// 設定流程只保留一台已登入裝置的快照，寫入時重新取得相同資源。
Target target06;
Config06 snapshot06,original06;
future<Config06> work06;
int area06=0,index06=-1;
long long audit06=0;
string proposed06,confirm06,action06;
bool reviewMode06=false;
map<string,string> imported06;
const string areas06[]={"BIOS","Network","Accounts","Time"};
// 以文字輸入的欄位，其餘在允許的值之間切換。
bool typed06(const Option06& r){return area06==1||(area06==3&&r.choices.empty());}
// 與這台電腦相差的分鐘數，四捨五入，避免傳輸時間造成誤差。
long long clockGap06(const string& info){return (llabs(stoll(info))+30)/60;}
string clockNote06(const string& info){
    auto seconds=stoll(info),minutes=clockGap06(info);
    if(!minutes)return tr("Matches this computer");
    string span;
    if(minutes>=1440)span=to_string(minutes/1440)+" d ";
    if(minutes>=60)span+=to_string(minutes/60%24)+" h ";
    return tr(seconds>0?"Ahead of this computer by":"Behind this computer by")+" "+span+to_string(minutes%60)+" min";
}
string clockNote06(const Config06& all){
    for(auto& r:all.rows)if(r.property=="DateTime"&&clockGap06(r.info))return tr("BMC time")+"   "+clockNote06(r.info);
    return "";
}
void reset06(){
    imported06.clear();snapshot06={};original06={};reviewMode06=false;index06=-1;offset04=0;editing=nullptr;
    proposed06.clear();confirm06.clear();powerDirty=true;
}
#include "config_json.inc"
void open06(){
    if(!powerPanel)openPower();
    navigate04(5);target06={};reset06();area06=0;
    powerMessage="Choose a signed-in device. Changes require review and confirmation.";
}
void check06(){
    if(!permitted09('c',target06.uuid))throw runtime_error("Settings access denied");
    auto problem=checkTarget(target06);
    if(!problem.empty())throw runtime_error(problem);
    if(!devices.at(target06.uuid).configure)throw runtime_error("Sign in again");
    if(work06.valid())throw runtime_error("Request in progress");
}
void load06(int area){
    reset06();area06=area;check06();audit06=0;
    powerMessage="Reading settings...";
    work06=async(launch::async,devices.at(target06.uuid).configure,area,Option06{},string{});
}
void choose06(int i){
    auto& r=snapshot06.rows.at(i);
    index06=i;reviewMode06=false;confirm06.clear();proposed06.clear();
    auto effective=r.pending.empty()?r.current:r.pending;
    if(imported06.count(r.name))proposed06=imported06.at(r.name);
    else if(r.property=="DateTimeLocalOffset"&&!sameTime06(r.property,localOffset06(),effective))proposed06=localOffset06();
    else if(typed06(r))proposed06=effective;
    else for(auto& value:r.choices)if(value!=effective){proposed06=value;break;}
    powerMessage="Only the selected field will change.";
}
void validate06(){
    check06();
    auto& r=snapshot06.rows.at(index06);
    if(r.etag.empty())throw runtime_error("Read only: resource has no ETag");
    if(area06==3&&!proposed06.empty()){
        proposed06=timeValue06(r.property,proposed06);
        if(sameTime06(r.property,proposed06,r.current))throw runtime_error("Choose a different value");
        if(r.property=="ProtocolEnabled"&&proposed06=="Enabled")for(auto& other:snapshot06.rows)
            if(other.property=="NTPServers"&&other.current.empty()&&other.info.empty())throw runtime_error("Set an NTP server first");
    }
    if(proposed06.empty()||proposed06==(r.pending.empty()?r.current:r.pending))throw runtime_error("Choose a different value");
    if(!typed06(r)&&find(r.choices.begin(),r.choices.end(),proposed06)==r.choices.end())throw runtime_error("Protected account or unsupported setting");
    if(r.property=="IPv4StaticAddresses"){
        string addr=proposed06;
        if(scope.lab){
            if(addr!="127.0.0.1"&&addr!="127.0.0.2")throw runtime_error("Lab IP must be 127.0.0.1 or 127.0.0.2");
            addr+=target06.endpoint.substr(target06.endpoint.find(':'));
        }else{
            auto ip=parseScope(addr+"/32").first;
            if(ip<launchScope.first||ip-launchScope.first>=launchScope.count)throw runtime_error("Outside the current management range");
        }
        for(auto& n:report.nodes)if(n.endpoint==addr)throw runtime_error("Address already discovered");
        for(auto& [id,d]:devices)if(d.node.endpoint==addr)throw runtime_error("Address already managed");
    }
}
void review06(){
    validate06();confirm06.clear();editing=&confirm06;reviewMode06=true;
    powerMessage="Check the device, account and difference. Type APPLY to continue.";
}
void apply06(){
    if(!reviewMode06||confirm06!="APPLY")throw runtime_error("Type APPLY to confirm.");
    validate06();
    if(!runs.empty()||active)throw runtime_error("Wait for discovery or power jobs to finish");
    auto r=snapshot06.rows.at(index06);
    auto id=jobId();
    action06=areas06[area06]+" / "+r.name;
    backup06(target06,area06,original06.rows.empty()?snapshot06:original06,id);
    logPower(id,target06,action06,"Dispatching: "+(r.pending.empty()?r.current:r.pending)+" > "+proposed06);
    work06=async(launch::async,devices.at(target06.uuid).configure,area06,r,proposed06);
    audit06=id;reviewMode06=false;editing=nullptr;confirm06.clear();
    powerMessage="Saved snapshot. Validating and applying...";
}
void poll06(){
    if(!work06.valid()||work06.wait_for(chrono::seconds(0))!=future_status::ready)return;
    auto request=audit06;audit06=0;
    reset06();
    try{
        auto result=work06.get();
        auto& d=devices.at(target06.uuid);
        if(d.user!=target06.account||d.node.endpoint!=target06.endpoint)throw runtime_error("Device changed. Reload.");
        powerMessage=request?result.result:"Loaded. Select a row to edit.";
        if(request&&action06=="Network / Static IPv4"){
            d.sample={};d.power={};d.indicate={};d.events={};d.configure={};d.firmwareCall={};d.remote={};
        }
        if(!result.newEndpoint.empty()){
            auto replacement=d;replacement.node.endpoint=result.newEndpoint;
            replacement.sample={};replacement.power={};replacement.indicate={};replacement.events={};replacement.configure={};
            storeDevice(replacement);d=move(replacement);
            streams.erase(target06.uuid);feeds.erase(target06.uuid);
            logPower(request,target06,action06,powerMessage);
            target06={};return;
        }
        if(!request||result.result.find("Verified")==0)snapshot06=move(result);
    }catch(const exception& e){powerMessage=e.what();}
    if(request)logPower(request,target06,action06,powerMessage);
    // 改時區不會修正走錯的時鐘，寫入後仍有落差時提醒。
    if(request&&area06==3&&powerMessage.rfind("Verified",0)==0){
        auto left=clockNote06(snapshot06);
        if(!left.empty())powerMessage+="   "+left;
    }
    powerDirty=true;
}
void boot113();
void renderConfig(){
    auto p=powerPanel;
    if(work06.valid()){label(p,62,130,powerMessage,teal,20);return;}
    if(target06.uuid.empty()){

        label(p,54,116,"Device configuration",ink,20);
        label(p,54,165,"MANAGED ENDPOINT                                 ACCOUNT                                     SESSION",muted);
        pages04(int(devices.size()));
        int i=0;
        for(auto& [id,d]:devices){
            if(i++<offset04||i>offset04+9)continue;
            int y=192+51*(i-offset04-1);
            Target t{id,d.node.endpoint,d.user};
            line04(54,y+11,320,t.endpoint);line04(383,y+11,254,t.account);
            auto status=checkTarget(t);
            line04(656,y+11,340,status.empty()?"Ready":status,status.empty()?teal:muted);
            if(status.empty())act(1020,y,186,"Configure",[t]{target06=t;load06(0);},true);
        }
        if(devices.empty())label(p,54,211,"Sign in from Discovery first.",teal);
        return;
    }
    auto it=devices.find(target06.uuid);
    line04(52,112,reviewMode06?661:596,(it==devices.end()?target06.uuid:lang10::clip(displayName(it->second),24))+" / "+target06.endpoint+" / "+target06.account,teal);
    if(reviewMode06){
        line04(716,112,480,target06.uuid,muted);
        auto& r=snapshot06.rows.at(index06);
        label(p,52,166,"Review   /   "+areas06[area06],ink,28);
        line04(52,221,1130,r.path,muted);
        line04(52,259,1130,r.name+"     "+r.info);
        label(p,52,320,"CURRENT",muted);label(p,442,320,"PENDING",muted);label(p,832,320,"PROPOSED",teal);
        line04(52,360,377,r.current);line04(442,360,377,r.pending.empty()?"-":r.pending);line04(832,360,377,proposed06,teal);
        label(p,52,426,area06==0?"Writes pending BIOS settings only. No restart will be sent.":area06==1?
            "Connection may be lost. Verify address availability and ensure local recovery access.":area06==3?
            "BMC services may restart briefly. A new offset does not correct a wrong clock, NTP does.":"Changing account access may interrupt management sessions.",0xffbb76);
        label(p,52,487,"A local snapshot and an audit entry will be saved. Type APPLY to confirm.",muted);
        act(52,548,160,"Edit",[]{reviewMode06=false;confirm06.clear();});
        edit04(242,548,218,confirm06,"Type here");
        act(492,548,246,"Apply one change",[]{sensitive09('c',apply06);},true);
        return;
    }
    for(int i=0;i<4;i++)act(662+110*i,102,104,areas06[i],[i]{load06(i);},area06==i);
    act(1102,102,132,"Boot once",boot113);
    label(p,52,164,snapshot06.title.empty()?areas06[area06]:snapshot06.title,ink,20);
    if(area06==0&&!snapshot06.rows.empty()&&imported06.empty()){
        act(890,153,154,"Export JSON",[]{exportBios06();});
        act(1056,153,158,"Compare JSON",compareBios06);
    }
    label(p,52,204,"SETTING",muted);label(p,330,204,"CURRENT",muted);label(p,595,204,area06==0?(imported06.empty()?"PENDING":"IMPORTED"):"DETAILS",muted);
    pages04(int(snapshot06.rows.size()));
    for(int i=offset04;i<min(offset04+9,int(snapshot06.rows.size()));i++){
        auto& r=snapshot06.rows[i];int y=231+47*(i-offset04);
        if(i==index06)box(p,44,y,1176,40,0x1e4250,6);
        line04(52,y+11,268,area06==3?tr(r.name):r.name);line04(330,y+11,area06==3&&r.property!="DateTime"&&r.info.empty()?700:246,r.current.empty()?"-":r.current,ink,22);
        line04(595,y+11,438,area06==0?(imported06.empty()?(r.pending.empty()?"-":r.pending):imported06.at(r.name)):r.property=="DateTime"?clockNote06(r.info):r.info,r.property=="DateTime"&&clockGap06(r.info)?0xffbb76:muted);
        if(r.property=="DateTime")label(p,1060,y+11,"Read only",muted);
        else if(r.etag.empty()||(!typed06(r)&&r.choices.empty()))label(p,1060,y+11,"Protected",muted);
        else act(1056,y,150,"Edit",[i]{choose06(i);},i==index06);
    }
    act(32,690,130,"Devices",[]{open06();});
    act(172,690,124,"Reload",[]{load06(area06);});
    if(index06>=0){
        if(typed06(snapshot06.rows.at(index06)))edit04(314,690,336,proposed06,"Enter new value");
        else act(314,690,336,proposed06+"   "+LV_SYMBOL_RIGHT,[]{
            auto& options=snapshot06.rows.at(index06).choices;
            auto i=find(options.begin(),options.end(),proposed06);
            proposed06=i==options.end()||++i==options.end()?options.front():*i;
        });
        act(668,690,270,"Review change",review06,true);
    }
}
