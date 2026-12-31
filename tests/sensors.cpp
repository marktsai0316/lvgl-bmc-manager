#include "manage.h"
#include "access.h"
#include <fstream>
#include <future>
#include <set>
#include <cstdlib>
#include <iostream>
#include <thread>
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
            // 登入暫時被 403 拒絕時多等幾次，恢復就繼續，一直未恢復才停止。
            const string cut="Signed in, but the BMC then refused this session. Wait a few minutes, then sign in again.|",refused="HTTP 403 InsufficientPrivilege"+cpu;
            check(fail("blocked:1")==denied+refused+"; session still valid after 6 s|retry");
            check(d.sample().size()==13);
            check(fail("blocked:4")==cut+refused+"; session check HTTP 403 InsufficientPrivilege after 31 s|stop");
            // 登入結束時不等完，立即中止。
            {
                auto other=authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);
                ofstream("deny.txt")<<"blocked:4";
                auto job=async(launch::async,other.sample);
                this_thread::sleep_for(chrono::milliseconds(150));
                haltSampling(other);
                bool halted=false;
                try{job.get();}catch(const SampleHalted&){halted=true;}
                check(halted);
                check(fail("blocked:0")==denied+refused+"; session still valid|retry"); // 清除模擬器剩餘的拒絕次數
            }
            // 登入被拒與登入後被拒分開顯示。
            auto entry=[&](const char* password){
                try{authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,"Sensors","operator",password,false);}
                catch(const exception& e){return string(e.what());}
                return string("no error");
            };
            check(entry("wrong")=="The BMC rejected the username or password.");
            ofstream("deny.txt")<<"login";
            check(entry(getenv("BMC_LAB_ONETIME")).rfind("The BMC refused the sign-in (HTTP 403).",0)==0);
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
            check(fail("session")==cut+"HTTP 401 NoValidSession"+cpu+"; session check HTTP 401 NoValidSession|stop");
        }
        {
            // BIOS 設定：缺少標準的待生效資源或說明資料時仍顯示目前值，但只能讀取。
            auto open=[&](int i){return authenticate(Node{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);};
            auto lab=open(1).configure(0,{},"");
            check(lab.rows.size()==3&&lab.rows[0].name=="BootMode"&&lab.rows[0].current=="UEFI"&&lab.rows[0].choices.size()==2&&lab.result.empty());
            check(lab.note.empty());
            ofstream("deny.txt")<<"license";
            string locked;
            try{open(1).configure(0,{},"");}catch(const runtime_error& e){locked=e.what();}
            check(locked=="The BMC needs a license for BIOS settings: HTTP 403 OemLicenseNotPassed at /redfish/v1/Systems/Host/Bios");
            // 待生效資源在其他位置時只能讀取。
            ofstream("deny.txt")<<"moved";
            auto moved=open(1).configure(0,{},"");
            check(moved.rows.size()==1&&moved.rows[0].choices.empty()&&moved.result=="Loaded, read only. These BIOS settings cannot be changed here.");
            check(moved.note=="read only, 1 settings, pending /redfish/v1/Systems/Host/Bios/Elsewhere unreadable, ETag none, registry loaded");
            // 待生效資源名稱為 SD 時，只有選項型且未標示唯讀的項目可以修改。
            auto device=open(2);
            auto odd=device.configure(0,{},"");
            check(odd.rows.size()==9&&odd.result.empty());
            check(odd.note=="editable 3 of 9, read only: Locked 1, No range 1, Not listed 1, Password 1, Text 1, Unmarked 1");
            auto first=odd.rows[0];
            check(first.title=="ACPI Sleep State"&&first.current=="ACPI001Enabled"&&first.pending=="ACPI001Enabled"&&first.labels.at(first.current)=="Enabled"&&first.choices.size()==2);
            check(odd.rows[1].title=="Retry Count"&&odd.rows[1].current=="3"&&odd.rows[2].current=="True");
            check(odd.rows[3].title=="Setup Password"&&odd.rows[3].current.empty()&&odd.rows[8].name=="Extra"&&odd.rows[8].current=="Raw");
            const vector<string> reasons={"","","","Password","No range","Text","Locked","Unmarked","Not listed"};
            for(size_t i=0;i<odd.rows.size();i++)check(odd.rows[i].why==reasons[i]&&editable06(odd.rows[i])==(i<3));
            check(odd.rows[1].number&&odd.rows[1].low==1&&odd.rows[1].high==9&&odd.rows[1].step==2);
            check(odd.rows[2].logical&&odd.rows[2].choices==vector<string>({"True","False"}));
            auto fails=[&](const Option06& row,const string& value){
                try{device.configure(0,row,value);}catch(const runtime_error&){return true;}
                return false;
            };
            check(fails(first,"ACPI001Other")&&fails(first,"ACPI001Enabled")&&fails(odd.rows[1],"4")&&fails(odd.rows[1],"11")&&fails(odd.rows[1],"05")&&fails(odd.rows[1],"5x")&&fails(odd.rows[2],"true")&&fails(odd.rows[4],"5")&&fails(odd.rows[6],"True")&&fails(odd.rows[3],"x"));
            ofstream("deny.txt")<<"value";
            check(device.configure(0,first,"ACPI001Disabled").result=="Rejected: HTTP 400 PropertyValueNotInList");
            auto done=device.configure(0,first,"ACPI001Disabled");
            check(done.result=="Verified pending. No reboot sent."&&done.rows[0].pending=="ACPI001Disabled"&&done.rows[0].current=="ACPI001Enabled");
            check(fails(first,"ACPI001Disabled")); // 舊的內容不能再送出
            // 數字與布林值以原本的型別送出，再讀回核對。
            done=device.configure(0,done.rows[1],"5");
            check(done.result=="Verified pending. No reboot sent."&&done.rows[1].pending=="5"&&done.rows[1].current=="3");
            done=device.configure(0,done.rows[2],"False");
            check(done.result=="Verified pending. No reboot sent."&&done.rows[2].pending=="False"&&done.rows[2].current=="True");
            check(done.rows[0].pending=="ACPI001Disabled"&&done.rows[1].pending=="5");
            check(device.configure(0,done.rows[0],"ACPI001Enabled").rows[0].pending=="ACPI001Enabled");
            auto raw=open(3).configure(0,{},"");
            check(raw.rows.size()==3&&raw.rows[1].current=="3"&&raw.rows[2].name=="AdminPassword"&&raw.rows[2].current.empty());
            check(raw.note=="read only, 3 settings, pending none, ETag none, registry Missing BIOS registry");
            check(raw.result.rfind("Loaded, read only. The BMC did not provide setting names",0)==0);
            string reason;
            try{open(5).configure(0,{},"");}catch(const runtime_error& e){reason=e.what();}
            check(reason.rfind("The BMC lists no BIOS settings.",0)==0);
            try{open(4).configure(0,{},"");}catch(const runtime_error& e){reason=e.what();}
            check(reason.rfind("The BMC did not return BIOS settings: HTTP 503",0)==0);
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
