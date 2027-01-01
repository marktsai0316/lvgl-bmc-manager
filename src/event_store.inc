void eventTables(){
    query("CREATE TABLE IF NOT EXISTS events(seq INTEGER PRIMARY KEY,uuid TEXT,k TEXT,origin TEXT,level TEXT,message TEXT,source TEXT,created TEXT,ms INTEGER,notify INTEGER,ack INTEGER DEFAULT 0,UNIQUE(uuid,k))");
    query("CREATE INDEX IF NOT EXISTS event_time ON events(uuid,origin,seq)");
    query("CREATE INDEX IF NOT EXISTS event_notices ON events(seq) WHERE notify=1");
    query("CREATE INDEX IF NOT EXISTS event_retention ON events(ms)");
    query("CREATE INDEX IF NOT EXISTS event_created ON events(uuid,created)");
}
bool saveNotice(const string& uuid,const Notice& n,long long ms){
    // 舊版只保存訊息的前 128 個位元組。BMC 仍保留該筆日誌時，再次讀取即可補回全文。
    const size_t cut=128;
    const string start=n.message.substr(0,cut);
    auto known=query("SELECT seq,message FROM events WHERE uuid=? AND k=?",{uuid,n.key},2);
    // 部分 BMC 會重新編號舊日誌，改以時間、來源與內容辨識。時鐘未設定時的時間不可靠，不適用。
    if(known.empty()&&n.source=="Log"&&n.created>="2000")
        known=query("SELECT seq,message FROM events WHERE uuid=? AND created=? AND origin=? AND message IN (?,?) ORDER BY message=? DESC LIMIT 1",{uuid,n.created,n.origin,n.message,start,n.message},2);
    if(!known.empty()){
        if(n.message.size()>cut&&known[0][1]==start)query("UPDATE events SET message=? WHERE seq=?",{n.message,known[0][0]});
        return false;
    }
    auto prev=query("SELECT level,ms,created FROM events WHERE uuid=? AND origin=? AND notify=1 ORDER BY seq DESC LIMIT 1",{uuid,n.origin},3);
    bool notify=n.level=="Warning"||n.level=="Critical";
    if(!prev.empty()){
        auto& r=prev.front();
        if(n.level=="OK")notify=r[0]=="Warning"||r[0]=="Critical";
        if((r[0]==n.level&&ms-stoll(r[1])<300000)||(!n.created.empty()&&n.created<r[2]))notify=false;
    }
    // 回補舊日誌時保留歷史，但不重播過期告警。
    if(n.source=="Log"){
        auto recent=query("SELECT abs(CAST(strftime('%s',?) AS INTEGER)-CAST(? AS INTEGER))<=300",
                          {n.created,to_string(ms/1000)},1);
        if(recent.empty()||recent[0][0]!="1")notify=false;
    }
    query("INSERT INTO events(uuid,k,origin,level,message,source,created,ms,notify) VALUES(?,?,?,?,?,?,?,?,?)",
          {uuid,n.key,n.origin,n.level,n.message,n.source,n.created,to_string(ms),notify?"1":"0"});
    return notify;
}
string lastLevel(const string& uuid,const string& origin){
    auto r=query("SELECT level FROM events WHERE uuid=? AND origin=? ORDER BY seq DESC LIMIT 1",{uuid,origin},1);
    return r.empty()?"":r[0][0];
}
string newestLog(const string& uuid){
    return query("SELECT coalesce(max(created),'') FROM events WHERE uuid=? AND source='Log'",{uuid},1)[0][0];
}
// 部分 BMC 沒有 LastResetTime。先有關機或重置紀錄，之後又有開機自檢上傳 SMBIOS 的紀錄，才算重新開機。
// 只比對 BMC 自己的時間，兩邊時鐘不同也不受影響。
bool restartLogged(const string& uuid,const string& after){
    if(after.empty())return false;
    return stoi(query("SELECT count(*) FROM events a JOIN events b ON b.uuid=a.uuid AND b.source='Log' AND b.created>a.created "
        "WHERE a.uuid=? AND a.source='Log' AND a.created>? AND a.origin LIKE '%.SystemPowerAction' AND a.message NOT LIKE '%power on%' "
        "AND b.origin LIKE '%.FileUploaded' AND b.message LIKE '%smbios%'",{uuid,after},1)[0][0])>0;
}
// 事件發生的時間（秒）。裝置沒有提供或格式無法辨識時改用接收時間。
static const string eventTime="coalesce(CAST(strftime('%s',e.created) AS INTEGER),e.ms/1000) ";
// ack 為 2 表示已從清單清除。紀錄保留到期滿，BMC 的舊日誌才不會在下次登入時重新匯入。
// since 是事件時間的下限（毫秒），0 為不限。
static const string eventMatch="FROM events e LEFT JOIN devices d ON e.uuid=d.uuid LEFT JOIN membership m ON m.uuid=e.uuid LEFT JOIN names n ON n.uuid=e.uuid "
        "WHERE e.ack<2 AND (?='*' OR (d.uuid IS NOT NULL AND (m.folder=? OR instr(m.folder,?||'/')=1))) AND instr(lower(e.message||' '||e.origin||' '||e.uuid||' '||coalesce(d.endpoint,'')||' '||coalesce(n.name,d.name,'')),lower(?))>0 "
        "AND (?='' OR m.folder=? OR instr(m.folder,?||'/')=1) AND (?='All' OR e.level=?) AND (CAST(? AS INTEGER)=0 OR "+eventTime+">=CAST(? AS INTEGER)) AND (?='' OR e.uuid=?) ";
LogRows eventRows(string term,string group,string level,long long since,int count,int offset,string uuid){
    auto sql="SELECT e.seq,e.ms,coalesce(d.endpoint,e.uuid),e.level,e.source,e.message,e.ack,e.notify,e.created,e.origin,e.uuid,"+eventTime+eventMatch+"ORDER BY "+eventTime+"DESC,e.seq DESC LIMIT ? OFFSET ?";
    return query(sql.c_str(),
        {access09::user.scope,access09::user.scope,access09::user.scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000),uuid,uuid,to_string(count),to_string(offset)},12);
}
int eventCount(string term,string group,string level,long long since,string uuid){
    auto& scope=access09::user.scope;
    return stoi(query(("SELECT count(*) "+eventMatch).c_str(),{scope,scope,scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000),uuid,uuid},1)[0][0]);
}
LogRows recentAlerts111(){
    if(!access09::user.can('v'))return {};
    const auto& scope=access09::user.scope;
    return query("SELECT e.uuid,e.ms,e.level,e.message FROM events e "
        "JOIN devices d ON e.uuid=d.uuid LEFT JOIN membership m ON e.uuid=m.uuid "
        "WHERE e.notify=1 AND e.ack<2 AND e.level IN ('Warning','Critical','OK') "
        "AND (?='*' OR m.folder=? OR instr(m.folder,?||'/')=1) "
        "ORDER BY e.seq DESC LIMIT 3",{scope,scope,scope},4);
}
void acknowledge(const string& seq){
    access09::require('m');
    auto& scope=access09::user.scope;
    query("UPDATE events SET ack=1 WHERE seq=? AND ack<2 AND (?='*' OR uuid IN (SELECT uuid FROM membership WHERE folder=? OR instr(folder,?||'/')=1))",{seq,scope,scope,scope});
}
long long newestEvent(){
    return stoll(query("SELECT coalesce(max(seq),0) FROM events",{},1)[0][0]);
}
// 清除符合條件的事件，last 之後才收到的不受影響。回傳清除的筆數。
int clearEvents(string term,string group,string level,long long since,long long last,string uuid){
    access09::require('a');
    auto& scope=access09::user.scope;
    query(("UPDATE events SET ack=2 WHERE seq<=CAST(? AS INTEGER) AND seq IN (SELECT e.seq "+eventMatch+")").c_str(),
        {to_string(last),scope,scope,scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000),uuid,uuid});
    return stoi(query("SELECT changes()",{},1)[0][0]);
}
int readEvents(string term,string group,string level,long long since,long long last,string uuid){
    access09::require('m');
    auto& scope=access09::user.scope;
    query(("UPDATE events SET ack=1 WHERE ack=0 AND level IN ('Warning','Critical') AND seq<=CAST(? AS INTEGER) AND seq IN (SELECT e.seq "+eventMatch+")").c_str(),
        {to_string(last),scope,scope,scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000),uuid,uuid});
    return stoi(query("SELECT changes()",{},1)[0][0]);
}
void cleanEvents(long long ms){
    query("DELETE FROM events WHERE seq IN (SELECT seq FROM events WHERE ms<? LIMIT 500)",{to_string(ms-90LL*86400000)});
    query("DELETE FROM power_log WHERE id IN (SELECT id FROM power_log WHERE stamp<? LIMIT 500)",{to_string(ms/1000-365LL*86400)});
}
