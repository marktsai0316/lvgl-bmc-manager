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
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <thread>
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
// 部分 BMC 在 HTTPS 回應標頭提供製造商與型號，只供顯示，不用於判斷身分。
static size_t makerHeader(char* data,size_t size,size_t n,void* user){
    auto& node=*static_cast<Node*>(user);
    string line(data,size*n);
    auto colon=line.find(':');
    if(colon==string::npos)return size*n;
    string name=line.substr(0,colon),value;
    for(char& c:name)c=tolower((unsigned char)c);
    if(name!="x-manufacturer"&&name!="x-model")return size*n;
    // 只保留可列印的 ASCII，避免控制字元或無效編碼進入畫面。
    for(char c:line.substr(colon+1))if(c>=' '&&c<='~')value+=c;
    auto first=value.find_first_not_of(' ');
    value=first==string::npos?"":value.substr(first,value.find_last_not_of(' ')-first+1);
    (name=="x-model"?node.model:node.maker)=value.substr(0,42);
    return size*n;
}
static bool readRoot(const string& endpoint,bool lab,Node& node,bool* badCert=nullptr,const string& pin="",string* problem=nullptr){
    // 已確認的公鑰取代憑證鏈與名稱檢查，沒有紀錄時維持一般驗證。
    auto key=pin.empty()?trust::find(endpoint).pin:pin;
    string body,url="https://"+endpoint+"/redfish/v1/";
    unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    if(!c) return false;
    auto set=[&](const char* key,auto value){
        auto opt=curl_easy_option_by_name(key);
        return opt && !curl_easy_setopt(c.get(),opt->id,value);
    };
    node.maker.clear();node.model.clear();
    if(!set("URL",url.c_str()) || !set("PROXY","") || !set("FAILONERROR",1L) ||
       !set("CONNECTTIMEOUT_MS",1200L) || !set("TIMEOUT_MS",long(prefs::timeoutMs.load())) ||
       !set("NOSIGNAL",1L) || !set("WRITEFUNCTION",&receive) || !set("WRITEDATA",&body) ||
       !set("HEADERFUNCTION",&makerHeader) || !set("HEADERDATA",&node) ||
       (key.empty() ? lab && !set("CAINFO","test.pem") : !set("PINNEDPUBLICKEY",key.c_str()) ||
        !set("SSL_VERIFYPEER",0L) || !set("SSL_VERIFYHOST",0L))) return false;
    if(int rc=curl_easy_perform(c.get())){
        // 60 憑證未通過，77 沒有可用的 CA 清單，90 公鑰與確認過的不同
        bool bad=rc==60||rc==77||rc==90;
        if(badCert) *badCert=bad;
        // 憑證以外的失敗另外說明，不當成裝置身分改變。
        if(problem&&!bad){
            long code=0;auto info=curl_easy_getinfo(c.get(),0x200002,&code); // CURLINFO_RESPONSE_CODE
            *problem=rc==22&&!info?"HTTP "+to_string(code):"connection "+to_string(rc);
        }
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
    CertIssue issue; // 憑證未通過時取得，否則 pin 為空
};
CertIssue untrusted(const string& endpoint){
    CertIssue out{endpoint,trust::inspect(endpoint),trust::find(endpoint).fingerprint};
    // 讀到標頭就保留，不要求內容是有效的 Redfish 服務根。
    Node seen;
    probeCertificate(out,seen);
    out.maker=seen.maker;out.model=seen.model;
    return out;
}
static Checked check(const string& ep,bool lab,bool announced){
    Checked out;
    out.node={"","",ep,announced};
    bool badCert=false;
    out.ok=readRoot(ep,lab,out.node,&badCert);
    if(!out.ok&&lab){
        out.node.endpoint="127.0.0.2"+ep.substr(ep.find(':'));
        out.node.announced=false;
        out.ok=readRoot(out.node.endpoint,true,out.node);
    }else if(!out.ok&&badCert){out.issue=untrusted(ep);out.issue.announced=announced;}
    out.done=true;
    return out;
}
static const string redfishService="urn:dmtf-org:service:redfish-rest:1";
bool announces(const string& packet,const string& endpoint){
    istringstream in(packet);
    string line;
    auto next=[&]{
        if(!getline(in,line))return false;
        for(char& c:line)c=tolower((unsigned char)c);
        return true;
    };
    auto trim=[](const string& s){
        auto a=s.find_first_not_of(" \t\r");
        return a==string::npos?string():s.substr(a,s.find_last_not_of(" \t\r")-a+1);
    };
    if(!next()||line.rfind("http/1.1 200",0)!=0)return false;
    bool service=false,match=false;
    while(next()){
        auto colon=line.find(':');
        if(colon==string::npos)continue;
        auto name=trim(line.substr(0,colon)),value=trim(line.substr(colon+1));
        // 服務類型可附加次版本，例如 redfish-rest:1:4。
        if(name=="st")service=value==redfishService||value.rfind(redfishService+":",0)==0;
        // 標準以 AL 提供服務網址。部分裝置放在 LOCATION，標準中 LOCATION 指向 UPnP 描述檔。
        else if(name=="al"||name=="location")for(auto& url:{"https://"+endpoint,"https://"+endpoint+":443"})
            match|=value==url||value.rfind(url+"/",0)==0;
    }
    return service&&match;
}

// 有多張網卡時，系統預設的多播介面不一定通往掃描範圍，改用路由表選出的介面。
static bool routeSource(unsigned target,in_addr& source){
    SOCKET probe=socket(AF_INET,SOCK_DGRAM,0);
    if(probe==INVALID_SOCKET)return false;
    sockaddr_in to{},local{};
    to.sin_family=AF_INET;to.sin_port=htons(1900);to.sin_addr.s_addr=htonl(target);
    socklen_t size=sizeof local;
    // UDP 的 connect 只查詢路由，不送出封包。
    bool ok=!connect(probe,reinterpret_cast<sockaddr*>(&to),sizeof to)&&!getsockname(probe,reinterpret_cast<sockaddr*>(&local),&size);
    closesocket(probe);
    source=local.sin_addr;
    return ok&&source.s_addr;
}
static void useRoute(SOCKET s,unsigned target){
    in_addr source{};
    if(routeSource(target,source))
        setsockopt(s,IPPROTO_IP,IP_MULTICAST_IF,reinterpret_cast<const char*>(&source),sizeof source);
}
string localAddress(unsigned target){
    in_addr source{};
    return routeSource(target,source)?addr(ntohl(source.s_addr)):"";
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
    string msg="M-SEARCH * HTTP/1.1\r\nHOST: "+host+":"+to_string(ntohs(dst.sin_port))+
        "\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: "+redfishService+"\r\n\r\n";
    // Redfish 標準建議的多播 TTL。設定失敗時沿用系統預設值。
    int ttl=2;
    if(s!=INVALID_SOCKET)setsockopt(s,IPPROTO_IP,IP_MULTICAST_TTL,reinterpret_cast<const char*>(&ttl),sizeof ttl);
    if(s!=INVALID_SOCKET&&!scope.lab)useRoute(s,scope.first);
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
            // 公告僅作為提示，不追蹤外部 URL。
            for(auto& ep:targets)if(announces(packet,ep))announced.insert(ep);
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
            if(!r.issue.cert.pin.empty())out.issues.push_back(r.issue);
        }else if(!seen.insert(r.node.uuid).second)out.conflicts++;
        else out.nodes.push_back(r.node);
    }
    sort(out.nodes.begin(),out.nodes.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
    return out;
}


bool probeCertificate(const CertIssue& issue,Node& node){
    node={"","",issue.endpoint,issue.announced};
    return !issue.cert.pin.empty() && readRoot(issue.endpoint,false,node,nullptr,issue.cert.pin);
}
Report recheck(const string& endpoint,bool lab,bool announced){
    Report out;
    auto r=check(endpoint,lab,announced);
    if(r.ok)out.nodes.push_back(r.node);
    else{
        out.failed=1;
        if(!r.issue.cert.pin.empty())out.issues.push_back(r.issue);
    }
    return out;
}
string rootProblem(const Node& node,bool lab){
    // 部分 BMC 會短暫拒絕讀取。只有 HTTP 錯誤才重試，憑證或身分不符立即停止。
    for(int i=0;;i++){
        Node fresh;string problem;
        if(readRoot(node.endpoint,lab,fresh,nullptr,"",&problem))return fresh.uuid==node.uuid?"":"identity or TLS";
        if(problem.empty())return "identity or TLS";
        if(i==2||problem.rfind("HTTP ",0)!=0)return problem;
        this_thread::sleep_for(chrono::milliseconds(700));
    }
}
bool verifyRoot(const Node& node,bool lab){return rootProblem(node,lab).empty();}
