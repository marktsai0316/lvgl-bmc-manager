#include "preferences.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/select.h>
using SOCKET=int;
#define closesocket close
#define INVALID_SOCKET (-1)
#endif
#include "discovery.h"
#include "transport.h"
#include "cJSON.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <future>
#include <memory>
#include <regex>
#include <set>
#include <stdexcept>
#include <system_error>
using namespace std;

bool startNetwork(){
#ifdef _WIN32
    WSADATA w;
    if(WSAStartup(MAKEWORD(2,2),&w)) return false;
#endif
    return curl_global_init(3L)==0;
}
void endNetwork(){
    curl_global_cleanup();
#ifdef _WIN32
    WSACleanup();
#endif
}

// 只接受明確指定的 IPv4 管理網段，單次最多 256 個位址。
Scope parseScope(string cidr){
    auto slash=cidr.find('/');
    in_addr ip{};
    if(slash==string::npos || !regex_match(cidr.substr(slash+1),regex("2[4-9]|3[0-2]")) ||
       inet_pton(AF_INET,cidr.substr(0,slash).c_str(),&ip)!=1) throw invalid_argument("Expected IPv4 /24 ... /32");
    unsigned n=1u<<(32-stoi(cidr.substr(slash+1)));
    unsigned base=ntohl(ip.s_addr)&~(n-1);
    if(!base || base>=0xe0000000u) throw invalid_argument("Invalid network");
    return {false,base+(n>2),n>2?n-2:n};
}

static string addr(unsigned n){
    in_addr ip{ }; ip.s_addr=htonl(n);
    char buf[32];
    return inet_ntop(AF_INET,&ip,buf,sizeof buf);
}
Scope typedScope(string& text){
    auto first=text.find_first_not_of(" \t");
    auto value=first==string::npos?"":text.substr(first,text.find_last_not_of(" \t")-first+1);
    if(value.find('/')==string::npos)value+="/32";
    auto result=parseScope(value);
    text=addr(result.first-(result.count>2))+value.substr(value.find('/'));
    return result;
}
static size_t receive(char* data,size_t size,size_t n,void* user){
    auto& s=*static_cast<string*>(user);
    if(size*n>262144-s.size()) return 0;
    s.append(data,size*n);
    return size*n;
}
static bool readRoot(const string& endpoint,bool lab,Node& node,bool* badCert=nullptr,const string& pin=""){
    auto route=tlsRoute(endpoint);
    if(!pin.empty()){route=TlsRoute{};route.authority=endpoint;route.pin=pin;}
    string body,url="https://"+route.authority+"/redfish/v1/";
    unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c) return false;
    auto set=[&](const char* key,auto value){
        auto opt=curl_easy_option_by_name(key);
        return opt && !curl_easy_setopt(c.get(),opt->id,value);
    };
    const char* ca=lab?"test.pem":getenv("BMC_CA_FILE");
    if(!set("URL",url.c_str()) || !set("PROXY","") || !set("FAILONERROR",1L) ||
       !set("CONNECTTIMEOUT_MS",1200L) || !set("TIMEOUT_MS",long(prefs::timeoutMs.load())) ||
       !set("NOSIGNAL",1L) || !set("WRITEFUNCTION",&receive) || !set("WRITEDATA",&body) ||
       (route.connect && !set("CONNECT_TO",route.connect.get())) ||
       (route.pin.empty() ? ca && !set("CAINFO",ca) : !set("PINNEDPUBLICKEY",route.pin.c_str()) ||
        !set("SSL_VERIFYPEER",0L) || !set("SSL_VERIFYHOST",0L))) return false;
    if(int rc=curl_easy_perform(c.get())){
        // 60 憑證未通過，77 無法讀取 CA 檔，90 公鑰與確認過的不同
        if(badCert) *badCert=rc==60||rc==77||rc==90;
        return false;
    }
    unique_ptr<cJSON,decltype(&cJSON_Delete)> doc(cJSON_Parse(body.c_str()),cJSON_Delete);
    auto field=[&](const char* k)->string{
        auto p=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc.get(),k));
        return p?p:"";
    };
    node.uuid=field("UUID");
    node.name=field("Name").substr(0,42);
    static const regex id("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}");
    if(field("RedfishVersion").empty() || !regex_match(node.uuid,id) ||
       !cJSON_IsObject(cJSON_GetObjectItemCaseSensitive(doc.get(),"Managers"))) return false;
    for(char& x:node.uuid) x=tolower((unsigned char)x);
    return node.uuid!="00000000-0000-0000-0000-000000000000";
}

// 同時檢查的位址數。沒有回應的位址要等到逾時，逐一檢查 /24 需數分鐘。
const unsigned checkers=32;
struct Checked {
    bool done=false,ok=false;
    Node node;
    CertInfo cert; // 憑證未通過時取得，否則 pin 為空
};
static Checked check(const string& ep,bool lab,bool announced){
    Checked out;
    out.node={"","",ep,announced};
    bool badCert=false;
    out.ok=readRoot(ep,lab,out.node,&badCert);
    if(!out.ok&&lab){
        out.node.endpoint="127.0.0.2"+ep.substr(ep.find(':'));
        out.node.announced=false;
        out.ok=readRoot(out.node.endpoint,true,out.node);
    }else if(!out.ok&&badCert)out.cert=trust::inspect(ep);
    out.done=true;
    return out;
}
Report discover(Scope scope,atomic_bool& cancel){
    Report out;
    vector<string> targets;
    for(unsigned i=0;i<scope.count;i++)
        targets.push_back(scope.lab?"127.0.0.1:"+to_string(18441+i):addr(scope.first+i));
    set<string> announced;
    SOCKET s=socket(AF_INET,SOCK_DGRAM,0);
    sockaddr_in dst{};
    dst.sin_family=AF_INET;
    dst.sin_port=htons(scope.lab?19190:1900);
    string host=scope.lab?"127.0.0.1":"239.255.255.250";
    inet_pton(AF_INET,host.c_str(),&dst.sin_addr);
    string st="urn:dmtf-org:service:redfish-rest:1";
    string msg="M-SEARCH * HTTP/1.1\r\nHOST: "+host+":"+to_string(ntohs(dst.sin_port))+
        "\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: "+st+"\r\n\r\n";
    if(s==INVALID_SOCKET || sendto(s,msg.data(),int(msg.size()),0,(sockaddr*)&dst,sizeof dst)<0)
        out.error="SSDP unavailable";
    else {
        auto until=chrono::steady_clock::now()+chrono::milliseconds(scope.lab?300:1300);
        while(!cancel && chrono::steady_clock::now()<until){
            fd_set f; FD_ZERO(&f); FD_SET(s,&f);
            timeval tv{0,40000};
            if(select(int(s+1),&f,nullptr,nullptr,&tv)<=0) continue;
            char data[4096]; int n=recv(s,data,sizeof data,0);
            if(n<=0) continue;
            string packet(data,n);
            for(char& ch:packet) ch=tolower((unsigned char)ch);
            // 公告僅作為提示，不追蹤外部 URL。
            if(packet.find("http/1.1 200")!=0 || packet.find(st)==string::npos) continue;
            for(auto& ep:targets)
                if(packet.find("location: https://"+ep+"/")!=string::npos ||
                   (!scope.lab && packet.find("location: https://"+ep+":443/")!=string::npos))
                    announced.insert(ep);
        }
    }
    if(s!=INVALID_SOCKET) closesocket(s);
    stable_partition(targets.begin(),targets.end(),[&](auto& x){return announced.count(x);});
    // 每個位址只寫入自己的欄位，全部完成後依原順序彙整，結果不受完成先後影響。
    vector<Checked> results(targets.size());
    atomic<size_t> next{0};
    auto work=[&]{
        for(size_t i;!cancel&&(i=next++)<targets.size();)
            results[i]=check(targets[i],scope.lab,announced.count(targets[i])>0);
    };
    {
        vector<future<void>> helpers;
        try{
            while(helpers.size()+1<min<size_t>(checkers,targets.size()))helpers.push_back(async(launch::async,work));
        }catch(const system_error&){} // 無法再建立執行緒時，以現有數量繼續
        work();
        for(auto& h:helpers)h.get();
    }
    set<string> seen;
    for(size_t i=0;i<targets.size();i++){
        auto& r=results[i];
        if(!r.done)continue;
        if(!r.ok){
            out.failed++;
            if(!r.cert.pin.empty())out.issues.push_back({targets[i],r.cert,trust::find(targets[i]).fingerprint});
        }else if(!seen.insert(r.node.uuid).second)out.conflicts++;
        else out.nodes.push_back(r.node);
    }
    sort(out.nodes.begin(),out.nodes.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
    return out;
}


bool probeCertificate(const CertIssue& issue,Node& node){
    node={"","",issue.endpoint,false};
    return !issue.cert.pin.empty() && readRoot(issue.endpoint,false,node,nullptr,issue.cert.pin);
}
bool verifyRoot(const Node& node,bool lab){
    Node fresh;
    return readRoot(node.endpoint,lab,fresh) && fresh.uuid==node.uuid;
}
