#include <mutex>
#include "manage.h"
#include "host_power.h"
#include <thread>
#include <algorithm>
#include "transport.h"
#include "cJSON.h"
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <cstdlib>
using namespace std;
void storeDevice(const Device&);
string vault(string,string,const string&);
namespace {
struct Reply {
    int code=0;
    string token,location,body;
};
size_t header(char* p,size_t a,size_t b,void* data){
    string s(p,a*b);
    auto& out=*static_cast<Reply*>(data);
    if(s.find("HTTP/")==0){
        auto pos=s.find(' ');
        if(pos!=string::npos) out.code=atoi(s.c_str()+pos+1);
    }
    auto pos=s.find(':');
    if(pos!=string::npos){
        string name=s.substr(0,pos);
        for(char& c:name) c=tolower((unsigned char)c);
        auto start=s.find_first_not_of(" \t",pos+1);
        if(start!=string::npos){
            auto val=s.substr(start);
            val.erase(val.find_last_not_of(" \r\n\t")+1);
            if(name=="x-auth-token") out.token=val;
            if(name=="location") out.location=val;
        }
    }
    return a*b;
}
size_t body(char* p,size_t a,size_t b,void* data){
    auto& out=static_cast<Reply*>(data)->body;
    if(out.size()+a*b>524288) return 0;
    out.append(p,a*b);return a*b;
}
using Json=unique_ptr<cJSON,decltype(&cJSON_Delete)>;
string field(cJSON* obj,const char* key){
    auto p=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj,key));
    return p?string(p).substr(0,128):"";
}
struct Client {
    string base;
    TlsRoute route;
    bool lab;
    string token,location;
    // 分頁查詢字串只接受這些字元，避免夾帶其他路徑或標頭。
    static bool pageQuery(const string& q){
        return regex_match(q,regex("[A-Za-z0-9$%&=_.~,:+-]{1,256}"));
    }
    Reply request(string path,string method="GET",const char* payload=nullptr,bool stream=false,string etag="",string query=""){
        // 僅在同一個已驗證端點內使用相對資源，不跟隨重新導向。
        if(path.find("/redfish/v1/")!=0 || path.find("..")!=string::npos ||
           path.find_first_of("?#\\\r\n")!=string::npos) throw runtime_error("Invalid Redfish resource");
        if(!query.empty()&&!pageQuery(query)) throw runtime_error("Invalid Redfish page");
        string url=base+path+(query.empty()?"":"?"+query);
        Reply r;
        auto list=curl_slist_append(nullptr,stream?"Accept: text/event-stream":"Content-Type: application/json");
        if(!list) throw bad_alloc();
        if(!etag.empty()){
            if(etag.find_first_of("\r\n")!=string::npos){curl_slist_free_all(list);throw runtime_error("Invalid ETag");}
            auto next=curl_slist_append(list,("If-Match: "+etag).c_str());
            if(!next){curl_slist_free_all(list);throw bad_alloc();}
            list=next;
        }
        if(!token.empty()){
            auto next=curl_slist_append(list,("X-Auth-Token: "+token).c_str());
            if(!next){curl_slist_free_all(list);throw bad_alloc();}
            list=next;
        }
        unique_ptr<curl_slist,decltype(&curl_slist_free_all)> headers(list,curl_slist_free_all);
        unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
        auto set=[&](const char* name,auto value){
            auto opt=curl_easy_option_by_name(name);
            if(!c || !opt || curl_easy_setopt(c.get(),opt->id,value)) throw runtime_error("HTTPS setup failed");
        };
        set("URL",url.c_str()); set("PROXY","");set("NOSIGNAL",1L);
        set("CONNECTTIMEOUT_MS",2500L);set("TIMEOUT_MS",6000L);
        set("HEADERFUNCTION",&header);set("HEADERDATA",&r);
        set("WRITEFUNCTION",&body);set("WRITEDATA",&r);
        set("HTTPHEADER",list);
        if(!route.pin.empty()){
            set("PINNEDPUBLICKEY",route.pin.c_str());
            set("SSL_VERIFYPEER",0L);set("SSL_VERIFYHOST",0L);
        }else if(auto ca=lab?"test.pem":getenv("BMC_CA_FILE")) set("CAINFO",ca);
        if(route.connect) set("CONNECT_TO",route.connect.get());
        if(payload) set("POSTFIELDS",payload);
        set("CUSTOMREQUEST",method.c_str());
        auto rc=curl_easy_perform(c.get());
        if(rc==7||(!stream&&rc==28))throw Unreachable11("Endpoint unreachable or timed out");
        if(rc&&!(stream&&rc==28&&r.code==200)) throw runtime_error("Connection or certificate failed");
        if(r.code==401 || r.code==403) throw runtime_error("Authentication denied. No retry.");
        if(r.code<200 || r.code>299) throw runtime_error("Redfish HTTP "+to_string(r.code));
        return r;
    }
    Json get(const string& path,const string& query=""){
        auto r=request(path,"GET",nullptr,false,"",query);
        Json v(cJSON_Parse(r.body.c_str()),cJSON_Delete);
        if(!v) throw runtime_error("Invalid Redfish response");
        return v;
    }
    void logout(){
        string path=move(location);location.clear();
        request(path,"DELETE");
        token.clear();
    }
    ~Client(){if(!location.empty()) try{logout();}catch(...){}}
};
}
#include "readings.inc"
#include "power_redfish.inc"
#include "event_reader.inc"
#include "config_reader.inc"
#include "remote_reader.inc"
#include "login_password.h"
static Device verifyLogin(Node node,bool lab,string profile,string user,const string& password){
    if(profile.empty() || user.empty()) throw runtime_error("Enter profile and username");
    if(!verifyRoot(node,lab)) throw runtime_error("Certificate, connection or device identity changed");
    auto session=make_shared<Client>();
    auto& c=*session; c.route=tlsRoute(node.endpoint); c.base="https://"+c.route.authority; c.lab=lab;
    Json auth(cJSON_CreateObject(),cJSON_Delete);
    cJSON_AddStringToObject(auth.get(),"UserName",user.c_str());
    cJSON_AddStringToObject(auth.get(),"Password",password.c_str());
    unique_ptr<char,decltype(&cJSON_free)> payload(cJSON_PrintUnformatted(auth.get()),cJSON_free);
    if(!payload) throw bad_alloc();
    auto login=c.request("/redfish/v1/SessionService/Sessions","POST",payload.get());
    if(login.location.find(c.base+"/")==0) login.location.erase(0,c.base.size());
    if(login.token.empty() || login.token.find_first_of("\r\n")!=string::npos ||
       !regex_match(login.location,regex("/redfish/v1/SessionService/Sessions/[A-Za-z0-9._~-]+/?")))
        throw runtime_error("Session headers missing or invalid");
    c.location=login.location; c.token=login.token;
    auto root=c.get("/redfish/v1/");
    auto managers=c.get(field(cJSON_GetObjectItem(root.get(),"Managers"),"@odata.id"));
    auto first=cJSON_GetArrayItem(cJSON_GetObjectItem(managers.get(),"Members"),0);
    auto link=field(first,"@odata.id");
    if(link.find("/redfish/v1/Managers/")!=0) throw runtime_error("Manager not found");
    auto m=c.get(link);
    Device d{node,profile,user,field(m.get(),"Model"),field(m.get(),"FirmwareVersion"),
             field(cJSON_GetObjectItem(m.get(),"Status"),"Health")};
    d.manager={field(m.get(),"ManagerType"),field(m.get(),"Name"),field(m.get(),"UUID")};
    auto chassis=field(cJSON_GetObjectItem(root.get(),"Chassis"),"@odata.id");
    auto gate=make_shared<mutex>();
    if(lab&&regex_match(node.endpoint,regex(R"(127\.0\.0\.[12]:184(4[1-9]|50))"))&&user=="operator"){
        d.remote=[session,node,gate](string op,string revision){
            lock_guard<mutex> guard(*gate);
            return remote08(*session,node,op,revision);
        };
        d.firmwareCall=[session,node,gate](const fw::Image& img,bool write){
            lock_guard<mutex> guard(*gate);
            if(!verifyRoot(node,true))throw runtime_error("Lab identity mismatch");
            auto info=session->get("/redfish/v1/UpdateService");
            string path="/redfish/v1/UpdateService/LabPush";
            if(field(info.get(),"LabPush")!=path)throw runtime_error("No lab update service");
            fw::Inventory current{field(info.get(),"Model"),field(info.get(),img.component.c_str())};
            if(write){
                if(current.model!=img.model||fw::version(current.version)>=fw::version(img.version))
                    throw runtime_error("Inventory changed");
                string hex;
                for(unsigned char b:img.bytes){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
                auto data=R"({"Component":")"+img.component+R"(","Image":")"+hex+R"("})";
                session->request(path,"POST",data.c_str());
            }
            return current;
        };
    }
    d.configure=[session,gate,node,user](int area,Option06 row,string value){
        lock_guard<mutex> guard(*gate);
        return configure06(*session,node,user,area,row,value);
    };
    d.events=[session,link](bool stream,bool poll){return receiveEvents(*session,link,stream,poll);};
    d.power=[session,node,gate](const string& action){lock_guard<mutex> guard(*gate);return powerRequest(*session,node,action);};
    // 主機電源為選讀欄位，缺少資源時保留登入結果。
    auto fetch=[session](const string& path){return session->get(path);};
    string host;
    try{
        host=dashboardPower::locate(root.get(),fetch);
        if(!host.empty()){
            auto system=fetch(host);
            d.hostPower=dashboardPower::power(system.get());
            d.host={field(system.get(),"Manufacturer"),field(system.get(),"Model"),field(system.get(),"UUID")};
        }
    }catch(const runtime_error&){}
    d.hostRead=true;
    if(!chassis.empty()) d.sample=[session,chassis,gate,host,fetch]{
        lock_guard<mutex> guard(*gate);
        auto out=collectSensors(*session,chassis);
        // 電源讀取失敗時視為未知，不影響這一輪的感測器讀值。
        if(!host.empty())try{out.power=dashboardPower::state(host,fetch);}catch(const runtime_error&){}
        return out;
    };
    return d;
}
Device authenticate(Node node,bool lab,string profile,string user,string password,bool remember){
    return withPassword(profile,user,move(password),remember,vault,[&](const string& value){
        return verifyLogin(node,lab,profile,user,value);
    });
}
