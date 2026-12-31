struct RemotePanel {
    Target target,configurationTarget;
    Remote08 state;
    string review,operation;
    long long id=0;
    future<Remote08> work;
} remotePanel;
void execute08(string op){
    auto& r=remotePanel;
    if(r.work.valid()||active||!runs.empty())throw runtime_error("Wait for current operations to finish");
    if(!scope.lab)throw runtime_error("No verified live console adapter. Only loopback simulation is enabled.");
    if(r.configurationTarget.uuid.empty())throw runtime_error("Choose a signed-in device first.");
    auto t=r.configurationTarget;
    if(!permitted09(op=="Reload"||op=="KVM"?'k':'c',t.uuid))throw runtime_error("Remote access denied");
    auto issue=checkTarget(t);
    if(!issue.empty())throw runtime_error(issue);
    auto call=devices.at(t.uuid).remote;
    if(!call)throw runtime_error("Sign in as lab operator");
    if(op!="Reload" && (r.state.revision.empty()||r.target.uuid!=t.uuid||
        r.target.endpoint!=t.endpoint||r.target.account!=t.account))throw runtime_error("Reload this target first");
    if(op!="Reload"&&op!="KVM"&&r.review!=op)throw runtime_error("Review the operation first");
    r.target=t;r.operation=op;r.id=jobId();r.review.clear();
    auto revision=r.state.revision;
    r.state={};
    logPower(r.id,t,"Remote "+op,"Requested");
    r.work=async(launch::async,call,op,revision);
    powerMessage="Checking session and device...";
}
void poll08(bool closing=false){
    auto& r=remotePanel;
    if(!r.work.valid()||r.work.wait_for(chrono::seconds(0))!=future_status::ready)return;
    powerDirty=true;
    try{
        r.state=r.work.get();
        if(r.operation=="KVM"){
            if(closing||!checkTarget(r.target).empty())throw runtime_error("Console launch cancelled");
            if(SDL_OpenURL(r.state.console.c_str())!=0)throw runtime_error("Cannot start external browser");
            powerMessage="Console sent to browser. Lab input stays in the tab.";
        }else powerMessage=r.operation=="Reload"?"Lab capabilities loaded.":"Verified by readback. No restart requested.";
    }catch(const exception& e){r.state={};powerMessage=e.what();}
    logPower(r.id,r.target,"Remote "+r.operation,powerMessage);
}
// 實機沒有共通的 KVM 介面，改用瀏覽器開啟 BMC 網頁，由使用者在網頁登入。網址只含位址，不帶帳號或登入資料。
bool (*browser08)(const string&)=[](const string& url){return SDL_OpenURL(url.c_str())==0;};
string webUrl08(const string& endpoint){
    return regex_match(endpoint,regex(R"([0-9]{1,3}(\.[0-9]{1,3}){3}(:[0-9]{1,5})?)"))?"https://"+endpoint:"";
}
void openWeb08(const Target& t){
    auto it=devices.find(t.uuid);
    if(!permitted09('k',t.uuid))throw runtime_error("Remote access denied");
    if(it==devices.end()||it->second.node.endpoint!=t.endpoint)throw runtime_error("Skipped: target changed");
    auto url=webUrl08(t.endpoint);
    if(url.empty())throw runtime_error("Invalid BMC address");
    bool opened=browser08(url);
    logPower(jobId(),t,"Open web page",opened?"Sent to browser":"Cannot start external browser");
    if(!opened)throw runtime_error("Cannot start external browser");
    powerMessage="Opened in the browser. Sign in there, then start its remote console.";
}
// 唯讀偵測的結果。只留在記憶體，重新進入頁面時清除。
struct SupportView08 {
    Target target;
    rc::Report found;
    bool ready=false;
    time_t at=0;
    future<rc::Report> task;
    string review,choice; // 待確認與執行中的單次開機
    long long id=0;
    future<rc::BootResult> write;
} support08;
atomic_bool stop08{false};
void check08(const Target& t){
    auto& v=support08;
    if(v.task.valid()||v.write.valid())throw runtime_error("Request in progress");
    if(!permitted09('k',t.uuid))throw runtime_error("Remote access denied");
    auto problem=checkTarget(t);
    if(!problem.empty())throw runtime_error(problem);
    auto call=devices.at(t.uuid).remoteSupport;
    if(!call)throw runtime_error("Sign in again");
    v.target=t;v.ready=false;v.review.clear();stop08=false;powerMessage.clear();
    v.task=async(launch::async,[call]{return call(stop08);});
}
void leaveSupport08(){
    stop08=true;support08.target={};support08.ready=false;support08.review.clear();offset04=0;powerMessage.clear();
}
const map<string,string> bootNames08={{"Pxe","PXE"},{"Cd","CD / DVD"},{"Usb","USB"},{"Hdd","Hard disk"},{"BiosSetup","BIOS setup"},{"Disabled","Clear boot once"}};
string bootState08(const rc::Boot& b){
    auto name=bootNames08.find(b.target);
    auto target=name==bootNames08.end()?b.target:tr(name->second);
    auto text=b.enabled.empty()?string("-"):b.enabled=="Disabled"?tr("Disabled"):tr(b.enabled)+": "+target;
    return b.mode.empty()?text:text+" / "+b.mode;
}
// 稽核保留原始結果，畫面改用可翻譯的說明。
string bootNote08(const string& result,const string& choice){
    auto starts=[&](const char* s){return result.rfind(s,0)==0;};
    auto more=[&](const string& text){auto at=result.find(": ");return at==string::npos?text:text+"   /   "+result.substr(at+2);};
    if(starts("Verified"))return choice=="Disabled"?"Boot once cleared.":"Boot once set. It applies to the next host boot.";
    if(starts("Rejected"))return result;
    if(starts("Accepted"))return "The BMC accepted it, but the setting did not read back. Check again.";
    if(starts("Unknown"))return more("The result is unknown. Check again before retrying.");
    if(result=="Skipped: state changed")return "The boot setting changed. Check again and review.";
    if(result=="Skipped: permanent override")return "A permanent boot override is set. It is not changed here.";
    if(result=="Skipped: already set")return "The boot setting is already in place.";
    return more("Nothing was sent to the BMC.");
}
void setBoot08(){
    auto& v=support08;
    if(v.task.valid()||v.write.valid())throw runtime_error("Request in progress");
    if(!v.ready||v.review.empty())throw runtime_error("Review the operation first");
    if(!permitted09('c',v.target.uuid))throw runtime_error("Remote access denied");
    auto problem=checkTarget(v.target);
    if(!problem.empty())throw runtime_error(problem);
    auto call=devices.at(v.target.uuid).setBoot;
    if(!call)throw runtime_error("Sign in again");
    v.choice=v.review;v.review.clear();v.id=jobId();
    logPower(v.id,v.target,"Boot once "+v.choice,"Dispatching");
    v.write=async(launch::async,call,v.found.once,v.choice);
    powerMessage.clear();
}
void pollBoot08(){
    auto& v=support08;
    if(!v.write.valid()||v.write.wait_for(chrono::seconds(0))!=future_status::ready)return;
    rc::BootResult done;
    try{done=v.write.get();}catch(...){done.result="Unknown: worker error";}
    if(!done.now.path.empty())v.found.once=done.now;
    powerMessage=bootNote08(done.result,v.choice);
    if(done.result.rfind("Verified",0))failure04=powerMessage;
    powerDirty=true;
    logPower(v.id,v.target,"Boot once "+v.choice,done.result);
}
void renderBoot08(){
    auto p=host04;
    auto& v=support08;
    auto& b=v.found.once;
    label(p,22,338,"Boot once",teal,20);
    if(b.path.empty()||b.options.empty()){line04(262,342,716,tr("The BMC lists no boot sources, so they cannot be set here."),muted);return;}
    line04(262,342,510,tr("Current setting")+": "+bootState08(b));
    if(!access09::user.can('c')){label(p,22,390,"Media and boot changes restricted",muted);return;}
    if(b.enabled=="Continuous"){line04(22,390,956,tr("A permanent boot override is set. It is not changed here."),0xffbb76);return;}
    auto choose=[](int x,int y,const string& choice){
        act(x,y,182,bootNames08.at(choice),[choice]{support08.review=choice;powerMessage="Review the target and change before confirming.";},support08.review==choice);
    };
    if(b.enabled=="Once")choose(796,332,"Disabled");
    int x=22;
    for(auto& choice:rc::choices)if(rc::has(b.options,choice)){choose(x,384,choice);x+=192;}
    line04(22,440,956,tr("Changes the next host boot only. The host is not restarted."),muted);
    if(v.review.empty())return;
    line04(22,508,956,tr("Confirm change")+"   /   "+tr("Boot once")+": "+tr(bootNames08.at(v.review))+"   /   "+displayName(devices.at(v.target.uuid))+"   /   "+v.target.endpoint,0xffbb76);
    act(22,548,170,"Cancel",[]{support08.review.clear();powerMessage="Cancelled";});
    act(212,548,246,"Confirm change",[]{sensitive09('c',[]{setBoot08();});},true);
}
void pollSupport08(){
    auto& v=support08;
    if(!v.task.valid()||v.task.wait_for(chrono::seconds(0))!=future_status::ready)return;
    string message;
    try{
        auto found=v.task.get();
        if(!stop08){v.found=move(found);v.ready=true;v.at=time(nullptr);}
    }catch(const exception& e){message=e.what();}
    powerDirty=true;
    if(stop08)return;
    if(section==7)powerMessage=message;
    if(!v.ready)v.target={};
}
// 回傳 false 表示沒有選擇裝置，改為顯示清單。
bool renderSupport08(){
    auto p=host04;
    auto& v=support08;
    auto it=devices.find(v.target.uuid);
    if(it==devices.end()||it->second.node.endpoint!=v.target.endpoint||!permitted09('k',v.target.uuid))return false;
    if(v.write.valid()){line04(22,112,956,displayName(it->second)+" / "+v.target.endpoint,teal);label(p,22,175,"Waiting for device...",teal,20);return true;}
    act(0,690,130,"Devices",leaveSupport08);
    act(140,690,186,"Open web page",[]{openWeb08(support08.target);},true);
    line04(22,112,956,displayName(it->second)+" / "+v.target.endpoint+(v.ready?" / "+dateText(v.at):""),teal);
    if(!v.ready){label(p,22,175,"Checking remote functions...",ink,20);return true;}
    act(336,690,170,"Check again",[]{check08(support08.target);});
    auto serial=v.found.serial;
    if(!v.found.services.empty())serial.detail+=(serial.detail.empty()?"":"   /   ")+tr("BMC services on")+": "+v.found.services;
    const pair<const char*,const rc::Feature*> rows[]={{"Remote console",&v.found.console},{"Serial console (SOL)",&serial},{"Virtual media",&v.found.media},{"Boot once",&v.found.boot}};
    int y=140;
    for(auto& [name,f]:rows){
        auto row=box(p,22,y,956,44,0x192e45,6);
        label(row,16,9,name,ink,20);
        bool good=f->state=="Supported",none=f->state=="Not reported";
        auto state=label(row,300,2,tr(f->state),good?teal:none?muted:0xffbb76);
        lv_obj_set_size(state,630,20);lv_label_set_long_mode(state,LV_LABEL_LONG_MODE_DOTS);
        auto detail=label(row,300,22,f->detail.empty()?string("-"):f->detail,f->detail.empty()?muted:ink);
        lv_obj_set_size(detail,630,20);lv_label_set_long_mode(detail,LV_LABEL_LONG_MODE_DOTS);
        y+=48;
    }
    renderBoot08();
    line04(22,622,956,tr("Not reported means the BMC does not list it through Redfish. Its web page may still offer it."),muted);
    return true;
}
const map<string,string> operations08={{"ISO","Mount rescue.iso"},{"IMG","Mount boot.img"},{"Eject","Eject"},{"Cd","CD / DVD"},{"Usb","USB"},{"Pxe","PXE"}};
void render08(){
    auto& r=remotePanel;
    auto p=host04;
    if(!scope.lab){
        if(renderSupport08())return;
        chooseDevice04("Open web page",openWeb08,true,"Check support",check08);
        line04(0,702,740,tr("The browser may warn about the certificate. Trust confirmed here applies only to this app."),muted);
        return;
    }
    auto& t=r.configurationTarget;
    if(t.uuid.empty()){chooseDevice04("Open",[](const Target& d){remotePanel.configurationTarget=d;execute08("Reload");});return;}
    line04(22,112,570,deviceName04(t.uuid)+" / "+t.endpoint+" / "+t.account,teal);
    if(r.work.valid()){label(p,22,175,"Waiting for device...",teal);return;}
    act(610,101,190,"Change device",[]{remotePanel=RemotePanel{};offset04=0;powerMessage.clear();});
    act(812,101,166,"Reload",[]{execute08("Reload");});
    if(r.state.revision.empty()){label(p,22,175,"Reload to check capabilities and current state.",muted);return;}
    auto& s=r.state;
    label(p,22,184,"HTML5 console",teal,20);
    act(262,176,230,"Open in browser",[]{execute08("KVM");},true);
    label(p,512,188,"Local canvas demo only. No credentials in URL.",muted);
    if(!access09::user.can('c')){label(p,22,268,"Media and boot changes restricted",muted);return;}
    auto choose=[](int x,int y,string op){
        act(x,y,184,operations08.at(op),[op]{remotePanel.review=op;powerMessage="Review the target and change before confirming.";},remotePanel.review==op);
    };
    label(p,22,280,"Virtual media",teal,20);
    line04(262,244,716,s.image.empty()?tr("No media inserted"):s.image);
    if(s.image.empty()){choose(262,272,"ISO");choose(462,272,"IMG");}
    else choose(262,272,"Eject");
    label(p,22,376,"Boot once",teal,20);
    label(p,262,340,s.boot.empty()?tr("Disabled"):tr("Once")+": "+s.boot,ink);
    choose(262,368,"Cd");choose(462,368,"Usb");choose(662,368,"Pxe");
    label(p,22,440,"Read-only simulated images. Boot once changes the next host boot only.",muted);
    if(!r.review.empty()){
        line04(22,508,956,tr("Confirm change")+"   /   "+tr(operations08.at(r.review))+"   /   "+t.endpoint+"   /   "+s.revision,0xffbb76);
        act(22,548,170,"Cancel",[]{remotePanel.review.clear();powerMessage="Cancelled";});
        act(212,548,246,"Confirm change",[]{sensitive09('c',[]{execute08(remotePanel.review);});},true);
    }
}
