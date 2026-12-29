void eventTables(){
    query("CREATE TABLE IF NOT EXISTS events(seq INTEGER PRIMARY KEY,uuid TEXT,k TEXT,origin TEXT,level TEXT,message TEXT,source TEXT,created TEXT,ms INTEGER,notify INTEGER,ack INTEGER DEFAULT 0,UNIQUE(uuid,k))");
    query("CREATE INDEX IF NOT EXISTS event_time ON events(uuid,origin,seq)");
    query("CREATE INDEX IF NOT EXISTS event_notices ON events(seq) WHERE notify=1");
    query("CREATE INDEX IF NOT EXISTS event_retention ON events(ms)");
}
bool saveNotice(const string& uuid,const Notice& n,long long ms){
    if(!query("SELECT seq FROM events WHERE uuid=? AND k=?",{uuid,n.key},1).empty())return false;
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
// 事件發生的時間（秒）。裝置沒有提供或格式無法辨識時改用接收時間。
static const string eventTime="coalesce(CAST(strftime('%s',e.created) AS INTEGER),e.ms/1000) ";
// since 是事件時間的下限（毫秒），0 為不限。
static const string eventMatch="FROM events e LEFT JOIN devices d ON e.uuid=d.uuid LEFT JOIN membership m ON m.uuid=e.uuid "
        "WHERE (?='*' OR (d.uuid IS NOT NULL AND (m.folder=? OR instr(m.folder,?||'/')=1))) AND instr(lower(e.message||' '||e.origin||' '||e.uuid||' '||coalesce(d.endpoint,'')),lower(?))>0 "
        "AND (?='' OR m.folder=? OR instr(m.folder,?||'/')=1) AND (?='All' OR e.level=?) AND (CAST(? AS INTEGER)=0 OR "+eventTime+">=CAST(? AS INTEGER)) ";
LogRows eventRows(string term,string group,string level,long long since,int count,int offset){
    auto sql="SELECT e.seq,e.ms,coalesce(d.endpoint,e.uuid),e.level,e.source,e.message,e.ack,e.notify,e.created,e.origin,e.uuid,"+eventTime+eventMatch+"ORDER BY "+eventTime+"DESC,e.seq DESC LIMIT ? OFFSET ?";
    return query(sql.c_str(),
        {access09::user.scope,access09::user.scope,access09::user.scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000),to_string(count),to_string(offset)},12);
}
int eventCount(string term,string group,string level,long long since){
    auto& scope=access09::user.scope;
    return stoi(query(("SELECT count(*) "+eventMatch).c_str(),{scope,scope,scope,term,group,group,group,level,level,to_string(since/1000),to_string(since/1000)},1)[0][0]);
}
LogRows recentAlerts111(){
    if(!access09::user.can('v'))return {};
    const auto& scope=access09::user.scope;
    return query("SELECT e.uuid,e.ms,e.level,e.message FROM events e "
        "JOIN devices d ON e.uuid=d.uuid LEFT JOIN membership m ON e.uuid=m.uuid "
        "WHERE e.notify=1 AND e.level IN ('Warning','Critical','OK') "
        "AND (?='*' OR m.folder=? OR instr(m.folder,?||'/')=1) "
        "ORDER BY e.seq DESC LIMIT 3",{scope,scope,scope},4);
}
void acknowledge(const string& seq){
    access09::require('m');
    auto& scope=access09::user.scope;
    query("UPDATE events SET ack=1 WHERE seq=? AND (?='*' OR uuid IN (SELECT uuid FROM membership WHERE folder=? OR instr(folder,?||'/')=1))",{seq,scope,scope,scope});
}
void cleanEvents(long long ms){
    query("DELETE FROM events WHERE seq IN (SELECT seq FROM events WHERE ms<? LIMIT 500)",{to_string(ms-90LL*86400000)});
    query("DELETE FROM power_log WHERE id IN (SELECT id FROM power_log WHERE stamp<? LIMIT 500)",{to_string(ms/1000-365LL*86400)});
}
