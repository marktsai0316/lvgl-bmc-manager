#include "preferences.h"
#include "manage.h"
#include "access.h"
#include <stdexcept>
#include <memory>
#include <filesystem>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincred.h>
// Windows 內建 WinSQLite3 的 C API
extern "C" {
struct sqlite3;
struct sqlite3_stmt;
int sqlite3_open(const char*,sqlite3**);
int sqlite3_close(sqlite3*);
int sqlite3_prepare_v2(sqlite3*,const char*,int,sqlite3_stmt**,const char**);
int sqlite3_step(sqlite3_stmt*);
int sqlite3_finalize(sqlite3_stmt*);
int sqlite3_bind_text(sqlite3_stmt*,int,const char*,int,void(*)(void*));
const unsigned char* sqlite3_column_text(sqlite3_stmt*,int);
int sqlite3_busy_timeout(sqlite3*,int);
}
#else
#include <sqlite3.h>
#include <libsecret/secret.h>
#endif
using namespace std;
namespace {
sqlite3* db=nullptr;
string prefix;
using Row=vector<string>;
vector<Row> query(const char* sql,Row args={},int cols=0){
    sqlite3_stmt* p=nullptr;
    if(sqlite3_prepare_v2(db,sql,-1,&p,nullptr)) throw runtime_error("Database unavailable");
    unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)> stmt(p,sqlite3_finalize);
    int n=0;
    for(auto& a:args)
        if(sqlite3_bind_text(p,++n,a.c_str(),-1,nullptr)) throw runtime_error("Database binding failed");
    vector<Row> rows;
    int rc;
    while((rc=sqlite3_step(p))==100){
        Row r;
        for(int i=0;i<cols;i++){
            auto v=sqlite3_column_text(p,i);
            r.emplace_back(v?reinterpret_cast<const char*>(v):"");
        }
        rows.push_back(move(r));
    }
    if(rc!=101) throw runtime_error("Database operation failed");
    return rows;
}
#ifndef _WIN32
const SecretSchema schema={"org.lvgl.BmcManager",SECRET_SCHEMA_NONE,{{"ref",SECRET_SCHEMA_ATTRIBUTE_STRING},{nullptr,SECRET_SCHEMA_ATTRIBUTE_STRING}}};
#endif
}
void openInventory(const string& path,bool lab){
    prefix=lab?"LvglBmcManager/Lab/":"LvglBmcManager/Devices/";
    if(sqlite3_open(path.c_str(),&db)) throw runtime_error("Cannot open local database");
    sqlite3_busy_timeout(db,1500);
    query("CREATE TABLE IF NOT EXISTS devices(uuid TEXT PRIMARY KEY,name TEXT,endpoint TEXT,profile TEXT,user TEXT,model TEXT,firmware TEXT,health TEXT)");
    // 另立資料表，保持 devices 結構不變，舊備份才能還原。
    query("CREATE TABLE IF NOT EXISTS managers(uuid TEXT PRIMARY KEY,type TEXT,name TEXT,manager_uuid TEXT)");
    query("CREATE TABLE IF NOT EXISTS names(uuid TEXT PRIMARY KEY,name TEXT)");
    query("CREATE TABLE IF NOT EXISTS hosts(uuid TEXT PRIMARY KEY,manufacturer TEXT,model TEXT,system_uuid TEXT)");
    query("CREATE TABLE IF NOT EXISTS macs(uuid TEXT PRIMARY KEY,mac TEXT)");
    // 之後新增的欄位以名稱區分，不必再改資料表結構。有紀錄即表示已讀取。
    query("CREATE TABLE IF NOT EXISTS details(uuid TEXT NOT NULL,name TEXT NOT NULL,value TEXT,PRIMARY KEY(uuid,name))");
    query("CREATE TABLE IF NOT EXISTS rack_slots(uuid TEXT PRIMARY KEY NOT NULL,rack INTEGER NOT NULL CHECK(rack BETWEEN 1 AND 99),"
          "base INTEGER NOT NULL CHECK(base BETWEEN 1 AND 42),height INTEGER NOT NULL CHECK(height BETWEEN 1 AND 43-base))");
    sensorTables();powerTables();eventTables();
    query("CREATE TABLE IF NOT EXISTS config_backup(job INTEGER,uuid TEXT,endpoint TEXT,account TEXT,area INTEGER,path TEXT,name TEXT,current TEXT,pending TEXT,info TEXT)");
}
bool canEditRack(){return access09::user.can('g')&&access09::user.can('v');}
RackLayout rackLayout(){
    RackLayout result;
    if(!access09::user.can('v'))return result;
    auto scope=access09::user.scope;
    for(auto& r:query("SELECT s.uuid,s.rack,s.base,s.height FROM rack_slots s JOIN devices d ON d.uuid=s.uuid "
                     "LEFT JOIN membership m ON m.uuid=s.uuid WHERE ?='*' OR m.folder=? OR instr(m.folder,?||'/')=1",
                     {scope,scope,scope},4))
        result.emplace(r[0],RackSlot{stoi(r[1]),stoi(r[2]),stoi(r[3])});
    return result;
}
void placeRack(const string& id,RackSlot s){
    access09::require('g');
    // One statement keeps the previous position intact on a collision, including concurrent writes.
    query("INSERT OR REPLACE INTO rack_slots(uuid,rack,base,height) VALUES("
          "(SELECT uuid FROM devices WHERE uuid=?1 AND NOT EXISTS(SELECT 1 FROM rack_slots "
          "WHERE uuid<>?1 AND rack=CAST(?2 AS INTEGER) AND base<(?3+?4) AND CAST(?3 AS INTEGER)<base+height)),?2,?3,?4)",
          {id,to_string(s.rack),to_string(s.base),to_string(s.height)});
}
void unplaceRack(const string& id){
    access09::require('g');
    query("DELETE FROM rack_slots WHERE uuid=?",{id});
}
Inventory loadDevices(){
    Inventory result;
    for(auto& r:query("SELECT d.uuid,d.name,d.endpoint,d.profile,d.user,d.model,d.firmware,d.health,m.type,m.name,m.manager_uuid,n.name,h.uuid,h.manufacturer,h.model,h.system_uuid,a.uuid,a.mac,b.uuid,b.value "
                      "FROM devices d LEFT JOIN managers m ON m.uuid=d.uuid LEFT JOIN names n ON n.uuid=d.uuid "
                      "LEFT JOIN hosts h ON h.uuid=d.uuid LEFT JOIN macs a ON a.uuid=d.uuid "
                      "LEFT JOIN details b ON b.uuid=d.uuid AND b.name='bios'",{},20)){
        Device d{{r[0],r[1],r[2],false},r[3],r[4],r[5],r[6],r[7]};
        d.manager={r[8],r[9],r[10],r[17]};d.macRead=!r[16].empty();d.alias=r[11];
        d.hostRead=!r[12].empty();d.host={r[13],r[14],r[15],r[19]};d.biosRead=!r[18].empty();
        result[r[0]]=move(d);
    }
    return result;
}
void closeInventory(){sqlite3_close(db);db=nullptr;}
void forgetName(const string& uuid){query("DELETE FROM names WHERE uuid=?",{uuid});}
void forgetDevice(const string& uuid){
    query("DELETE FROM rack_slots WHERE uuid=?",{uuid});
    query("DELETE FROM managers WHERE uuid=?",{uuid});
    query("DELETE FROM hosts WHERE uuid=?",{uuid});
    query("DELETE FROM macs WHERE uuid=?",{uuid});
    query("DELETE FROM details WHERE uuid=?",{uuid});
    forgetName(uuid);
    query("DELETE FROM online_slots WHERE uuid=?",{uuid});
    query("DELETE FROM membership WHERE uuid=?",{uuid});
    query("DELETE FROM devices WHERE uuid=?",{uuid});
}
void renameDevice(const string& uuid,const string& name){
    access09::require('m');
    if(name.empty())query("DELETE FROM names WHERE uuid=?",{uuid});
    else if(!uuid.empty())query("INSERT OR REPLACE INTO names VALUES(?,?)",{uuid,name});
}
map<string,string> loadNames(){
    map<string,string> result;
    for(auto& r:query("SELECT uuid,name FROM names",{},2))result[r[0]]=r[1];
    return result;
}
void storeDevice(const Device& d){
    query("BEGIN IMMEDIATE");
    try{
        query("INSERT OR REPLACE INTO devices VALUES(?,?,?,?,?,?,?,?)",
            {d.node.uuid,d.node.name,d.node.endpoint,d.profile,d.user,d.model,d.firmware,d.health});
        query("INSERT OR REPLACE INTO managers VALUES(?,?,?,?)",{d.node.uuid,d.manager.type,d.manager.name,d.manager.uuid});
        if(d.hostRead)query("INSERT OR REPLACE INTO hosts VALUES(?,?,?,?)",{d.node.uuid,d.host.manufacturer,d.host.model,d.host.uuid});
        if(d.macRead)query("INSERT OR REPLACE INTO macs VALUES(?,?)",{d.node.uuid,d.manager.mac});
        if(d.biosRead)query("INSERT OR REPLACE INTO details VALUES(?,'bios',?)",{d.node.uuid,d.host.bios});
        query("COMMIT");
    }catch(...){query("ROLLBACK");throw;}
}
// SQLite 只保留設定檔名稱與帳號，密碼僅交給作業系統。
SavedState savedState(const string& profile,const string& user){
    if(profile.empty() || user.empty()) return SavedState::Missing;
    auto key=prefix+profile+"/"+user;
#ifdef _WIN32
    PCREDENTIALA c=nullptr;
    if(!CredReadA(key.c_str(),CRED_TYPE_GENERIC,0,&c))
        return GetLastError()==ERROR_NOT_FOUND?SavedState::Missing:SavedState::Unavailable;
    CredFree(c);
#else
    GError* error=nullptr;
    auto s=secret_password_lookup_sync(&schema,nullptr,&error,"ref",key.c_str(),nullptr);
    if(error){g_error_free(error);return SavedState::Unavailable;}
    if(!s)return SavedState::Missing;
    secret_password_free(s);
#endif
    return SavedState::Saved;
}
void forgetPassword(const string& profile,const string& user){
    auto key=prefix+profile+"/"+user;
#ifdef _WIN32
    if(CredDeleteA(key.c_str(),CRED_TYPE_GENERIC,0) || GetLastError()==ERROR_NOT_FOUND)return;
#else
    GError* error=nullptr;
    secret_password_clear_sync(&schema,nullptr,&error,"ref",key.c_str(),nullptr);
    if(!error)return;
    g_error_free(error);
#endif
    throw runtime_error("Cannot delete saved password.");
}
string vault(string profile,string user,const string& password){
    string key=prefix+profile+"/"+user;
#ifdef _WIN32
    if(password.empty()){
        PCREDENTIALA c=nullptr;
        if(!CredReadA(key.c_str(),CRED_TYPE_GENERIC,0,&c)) throw runtime_error(GetLastError()==ERROR_NOT_FOUND?"No saved password. Enter a password.":"Credential Manager unavailable.");
        string value(reinterpret_cast<char*>(c->CredentialBlob),c->CredentialBlobSize);
        CredFree(c);
        return value;
    }
    CREDENTIALA c{};
    c.Type=CRED_TYPE_GENERIC; c.TargetName=key.data(); c.UserName=user.data();
    c.Persist=CRED_PERSIST_LOCAL_MACHINE;
    c.CredentialBlobSize=DWORD(password.size());
    c.CredentialBlob=(LPBYTE)password.data();
    if(!CredWriteA(&c,0)) throw runtime_error("Credential Manager unavailable. Use one-time sign-in.");
#else
    if(password.empty()){
        auto s=secret_password_lookup_sync(&schema,nullptr,nullptr,"ref",key.c_str(),nullptr);
        if(!s) throw runtime_error("Profile unavailable. Enter a password.");
        string value=s; secret_password_free(s);return value;
    }
    if(!secret_password_store_sync(&schema,SECRET_COLLECTION_DEFAULT,key.c_str(),password.c_str(),
        nullptr,nullptr,"ref",key.c_str(),nullptr)) throw runtime_error("Keyring unavailable. Use one-time sign-in.");
#endif
    return {};
}

void observe112(const string& id,long long ms,bool online){
    query("INSERT INTO online_slots(uuid,slot,ms,online) VALUES(?,?,?,?) "
          "ON CONFLICT(uuid,slot) DO UPDATE SET ms=excluded.ms,online=excluded.online "
          "WHERE excluded.ms>=online_slots.ms",
          {id,to_string(ms/slot112),to_string(ms),online?"1":"0"});
}
Trend112 trend112(long long now){
    Trend112 result;result.fill(-1);
    if(!access09::user.can('v'))return result;
    auto& scope=access09::user.scope;
    auto first=now/slot112-96;
    auto rows=query("SELECT s.slot,sum(s.online) FROM online_slots s "
        "JOIN devices d ON d.uuid=s.uuid LEFT JOIN membership m ON m.uuid=s.uuid "
        "WHERE s.ms>? AND s.ms<=? AND (?='*' OR m.folder=? OR instr(m.folder,?||'/')=1) "
        "GROUP BY s.slot",{to_string(now-96*slot112),to_string(now),scope,scope,scope},2);
    for(auto& r:rows){
        auto pos=stoll(r[0])-first;
        if(pos>=0&&pos<97)result[pos]=stoi(r[1]);
    }
    return result;
}
void sensorTables(){
    query("CREATE TABLE IF NOT EXISTS online_slots(uuid TEXT,slot INTEGER,ms INTEGER,online INTEGER,PRIMARY KEY(uuid,slot))");
    query("CREATE INDEX IF NOT EXISTS online_time ON online_slots(ms)");
    query("CREATE TABLE IF NOT EXISTS samples(uuid TEXT,id TEXT,ms INTEGER,value REAL,state TEXT,name TEXT,unit TEXT,w REAL,c REAL,low INTEGER,PRIMARY KEY(uuid,id,ms))");
    query("CREATE INDEX IF NOT EXISTS sample_time ON samples(ms)");
    query("CREATE INDEX IF NOT EXISTS sample_latest ON samples(uuid,ms)");
    query("CREATE TABLE IF NOT EXISTS limits(uuid TEXT,id TEXT,w REAL,c REAL,PRIMARY KEY(uuid,id))");
    query("CREATE TABLE IF NOT EXISTS alerts(uuid TEXT,id TEXT,ms INTEGER,previous TEXT,current TEXT)");
}
static string number(double x){return isfinite(x)?to_string(x):"";}
static double realValue(const string& x){return x.empty()?NAN:stod(x);}
// 同時有上下限時，下限另存一列。資料表不變，舊版與既有備份仍可使用。
static string lowerKey(const string& id){return id+"|low";}
void limitsFor(const string& uuid,Sensor& s,bool reset,bool lower){
    if(reset) query("DELETE FROM limits WHERE uuid=? AND id IN (?,?)",{uuid,s.id,lowerKey(s.id)});
    else query("INSERT OR REPLACE INTO limits VALUES(?,?,?,?)",{uuid,lower?lowerKey(s.id):s.id,number(lower?s.lowWarn:s.warn),number(lower?s.lowCritical:s.critical)});
}
void record(const string& uuid,Samples& batch,long long ms){
    query("BEGIN IMMEDIATE");
    try{
        static long long prune=0;
        if(ms>=prune){
            auto cutoff=to_string(ms-prefs::days[prefs::saved[prefs::Retention]]*86400000LL);
            query("DELETE FROM online_slots WHERE ms<=?",{to_string(ms-96*slot112)});
            query("DELETE FROM samples WHERE ms<?",{cutoff});
            query("DELETE FROM alerts WHERE ms<?",{cutoff});
            prune=ms+3600000;
        }
        if(!batch.empty())observe112(uuid,ms,true);
        for(auto& s:batch){
            auto limits=query("SELECT w,c FROM limits WHERE uuid=? AND id=?",{uuid,s.id},2);
            if(!limits.empty()){s.warn=realValue(limits[0][0]);s.critical=realValue(limits[0][1]);}
            if(!s.low){
                limits=query("SELECT w,c FROM limits WHERE uuid=? AND id=?",{uuid,lowerKey(s.id)},2);
                if(!limits.empty()){s.lowWarn=realValue(limits[0][0]);s.lowCritical=realValue(limits[0][1]);}
            }
            auto last=query("SELECT state FROM samples WHERE uuid=? AND id=? ORDER BY ms DESC LIMIT 1",{uuid,s.id},1);
            string state=s.state(),prior=last.empty()?(s.measured()?"OK":state):last[0][0];
            // 辨識出未安裝、停用或狀態代碼，不等於感測器發生變化。
            bool identified=state=="Code"||(prior=="Unknown"&&!s.measured());
            if(prior!=state&&!identified) query("INSERT INTO alerts VALUES(?,?,?,?,?)",{uuid,s.id,to_string(ms),prior,state});
            query("INSERT OR REPLACE INTO samples VALUES(?,?,?,?,?,?,?,?,?,?)",
                {uuid,s.id,to_string(ms),number(s.value),state,s.name,s.unit,number(s.warn),number(s.critical),s.low?"1":"0"});
        }
        query("COMMIT");
        batch.taken=ms;
    } catch(...){query("ROLLBACK");throw;}
}
Samples lastSamples(const string& uuid){
    Samples out;
    for(auto& r:query("SELECT id,name,unit,value,w,c,low,state,ms FROM samples WHERE uuid=? AND ms=(SELECT MAX(ms) FROM samples WHERE uuid=?) ORDER BY rowid",{uuid,uuid},9)){
        // 資料表沒有下限欄位，沿用取樣當時的狀態。
        out.push_back({r[0],r[1],r[2],realValue(r[3]),realValue(r[4]),realValue(r[5]),r[6]=="1",NAN,NAN,r[7]});
        out.taken=stoll(r[8]);
    }
    return out;
}
Series history(const string& uuid,const string& id,long long since,long long until){
    Series out;
    for(auto& r:query("SELECT ms,value,state FROM samples WHERE uuid=? AND id=? AND ms>=? AND ms<? ORDER BY ms",{uuid,id,to_string(since),to_string(until)},3))
        out.push_back({stoll(r[0]),realValue(r[1]),r[2]});
    return out;
}
#include "power_store.inc"
#include "event_store.inc"

void backup06(const Target& t,int area,const Config06& snapshot,long long job){
    query("BEGIN IMMEDIATE");
    try{
        for(auto& r:snapshot.rows)
            query("INSERT INTO config_backup VALUES(?,?,?,?,?,?,?,?,?,?)",{to_string(job),t.uuid,t.endpoint,t.account,to_string(area),r.path,r.name,r.current,r.pending,r.info});
        query("COMMIT");
    }catch(...){query("ROLLBACK");throw;}
}

// \u53ea\u63a5\u53d7\u76ee\u524d\u7ba1\u7406\u7a0b\u5f0f\u7684\u8cc7\u6599\u8868\uff0c\u4e0d\u57f7\u884c\u5099\u4efd\u4e2d\u7684 SQL\u3002
namespace {
const vector<string> tables09={"devices","membership","samples","limits","alerts","events",
    "jobs","targets","power_log","config_backup","online_slots","rack_slots","managers","names","hosts","macs","details"};
// 較早版本的備份可能沒有這些資料表。
bool added09(const string& table){return table=="online_slots"||table=="rack_slots"||table=="managers"||table=="names"||table=="hosts"||table=="macs"||table=="details";}
void inspect09(const string& schema){
    auto result=query(("PRAGMA "+schema+".integrity_check").c_str(),{},1);
    if(result.size()!=1||result[0][0]!="ok")throw runtime_error("Database integrity check failed");
    auto rows=query(("SELECT name FROM "+schema+".sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%'").c_str(),{},1);
    if(rows.size()!=tables09.size()&&!(schema=="saved"&&rows.size()+count_if(tables09.begin(),tables09.end(),added09)>=tables09.size()))throw runtime_error("Unexpected inventory schema");
    for(auto& row:rows)if(find(tables09.begin(),tables09.end(),row[0])==tables09.end())throw runtime_error("Unknown table");
    if(!query(("SELECT name FROM "+schema+".sqlite_master WHERE type IN ('trigger','view')").c_str(),{},1).empty())
        throw runtime_error("Unexpected database objects");
}
}
void snapshot09(const string& path){
    access09::require('a');
    inspect09("main");
    if(filesystem::exists(filesystem::u8path(path)))throw runtime_error("Snapshot already exists");
    auto size=stoull(query("PRAGMA page_count",{},1)[0][0])*stoull(query("PRAGMA page_size",{},1)[0][0]);
    if(filesystem::space(filesystem::absolute(filesystem::u8path(path)).parent_path()).available<size*2+1048576)
        throw runtime_error("Insufficient space for snapshot");
    query("VACUUM INTO ?",{path});
}
void restore09(const string& path){
    access09::require('a');
    if(!filesystem::is_regular_file(filesystem::u8path(path)))throw runtime_error("Snapshot unavailable");
    query("PRAGMA trusted_schema=OFF");
    query("ATTACH DATABASE ? AS saved",{path});
    try{
        query("BEGIN");
        inspect09("saved");
        for(auto& table:tables09){
            if(!query(("SELECT 1 FROM main."+table+" LIMIT 1").c_str(),{},1).empty())
                throw runtime_error("Restore requires an empty inventory");
            if(added09(table)&&
               query("SELECT name FROM saved.sqlite_master WHERE type='table' AND name=?",{table},1).empty())continue;
            auto expected=query("SELECT sql FROM main.sqlite_master WHERE type='table' AND name=?",{table},1);
            if(expected.empty()||query("SELECT sql FROM saved.sqlite_master WHERE type='table' AND name=?",{table},1)!=expected)
                throw runtime_error("Incompatible backup schema");
            query(("INSERT INTO main."+table+" SELECT * FROM saved."+table).c_str());
        }
        if(!query("SELECT 1 FROM rack_slots a LEFT JOIN devices d ON d.uuid=a.uuid WHERE d.uuid IS NULL OR "
                    "EXISTS(SELECT 1 FROM rack_slots b WHERE a.uuid<>b.uuid AND a.rack=b.rack "
                    "AND a.base<b.base+b.height AND b.base<a.base+a.height) LIMIT 1",{},1).empty())
            throw runtime_error("Invalid rack layout");
        query("UPDATE jobs SET enabled=0");
        query("UPDATE devices SET profile='',user=''");
        inspect09("main");
        query("COMMIT");
    }catch(...){
        try{query("ROLLBACK");}catch(...){}
        query("DETACH DATABASE saved");throw;
    }
    query("DETACH DATABASE saved");
}
