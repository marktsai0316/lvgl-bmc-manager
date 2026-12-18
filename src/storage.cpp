#include "manage.h"
#include <stdexcept>
#include <memory>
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
}
Inventory loadDevices(){
    Inventory result;
    for(auto& r:query("SELECT uuid,name,endpoint,profile,user,model,firmware,health FROM devices",{},8))
        result[r[0]]={{r[0],r[1],r[2],false},r[3],r[4],r[5],r[6],r[7]};
    return result;
}
void closeInventory(){sqlite3_close(db);db=nullptr;}
void forgetDevice(const string& uuid){
    query("DELETE FROM devices WHERE uuid=?",{uuid});
}
void storeDevice(const Device& d){
    query("INSERT OR REPLACE INTO devices VALUES(?,?,?,?,?,?,?,?)",
        {d.node.uuid,d.node.name,d.node.endpoint,d.profile,d.user,d.model,d.firmware,d.health});
}
// SQLite 只保留設定檔名稱與帳號，密碼僅交給作業系統。
string vault(string profile,string user,const string& password){
    string key=prefix+profile+"/"+user;
#ifdef _WIN32
    if(password.empty()){
        PCREDENTIALA c=nullptr;
        if(!CredReadA(key.c_str(),CRED_TYPE_GENERIC,0,&c)) throw runtime_error("Profile unavailable. Enter a password.");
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
