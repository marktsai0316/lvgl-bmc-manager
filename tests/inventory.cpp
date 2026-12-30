#include "manage.h"
#include "host_power.h"
#include "bmc_mac.h"
#include "sensors.h"
#include <memory>
#include "access.h"
#include <iostream>
#include <chrono>
#include <set>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
extern "C" {
struct sqlite3;
int sqlite3_open(const char*,sqlite3**);
int sqlite3_exec(sqlite3*,const char*,int(*)(void*,int,char**,char**),void*,char**);
int sqlite3_close(sqlite3*);
}
#else
#include <sys/resource.h>
#include <sqlite3.h>
#endif
using namespace std;
using Clock09=chrono::steady_clock;
double ms09(Clock09::time_point t){return chrono::duration<double,milli>(Clock09::now()-t).count();}
double cpu09(){
#ifdef _WIN32
    FILETIME a,b,k,u;
    if(!GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u))throw runtime_error("CPU metrics unavailable");
    auto ticks=[](FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)+t.dwLowDateTime;};
    return (ticks(k)+ticks(u))/10000.;
#else
    return clock()*1000./CLOCKS_PER_SEC;
#endif
}
double peak09(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS m{};
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof m))throw runtime_error("Memory metrics unavailable");
    return m.PeakWorkingSetSize/1048576.;
#else
    rusage m{};getrusage(RUSAGE_SELF,&m);return m.ru_maxrss/1024.;
#endif
}
void verify09(bool ok){if(!ok)throw runtime_error("Inventory check failed");}
int dashboardCheck(){
    auto dir=filesystem::temp_directory_path()/("bmc-dashboard-"+to_string(Clock09::now().time_since_epoch().count()));
    verify09(filesystem::create_directory(dir));
    access09::initialize(dir.u8string());
    access09::user=access09::lookup(access09::policy,access09::osIdentity());
    openInventory(":memory:",true);
    for(string id:{"A","B","C"}){
        Device d{};d.node={id,"Lab "+id,"localhost",false};storeDevice(d);
        assignGroup(id,{id=="B"?"Lab/AB":"Lab/A/Child",""});
    }
    auto alert=[](string id,string level,int n){
        return saveNotice(id,{to_string(n),"cpu",level,"CPU "+level,"Sensor",""},n);
    };
    verify09(alert("A","Warning",1)&&alert("A","Critical",2));
    verify09(!alert("A","Critical",3)&&alert("A","OK",4));
    verify09(alert("B","Critical",5)&&alert("C","Warning",6));
    verify09(recentAlerts111().size()==3);
    const long long now=200*slot112+5000;
    observe112("A",now-96*slot112,true);
    observe112("A",now-2*slot112,false);observe112("A",now-2*slot112-1,true);
    observe112("A",now-1,false);
    Samples sample={{"cpu","CPU","C",44,80,90}};record("A",sample,now);
    observe112("B",now,true);observe112("C",now,true);
    auto all=trend112(now);
    verify09(all[0]==-1&&all[94]==0&&all[95]==-1&&all[96]==3);
    verify09(canEditRack());
    placeRack("A",{1,1,2});placeRack("B",{1,3,1});placeRack("C",{2,1,42});
    auto rejected=[](string id,RackSlot slot){
        try{placeRack(id,slot);}catch(const runtime_error&){return true;}
        return false;
    };
    verify09(rejected("B",{1,2,1})&&rejected("A",{1,1,3})&&rejected("A",{1,42,2}));
    verify09(rejected("A",{0,1,1})&&rejected("X",{3,1,1})&&rackLayout().at("B").base==3);
    unplaceRack("B");verify09(!rackLayout().count("B"));
    placeRack("B",{1,42,1});placeRack("A",{1,20,4});
    auto backup=(dir/"snap.sqlite").u8string();
    snapshot09(backup);closeInventory();openInventory(":memory:",true);
    restore09(backup);verify09(trend112(now)==all);filesystem::remove(dir/"snap.sqlite");
    verify09(rackLayout().size()==3&&rackLayout().at("A").top()==23);
    forgetDevice("C");verify09(trend112(now)[96]==2);
    access09::user=access09::Grant{"os:local","Viewer","Lab/A","v","-"};
    verify09(trend112(now)[96]==1);
    verify09(!canEditRack()&&rackLayout().size()==1&&rackLayout().count("A")&&rejected("A",{1,7,1}));
    auto rows=recentAlerts111();
    verify09(rows.size()==3&&rows[0][2]=="OK"&&rows[1][2]=="Critical"&&rows[2][2]=="Warning");
    for(auto& r:rows)verify09(r[0]=="A");
    access09::user.rights.clear();verify09(rackLayout().empty());verify09(recentAlerts111().empty()&&trend112(now)[96]==-1);
    closeInventory();
    filesystem::remove(access09::policy);filesystem::remove(dir/"access09");filesystem::remove(dir);
    auto parse=[](const char* data){return unique_ptr<cJSON,decltype(&cJSON_Delete)>(cJSON_Parse(data),cJSON_Delete);};
    auto root=parse(R"({"Systems":{"@odata.id":"/redfish/v1/Systems"}})");
    string collection=R"({"Members":[{"@odata.id":"/redfish/v1/Systems/Host"}]})";
    string host;
    int reads=0;
    auto fetch=[&](const string& path){
        if(path=="/redfish/v1/Systems")return parse(collection.c_str());
        verify09(path=="/redfish/v1/Systems/Host");reads++;return parse(host.c_str());
    };
    for(string state:{"On","Off","PoweringOn"}){
        host="{\"PowerState\":\""+state+"\"}";
        verify09(dashboardPower::read(root.get(),fetch)==(state=="PoweringOn"?"":state));
    }
    verify09(dashboardPower::locate(root.get(),fetch)=="/redfish/v1/Systems/Host"&&reads==3);
    for(auto& c:{make_pair(R"({"IndicatorLED":"Lit"})","Lit"),make_pair(R"({"IndicatorLED":"Blinking","LocationIndicatorActive":false})","Blinking"),
        make_pair(R"({"IndicatorLED":"Off"})","Off"),make_pair(R"({"LocationIndicatorActive":true})","Lit"),
        make_pair(R"({"IndicatorLED":"Unknown","LocationIndicatorActive":false})","Off"),make_pair(R"({"IndicatorLED":"Unknown"})","Unknown"),make_pair(R"({"IndicatorLED":"On"})","On"),
        make_pair(R"({"IndicatorLED":null,"LocationIndicatorActive":null})",""),make_pair("{}","")})
        verify09(dashboardPower::indicator(parse(c.first).get())==c.second);
    collection=R"({"Members":[{},{}]})";
    verify09(dashboardPower::read(root.get(),fetch).empty()&&reads==3);
    {
        // BMC 的 MAC：固定取自 eth0。沒有 eth0 時才看連線位址所在的介面，無法判斷時列出全部。
        const string base="/redfish/v1/Managers/Self",net=base+"/EthernetInterfaces";
        auto manager=parse((R"({"EthernetInterfaces":{"@odata.id":")"+net+"\"}}").c_str());
        map<string,string> ports{{"usb0",R"({"MACAddress":"02-00-00-00-00-0a","IPv4Addresses":[{"Address":"198.51.100.1"}]})"},
            {"eth0",R"({"MACAddress":"02:00:00:00:00:0b","IPv4Addresses":[{"Address":"192.0.2.30"}]})"},
            {"eth1",R"({"MACAddress":"02:00:00:00:00:0c","IPv4Addresses":[{"Address":"192.0.2.31"},{"Address":"192.0.2.3"}]})"}};
        string list=R"({"Members":[{"@odata.id":")"+net+"/usb0\"},{\"@odata.id\":\""+net+"/eth1/\"},{\"@odata.id\":\"/redfish/v1/Systems/Self\"},{}]}";
        vector<string> calls;
        auto get=[&](const string& path){
            calls.push_back(path);
            if(path==net)return parse(list.c_str());
            verify09(path.find(net+"/")==0||path.find("/redfish/v1/Managers/Other/")==0);
            auto id=path.substr(path.rfind('/',path.size()-2)+1);if(id.back()=='/')id.pop_back();
            auto it=ports.find(id);return parse(it==ports.end()||path.find(net)?"":it->second.c_str());
        };
        auto mac=[&](const char* ip){calls.clear();return bmcMac::read(manager.get(),base+"/",ip,get);};
        verify09(mac("192.0.2.3")=="02:00:00:00:00:0B"&&calls==vector<string>{net+"/eth0"}); // 連線經由 eth1 時仍取 eth0，也不讀其他介面
        ports["eth0"]=R"({"MACAddress":"00:00:00:00:00:00","PermanentMACAddress":"02:00:00:00:00:0d"})";
        verify09(mac("192.0.2.3")=="02:00:00:00:00:0D");
        ports.erase("eth0");
        verify09(mac("192.0.2.3")=="02:00:00:00:00:0C");
        verify09(mac("192.0.2.9")=="02:00:00:00:00:0A / 02:00:00:00:00:0C");
        ports["usb0"]="";verify09(mac("192.0.2.9")=="02:00:00:00:00:0C");
        ports["eth1"]=R"({"MACAddress":"unknown"})";verify09(mac("192.0.2.3").empty());
        list="{}";verify09(mac("192.0.2.3").empty());
        verify09(bmcMac::read(manager.get(),"/redfish/v1/Managers/Other","192.0.2.3",get).empty());
        auto none=parse("{}");verify09(bmcMac::read(none.get(),base,"192.0.2.3",get).empty());
    }
    cout<<"Dashboard: scoped alerts, deduplication, recovery, host power OK"<<endl;
    return 0;
}
int main(int argc,char** argv){
    if(argc==2&&string(argv[1])=="--dashboard")return dashboardCheck();
    if(argc!=2||!startNetwork())return 2;
    try{
        unsigned count=stoul(argv[1]);
        if(count!=1&&count!=10&&count!=100&&count!=1000)return 2;
        if(filesystem::exists("load.sqlite")||filesystem::exists("access09")||!filesystem::exists("test.pem"))return 2;
        access09::initialize(".");
        access09::user=access09::lookup(access09::policy,access09::osIdentity());
        openInventory("load.sqlite",true);
        auto bytes=filesystem::file_size("load.sqlite");
        auto start=Clock09::now();double cpu=cpu09();
        atomic_bool cancel{false};
        auto r=discover(Scope{true,0,count},cancel);
        double discovery=ms09(start);
        vector<double> times;
        for(auto& n:r.nodes){
            auto t=Clock09::now();
            Device d{n,"Test09","operator","Lab","1","OK"};
            d.manager={"BMC","Manager","m-"+n.uuid,"02:00:00:00:00:01"};d.macRead=true;
            d.host={"Maker","Server","s-"+n.uuid,"F1a"};d.hostRead=d.biosRead=true;
            storeDevice(d);
            times.push_back(ms09(t));
        }
        sort(times.begin(),times.end());
        auto loaded=loadDevices();
        cout<<count<<","<<discovery<<","<<count-loaded.size()<<","<<cpu09()-cpu<<","<<peak09()<<","
            <<filesystem::file_size("load.sqlite")-bytes<<","<<(times.empty()?0:times[(times.size()*95-1)/100])<<endl;
        verify09(loaded.size()==count&&!r.failed&&!r.conflicts);
        auto& first=r.nodes.front();
        assignGroup(first.uuid,{"Lab/A/Child","test"});
        if(count>=10){
            assignGroup(r.nodes[1].uuid,{"Lab/AB",""});
            saveNotice(first.uuid,{"first","a","OK","A","Mock",""},1);
            saveNotice(r.nodes[1].uuid,{"second","b","OK","B","Mock",""},2);
            auto admin=access09::user;
            ofstream(access09::policy,ios::app)<<"os:restricted Viewer Lab/A -\n";
            access09::user=access09::lookup(access09::policy,"os:restricted");
            auto events=eventRows("","","All",0,10,0);
            verify09(events.size()==1 && events[0].at(10)==first.uuid);
            try{snapshot09("forbidden.sqlite");return 8;}catch(const runtime_error&){}
            try{acknowledge(events[0][0]);return 9;}catch(const runtime_error&){}
            try{clearEvents("","","All",0,99);return 9;}catch(const runtime_error&){}
            access09::user=admin;
            verify09(!filesystem::exists("forbidden.sqlite"));
        }
        Schedule plan;
        plan.due=time(nullptr)+3600;plan.enabled=true;plan.id=1;plan.action="On";plan.targets={{first.uuid,first.endpoint,"operator"}};
        savePlan(plan);
        renameDevice(first.uuid,u8"機房 A");
        // 尚未納管的裝置也能命名，不會因此出現在清單。
        renameDevice("found",u8"待上架");
        verify09(loadNames()==map<string,string>{{first.uuid,u8"機房 A"},{"found",u8"待上架"}}&&loadDevices().size()==count);
        snapshot09("backup.sqlite");
        closeInventory();
        openInventory("restored.sqlite",true);
        ofstream("bad.sqlite")<<"invalid";
        try{restore09("bad.sqlite");return 7;}catch(const runtime_error&){}
        verify09(loadDevices().empty());
        restore09("backup.sqlite");
        auto restored=loadDevices();
        verify09(restored.size()==count && restored.at(first.uuid).profile.empty() &&
            restored.at(first.uuid).user.empty()&&!loadPlans().at(1).enabled &&
            getGroups().at(first.uuid).group=="Lab/A/Child");
        try{restore09("backup.sqlite");return 5;}catch(const runtime_error&){}
        verify09(loadDevices().size()==count);
        auto same=[&](const Device& d){return d.manager.type=="BMC"&&d.manager.name=="Manager"&&d.manager.uuid=="m-"+first.uuid&&
            d.macRead&&d.manager.mac=="02:00:00:00:00:01"&&
            d.hostRead&&d.host.manufacturer=="Maker"&&d.host.model=="Server"&&d.host.uuid=="s-"+first.uuid&&
            d.biosRead&&d.host.bios=="F1a";};
        verify09(same(loaded.at(first.uuid))&&same(restored.at(first.uuid)));
        verify09(displayName(loaded.at(first.uuid))==first.name&&displayName(restored.at(first.uuid))==u8"機房 A");
        // 重新登入會覆寫裝置紀錄，自訂名稱不受影響。清空後恢復回報的名稱。
        storeDevice(Device{first,"Test09","operator","Lab","2","OK"});
        verify09(loadDevices().at(first.uuid).alias==u8"機房 A");
        renameDevice(first.uuid,"");
        verify09(displayName(loadDevices().at(first.uuid))==first.name&&loadNames().at("found")==u8"待上架");
        renameDevice("found","");verify09(loadNames().empty());
        closeInventory();
        // 舊版備份沒有 managers、names、hosts、macs 與 details 資料表，還原後欄位為空。
        sqlite3* old=nullptr;
        verify09(!sqlite3_open("backup.sqlite",&old)&&!sqlite3_exec(old,"DROP TABLE managers;DROP TABLE names;DROP TABLE hosts;DROP TABLE macs;DROP TABLE details",nullptr,nullptr,nullptr));
        sqlite3_close(old);
        openInventory("older.sqlite",true);
        restore09("backup.sqlite");
        auto older=loadDevices();
        verify09(older.size()==count&&older.at(first.uuid).model=="Lab"&&older.at(first.uuid).manager.type.empty()&&!older.at(first.uuid).hostRead&&!older.at(first.uuid).macRead&&!older.at(first.uuid).biosRead);
        forgetDevice(first.uuid);verify09(loadDevices().size()==count-1);
        closeInventory();
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
    endNetwork();
}
