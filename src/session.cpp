#include <mutex>
#include <cstring>
#include <random>
#include <fstream>
#include "manage.h"
#include "discovery.h"
#include "host_power.h"
#include "bmc_mac.h"
#include <thread>
#include <algorithm>
#include "transport.h"
#include "trust.h"
#include "cJSON.h"
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <iomanip>
#include <cstdlib>
using namespace std;
void storeDevice(const Device&);
string vault(string,string,const string&);
namespace {
struct Reply {
    int code=0;
    string token,location,etag,body;
    size_t limit=524288;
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
            if(name=="etag") out.etag=val;
        }
    }
    return a*b;
}
size_t body(char* p,size_t a,size_t b,void* data){
    auto& out=static_cast<Reply*>(data)->body;
    if(out.size()+a*b>static_cast<Reply*>(data)->limit) return 0;
    out.append(p,a*b);return a*b;
}
using Json=unique_ptr<cJSON,decltype(&cJSON_Delete)>;
string field(cJSON* obj,const char* key){
    auto p=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(obj,key));
    return p?string(p).substr(0,128):"";
}
// what() 維持固定文字，detail 保留狀態碼、連線錯誤碼與 Redfish 訊息代碼，供稽核判斷原因。
struct RequestError:runtime_error {
    string detail,path;
    RequestError(const string& text,string more,string where):runtime_error(text),detail(move(more)),path(move(where)){}
};
// 401 或 403。與其他錯誤分開，避免被當成一般失敗而改試其他資源。
struct Denied:runtime_error {
    string detail,path;
    Denied(string more,string where):runtime_error("Authentication denied. No retry."),detail(move(more)),path(move(where)){}
};
// 登入成功後 BMC 又拒絕這次登入，與帳號或密碼錯誤分開顯示。
const char* const cutOff="Signed in, but the BMC then refused this session. Wait a few minutes, then sign in again.";
// 只取訊息代碼的最後一段，不帶出 BMC 的自由文字。
string messageId(const string& reply){
    Json v(cJSON_Parse(reply.c_str()),cJSON_Delete);
    auto error=cJSON_GetObjectItemCaseSensitive(v.get(),"error");
    vector<string> found;
    cJSON* item=nullptr;
    cJSON_ArrayForEach(item,cJSON_GetObjectItemCaseSensitive(error,"@Message.ExtendedInfo"))found.push_back(field(item,"MessageId"));
    found.push_back(field(error,"code"));
    string general;
    for(auto& id:found){
        id.erase(0,id.rfind('.')+1);
        if(!regex_match(id,regex("[A-Za-z0-9_-]{1,64}")))continue;
        if(id!="GeneralError")return id;
        general=id;
    }
    return general;
}
// BMC 指出的欄位。只回傳這次送出的欄位名稱，不帶出值，因為部分 BMC 會附上原值（包含密碼）。
string rejectedField(const string& reply,const char* payload){
    if(!payload)return "";
    Json v(cJSON_Parse(reply.c_str()),cJSON_Delete),sent(cJSON_Parse(payload),cJSON_Delete);
    cJSON *item=nullptr,*key=nullptr;
    cJSON_ArrayForEach(item,cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(v.get(),"error"),"@Message.ExtendedInfo"))
        for(const char* list:{"RelatedProperties","MessageArgs"}){
            auto all=cJSON_GetObjectItemCaseSensitive(item,list);
            for(int i=cJSON_GetArraySize(all)-1;i>=0;i--){
                auto text=cJSON_GetStringValue(cJSON_GetArrayItem(all,i));
                if(!text)continue;
                string name=text;
                if(*list=='R')name.erase(0,name.rfind('/')+1);
                cJSON_ArrayForEach(key,sent.get())if(key->string&&name==key->string)return name;
            }
        }
    return "";
}
struct UploadBody;
thread_local const atomic_bool* readStop=nullptr;
int checkStop(void*,long long,long long,long long,long long){return readStop&&*readStop;}
const char* const signInPath="/redfish/v1/SessionService/Sessions";
struct Client {
    Reply upload(const string& path,const string& type,UploadBody& body,unsigned long long length);
    string base;
    string pin; // 已確認的公鑰，存在時取代憑證鏈與名稱檢查
    bool lab;
    string token,location;
    mutex keys; // 自動重新登入會更換權杖，其他執行緒可能同時送出要求
    string key(){lock_guard<mutex> guard(keys);return token;}
    // 分頁查詢字串只接受這些字元，避免夾帶其他路徑或標頭。
    static bool pageQuery(const string& q){
        return regex_match(q,regex("[A-Za-z0-9$%&=_.~,:+-]{1,256}"));
    }
    Reply request(string path,string method="GET",const char* payload=nullptr,bool stream=false,string etag="",string query="",bool large=false){
        if(readStop&&*readStop)throw runtime_error("Reading stopped");
        // 僅在同一個已驗證端點內使用相對資源，不跟隨重新導向。
        if(path.find("/redfish/v1/")!=0 || path.find("..")!=string::npos ||
           path.find_first_of("?#\\\r\n")!=string::npos) throw runtime_error("Invalid Redfish resource");
        if(!query.empty()&&!pageQuery(query)) throw runtime_error("Invalid Redfish page");
        string url=base+path+(query.empty()?"":"?"+query);
        Reply r;
        if(large)r.limit=16<<20; // BIOS 說明資料可能有數 MB
        auto list=curl_slist_append(nullptr,stream?"Accept: text/event-stream":"Content-Type: application/json");
        if(!list) throw bad_alloc();
        if(!etag.empty()){
            if(etag.find_first_of("\r\n")!=string::npos){curl_slist_free_all(list);throw runtime_error("Invalid ETag");}
            auto next=curl_slist_append(list,("If-Match: "+etag).c_str());
            if(!next){curl_slist_free_all(list);throw bad_alloc();}
            list=next;
        }
        // 登入時不附上舊的權杖，避免因權杖失效而被拒。
        if(auto now=key();!now.empty()&&!(method=="POST"&&path==signInPath)){
            auto next=curl_slist_append(list,("X-Auth-Token: "+now).c_str());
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
        set("CONNECTTIMEOUT_MS",2500L);set("TIMEOUT_MS",large?20000L:6000L);
        if(large)set("ACCEPT_ENCODING","");
        if(readStop){set("NOPROGRESS",0L);set("XFERINFOFUNCTION",&checkStop);}
        set("HEADERFUNCTION",&header);set("HEADERDATA",&r);
        set("WRITEFUNCTION",&body);set("WRITEDATA",&r);
        set("HTTPHEADER",list);
        secure(set);
        if(payload) set("POSTFIELDS",payload);
        set("CUSTOMREQUEST",method.c_str());
        auto rc=curl_easy_perform(c.get());
        if(rc==7||(!stream&&rc==28))throw Unreachable11("Endpoint unreachable or timed out",(rc==28?"timeout at ":"unreachable at ")+path);
        if(rc&&!(stream&&rc==28&&r.code==200)) throw RequestError("Connection or certificate failed","connection "+to_string(int(rc))+(r.code?" HTTP "+to_string(r.code):""),path);
        return accepted(move(r),path,payload);
    }
    // 所有要求共用相同的憑證檢查。
    template<class Set> void secure(Set& set){
        if(!pin.empty()){
            set("PINNEDPUBLICKEY",pin.c_str());
            set("SSL_VERIFYPEER",0L);set("SSL_VERIFYHOST",0L);
        }else if(lab) set("CAINFO","test.pem");
    }
    static Reply accepted(Reply r,const string& path,const char* payload=nullptr){
        if(r.code<200 || r.code>299) {
            auto id=messageId(r.body),text="HTTP "+to_string(r.code);
            auto detail=id.empty()?text:text+" "+id,where=rejectedField(r.body,payload);
            if(!where.empty())detail+=" "+where;
            if(r.code==401||r.code==403)throw Denied(detail,path);
            throw RequestError("Redfish "+text,detail,path);
        }
        return r;
    }
    Json get(const string& path,const string& query="",bool large=false){
        auto r=request(path,"GET",nullptr,false,"",query,large);
        Json v(cJSON_Parse(r.body.c_str()),cJSON_Delete);
        if(!v) throw runtime_error("Invalid Redfish response");
        return v;
    }
    void logout(){
        string path=move(location);location.clear();
        request(path,"DELETE");
        lock_guard<mutex> guard(keys);
        token.clear();
    }
    // 只查詢目前的工作階段，不重送密碼，不會增加登入失敗次數。
    bool alive(string& note){
        try{request(location);note="session still valid";return true;}
        catch(const Denied& e){note="session check "+e.detail;}
        catch(const RequestError& e){note="session check "+e.detail;}
        catch(const Unreachable11&){note="session check unreachable";}
        catch(const runtime_error&){note="session check failed";}
        return false;
    }
    // 建立工作階段並記下權杖。失敗時保留原本的內容。
    void signIn(const string& user,const string& password){
        Json auth(cJSON_CreateObject(),cJSON_Delete);
        cJSON_AddStringToObject(auth.get(),"UserName",user.c_str());
        cJSON_AddStringToObject(auth.get(),"Password",password.c_str());
        unique_ptr<char,decltype(&cJSON_free)> payload(cJSON_PrintUnformatted(auth.get()),cJSON_free);
        if(!payload) throw bad_alloc();
        auto login=request(signInPath,"POST",payload.get());
        if(login.location.find(base+"/")==0) login.location.erase(0,base.size());
        if(login.token.empty() || login.token.find_first_of("\r\n")!=string::npos ||
           !regex_match(login.location,regex("/redfish/v1/SessionService/Sessions/[A-Za-z0-9._~-]+/?")))
            throw runtime_error("Session headers missing or invalid");
        lock_guard<mutex> guard(keys);
        location=login.location;token=login.token;
    }
    ~Client(){if(!location.empty()) try{logout();}catch(...){}}
};
}
#include "readings.inc"
#include "power_redfish.inc"
#include "led_redfish.inc"
#include "event_reader.inc"
#include "account_rules.h"
#include "config_reader.inc"
#include "bios_reader.inc"
#include "time_redfish.inc"
#include "account_redfish.inc"
#include "firmware_reader.inc"
#include "hardware_reader.inc"
#include "boot_redfish.inc"
#include "remote_support.inc"
#include "firmware_upload.inc"
#include "remote_reader.inc"
#include "login_password.h"
// 以已儲存的密碼重新登入。先核對裝置身分與憑證，才送出密碼。空字串表示成功，逾時另外拋出。
static string signInAgain(Client& c,const Node& node,bool lab,const string& profile,const string& user){
    auto problem=rootProblem(node,lab);
    if(problem=="connection 28"||problem=="connection 7")throw Unreachable11("Endpoint unreachable or timed out");
    if(!problem.empty())return problem;
    try{c.signIn(user,vault(profile,user,""));return "";}
    catch(const Unreachable11&){throw;}
    catch(const Denied& e){return e.detail;}
    catch(const RequestError& e){return e.detail;}
    catch(const exception& e){return e.what();}
}
// 送出密碼前核對裝置身分與憑證，不符時說明原因。空字串表示通過。
static string loginProblem(const Node& node,bool lab){
    auto problem=rootProblem(node,lab);
    if(problem.empty())return "";
    if(problem.rfind("connection ",0)==0)return "Cannot connect to the device. Check its power and network, then try again.";
    if(problem.rfind("HTTP ",0)==0)return "The BMC is not ready ("+problem+"). Wait a moment and try again.";
    auto now=recheck(node.endpoint,lab,false);
    if(!now.issues.empty())return certificateChanged;
    if(!now.nodes.empty()&&now.nodes[0].uuid!=node.uuid)return "A different device now uses this address. No password was sent.";
    return "Certificate, connection or device identity changed";
}
// stored 表示這次登入使用已儲存的密碼，或已選擇儲存。
static Device verifyLogin(Node node,bool lab,string profile,string user,const string& password,bool stored){
    if(profile.empty() || user.empty()) throw runtime_error("Enter profile and username");
    auto problem=loginProblem(node,lab);
    if(!problem.empty())throw runtime_error(problem);
    auto session=make_shared<Client>();
    auto& c=*session; c.pin=trust::find(node.endpoint).pin; c.base="https://"+node.endpoint; c.lab=lab;
    try{c.signIn(user,password);}
    catch(const Denied& e){
        throw runtime_error(e.detail.rfind("HTTP 401",0)==0?"The BMC rejected the username or password.":
            "The BMC refused the sign-in (HTTP 403). Check the account, or wait a few minutes and try again.");
    }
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
        d.install=[session,node](const fw::Order& order,fw::Progress& p){return installFirmware(*session,node,order,p);};
    }
    d.detect=[session,node](const atomic_bool& stop){return readSupport(*session,node,stop);};
    d.hardware=[session,node](const atomic_bool& stop){return readHardware(*session,node,stop);};
    d.partVersion=[session](const string& path){return partVersion(*session,path);};
    d.configure=[session,gate,node,user](int area,Option06 row,string value){
        lock_guard<mutex> guard(*gate);
        return configure06(*session,node,user,area,row,value);
    };
    auto marks=make_shared<map<string,LogMark>>();
    d.events=[session,link,marks](bool stream,bool poll){return receiveEvents(*session,link,stream,poll,*marks);};
    d.power=[session,node,gate](const string& action){lock_guard<mutex> guard(*gate);return powerRequest(*session,node,action);};
    // 主機電源為選讀欄位，缺少資源時保留登入結果。
    auto fetch=[session](const string& path){return session->get(path);};
    string host;
    try{
        host=dashboardPower::locate(root.get(),fetch);
        if(!host.empty()){
            auto system=fetch(host);
            d.hostPower=dashboardPower::power(system.get());
            d.led=dashboardPower::indicator(system.get());
            d.host={field(system.get(),"Manufacturer"),field(system.get(),"Model"),field(system.get(),"UUID"),
                field(system.get(),"BiosVersion")};
        }
    }catch(const runtime_error&){}
    if(!host.empty())d.powerState=[session,host]{
        auto system=session->get(host);
        return PowerResult{"",dashboardPower::power(system.get()),field(system.get(),"LastResetTime")};
    };
    d.hostRead=d.biosRead=true;
    d.indicate=[session,node,gate,host](const string& state){lock_guard<mutex> guard(*gate);return ledRequest(*session,node,host,state);};
    // MAC 位址同樣選讀。單一介面讀取失敗時略過，端點沒有回應時不再逐一嘗試。
    try{
        d.manager.mac=bmcMac::read(m.get(),link,node.endpoint.substr(0,node.endpoint.find(':')),[&](const string& path){
            try{return c.get(path);}
            catch(const Unreachable11&){throw;}
            catch(const runtime_error&){return Json(nullptr,cJSON_Delete);}
        });
    }catch(const runtime_error&){}
    d.macRead=true;
    d.halt=make_shared<atomic_bool>(false);
    d.powerOptions=[session,halt=d.halt]{return readPowerOptions(*session,*halt);};
    d.renew=make_shared<atomic_bool>(true);
    auto renewals=make_shared<int>(0); // 上次完整讀取後自動登入的次數
    if(!chassis.empty()) d.sample=[session,chassis,gate,host,fetch,lab,node,profile,user,stored,renewals,halt=d.halt,renew=d.renew]{
        unique_lock<mutex> guard(*gate);
        // 等待時讓出工作階段，電源等操作不必等到確認結束。模擬器縮短為五十分之一。
        auto rest=[&](int ms){
            guard.unlock();
            auto until=chrono::steady_clock::now()+chrono::milliseconds(lab?ms/50:ms);
            while(!*halt&&chrono::steady_clock::now()<until)
                this_thread::sleep_for(min<chrono::steady_clock::duration>(chrono::milliseconds(50),until-chrono::steady_clock::now()));
            guard.lock();
            if(*halt)throw SampleHalted();
        };
        Samples out;
        try{out=collectSensors(*session,chassis);*renewals=0;}
        catch(const RequestError& e){throw SampleError(e.what(),e.detail+" at "+e.path,false);}
        catch(const Denied& e){
            // BMC 可能在忙碌時誤拒單一請求。稍候確認登入是否仍有效，再決定略過這一輪或停止。
            string note;
            auto refused=[&]{return note.rfind("session check HTTP 403",0)==0;};
            rest(1000);
            bool valid=session->alive(note);
            // 403 可能只是暫時不接受要求，隔久一點再確認。401 表示登入已不存在，不再等待。
            int waited=1;
            for(int more:{5,10,15}){
                if(valid||!refused())break;
                rest(more*1000);waited+=more;
                valid=session->alive(note);
            }
            if(waited>1)note+=" after "+to_string(waited)+" s";
            bool ended=!valid&&note.rfind("session check HTTP 40",0)==0;
            auto detail=e.detail+" at "+e.path+"; "+note;
            // 登入已不存在時，用已儲存的密碼重新登入一次。連續三次登入後仍無法讀完一輪就停止。
            if(!valid&&note.rfind("session check HTTP 401",0)==0&&*renew){
                if(*halt)throw SampleHalted();
                if(!stored)detail+="; password not saved";
                else if(*renewals<3){
                    ++*renewals;
                    string why;
                    // 沒有回應時密碼未被判斷，視為逾時處理。
                    try{why=signInAgain(*session,node,lab,profile,user);}
                    catch(const Unreachable11& lost){throw Unreachable11(lost.what(),detail+"; automatic sign-in timed out");}
                    if(why.empty())throw SampleError(e.what(),detail+"; signed in again",true,true);
                    detail+="; automatic sign-in failed; "+why;
                }
            }
            throw SampleError(ended?cutOff:e.what(),detail,valid);
        }
        // 主機資源讀取失敗時電源視為未知，不影響這一輪的感測器讀值。主機沒有指示燈時沿用機箱的。
        if(!host.empty())try{
            auto system=fetch(host);
            out.power=dashboardPower::power(system.get());
            auto led=dashboardPower::indicator(system.get());
            if(!led.empty()&&(led!="Unknown"||out.led.empty()))out.led=led;
        }catch(const runtime_error&){}
        return out;
    };
    d.remoteSupport=[session,node,host](const atomic_bool& stop){return readRemoteSupport(*session,node,host,stop);};
    d.setBoot=[session,gate,node,host](const rc::Boot& seen,const string& choice){
        lock_guard<mutex> guard(*gate);
        return writeBoot(*session,node,host,seen,choice);
    };
    return d;
}
void stopReading(const atomic_bool* stop){readStop=stop;}
Device authenticate(Node node,bool lab,string profile,string user,string password,bool remember){
    const bool stored=remember||password.empty();
    return withPassword(profile,user,move(password),remember,vault,[&](const string& value){
        try{return verifyLogin(node,lab,profile,user,value,stored);}
        catch(const Denied&){throw runtime_error(cutOff);}
    });
}
