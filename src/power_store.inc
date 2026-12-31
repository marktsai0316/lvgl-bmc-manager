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
// 結果開頭是固定文字，依此分類。改名的結果是新舊名稱，另以動作判斷。
static const string auditMatch="FROM power_log l LEFT JOIN membership m ON m.uuid=l.uuid WHERE (?='' OR l.uuid=?) "
    "AND (?='' OR m.folder=? OR instr(m.folder,?||'/')=1) AND l.stamp>=CAST(? AS INTEGER) AND (?='' OR ?=CASE "
    "WHEN l.action IN ('Rename device','Clear events','Clear audit') OR l.result LIKE 'Verified%' OR l.result LIKE 'Installed%' OR l.result LIKE 'Confirmed:%' "
    "OR l.result LIKE 'Removed:%' OR l.result LIKE 'Sent to browser%' OR l.result LIKE 'editable %' OR l.result LIKE 'read only%' THEN 'Succeeded' "
    "WHEN l.result LIKE 'Accepted%' OR l.result LIKE 'Unknown%' OR l.result LIKE 'Unverified%' THEN 'Not confirmed' "
    "WHEN l.result LIKE 'Failed%' OR l.result LIKE 'Rejected%' OR l.result LIKE 'Stopped%' OR l.result LIKE 'Cannot %' THEN 'Failed or stopped' "
    "WHEN l.result LIKE 'Skipped%' OR l.result LIKE 'Missed%' OR l.result LIKE 'Cancelled%' THEN 'Skipped' ELSE 'Other' END) ";
int powerLogCount(const AuditFilter& f){
    return stoi(query(("SELECT count(*) "+auditMatch).c_str(),{f.device,f.device,f.group,f.group,f.group,to_string(f.since),f.outcome,f.outcome},1)[0][0]);
}
LogRows powerLogs(int offset,const AuditFilter& f,int count){
    return query(("SELECT l.stamp,l.job,l.endpoint,l.account,l.action,l.result,l.uuid,l.id "+auditMatch+"ORDER BY l.id DESC LIMIT ? OFFSET ?").c_str(),
        {f.device,f.device,f.group,f.group,f.group,to_string(f.since),f.outcome,f.outcome,to_string(count),to_string(offset)},8);
}
// 清除紀錄本身一律保留，才看得出何時清除過。
int clearPowerLogs(const vector<string>& ids,const string& note){
    access09::require('a');
    int removed=0;
    query("BEGIN IMMEDIATE");
    try{
        for(auto& id:ids){
            query("DELETE FROM power_log WHERE id=CAST(? AS INTEGER) AND action<>?",{id,clearedAudit});
            removed+=stoi(query("SELECT changes()",{},1)[0][0]);
        }
        logPower(0,{"","-","-"},clearedAudit,to_string(removed)+" records / "+note);
        query("COMMIT");
    }catch(...){query("ROLLBACK");throw;}
    return removed;
}
