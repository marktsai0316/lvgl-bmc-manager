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
    if(r.configurationTarget.uuid.empty()&&draft.targets.size()!=1)throw runtime_error("Select exactly one signed-in device on Power");
    auto t=r.configurationTarget.uuid.empty()?draft.targets.front():r.configurationTarget;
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
void render08(){
    auto& r=remotePanel;
    auto p=powerPanel;
    label(p,56,116,"Remote console   /   Virtual media   /   Boot once",ink,20);
    if(!scope.lab){label(p,56,194,"Unsupported: no verified adapter for live hardware.",muted);return;}
    if(r.configurationTarget.uuid.empty()&&draft.targets.size()!=1){label(p,56,194,"On Power, select exactly one signed-in device. Lab BMC 01 and 02 support these actions.",muted);return;}
    auto t=r.configurationTarget.uuid.empty()?draft.targets.front():r.configurationTarget;
    line04(56,172,908,t.endpoint+"    /    "+t.account+"    /    "+t.uuid);
    if(r.work.valid()){label(p,56,232,"Waiting for device...",teal);return;}
    act(1020,158,174,"Reload",[]{execute08("Reload");});
    if(r.state.revision.empty()){label(p,56,236,"Reload to check capabilities and current state.",muted);return;}
    auto& s=r.state;
    label(p,56,239,"HTML5 console",teal,20);
    act(344,230,230,"Open in browser",[]{execute08("KVM");},true);
    label(p,600,241,"Local canvas demo only. No credentials in URL.",muted);
    if(!access09::user.can('c')){label(p,56,321,"Media and boot changes restricted",muted);return;}
    label(p,56,321,"Virtual media",teal,20);
    line04(344,289,820,s.image.empty()?"No media inserted":s.image);
    auto choose=[](int x,int y,string name,string op){
        act(x,y,184,name,[op]{remotePanel.review=op;powerMessage="Review the target and change before confirming.";});
    };
    if(s.image.empty()){choose(344,320,"Mount rescue.iso","ISO");choose(544,320,"Mount boot.img","IMG");}
    else choose(344,320,"Eject","Eject");
    label(p,56,420,"Boot once",teal,20);
    label(p,344,389,s.boot.empty()?"Disabled":"Once: "+s.boot,ink);
    choose(344,418,"CD / DVD","Cd");choose(544,418,"USB","Usb");choose(744,418,"PXE","Pxe");
    label(p,56,495,"Read-only simulated images. Boot once changes the next host boot only.",muted);
    if(!r.review.empty()){
        line04(56,577,705,"Confirm "+r.review+"   /   "+t.endpoint+"   /   "+t.account+"   /   revision "+s.revision,0xffbb76);
        act(775,565,170,"Cancel",[]{remotePanel.review.clear();powerMessage="Cancelled";});
        act(965,565,220,"Confirm change",[]{sensitive09('c',[]{execute08(remotePanel.review);});},true);
    }
}
