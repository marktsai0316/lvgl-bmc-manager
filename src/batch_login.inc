// 已納管裝置頁的「登入選取的裝置」。只用各裝置已儲存的密碼，按下後每台嘗試一次，失敗不重試，避免帳號被鎖定。
struct Signing17 {
    deque<Target> waiting;
    vector<pair<Target,future<Device>>> jobs;
    int total=0,done=0,good=0,failed=0,missing=0;
    string last; // 最後一台失敗的裝置與原因
};
Signing17 signing17;
const size_t signLimit17=4; // 同時登入的台數
// 可以用已儲存的密碼登入的裝置。韌體更新仍使用原本的登入，結束後才能重新登入。
bool canSignIn17(const string& id){
    auto it=devices.find(id);
    return it!=devices.end()&&permitted09('m',id)&&permitted09('s',id)&&!installing07(id)&&
        checkTarget({id,it->second.node.endpoint,it->second.user})=="Skipped: sign in required";
}
bool queued17(const string& id){
    return any_of(signing17.waiting.begin(),signing17.waiting.end(),[&](auto& t){return t.uuid==id;})||
        any_of(signing17.jobs.begin(),signing17.jobs.end(),[&](auto& j){return j.first.uuid==id;});
}
void note17(){
    auto& s=signing17;
    dash11::signing=!s.waiting.empty()||!s.jobs.empty();
    if(dash11::signing)dash11::signNote=tr("Signing in")+"   "+to_string(s.done)+" / "+to_string(s.total);
    else{
        auto text=tr("Signed in")+": "+to_string(s.good);
        if(s.failed)text+="   /   "+tr("Failed")+": "+to_string(s.failed);
        if(s.missing)text+="   /   "+tr("No saved password")+": "+to_string(s.missing);
        if(!s.last.empty())text+="   /   "+s.last;
        dash11::signNote=text;
    }
    dash11::update112=true;
}
int needSignIn11(const vector<string>& ids){return int(count_if(ids.begin(),ids.end(),canSignIn17));}
void signIn11(const vector<string>& ids){
    auto& s=signing17;
    if(!s.waiting.empty()||!s.jobs.empty()||!access09::unchanged())return;
    s={};
    for(auto& id:ids){
        if(!canSignIn17(id)||(pending.valid()&&selected.uuid==id))continue;
        auto& d=devices.at(id);
        if(savedState(d.profile,d.user)!=SavedState::Saved){s.missing++;continue;}
        s.waiting.push_back({id,d.node.endpoint,d.user});
    }
    s.total=int(s.waiting.size());
    if(s.total||s.missing)note17();
}
void finish17(const Target& t,const string& problem){
    auto& s=signing17;
    s.done++;
    if(problem.empty())s.good++;
    else{s.failed++;s.last=deviceName04(t.uuid)+": "+lang10::say(problem);}
    logPower(0,t,"Sign in",problem.empty()?"Signed in":"Failed: "+problem);
}
void poll17(){
    auto& s=signing17;
    if(s.waiting.empty()&&s.jobs.empty())return;
    bool changed=false;
    for(size_t i=0;i<s.jobs.size();){
        auto& job=s.jobs[i];
        if(job.second.wait_for(chrono::seconds(0))!=future_status::ready){i++;continue;}
        auto t=job.first;string problem;
        try{
            auto d=job.second.get();
            auto it=devices.find(t.uuid);
            // 等待期間可能已解除納管、改用新的位址或失去權限，此時不採用這次登入。
            if(it==devices.end()||it->second.node.endpoint!=t.endpoint||it->second.user!=t.account||!canSignIn17(t.uuid))throw runtime_error("Login access revoked");
            adoptLogin(d);
        }catch(const exception& e){problem=e.what();}
        s.jobs.erase(s.jobs.begin()+i);changed=true;
        finish17(t,problem);
        if(problem.empty()&&detail&&selected.uuid==t.uuid&&!pending.valid()){formOpen=false;showSummary();}
    }
    while(!s.waiting.empty()&&s.jobs.size()<signLimit17){
        auto t=s.waiting.front();s.waiting.pop_front();changed=true;
        auto it=devices.find(t.uuid);
        if(it==devices.end()||it->second.node.endpoint!=t.endpoint||it->second.user!=t.account||!canSignIn17(t.uuid)){finish17(t,"Skipped: target changed");continue;}
        auto& d=it->second;
        const bool known=any_of(report.nodes.begin(),report.nodes.end(),[&](auto& n){return n.uuid==t.uuid&&n.endpoint==t.endpoint;});
        if(!known&&!canCheck(d.node)){finish17(t,"This endpoint is outside the current discovery results. Rediscover before signing in.");continue;}
        s.jobs.push_back({t,async(launch::async,authenticate,d.node,scope.lab,d.profile,d.user,string{},false)});
    }
    if(changed)note17();
}
