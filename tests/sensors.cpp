#include "manage.h"
#include "access.h"
#include <cstdlib>
#include <iostream>
using namespace std;
static void check(bool ok,int line=__builtin_LINE()){
    if(!ok)throw runtime_error("Sensor assertion failed at line "+to_string(line));
}
// 分頁、上下限、未安裝感測器與狀態代碼。資料由本機模擬器提供。
int main(int argc,char** argv){
    if(argc!=6||!getenv("BMC_LAB_ONETIME")||!startNetwork())return 2;
    try{
        access09::initialize(".");
        access09::user=access09::lookup(access09::policy,access09::osIdentity());
        openInventory("sensors.sqlite",true);
        auto read=[&](int i){
            Node n{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false};
            return authenticate(n,true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false).sample();
        };
        auto find=[](const Samples& all,const string& name)->const Sensor&{
            for(auto& s:all)if(s.name==name)return s;
            throw runtime_error("Missing sensor "+name);
        };
        auto full=read(1);
        check(full.size()==11&&!full.partial);
        const map<string,string> expected={{"CPU","OK"},{"RailOK","OK"},{"RailLow","Warning"},{"RailDead","Critical"},
            {"RailHigh","Warning"},{"Slot","Absent"},{"Spare","Disabled"},{"Intrusion","Code"},{"Load","OK"},
            {"Silent","Unknown"},{"LastFan","OK"}};
        for(auto& e:expected)if(find(full,e.first).state()!=e.second)throw runtime_error("Wrong state for "+e.first);
        check(find(full,"LastFan").value==1300&&find(full,"LastFan").low);
        auto& rail=find(full,"RailLow");
        check(!rail.low&&rail.warn==3.6&&rail.critical==3.7&&rail.lowWarn==3&&rail.lowCritical==2.9);
        for(auto name:{"Slot","Spare","Intrusion"})check(!find(full,name).measured());
        // 清單預設只略過未安裝與停用，讀不到值與狀態代碼仍要看得到。
        auto brief=listedSensors(full,false);
        check(brief.size()==9&&listedSensors(full,true).size()==11);
        for(auto i:brief)check(full[i].name!="Slot"&&full[i].name!="Spare");
        Samples idle{find(full,"Slot"),find(full,"Spare")};
        check(listedSensors(idle,false).size()==2&&listedSensors({},false).empty());
        for(auto name:{"Load","Silent"})check(find(full,name).measured());
        // 連結離開集合、重複、數量不足、含不接受字元。保留已讀部分並標示不完整。
        for(int i:{2,3,4,5}){
            auto part=read(i);
            check(part.partial&&part.size()==(i==3?11u:6u));
            check(part.power==(i==4?"":"On")); // 電源讀取失敗時，感測器仍要保留
        }
        {
            // 由另一個工作階段開關機，下一次取樣就要反映。
            auto login=[&]{return authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);};
            auto watcher=login(),other=login();
            check(watcher.hostRead&&watcher.host.manufacturer=="Lab Systems"&&watcher.host.model=="Lab Server"&&watcher.host.uuid.size()==36);
            check(watcher.hostPower=="On"&&watcher.sample().power=="On");
            check(other.power("ForceOff").state=="Off"&&watcher.sample().power=="Off");
            check(other.power("On").state=="On"&&watcher.sample().power=="On");
        }
        // 新安裝時，未安裝、停用與狀態代碼不得留下變更紀錄。
        auto batch=full;
        record("fresh",batch,1000);
        auto saved=lastSamples("fresh");
        check(saved.size()==full.size()&&batch.taken==1000&&saved.taken==1000&&!full.taken);
        for(auto& s:full)check(find(saved,s.name).state()==s.state());
        // 舊版把這些感測器記為 Unknown 或 OK，升級後第一輪不得補發變更。
        Samples old;
        for(auto s:full){
            s.lowWarn=s.lowCritical=NAN;
            s.fixed=s.fixed=="Code"?"OK":s.measured()?"":"Unknown";
            old.push_back(s);
        }
        record("upgraded",old,2000);
        batch=full;record("upgraded",batch,3000);
        // 運作中的感測器被移除，仍是真正的變更。
        batch=full;batch[0].fixed="Absent";record("fresh",batch,4000);
        // 本機門檻只覆蓋上限，BMC 下限繼續生效。
        auto custom=rail;custom.warn=3.4;limitsFor("fresh",custom,false);
        batch=full;batch[0].fixed="Absent";record("fresh",batch,5000);
        check(find(batch,"RailLow").warn==3.4&&find(batch,"RailLow").state()=="Warning");
        closeInventory();
    }catch(const exception& e){cerr<<e.what()<<endl;endNetwork();return 1;}
    endNetwork();
}
