#include "manage.h"
#include "access.h"
#include <fstream>
#include <future>
#include <set>
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace std;
string vault(string,string,const string&);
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
            // 可用動作列在 ActionInfo、沒有列出，以及 BMC 拒絕時分開說明。
            auto act=[&](int i,const char* action){
                auto device=authenticate(Node{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);
                auto result=device.power(action).result;endSession(device);return result;
            };
            check(act(2,"GracefulRestart")=="Verified: reset");
            // 只讀取 BMC 公告的動作。沒有列出時視為不支援，讀不到則為未知。
            auto offers=[&](int i){
                auto device=authenticate(Node{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);
                auto found=device.powerOptions();endSession(device);
                string list;for(auto& name:found.names)list+=name+" ";
                return list+(found.host?"host":"-")+(found.bmc?" bmc":" -")+(found.forced?" forced":"")+"|"+found.note;
            };
            const auto most=offers(1);
            check(most.find("ForceOff ")!=string::npos&&most.find("PowerCycle ")!=string::npos&&most.find("BMC Reset host bmc|Host: On, ")!=string::npos&&most.find("; BMC: GracefulRestart")!=string::npos);
            check(offers(2)=="On GracefulShutdown GracefulRestart BMC Reset host bmc forced|Host: On, GracefulShutdown, GracefulRestart; BMC: ForceRestart");
            check(offers(3)=="host bmc|Host: reset options not listed; BMC: unsupported");
            check(offers(4).find("BMC Reset - bmc|Host: HTTP ")==0);
            // BMC 只提供強制重新啟動時改用 ForceRestart。沒有提供時不送出。
            check(act(2,"BMC Reset")=="Verified: reset"&&act(3,"BMC Reset")=="Skipped: unsupported");
            // 身分檢查遇到短暫的 HTTP 403 會重試，持續被拒時說明原因且不送出指令。
            check(watcher.powerState().state=="On");
            {
                auto mark=watcher.powerState().mark;
                check(other.power("ForceRestart").result=="Verified: reset"&&watcher.powerState().mark!=mark);
            }
            ofstream("deny.txt")<<"root:2";
            check(other.power("On").result=="Skipped: already on");
            ofstream("deny.txt")<<"root:3";
            check(other.power("ForceOff").result=="Skipped: preflight failed; HTTP 403"&&watcher.powerState().state=="On");
            check(act(2,"ForceOff")=="Skipped: unsupported; available: On, GracefulShutdown, GracefulRestart");
            check(act(3,"GracefulRestart")=="Skipped: reset options not listed");
            check(act(5,"GracefulRestart")=="Rejected: HTTP 400 ActionParameterNotSupported");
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
            auto failOn=[](Device& device,const string& mode){
                ofstream("deny.txt")<<mode;
                try{device.sample();}
                catch(const SampleError& e){return string(e.what())+"|"+e.detail+"|"+(e.renewed?"renewed":e.retry?"retry":"stop");}
                catch(const Unreachable11& e){return string(e.what())+"|"+e.detail+"|timeout";}
                return string("no error");
            };
            auto fail=[&](const string& mode){return failOn(d,mode);};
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
            // 身分不符或連不上時不送出密碼，並說明原因。
            auto reason=[&](const char* uuid,const char* endpoint){
                try{authenticate(Node{uuid,"Lab",endpoint,false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);}
                catch(const exception& e){return string(e.what());}
                return string("no error");
            };
            check(reason(argv[2],"127.0.0.1:18441").rfind("A different device now uses this address.",0)==0);
            check(reason(argv[1],"127.0.0.1:18499").rfind("Cannot connect to the device.",0)==0);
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
            const string lost="HTTP 401 NoValidSession"+cpu+"; session check HTTP 401 NoValidSession";
            check(fail("session")==cut+lost+"; password not saved|stop");
            // 登入失效時，用已儲存的密碼重新登入。測試用的密碼最後一律刪除。
            struct Saved{
                string profile="Relogin-"+to_string(chrono::system_clock::now().time_since_epoch().count());
                ~Saved(){try{forgetPassword(profile,"operator");}catch(...){}}
            } saved;
            const string code=getenv("BMC_LAB_ONETIME");
            auto open=[&](const string& password){return authenticate(Node{argv[1],"Lab","127.0.0.1:18441",false},true,saved.profile,"operator",password,!password.empty());};
            {
                auto kept=open(code);
                const string again=denied+lost+"; signed in again|renewed";
                check(failOn(kept,"session")==again&&kept.sample().size()==13&&kept.powerState().state=="On");
                // 連續三次重新登入後仍無法讀完一輪就停止。讀完一輪則重新計算。
                for(int i=0;i<3;i++)check(failOn(kept,"session")==again);
                check(failOn(kept,"session")==cut+lost+"|stop");
            }
            {
                auto kept=open(""); // 使用先前儲存的密碼登入，同樣適用
                check(failOn(kept,"session:login:slow")=="Endpoint unreachable or timed out|"+lost+"; automatic sign-in timed out|timeout");
                bool renewed=false;
                try{kept.sample();}catch(const SampleError& e){renewed=e.renewed;} // 下一輪再試一次
                check(renewed&&kept.sample().size()==13);
                *kept.renew=false; // 沒有管理權限或正在更新韌體時不重新登入
                check(failOn(kept,"session")==cut+lost+"|stop");
            }
            for(auto& [mode,why]:map<string,string>{{"session:login","HTTP 403 InsufficientPrivilege"},{"session:login:busy","HTTP 503 ServiceTemporarilyUnavailable"}}){
                auto kept=open("");
                check(failOn(kept,mode)==cut+lost+"; automatic sign-in failed; "+why+"|stop");
            }
            {
                auto kept=open("");
                vault(saved.profile,"operator","Lab-wrong-1");
                check(failOn(kept,"session")==cut+lost+"; automatic sign-in failed; HTTP 401|stop");
                forgetPassword(saved.profile,"operator");
            }
        }
        {
            // BIOS 設定：缺少標準的待生效資源或說明資料時仍顯示目前值，但只能讀取。
            auto open=[&](int i){return authenticate(Node{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false},true,"Sensors","operator",getenv("BMC_LAB_ONETIME"),false);};
            auto lab=open(1).configure(0,{},"");
            check(lab.rows.size()==5&&lab.rows[3].text&&lab.rows[0].name=="BootMode"&&lab.rows[0].current=="UEFI"&&lab.rows[0].choices.size()==2&&lab.result.empty());
            check(lab.note.empty());
            {
                // 有標準動作時以動作變更密碼，需核對目前密碼。結果與錯誤訊息都不含密碼。
                auto one=open(1);
                auto lock=lab.rows[4];
                check(lock.secret&&editable06(lock)&&lock.low==3&&lock.high==20&&lock.current.empty()&&lock.pending.empty());
                check(lock.action=="/redfish/v1/Systems/Host/Bios/Actions/Bios.ChangePassword");
                auto blocked=[&](const Option06& row,const string& value){
                    try{one.configure(0,row,value);}catch(const runtime_error& e){return string(e.what());}
                    return string();
                };
                check(blocked(lock,"ab")=="The password length is outside the allowed range."&&blocked(lock,"\u5bc6\u78bc")!="");
                auto done=one.configure(0,lock,"Lab-first-1");
                check(done.result==secretSent06&&done.keep&&done.rows.size()==5&&done.rows[4].current.empty());
                lock.old="Lab-wrong-1";
                done=one.configure(0,lock,"Lab-second-1");
                check(done.result=="Rejected: HTTP 400 ActionParameterValueError OldPassword"&&done.keep);
                lock.old="Lab-first-1";
                check(blocked(lock,"Lab-first-1")=="The new password is the same as the current one.");
                check(one.configure(0,lock,"Lab-second-1").result==secretSent06);
            }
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
            check(odd.rows.size()==13&&odd.result.empty());
            check(odd.note=="editable 6 of 13, read only: Complex rule 1, Locked 1, No length 1, No range 1, Not listed 1, Unmarked 2");
            auto first=odd.rows[0];
            check(first.title=="ACPI Sleep State"&&first.current=="ACPI001Enabled"&&first.pending=="ACPI001Enabled"&&first.labels.at(first.current)=="Enabled"&&first.choices.size()==2);
            check(odd.rows[1].title=="Retry Count"&&odd.rows[1].current=="3"&&odd.rows[2].current=="True");
            check(odd.rows[3].title=="Setup Password"&&odd.rows[3].current.empty()&&odd.rows[12].name=="Extra"&&odd.rows[12].current=="Raw");
            const vector<string> reasons={"","","","Unmarked","No range","No length","Locked","Unmarked","","","Complex rule","","Not listed"};
            for(size_t i=0;i<odd.rows.size();i++)check(odd.rows[i].why==reasons[i]&&editable06(odd.rows[i])==(i<3||i==8||i==9||i==11));
            check(odd.rows[1].number&&odd.rows[1].low==1&&odd.rows[1].high==9&&odd.rows[1].step==2);
            check(odd.rows[8].text&&odd.rows[8].low==1&&odd.rows[8].high==16&&odd.rows[8].pattern.empty()&&odd.rows[9].low==3&&odd.rows[9].high==textLimit06&&odd.rows[9].pattern=="^[A-Z]{2}[0-9]+$");
            check(odd.rows[11].name=="UserPassword"&&odd.rows[11].current.empty()&&odd.rows[11].pending.empty()&&odd.rows[11].secret&&odd.rows[11].action.empty()&&odd.rows[11].high==16);
            // 只接受比對時間有限的格式規則。
            for(auto good:{"^[A-Z]{2}[0-9]+$","[ -~]*","^[^\\]x]{1,8}$","\\d{4}-\\d{2}","^A\\$$","[a\\]b]+"})check(safePattern06(good));
            for(auto bad:{"(a+)+$","a|b","(ab){2}","[a-z","a**","\\1","a*b*c*d*","x{2","^\\"})check(!safePattern06(bad));
            check(odd.rows[2].logical&&odd.rows[2].choices==vector<string>({"True","False"}));
            auto fails=[&](const Option06& row,const string& value){
                try{device.configure(0,row,value);}catch(const runtime_error&){return true;}
                return false;
            };
            check(fails(first,"ACPI001Other")&&fails(first,"ACPI001Enabled")&&fails(odd.rows[1],"4")&&fails(odd.rows[1],"11")&&fails(odd.rows[1],"05")&&fails(odd.rows[1],"5x")&&fails(odd.rows[2],"true")&&fails(odd.rows[4],"5")&&fails(odd.rows[6],"True")&&fails(odd.rows[3],"x"));
            check(fails(odd.rows[8],"TAG-1")&&fails(odd.rows[8],"12345678901234567")&&fails(odd.rows[8]," A")&&fails(odd.rows[8],"\u6a5f\u623f")&&fails(odd.rows[9],"ab12")&&fails(odd.rows[9],"AB")&&fails(odd.rows[5],"Other")&&fails(odd.rows[10],"Other"));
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
            // 文字原樣送出並讀回，引號與反斜線不會改變內容。
            done=device.configure(0,done.rows[8],"A \"1\" \\ {b}");
            check(done.result=="Verified pending. No reboot sent."&&done.rows[8].pending=="A \"1\" \\ {b}"&&done.rows[8].current=="TAG-1");
            done=device.configure(0,done.rows[9],"CD34");
            check(done.rows[9].pending=="CD34"&&done.rows[9].current=="AB12");
            // 沒有標準動作時寫入待生效設定。讀回的內容不顯示密碼，舊的 ETag 不能再送出。
            auto stale=done.rows[11];
            check(fails(stale,"12345678901234567"));
            done=device.configure(0,stale,"Lab-user-1");
            check(done.result==secretSent06&&done.keep&&done.rows[11].current.empty()&&done.rows[11].pending.empty()&&done.note.empty());
            check(fails(stale,"Lab-user-2"));
            check(device.configure(0,done.rows[0],"ACPI001Enabled").rows[0].pending=="ACPI001Enabled");
            {
                // 值的格式和說明檔的類型不同時，只開放能確定合法值的項目，並照原本的格式送回。
                struct Mixed{Mixed(){ofstream("mixed.txt")<<"1";}~Mixed(){remove("mixed.txt");}} mixed;
                auto m=device.configure(0,{},"");
                auto at=[&](const string& name)->Option06&{
                    for(auto& r:m.rows)if(r.name==name)return r;
                    throw runtime_error("Missing BIOS item "+name);
                };
                check(m.rows.size()==13&&m.note.rfind("editable 7 of 13, read only: Empty value 1, No options 1, Symbols 1, Unknown type 1, Wrong format 2, details: ",0)==0);
                check(m.note.find("Enumeration as boolean (Wrong format) 1 [Named=False of Legacy|UEFI]")!=string::npos&&m.note.find("no type as boolean (Unknown type) 1 [Alone=True]")!=string::npos);
                check(at("Level").choices==vector<string>({"0","3","6"})&&at("Level").labels.at("3")=="Shown 3"&&at("Switch").choices==vector<string>({"True","False"}));
                check(at("FlagText").choices==vector<string>({"true","false"})&&at("NumberText").number&&at("NoTypeNumber").number&&at("Marks").choices.size()==2);
                check(at("Named").why=="Wrong format"&&at("Bare").why=="No options"&&at("Blank").why=="Empty value"&&at("Strange").why=="Wrong format"&&at("Alone").why=="Unknown type"&&at("Wide").why=="Symbols");
                check(fails(at("Level"),"4")&&fails(at("Named"),"UEFI")&&fails(at("Alone"),"False"));
                // 模擬器只接受和目前值相同的 JSON 型別。
                for(auto& [name,value]:vector<pair<string,string>>{{"Level","6"},{"Switch","True"},{"FlagText","true"},{"NumberText","7"},{"NoType","A"},{"NoTypeNumber","9"},{"Marks","Off"}}){
                    m=device.configure(0,at(name),value);
                    if(m.result!="Verified pending. No reboot sent."||at(name).pending!=value)throw runtime_error("BIOS value not sent as provided: "+name+" "+m.result);
                }
            }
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
        // 下限另外儲存，兩側互不影響。重設後恢復 BMC 的值。
        custom.lowWarn=2.94;custom.lowCritical=2.5;limitsFor("sides",custom,false);limitsFor("sides",custom,false,true);
        batch=full;record("sides",batch,6000);
        auto& both=find(batch,"RailLow");
        check(both.warn==3.4&&both.critical==3.7&&both.lowWarn==2.94&&both.lowCritical==2.5&&both.state()=="OK");
        check(find(batch,"RailOK").lowWarn==3);
        limitsFor("sides",custom,true);
        batch=full;record("sides",batch,7000);
        check(find(batch,"RailLow").warn==3.6&&find(batch,"RailLow").lowWarn==3&&find(batch,"RailLow").state()=="Warning");
        closeInventory();
    }catch(const exception& e){cerr<<e.what()<<endl;endNetwork();return 1;}
    endNetwork();
}
