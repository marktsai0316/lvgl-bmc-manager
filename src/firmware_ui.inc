// Only disposable lab packages and authenticated loopback sessions are supported.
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
void render07(){
    auto& j=update07;
    auto p=powerPanel;
    label(p,52,112,"Firmware library   /   Lab only",ink,20);
    if(!scope.lab){label(p,52,180,"Physical device updates are disabled.",muted);return;}
    if(!j.id){
        act(876,100,160,"BMC",[]{choose07("BMC");},j.image.component=="BMC");
        act(1048,100,160,"BIOS",[]{choose07("BIOS");},j.image.component=="BIOS");
    }
    if(j.image.component.empty()){
        label(p,52,188,"Select devices in Power or Groups, then choose BMC or BIOS here.",muted);
        return;
    }
    line04(52,160,1120,j.image.model+"    /    "+j.image.component+" "+j.image.version+"    /    "+j.image.notes);
    line04(52,193,1140,"RSA signature verified     SHA-256   "+j.image.digest,teal);
    if(j.targets.empty()){label(p,52,245,"No targets. Select devices on Power and choose the package again.");return;}
    pages04(int(j.targets.size()));
    for(int i=offset04;i<min(int(j.targets.size()),offset04+9);++i){
        auto& t=j.targets[i];
        line04(52,240+44*(i-offset04),1160,to_string(i+1)+"     "+t.account+" @ "+t.endpoint+"     "+t.uuid);
    }
    if(j.id)label(p,52,700,string(j.checking?"Checking ":"Updating ")+to_string(j.next+1)+" / "+to_string(j.targets.size()),teal);
    else{
        label(p,52,702,"Type UPDATE to confirm this lab batch",muted);
        edit04(382,690,216,j.confirmation,"Type here");
        act(620,690,218,"Update in order",[]{sensitive09('f',start07);},true);
    }
}
