#include "manage.h"
#include "access.h"
#include <iostream>
#include <chrono>
#include <set>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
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
int main(int argc,char** argv){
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
            storeDevice(Device{n,"Test09","operator","Lab","1","OK"});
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
            access09::user=admin;
            verify09(!filesystem::exists("forbidden.sqlite"));
        }
        Schedule plan;
        plan.due=time(nullptr)+3600;plan.enabled=true;plan.id=1;plan.action="On";plan.targets={{first.uuid,first.endpoint,"operator"}};
        savePlan(plan);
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
        closeInventory();
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
    endNetwork();
}
