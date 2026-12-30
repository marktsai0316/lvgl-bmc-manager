#include "preferences.h"
#include "events.h"
#include "transport.h"
#include <memory>
#include <regex>
#include <cstring>
#include <cstdlib>
#include <stdexcept>
using namespace std;
namespace {
string setting(const char* key){
    auto s=getenv(key);return s?s:"";
}
struct Payload {string body;size_t offset=0;};
size_t readMail(char* dst,size_t size,size_t count,void* data){
    auto& p=*static_cast<Payload*>(data);
    size_t n=min(size*count,p.body.size()-p.offset);
    memcpy(dst,p.body.data()+p.offset,n);p.offset+=n;return n;
}
size_t discardBody(char*,size_t size,size_t count,void*){return size*count;}
size_t statusHeader(char* buf,size_t size,size_t count,void* data){
    string line(buf,size*count);
    if(line.rfind("HTTP/",0)==0&&line.find(' ')!=string::npos)
        *static_cast<int*>(data)=atoi(line.c_str()+line.find(' ')+1);
    return size*count;
}
bool sendOne(bool mail,bool test,string url,string payload){
    if(url.empty())return true;
    if(url.find_first_of("\r\n\t ")!=string::npos)return false;
    if(mail?!regex_match(url,regex("smtps://[A-Za-z0-9.-]+(:[0-9]+)?/?")):
        !regex_match(url,regex("https://[A-Za-z0-9.-]+(:[0-9]+)?/[^#]*")))return false;
    auto from=test?"test@example.invalid":setting("BMC_MAIL_FROM");
    auto to=test?"alerts@example.invalid":setting("BMC_MAIL_TO");
    auto user=test?"":setting("BMC_MAIL_USER");
    auto password=test?"":setting("BMC_MAIL_PASSWORD");
    regex address("[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+");
    if(mail&&(!regex_match(from,address)||!regex_match(to,address)||user.empty()!=password.empty()))return false;
    string sender="<"+from+">",recipient="<"+to+">";
    Payload msg{"From: "+sender+"\r\nTo: "+recipient+"\r\nSubject: BMC Manager event\r\nContent-Type: text/plain; charset=utf-8\r\n\r\n"+payload+"\r\n"};
    unique_ptr<curl_slist,decltype(&curl_slist_free_all)> list(
        curl_slist_append(nullptr,mail?recipient.c_str():"Content-Type: application/json"),curl_slist_free_all);
    unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!list||!c)return false;
    auto set=[&](const char* name,auto value){
        auto opt=curl_easy_option_by_name(name);
        if(!opt||curl_easy_setopt(c.get(),opt->id,value))throw runtime_error("Delivery setup failed");
    };
    int status=0;
    set("URL",url.c_str());set("PROXY","");set("NOSIGNAL",1L);
    set("CONNECTTIMEOUT_MS",2500L);set("TIMEOUT_MS",6000L);
    set("WRITEFUNCTION",&discardBody);
    if(test)set("CAINFO","test.pem");
#ifdef _WIN32
    // 隨附的 libcurl 沒有 CA 清單，改用 Windows 信任的憑證（CURLSSLOPT_NATIVE_CA）。憑證鏈與名稱仍會檢查。
    else set("SSL_OPTIONS",1L<<4);
#endif
    if(mail){
        set("MAIL_FROM",sender.c_str());set("MAIL_RCPT",list.get());
        if(!user.empty()){set("USERNAME",user.c_str());set("PASSWORD",password.c_str());}
        set("READFUNCTION",&readMail);set("READDATA",&msg);set("UPLOAD",1L);
    }else{
        set("HTTPHEADER",list.get());set("POSTFIELDS",payload.c_str());
        set("HEADERFUNCTION",&statusHeader);set("HEADERDATA",&status);
    }
    return curl_easy_perform(c.get())==0&&(mail||(status>=200&&status<300));
}
}
bool externalEnabled(){
    return setting("BMC_NOTIFY")=="1"&&((prefs::hook&&!setting("BMC_WEBHOOK").empty())||(prefs::mail&&!setting("BMC_SMTP").empty()));
}
bool deliverNotice(string payload,bool test){
    try{
        if(!test&&!externalEnabled())return false;
        bool hook=(!test&&!prefs::hook)||sendOne(false,test,test?"https://127.0.0.1:18441/test-event":setting("BMC_WEBHOOK"),payload);
        bool mail=(!test&&!prefs::mail)||sendOne(true,test,test?"smtps://127.0.0.1:18451":setting("BMC_SMTP"),payload);
        return hook&&mail;
    }catch(...){return false;}
}
