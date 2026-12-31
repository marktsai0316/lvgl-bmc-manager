// 單台 BMC 韌體更新。只有模擬器的登入會提供 install，實機不會顯示這個流程。
struct InstallView {
    bool open=false,confirming=false;   // confirming 表示等待重新登入後確認版本
    Target target;
    fw::Part part;
    double limit=0;
    fw::Order order;
    string hash,version,confirmation,result,action;
    bool good=false;
    long long id=0;
    time_t began=0;
    shared_ptr<FilePick> pick;
    shared_ptr<atomic_bool> stopRead;
    future<fw::Package> reading;
    shared_ptr<fw::Progress> progress;
    future<fw::Outcome> task;
    future<string> check;
};
InstallView install07;
bool installing07(const string& uuid){return install07.task.valid()&&install07.target.uuid==uuid;}
bool canInstall07(const fw::Part& part){
    auto it=devices.find(support07.target.uuid);
    string id=part.id;
    for(char& c:id)c=char(tolower((unsigned char)c));
    return scope.lab&&it!=devices.end()&&it->second.install&&!support07.found.upload.empty()&&
        fw::blocked(support07.found).empty()&&id=="bmc"&&part.updateable=="Yes"&&!part.version.empty();
}
void openInstall07(const fw::Part& part){
    auto& v=install07;
    if(v.task.valid()||v.confirming||v.check.valid())throw runtime_error("Finish the previous firmware update first");
    if(v.stopRead)*v.stopRead=true;
    if(v.reading.valid())v.reading.wait();
    v=InstallView{};
    v.open=true;v.target=support07.target;v.part=part;v.limit=support07.found.limit;
    v.order.upload=support07.found.upload;v.order.part=part.path;v.order.from=part.version;
    if(powerTestMode){v.order.poll=50;v.order.wait=20;}
    powerMessage.clear();
}
void readImage07(const filesystem::path& path){
    auto& v=install07;
    if(v.reading.valid())throw runtime_error("Request in progress");
    v.order.file={};v.confirmation.clear();
    v.stopRead=make_shared<atomic_bool>(false);
    v.reading=async(launch::async,[path,limit=v.limit,stop=v.stopRead]{return fw::inspect(path,limit,*stop);});
}
// 尚不能開始的原因，空白表示可以開始。
string installProblem07(){
    auto& v=install07;
    if(v.reading.valid())return "Reading the file...";
    if(v.order.file.sha.empty())return "Choose the firmware file.";
    if(v.hash.empty())return "Paste the SHA-256 published by the vendor.";
    if(fw::cleanHash(v.hash).empty())return "The SHA-256 must be 64 hexadecimal characters.";
    if(fw::cleanHash(v.hash)!=v.order.file.sha)return "The SHA-256 does not match this file. Do not install it.";
    return fw::versionProblem(v.order.from,v.version);
}
void startInstall07(){
    auto& v=install07;
    auto problem=installProblem07();
    if(!problem.empty())throw runtime_error(problem);
    if(v.confirmation!="UPDATE")throw runtime_error("Type UPDATE to confirm.");
    if(!scope.lab)throw runtime_error("Firmware updates require the loopback lab");
    if(v.task.valid()||!v.result.empty())throw runtime_error("Request in progress");
    if(!permitted09('f',v.target.uuid))throw runtime_error("Firmware access denied");
    problem=checkTarget(v.target);
    if(!problem.empty())throw runtime_error(problem);
    if(!runs.empty()||work06.valid()||pending.valid()||update07.id)throw runtime_error("Wait for other work to finish");
    auto call=devices.at(v.target.uuid).install;
    if(!call)throw runtime_error("Unavailable lab session");
    v.id=jobId();v.order.version=v.version;v.confirmation.clear();v.began=time(nullptr);
    v.action="Firmware "+v.part.id+" "+v.version;
    logPower(v.id,v.target,v.action,"Dispatching: "+v.order.from+" > "+v.version+", SHA-256 "+v.order.file.sha);
    v.progress=make_shared<fw::Progress>();
    v.task=async(launch::async,[call,order=v.order,p=v.progress]{return call(order,*p);});
    powerMessage.clear();
}
void finishInstall07(const string& text,bool good){
    auto& v=install07;
    v.result=text;v.good=good;v.confirming=false;
    logPower(v.id,v.target,v.action,text);
    auto it=devices.find(v.target.uuid);
    if(good&&it!=devices.end()){it->second.firmware=v.order.version;storeDevice(it->second);}
    support07.ready=false;support07.target={}; // 舊的韌體清單不再正確
    powerDirty=true;
}
template<class T> bool ready07(future<T>& f){return f.valid()&&f.wait_for(chrono::seconds(0))==future_status::ready;}
void tickInstall07(){
    auto& v=install07;
    if(v.pick&&v.pick->done){
        auto path=v.pick->path;v.pick.reset();
        try{if(!path.empty()&&v.open)readImage07(path);}catch(const exception& e){powerMessage=e.what();}
        powerDirty=true;
    }
    if(ready07(v.reading)){
        try{v.order.file=v.reading.get();}
        catch(const exception& e){if(section==6)powerMessage=e.what();}
        powerDirty=true;
    }
    if(ready07(v.task)){
        fw::Outcome done;
        try{done=v.task.get();}catch(const exception& e){done.text=string("Unknown: ")+e.what();}
        if(done.signIn){
            v.confirming=true;
            logPower(v.id,v.target,v.action,"Installed: "+done.text);
            auto it=devices.find(v.target.uuid);
            if(it!=devices.end())endSession(it->second);
            powerDirty=true;
        }else finishInstall07(done.text,done.verified);
    }
    if(v.confirming&&!v.check.valid()){
        auto it=devices.find(v.target.uuid);
        if(it!=devices.end()&&it->second.partVersion&&it->second.node.endpoint==v.target.endpoint)
            v.check=async(launch::async,it->second.partVersion,v.order.part);
    }
    if(ready07(v.check)){
        try{
            auto seen=v.check.get();
            if(fw::sameVersion(seen,v.order.version))finishInstall07("Verified "+seen,true);
            else finishInstall07("Failed: version is "+(seen.empty()?"not reported":seen),false);
        }catch(const exception& e){finishInstall07(string("Unknown: ")+e.what(),false);}
    }
    // 進行中每秒更新畫面。
    static time_t drawn=0;
    if(v.task.valid()&&v.open&&section==6&&drawn!=time(nullptr)){drawn=time(nullptr);powerDirty=true;}
}
// 上傳中斷會讓結果不明，因此等檔案送完才能關閉程式。之後 BMC 會自行完成。
bool holdExit07(bool asked){
    auto& v=install07;
    if(!v.task.valid())return false;
    if(!asked)return true;
    if(v.progress->phase>fw::Uploading)return false;
    if(!powerPanel)openPower();
    // 詳情或設定視窗開啟時蓋在上層，才看得到提示。
    raised04=covered11();
    navigate04(6);support07.open=v.open=true;
    if(raised04)lv_obj_move_foreground(powerPanel);
    powerMessage="Wait until the firmware file is uploaded before closing.";powerDirty=true;
    return true;
}
void stopInstall07(){
    auto& v=install07;
    if(v.stopRead)*v.stopRead=true;
    if(v.reading.valid())v.reading.wait();
    if(v.progress)v.progress->stop=true;
    if(v.task.valid())v.task.wait();
    if(v.check.valid())v.check.wait();
    v.pick.reset();
    tickInstall07();
    if(v.confirming&&v.check.valid()){v.check.wait();tickInstall07();}
    if(v.confirming)finishInstall07("Unknown: closed before the version was checked",false);
}
void renderInstall07(){
    auto p=host04;
    auto& v=install07;
    auto it=devices.find(v.target.uuid);
    line04(22,118,956,(it==devices.end()?v.target.uuid:lang10::clip(displayName(it->second),40))+" / "+v.target.endpoint+" / "+v.target.account,teal);
    auto row=[&](int y,const char* name,const string& value,int color){
        label(p,22,y,name,muted);line04(240,y,738,value.empty()?"-":value,color);
    };
    row(184,v.good?"Previous version":"Current version",v.order.from,ink);
    if(!v.task.valid()&&!v.confirming&&v.result.empty()){
        auto& file=v.order.file;
        bool known=!file.sha.empty();
        act(240,214,170,known?"Change file":"Choose file",[]{
            if(install07.pick)return;
            install07.pick=chooseFile();
            if(!install07.pick)throw runtime_error("File selection is not available on this system");
        });
        label(p,22,225,"Firmware file",muted);
        line04(426,225,552,v.reading.valid()?tr("Reading the file..."):known?file.name+"     "+size07(double(file.size)):tr("Maximum image size")+": "+(v.limit?size07(v.limit):"-"),known?ink:muted);
        auto wanted=fw::cleanHash(v.hash);
        row(276,"SHA-256 of this file",file.sha,ink);
        label(p,22,wanted.empty()||!known?325:316,"Published SHA-256",muted);
        edit04(240,314,738,v.hash,"Paste with Ctrl+V");
        if(known&&!wanted.empty())label(p,22,336,wanted==file.sha?"Matches":"Does not match",wanted==file.sha?teal:0xff8c88);
        label(p,22,383,"New version",muted);
        edit04(240,372,260,v.version,"From the release notes");
        if(fw::versionProblem(v.order.from,v.version).empty()&&!fw::comparable(v.order.from,v.version))
            line04(518,383,460,tr("Cannot tell which version is newer. Check the release notes."),0xffbb76);
        line04(22,446,956,tr("The BMC restarts and all sessions end. Do not turn off the BMC or host power."),0xffbb76);
        line04(22,476,956,tr("The upload is sent once and cannot be cancelled. A failed update may need local recovery."),0xffbb76);
        auto problem=installProblem07();
        if(!problem.empty())line04(22,538,956,tr(problem),muted);
        else{
            label(p,22,538,"Type UPDATE to confirm",muted);
            edit04(240,527,218,v.confirmation,"Type here");
            act(478,527,200,"Start update",[]{sensitive09('f',startInstall07);},true);
        }
        act(0,690,130,"Cancel",[]{if(install07.stopRead)*install07.stopRead=true;install07.open=false;});
        return;
    }
    row(216,"New version",v.order.version,ink);
    row(248,"Firmware file",v.order.file.name+"     "+size07(double(v.order.file.size)),ink);
    const char* steps[]={"Check the device","Upload the file","BMC installs the firmware","BMC restarts","Confirm the version"};
    int now=v.confirming?4:v.task.valid()?max(0,int(v.progress->phase)-1):5;
    if(v.result.empty())for(int i=0;i<5;i++){
        auto text=tr(steps[i]);
        int color=i<now?teal:i==now?ink:muted;
        if(i<=now)label(p,22,306+38*i,i<now?LV_SYMBOL_OK:LV_SYMBOL_RIGHT,color);
        int percent=i==now&&v.task.valid()?int(v.progress->percent):-1;
        if(percent>=0)text+="     "+to_string(percent)+"%";
        line04(56,306+38*i,460,text,color);
        if(percent>=0){
            box(p,530,310+38*i,320,8,0x203851,4);
            if(percent)box(p,530,310+38*i,max(8,320*percent/100),8,teal,4);
        }
    }
    if(v.task.valid()){
        line04(22,526,956,tr("Do not turn off the BMC or host power."),0xffbb76);
        auto passed=long(time(nullptr)-v.began);
        char clock[24];snprintf(clock,sizeof clock,"%ld:%02ld",passed/60,passed%60);
        line04(22,558,600,tr("Elapsed")+"   "+clock,muted);
        return;
    }
    if(v.confirming){
        line04(22,526,956,tr(v.check.valid()?"Reading the version...":"The BMC restarted. Sign in to it again from Discovery, then return here for the result."),0xffbb76);
        if(!v.check.valid())act(0,690,250,"Close without checking",[]{finishInstall07("Unknown: closed before the version was checked",false);});
        return;
    }
    label(p,22,316,v.good?"The new version is installed.":"The update was not confirmed.",v.good?teal:0xffbb76,20);
    line04(22,360,956,lang10::say(v.result),ink);
    if(!v.good)line04(22,396,956,tr("Check the BMC before trying again. Nothing is sent again automatically."),muted);
    act(0,690,130,"Close",[]{install07.open=false;install07.result.clear();},true);
}
