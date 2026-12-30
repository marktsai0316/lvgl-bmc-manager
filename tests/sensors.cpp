#include "manage.h"
#include "access.h"
#include <fstream>
#include <future>
#include <set>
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
        check(full.size()==13&&!full.partial);
        const map<string,string> expected={{"CPU","OK"},{"RailOK","OK"},{"RailLow","Warning"},{"RailDead","Critical"},
            {"RailHigh","Warning"},{"Slot","Absent"},{"Spare","Disabled"},{"Intrusion","Code"},{"Load","OK"},
            {"Silent","Unknown"},{"LastFan","OK"},{"Door","Code"},{"Alarm","Critical"}};
        for(auto& e:expected)if(find(full,e.first).state()!=e.second)throw runtime_error("Wrong state for "+e.first);
        check(find(full,"LastFan").value==1300&&find(full,"LastFan").low);
        auto& rail=find(full,"RailLow");
        check(!rail.low&&rail.warn==3.6&&rail.critical==3.7&&rail.lowWarn==3&&rail.lowCritical==2.9);
        for(auto name:{"Slot","Spare","Intrusion","Door"})check(!find(full,name).measured());
        // 清單預設只略過未安裝與停用，讀不到值與狀態代碼仍要看得到。
        auto brief=listedSensors(full,false);
        check(brief.size()==11&&listedSensors(full,true).size()==13);
        for(auto i:brief)check(full[i].name!="Slot"&&full[i].name!="Spare");
        Samples idle{find(full,"Slot"),find(full,"Spare")};
        check(listedSensors(idle,false).size()==2&&listedSensors({},false).empty());
        for(auto name:{"Load","Silent","Alarm"})check(find(full,name).measured());
        // 連結離開集合、重複、數量不足、含不接受字元。保留已讀部分並標示不完整。
        for(int i:{2,3,4,5}){
            auto part=read(i);
            check(part.partial&&part.size()==(i==3?13u:6u));
            check(part.power==(i==4?"":"On")); // 電源讀取失敗時，感測器仍要保留
            check(part.led==(i==4?"Blinking":"Lit")); // 主機讀不到時改用機箱的指示燈
        }
        {
            // 由另一個工作階段開關機，下一次取樣就要反映。
            auto login=[&]{return authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);};
            auto watcher=login(),other=login();
            check(watcher.hostRead&&watcher.host.manufacturer=="Lab Systems"&&watcher.host.model=="Lab Server"&&watcher.host.uuid.size()==36);
            check(watcher.macRead&&watcher.manager.mac=="02:00:00:00:01:09"&&watcher.biosRead&&watcher.host.bios=="1.6.0");
            check(watcher.hostPower=="On"&&watcher.led=="Lit"&&watcher.sample().power=="On");
            check(other.power("ForceOff").state=="Off");
            auto off=watcher.sample();check(off.power=="Off"&&off.led=="Off");
            check(other.power("On").state=="On"&&watcher.sample().power=="On");
            // 設定指示燈並讀回，另一個工作階段下一次取樣也要看到。
            for(string state:{"Blinking","Off","Lit"}){
                auto done=other.indicate(state);
                check(done.result.rfind("Verified: ",0)==0&&done.state==state&&watcher.sample().led==state);
            }
            check(other.indicate("Lit").result=="Skipped: already set");
            check(other.indicate("On").result=="Skipped: invalid state");
            auto change=[&](int i,const string& state){
                auto d=authenticate(Node{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);
                auto done=d.indicate(state);
                return done.result+"|"+done.state;
            };
            auto a=async(launch::async,change,2,"Off"),b=async(launch::async,change,3,"Off"),c=async(launch::async,change,4,"Off");
            auto slow=a.get(),denied=b.get(),missing=c.get();
            check(slow=="Accepted: not verified, Systems accepted, Chassis HTTP 405|Lit");
            check(denied=="Rejected: Systems HTTP 405, Chassis HTTP 405|Lit"&&missing=="Skipped: preflight failed|");
            // 主機資源回傳伺服器錯誤時改寫機箱。回應遺失但已生效時，以讀回結果為準。
            check(change(3,"Blinking")=="Verified: Lit > Blinking (Systems HTTP 500 InternalError, Chassis accepted)|Blinking");
            check(change(3,"Lit").rfind("Verified: Blinking > Lit (Systems connection ",0)==0);
            check(change(5,"Blinking")=="Skipped: unsupported|Lit");
            check(change(5,"Off")=="Verified: Lit > Off|Off"&&change(5,"Lit")=="Verified: Off > Lit|Lit");
        }
        {
            // 單一請求被拒時確認登入是否仍有效，並記下錯誤碼與路徑。
            auto d=authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);
            auto fail=[&](const string& mode){
                ofstream("deny.txt")<<mode;
                try{d.sample();}
                catch(const SampleError& e){return string(e.what())+"|"+e.detail+"|"+(e.retry?"retry":"stop");}
                return string("no error");
            };
            const string denied="Authentication denied. No retry.|",cpu=" at /redfish/v1/Chassis/Board/Sensors/CPU";
            check(fail("busy")=="Redfish HTTP 503|HTTP 503 ServiceTemporarilyUnavailable"+cpu+"|stop");
            check(fail("once")==denied+"HTTP 401 NoValidSession"+cpu+"; session still valid|retry");
            check(d.sample().size()==13);
            check(fail("always")==denied+"HTTP 403 InsufficientPrivilege"+cpu+"; session still valid|retry");
            remove("deny.txt");
            // 日誌分次補齊，之後只讀第一頁與最後一頁。清除後重新讀取。
            set<string> seen;
            size_t longest=0;
            auto poll=[&]{
                auto batch=d.events(false,true);
                for(auto& e:batch.entries){seen.insert(e.key);if(e.message.size()>longest)longest=e.message.size();}
                return batch.polled?batch.entries.size():0;
            };
            check(poll()==200&&poll()==171&&seen.size()==321);
            check(longest==311); // 長訊息不截斷
            check(poll()==72&&seen.size()==322);
            check(poll()==60&&poll()==60);
            check(fail("session")==denied+"HTTP 401 NoValidSession"+cpu+"; session check HTTP 401 NoValidSession|stop");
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
