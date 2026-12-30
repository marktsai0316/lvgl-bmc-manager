// 主執行緒先寫入派送紀錄，再逐台送出，網路請求交由背景工作。
Plans plans;
Groups groups;
bool summaryDirty111=false;
map<string,string> lastPower;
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
    if(none_of(report.nodes.begin(),report.nodes.end(),[&](auto& n){return n.uuid==t.uuid && n.endpoint==t.endpoint;}))
        return "Skipped: not discovered";
    return "";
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
            powerWork=async(launch::async,devices.at(t.uuid).power,s.action);
            return;
        }
    }
    ++r.index;
    r.ready=queueMs()+1000LL*s.gap;
    lastOutcome[t.uuid]=result.result;
    if(s.action!="BMC Reset"&&!result.state.empty()){
        lastPower[t.uuid]=result.state;summaryDirty111=true;
    }
    powerMessage=t.endpoint+"   /   "+s.action+"   /   "+result.result;
    logPower(s.id,t,s.action,result.result);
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
