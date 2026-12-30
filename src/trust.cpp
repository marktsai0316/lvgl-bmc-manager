#include "trust.h"
#include "transport.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <vector>
#ifdef BMC_CRYPTO_RUNTIME
extern "C" {
struct X509;
struct X509_PUBKEY;
X509* d2i_X509(X509**,const unsigned char**,long);
void X509_free(X509*);
X509_PUBKEY* X509_get_X509_PUBKEY(const X509*);
int i2d_X509_PUBKEY(const X509_PUBKEY*,unsigned char**);
unsigned char* SHA256(const unsigned char*,size_t,unsigned char*);
int EVP_EncodeBlock(unsigned char*,const unsigned char*,int);
int EVP_DecodeBlock(unsigned char*,const unsigned char*,int);
}
#else
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <openssl/x509.h>
#endif
using namespace std;
namespace {
mutex gate;
filesystem::path file;
map<string,CertInfo> known;
const char* const tag="BMC-TRUST-1";
bool valid(const string& endpoint,const CertInfo& c){
    static const regex ep(R"([0-9]{1,3}(\.[0-9]{1,3}){3}(:[0-9]{1,5})?)"),
        fp("([0-9A-F]{2}:){31}[0-9A-F]{2}"),pin("sha256//[A-Za-z0-9+/]{43}=");
    return regex_match(endpoint,ep)&&regex_match(c.fingerprint,fp)&&regex_match(c.pin,pin);
}
// 憑證文字來自尚未信任的對方，只保留可列印的 ASCII。
string plain(string s){
    for(char& c:s)if(c<32||c>126)c='?';
    return s.substr(0,160);
}
void digest(CertInfo& out,const string& pem){
    const string head="-----BEGIN CERTIFICATE-----",tail="-----END CERTIFICATE-----";
    auto a=pem.find(head),b=pem.find(tail);
    if(a==string::npos||b==string::npos||b<a)return;
    string text;
    for(char c:pem.substr(a+head.size(),b-a-head.size()))if(!isspace((unsigned char)c))text+=c;
    if(text.empty()||text.size()%4||text.size()>65536)return;
    vector<unsigned char> der(text.size()/4*3+1);
    int size=EVP_DecodeBlock(der.data(),reinterpret_cast<const unsigned char*>(text.data()),int(text.size()));
    if(size<=0)return;
    for(size_t i=text.size();i&&text[i-1]=='=';i--)size--;
    const unsigned char* at=der.data();
    unique_ptr<X509,decltype(&X509_free)> cert(d2i_X509(nullptr,&at,size),X509_free);
    if(!cert||at!=der.data()+size)return;
    auto key=X509_get_X509_PUBKEY(cert.get());
    int length=key?i2d_X509_PUBKEY(key,nullptr):0;
    if(length<=0)return;
    vector<unsigned char> spki(length);
    auto to=spki.data();
    if(i2d_X509_PUBKEY(key,&to)!=length)return;
    unsigned char hash[32],encoded[64]{};
    if(!SHA256(der.data(),size,hash))return;
    string fingerprint;
    for(int i=0;i<32;i++){
        if(i)fingerprint+=':';
        fingerprint+="0123456789ABCDEF"[hash[i]>>4];fingerprint+="0123456789ABCDEF"[hash[i]&15];
    }
    if(!SHA256(spki.data(),spki.size(),hash))return;
    EVP_EncodeBlock(encoded,hash,32);
    out.fingerprint=fingerprint;
    out.pin="sha256//"+string(reinterpret_cast<char*>(encoded));
}
}
void trust::open(const string& dir){
    lock_guard<mutex> guard(gate);
    known.clear();
    file=filesystem::u8path(dir)/"bmc-trust.txt";
    ifstream in(file);
    string line;
    if(!getline(in,line)||line.substr(0,line.find('\r'))!=tag)return;
    // 格式不符的項目不生效，該端點會重新要求核對。
    while(getline(in,line)){
        istringstream row(line);
        string endpoint,extra;CertInfo c;
        if(row>>endpoint>>c.fingerprint>>c.pin&&!(row>>extra)&&valid(endpoint,c))known[endpoint]=c;
    }
}
CertInfo trust::find(const string& endpoint){
    lock_guard<mutex> guard(gate);
    auto it=known.find(endpoint);
    return it==known.end()?CertInfo{}:it->second;
}
// 呼叫端須持有 gate。寫入成功後才更新記憶體內的紀錄。
static void store(map<string,CertInfo> next){
    auto tmp=file;tmp+=".tmp";
    ofstream out(tmp,ios::trunc);
    out<<tag<<"\n";
    for(auto& item:next)out<<item.first<<" "<<item.second.fingerprint<<" "<<item.second.pin<<"\n";
    out.close();
    error_code ec;
    if(out)filesystem::rename(tmp,file,ec);
    if(!out||ec){
        filesystem::remove(tmp,ec);
        throw runtime_error("Cannot save the certificate");
    }
    known=move(next);
}
void trust::remember(const string& endpoint,const CertInfo& cert){
    lock_guard<mutex> guard(gate);
    if(file.empty()||!valid(endpoint,cert))throw runtime_error("Cannot save the certificate");
    auto next=known;
    next[endpoint]=cert;
    store(move(next));
}
void trust::forget(const string& endpoint){
    lock_guard<mutex> guard(gate);
    auto next=known;
    if(next.erase(endpoint))store(move(next));
}
CertInfo trust::inspect(const string& endpoint){
    CertInfo out;
    string url="https://"+endpoint+"/";
    unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    auto set=[&](const char* key,auto value){
        auto opt=curl_easy_option_by_name(key);
        return opt&&!curl_easy_setopt(c.get(),opt->id,value);
    };
    if(!c||!set("URL",url.c_str())||!set("PROXY","")||!set("NOSIGNAL",1L)||
       !set("CONNECTTIMEOUT_MS",1200L)||!set("TIMEOUT_MS",2500L)||!set("CONNECT_ONLY",1L)||
       !set("CERTINFO",1L)||!set("SSL_VERIFYPEER",0L)||!set("SSL_VERIFYHOST",0L)||curl_easy_perform(c.get()))return out;
    curl_certinfo* chain=nullptr;
    if(curl_easy_getinfo(c.get(),CURLINFO_CERTINFO,&chain)||!chain||chain->num_of_certs<1)return out;
    for(auto item=chain->certinfo[0];item;item=item->next){
        string text=item->data;
        auto take=[&](const char* key,string& to){
            if(!text.compare(0,strlen(key),key))to=plain(text.substr(strlen(key)));
        };
        take("Subject:",out.subject);take("Issuer:",out.issuer);
        take("Start date:",out.from);take("Expire date:",out.until);
        if(!text.compare(0,5,"Cert:"))digest(out,text);
    }
    return out;
}
