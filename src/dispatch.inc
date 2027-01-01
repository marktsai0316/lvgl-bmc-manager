// 主執行緒先寫入派送紀錄，再逐台送出，網路請求交由背景工作。
Plans plans;
Groups groups;
bool summaryDirty111=false;
map<string,string> lastPower;
map<string,string> knownPower; // 登入期間最後確認的主機電源，讀不到時保留先前的狀態
void refreshOptions04(const string&);
// 登入期間主機電源改變時記入稽核，不論是由本程式或其他方式開關機。登入後的第一次讀取只作為基準。
void notePower(const string& uuid,const string& state){
    lastPower[uuid]=state;
    if(state!="On"&&state!="Off")return;
    auto before=knownPower[uuid];
    knownPower[uuid]=state;
    auto it=devices.find(uuid);
    if(before.empty()||before==state||it==devices.end())return;
    refreshOptions04(uuid); // 部分 BMC 的可用動作會隨電源狀態改變
    try{logPower(0,{uuid,it->second.node.endpoint,it->second.user},"Host power",before+" > "+state);}
    catch(const exception& e){powerMessage=e.what();}
}
map<string,string> lastOutcome;
long long queueMs(){
    return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count();
}
struct Run {
    Schedule spec;
    size_t index=0;
    long long ready=0;
    bool cancel=false;
};
deque<Run> runs;
future<PowerResult> powerWork;
bool powerDirty=false;
string powerMessage;
long long lastJob=0;
long long jobId(){return lastJob=max(lastJob+1,nowMs());}
string dateText(time_t t){
    if(!t)return "Now";
    tm v=*localtime(&t);char b[32];strftime(b,sizeof b,"%Y-%m-%d %H:%M:%S",&v);return b;
}
time_t parseLocal(string s){
    tm t{};t.tm_isdst=-1;
    istringstream in(s);in>>get_time(&t,"%Y-%m-%d %H:%M:%S");
    if(in.fail())throw runtime_error("Use YYYY-MM-DD HH:MM:SS");
    auto value=mktime(&t);
    if(value<=0||dateText(value)!=s)throw runtime_error("Invalid local date or time");
    return value;
}
time_t advanceDue(time_t previous,int repeat,time_t now){
    if(!repeat)return 0;
    tm next=*localtime(&previous);
    do{
        next.tm_mday+=repeat==1?1:7;next.tm_isdst=-1;
        previous=mktime(&next);
        if(previous<=0)throw runtime_error("Invalid schedule");
    }while(previous<=now);
    return previous;
}
void stamp(const Schedule& s,const string& status){
    for(auto& t:s.targets)logPower(s.id,t,s.action,status);
}
void enqueue(const Schedule& s){
    stamp(s,"Queued");
    runs.push_back({s});
    powerDirty=true;
}
void scheduleTick(time_t now){
    for(auto& entry:plans){
        auto& j=entry.second;
        if(!j.enabled || j.due>now)continue;
        Schedule current=j;
        j.due=advanceDue(j.due,j.repeat,now);
        j.enabled=j.due!=0;
        if(!j.enabled)j.due=current.due;
        savePlan(j);
        if(now-current.due>30) stamp(current,"Missed: not replayed");
        else if(any_of(runs.begin(),runs.end(),[&](auto& x){return x.spec.id==j.id;}))stamp(current,"Skipped: overlap");
        else enqueue(current);
        powerDirty=true;
    }
}
bool installing07(const string&);
string checkTarget(const Target& t){
    auto found=devices.find(t.uuid);
    if(found==devices.end()) return "Skipped: not managed";
    auto& d=found->second;
    if(d.node.endpoint!=t.endpoint||d.user!=t.account)return "Skipped: target changed";
    if(installing07(t.uuid))return "Skipped: firmware update in progress";
    if(!d.power)return "Skipped: sign in required";
    // 掃描時偶爾沒有回應的裝置不擋，送出前會再核對憑證與身分。掃描發現身分、位址或憑證不同時才略過。
    bool listed=false,changed=false;
    for(auto& n:report.nodes){
        bool same=n.uuid==t.uuid,here=n.endpoint==t.endpoint;
        listed|=same&&here;changed|=same!=here;
    }
    for(auto& c:report.issues)changed|=c.endpoint==t.endpoint;
    if(!listed&&changed)return "Skipped: not discovered";
    return "";
}
// 關機可能需要一兩分鐘。指令被接受後繼續讀取電源狀態，不佔用佇列。
// 重新啟動以 LastResetTime 改變，或看到關機後又開機為準。也可由 BMC 日誌確認。都沒有時維持尚未確認。
struct Follow {
    long long job;
    Target target;
    string action,before,mark;
    long long next,until;
    bool restart=false,wasOff=false;
    string logged; // 送出前最新的日誌時間，空白表示不採用日誌
    bool stale=false; // 同一台有新的指令，不再回報
    future<PowerResult> work;
};
deque<Follow> follows;
long long followStep=3000,followLimit=180000,restartLimit=300000; // 重新啟動要等主機完成開機自檢
map<string,string> logBefore;
void showFollow(const Follow& f,const string& result){
    // 訊息列已改為其他內容時不覆蓋。
    auto head=f.target.endpoint+"   /   "+f.action+"   /   ";
    if(powerMessage.rfind(head,0)==0){powerMessage=head+result;powerDirty=true;}
}
void followPower(){
    for(auto it=follows.begin();it!=follows.end();){
        auto& f=*it;
        bool done=false;
        if(f.work.valid()){
            if(f.work.wait_for(chrono::seconds(0))!=future_status::ready){++it;continue;}
            PowerResult seen;
            try{seen=f.work.get();}catch(const exception&){} // 讀取失敗時等下一次
            auto& state=seen.state;
            if(state=="Off")f.wasOff=true;
            bool reset=state=="On"&&(f.wasOff||(!f.mark.empty()&&!seen.mark.empty()&&seen.mark!=f.mark)||(f.restart&&restartLogged(f.target.uuid,f.logged)));
            if(!f.stale&&(f.restart?reset:state==(f.action=="On"?"On":"Off"))){
                auto result=f.restart?"Verified: reset":"Verified: "+f.before+" > "+state;
                lastOutcome[f.target.uuid]=result;notePower(f.target.uuid,state);
                logPower(f.job,f.target,f.action,result);
                showFollow(f,result);
                summaryDirty111=powerDirty=done=true;
            }
            f.next=queueMs()+followStep;
        }
        if(!done&&(f.stale||queueMs()>=f.until||!checkTarget(f.target).empty())){
            if(!f.stale)showFollow(f,"Accepted: not verified");
            done=true;
        }
        if(done){it=follows.erase(it);continue;}
        if(queueMs()>=f.next&&devices.at(f.target.uuid).powerState)f.work=async(launch::async,devices.at(f.target.uuid).powerState);
        ++it;
    }
}
// 開關機時 BMC 可能有一段時間沒有回應。送出指令後的兩分鐘內，逾時只略過並記錄，不結束登入。
map<string,long long> graceUntil;
long long graceTime=120000;
bool changing04(const string& uuid){
    auto it=graceUntil.find(uuid);
    return it!=graceUntil.end()&&queueMs()<it->second;
}
void pumpPower(){
    if(runs.empty())return;
    auto& r=runs.front();
    auto& s=r.spec;
    if(r.index>=s.targets.size()){runs.pop_front();powerDirty=true;return;}
    auto& t=s.targets[r.index];
    PowerResult result;
    if(powerWork.valid()){
        if(powerWork.wait_for(chrono::seconds(0))!=future_status::ready)return;
        try{result=powerWork.get();}catch(...){result.result="Unknown: worker error";}
    }else{
        if(!r.cancel && queueMs()<r.ready)return;
        result.result=r.cancel?"Cancelled":!permitted09('p',t.uuid)?"Skipped: access denied":checkTarget(t);
        if(result.result.empty()){
            logPower(s.id,t,s.action,"Dispatching");
            // 前一個指令還沒確認時，後到的日誌可能屬於前一次，這次不採用日誌。
            auto& before=logBefore[t.uuid]=newestLog(t.uuid);
            for(auto& f:follows)if(f.target.uuid==t.uuid){f.stale=true;if(f.restart)before.clear();}
            if(s.action!="Nmi"&&s.action!="BMC Reset")graceUntil[t.uuid]=queueMs()+graceTime;
            powerMessage=t.endpoint+"   /   "+s.action+"   /   Running";powerDirty=true;
            powerWork=async(launch::async,devices.at(t.uuid).power,s.action);
            return;
        }
    }
    ++r.index;
    r.ready=queueMs()+1000LL*s.gap;
    lastOutcome[t.uuid]=result.result;
    if(s.action!="BMC Reset"&&!result.state.empty()){
        notePower(t.uuid,result.state);summaryDirty111=true;
    }
    powerMessage=t.endpoint+"   /   "+s.action+"   /   "+result.result;
    logPower(s.id,t,s.action,result.result);
    // 指令沒有生效時不給寬限。
    for(const char* start:{"Skipped","Rejected"})if(result.result.rfind(start,0)==0)graceUntil.erase(t.uuid);
    if(result.result=="Accepted: not verified"&&s.action!="Nmi"&&s.action!="BMC Reset"&&
       devices.count(t.uuid)&&devices.at(t.uuid).powerState){
        bool restart=s.action!="On"&&s.action!="ForceOff"&&s.action!="GracefulShutdown";
        follows.push_back({s.id,t,s.action,s.action=="On"?"Off":"On",result.mark,queueMs()+followStep,queueMs()+(restart?restartLimit:followLimit),restart,result.state=="Off",logBefore[t.uuid]});
        showFollow(follows.back(),"Accepted: waiting for the power state");
    }
    powerDirty=true;
}
void stopQueue(){
    for(auto& r:runs)r.cancel=true;
    if(powerWork.valid())powerWork.wait();
    while(!runs.empty())pumpPower();
}
bool scopeChanged09(){
    auto fresh=getGroups();
    for(auto& item:devices){
        auto it=fresh.find(item.first);
        if(it==fresh.end()||!access09::user.covers(it->second.group))return true;
    }
    return false;
}
void initPower(){
    groups=getGroups();
    if(!access09::user.can('p')||!access09::user.global())return;
    plans=loadPlans();
    // 啟動後必須重新確認，不從硬碟直接執行先前核准的電源操作。
    for(auto& entry:plans){
        auto& j=entry.second;
        lastJob=max(lastJob,j.id);
        if(j.enabled){
            j.enabled=false;savePlan(j);stamp(j,"Paused: restart");
        }
    }
}
