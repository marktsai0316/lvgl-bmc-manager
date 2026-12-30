// Only disposable lab packages and authenticated loopback sessions are supported.
// 唯讀偵測可用於實機。背景讀取期間可以離開頁面，結果只保留在記憶體。
struct SupportView {
    bool open=false,ready=false;
    Target target;
    fw::Support found;
    time_t at=0;
    future<fw::Support> task;
};
SupportView support07;
atomic_bool stop07{false};
void leave07(){
    stop07=true;support07.target={};support07.ready=false;offset04=0;powerMessage.clear();
}
void check07(Target t){
    if(!permitted09('f',t.uuid))throw runtime_error("Firmware access denied");
    auto problem=checkTarget(t);
    if(!problem.empty())throw runtime_error(problem);
    if(support07.task.valid())throw runtime_error("Request in progress");
    auto call=devices.at(t.uuid).detect;
    if(!call)throw runtime_error("Sign in again");
    support07.target=t;support07.ready=false;stop07=false;offset04=0;powerMessage.clear();
    support07.task=async(launch::async,[call]{return call(stop07);});
}
void pollSupport07(){
    auto& v=support07;
    if(!v.task.valid()||v.task.wait_for(chrono::seconds(0))!=future_status::ready)return;
    string message;
    try{
        auto found=v.task.get();
        if(!stop07){v.found=move(found);v.ready=true;v.at=time(nullptr);}
    }catch(const exception& e){message=e.what();}
    if(stop07)return;
    if(section==6)powerMessage=message;
    if(!v.ready)v.target={};
    powerDirty=true;
}
void openInstall07(const fw::Part&);
bool canInstall07(const fw::Part&);
void renderInstall07();
bool installOpen07();
string size07(double bytes){
    char text[32];
    snprintf(text,sizeof text,bytes>=1048576?"%.0f MB":"%.0f KB",bytes/(bytes>=1048576?1048576:1024));
    return text;
}
void renderSupport07(){
    if(installOpen07()){renderInstall07();return;}
    auto p=host04;
    auto& v=support07;
    auto it=devices.find(v.target.uuid);
    if(it==devices.end()||it->second.node.endpoint!=v.target.endpoint||!permitted09('f',v.target.uuid)){
        label(p,22,112,"Firmware update support",ink,20);
        if(scope.lab)act(818,100,160,"Lab packages",[]{leave07();support07.open=false;});
        label(p,22,165,"DEVICE",muted);label(p,340,165,"ACCOUNT",muted);label(p,540,165,"SESSION",muted);
        pages04(int(devices.size()));
        int i=0;
        for(auto& [id,d]:devices){
            if(i++<offset04||i>offset04+9)continue;
            int y=192+51*(i-offset04-1);
            Target t{id,d.node.endpoint,d.user};
            deviceCell04(p,22,y+2,300,id,t.endpoint);line04(340,y+11,184,t.account);
            auto status=checkTarget(t);
            line04(540,y+11,236,status.empty()?"Ready":status,status.empty()?teal:muted);
            if(status.empty())act(792,y,186,"Check support",[t]{check07(t);},true);
        }
        if(devices.empty())label(p,22,211,"Sign in from Discovery first.",teal);
        return;
    }
    act(0,690,130,"Devices",leave07);
    line04(22,112,956,lang10::clip(displayName(it->second),40)+" / "+v.target.endpoint+" / "+v.target.account,teal);
    if(!v.ready){label(p,22,170,"Reading firmware information...",ink,20);return;}
    act(140,690,150,"Check again",[]{check07(support07.target);});
    auto& s=v.found;
    auto reason=fw::blocked(s);
    label(p,22,146,reason.empty()?"The BMC supports firmware updates.":reason.c_str(),reason.empty()?teal:0xffbb76,20);
    auto join=[](const vector<string>& all){string text;for(auto& x:all)text+=(text.empty()?"":", ")+x;return text;};
    auto shown=[](const string& value){return value.empty()?string("-"):value;};
    if(s.offered){
        line04(22,184,956,tr("Update service")+": "+(s.service.empty()?"-":tr(s.service))+"     "+tr("State")+": "+shown(s.state)+"     "+tr("Health")+": "+shown(s.health)+
            "     "+tr("Maximum image size")+": "+(s.limit?size07(s.limit):"-")+"     "+tr("Checked")+": "+dateText(v.at),muted,22);
        auto methods=join(s.methods),vendor=join(s.vendor);
        line04(22,211,956,tr("Update methods")+": "+shown(methods)+(vendor.empty()?"":"     "+tr("Vendor-specific")+": "+vendor),ink,36);
        const char* head[]={"FIRMWARE","VERSION","UPDATABLE","ID"};
        int x[]={22,326,580,700};
        for(int i=0;i<4;i++)label(p,x[i],247,head[i],muted);
        if(s.parts.empty())label(p,22,281,s.partial?"The firmware list could not be read.":"The BMC lists no firmware.",muted);
        else pages04(int(s.parts.size()));
        for(int i=offset04;i<min(offset04+9,int(s.parts.size()));i++){
            auto& part=s.parts[i];int y=278+42*(i-offset04);
            line04(x[0],y,290,part.name,ink,22);line04(x[1],y,240,shown(part.version),ink,22);
            line04(x[2],y,110,part.updateable.empty()?"-":tr(part.updateable),part.updateable=="Yes"?teal:muted,22);
            line04(x[3],y,130,part.id,muted,22);
            if(canInstall07(part))act(838,y-10,140,"Update",[part]{openInstall07(part);},true);
        }
    }
    if(s.partial&&!s.parts.empty())line04(308,702,430,tr("The firmware list is incomplete."),0xffbb76);
}
struct FirmwareJob {
    fw::Image image;
    vector<Target> targets;
    string confirmation;
    long long id=0;
    size_t next=0;
    bool checking=true;
    future<string> task;
};
FirmwareJob update07;
void choose07(string kind){
    update07=FirmwareJob{};
    if(!scope.lab)throw runtime_error("Firmware updates require the loopback lab");
    static const auto key=fw::read("lab-signing.pub",4096);
    auto image=fw::verify(filesystem::path("firmware")/kind,key);
    if(image.component!=kind)throw runtime_error("Component mismatch");
    update07.image=move(image);
    update07.targets=draft.targets;
    offset04=0;
    powerMessage="Signature and SHA-256 verified. Review all targets before applying.";
}
void start07(){
    auto& j=update07;
    if(!scope.lab||j.targets.empty()||j.confirmation!="UPDATE"||j.id)
        throw runtime_error("Select devices on Power and type UPDATE");
    if(!runs.empty()||work06.valid()||active)throw runtime_error("Wait for other work to finish");
    for(auto& t:j.targets){
        if(!permitted09('f',t.uuid))throw runtime_error("Firmware access denied");
        auto problem=checkTarget(t);
        if(!problem.empty())throw runtime_error(problem);
    }
    j.id=jobId();j.confirmation.clear();
    powerMessage="Checking the complete batch...";
}
void tick07(){
    auto& j=update07;
    if(!j.id)return;
    auto& t=j.targets.at(j.next);
    string action="Firmware "+j.image.component+" "+j.image.version;
    try{
        if(j.task.valid()){
            if(j.task.wait_for(chrono::seconds(0))!=future_status::ready)return;
            auto status=j.task.get();
            logPower(j.id,t,action,status);
            powerMessage=t.endpoint+"   "+status;
            if(!j.checking){
                auto& d=devices.at(t.uuid);
                if(j.image.component=="BMC")d.firmware=j.image.version;
                else{d.host.bios=j.image.version;d.biosRead=true;}
                storeDevice(d);
            }
            powerDirty=true;
            if(++j.next==j.targets.size()){
                j.next=0;
                if(!j.checking){j.id=0;j.image={};powerMessage="All versions verified. See Audit.";return;}
                j.checking=false;
            }
            return;
        }
        if(!permitted09('f',t.uuid))throw runtime_error("Firmware access denied");
        auto problem=checkTarget(t);
        if(!problem.empty())throw runtime_error(problem);
        auto call=devices.at(t.uuid).firmwareCall;
        if(!call||!scope.lab)throw runtime_error("Unavailable lab session");
        logPower(j.id,t,action,(j.checking?"Check ":"Dispatch ")+j.image.digest);
        j.task=async(launch::async,[call,img=j.image,check=j.checking]()->string{
            if(check){
                auto inv=call(img,false);
                if(inv.model!=img.model)throw runtime_error("Wrong model");
                if(fw::version(img.version)<=fw::version(inv.version))throw runtime_error("Downgrade or reinstall blocked");
                return "Ready: "+inv.version;
            }
            fw::run(img,{call},[](size_t,const string&){});
            return "Verified "+img.version;
        });
    }catch(const exception& e){
        auto id=j.id;j.id=0;j.image={};powerDirty=true;
        powerMessage=t.endpoint+" stopped: "+e.what();
        logPower(id,t,action,powerMessage);
    }
}
// 標題下方的說明。
string note07(){
    if(scope.lab&&(!support07.open||update07.id))return "Firmware library   /   Lab only";
    if(installOpen07())return tr("Update BMC firmware");
    if(scope.lab&&!support07.target.uuid.empty())return tr("Firmware update support");
    auto text=tr("Read only. Nothing is written to the BMC.");
    return scope.lab?text:text+"     "+tr("Installing firmware on physical devices is not available yet.");
}
void render07(){
    auto& j=update07;
    auto p=host04;
    // 實機只提供唯讀偵測，派送仍限模擬器。
    if(!scope.lab||(support07.open&&!j.id)){renderSupport07();return;}
    if(!j.id){
        act(804,100,174,"Check support",[]{support07.open=true;offset04=0;});
        act(22,100,140,"BMC",[]{choose07("BMC");},j.image.component=="BMC");
        act(172,100,140,"BIOS",[]{choose07("BIOS");},j.image.component=="BIOS");
    }
    if(j.image.component.empty()){
        label(p,22,188,"Select devices in Power or Groups, then choose BMC or BIOS here.",muted);
        return;
    }
    line04(22,160,956,j.image.model+"    /    "+j.image.component+" "+j.image.version+"    /    "+j.image.notes);
    line04(22,193,956,"RSA signature verified     SHA-256   "+j.image.digest,teal);
    if(j.targets.empty()){label(p,22,245,"No targets. Select devices on Power and choose the package again.");return;}
    pages04(int(j.targets.size()));
    for(int i=offset04;i<min(int(j.targets.size()),offset04+9);++i){
        auto& t=j.targets[i];
        line04(22,240+44*(i-offset04),956,to_string(i+1)+"     "+t.account+" @ "+t.endpoint+"     "+t.uuid);
    }
    if(j.id)label(p,0,702,string(j.checking?"Checking ":"Updating ")+to_string(j.next+1)+" / "+to_string(j.targets.size()),teal);
    else{
        label(p,0,702,"Type UPDATE to confirm this lab batch",muted);
        edit04(310,690,196,j.confirmation,"Type here");
        act(518,690,200,"Update in order",[]{sensitive09('f',start07);},true);
    }
}
