// 排程保存核准當時的 UUID、端點與帳號，不保存 Session 或密碼。
void powerTables(){
    query("CREATE TABLE IF NOT EXISTS membership(uuid TEXT PRIMARY KEY,folder TEXT,tags TEXT)");
    query("CREATE TABLE IF NOT EXISTS jobs(id INTEGER PRIMARY KEY,action TEXT,due INTEGER,repeat INTEGER,gap INTEGER,enabled INTEGER)");
    query("CREATE TABLE IF NOT EXISTS targets(job INTEGER,position INTEGER,uuid TEXT,endpoint TEXT,account TEXT,PRIMARY KEY(job,position))");
    query("CREATE TABLE IF NOT EXISTS power_log(id INTEGER PRIMARY KEY,stamp INTEGER,job INTEGER,uuid TEXT,endpoint TEXT,account TEXT,action TEXT,result TEXT)");
}
Groups getGroups(){
    Groups groups;
    for(auto& r:query("SELECT uuid,folder,tags FROM membership",{},3))groups[r[0]]={r[1],r[2]};
    return groups;
}
void assignGroup(const string& id,const Assignment& a){
    access09::require('g');
    if(!a.group.empty()&&!access09::pathOK(a.group))throw runtime_error("Invalid group path");
    query("INSERT OR REPLACE INTO membership VALUES(?,?,?)",{id,a.group,a.tags});
}
void moveGroup(const string& from,const string& to){
    if(from.empty())throw runtime_error("Select a group first");
    query("BEGIN IMMEDIATE");
    try{
        for(auto& [uuid,a]:getGroups()){
            if(a.group==from || a.group.find(from+"/")==0){
                a.group=to.empty()?"":to+a.group.substr(from.size());
                assignGroup(uuid,a);
            }
        }
        query("COMMIT");
    }catch(...){query("ROLLBACK");throw;}
}
Plans loadPlans(){
    Plans plans;
    for(auto& r:query("SELECT id,action,due,repeat,gap,enabled FROM jobs",{},6)){
        Schedule j{stoll(r[0]),r[1],{},time_t(stoll(r[2])),stoi(r[3]),stoi(r[4]),r[5]=="1"};
        if(j.repeat<0||j.repeat>2||j.gap<0||j.gap>3600||j.due<=0||!localtime(&j.due))
            throw runtime_error("Invalid saved schedule");
        for(auto& t:query("SELECT uuid,endpoint,account FROM targets WHERE job=? ORDER BY position",{r[0]},3))
            j.targets.push_back({t[0],t[1],t[2]});
        plans[j.id]=j;
    }
    return plans;
}
static void clearJob(long long id){
    query("DELETE FROM targets WHERE job=?",{to_string(id)});
    query("DELETE FROM jobs WHERE id=?",{to_string(id)});
}
void savePlan(const Schedule& j){
    query("BEGIN IMMEDIATE");
    try{
        clearJob(j.id);
        query("INSERT INTO jobs VALUES(?,?,?,?,?,?)",{to_string(j.id),j.action,to_string(j.due),to_string(j.repeat),to_string(j.gap),j.enabled?"1":"0"});
        int pos=0;
        for(auto& t:j.targets)
            query("INSERT INTO targets VALUES(?,?,?,?,?)",{to_string(j.id),to_string(pos++),t.uuid,t.endpoint,t.account});
        query("COMMIT");
    }catch(...){query("ROLLBACK");throw;}
}
void removePlan(long long id){
    query("BEGIN IMMEDIATE");
    try{clearJob(id);query("COMMIT");}catch(...){query("ROLLBACK");throw;}
}
void logPower(long long id,const Target& t,const string& action,const string& outcome){
    query("INSERT INTO power_log(stamp,job,uuid,endpoint,account,action,result) VALUES(?,?,?,?,?,?,?)",
        {to_string(time(nullptr)),to_string(id),t.uuid,t.endpoint,t.account,action,outcome+" / "+access09::user.principal});
}
int powerLogCount(){
    return stoi(query("SELECT count(*) FROM power_log",{},1)[0][0]);
}
LogRows powerLogs(int offset){
    return query("SELECT stamp,job,endpoint,account,action,result,uuid FROM power_log ORDER BY id DESC LIMIT 10 OFFSET ?",{to_string(offset)},7);
}
