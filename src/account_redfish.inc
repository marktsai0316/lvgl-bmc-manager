// 新增與刪除 BMC 本機帳號。密碼只放在送出的請求中，不寫入快照、稽核或錯誤訊息。
namespace {
const string accountRoot06="/redfish/v1/AccountService";
// 密碼長度與角色為選讀資料，沒有提供時使用 IPMI 的長度上限與標準角色。
void readRules06(Client& c,Accounts06& out){
    try{
        auto service=c.get(accountRoot06);
        auto number=[&](const char* key,int fallback){
            auto v=prop06(service.get(),key);
            return cJSON_IsNumber(v)&&v->valueint>0?v->valueint:fallback;
        };
        out.maximum=min(number("MaxPasswordLength",out.maximum),64);
        out.minimum=min(number("MinPasswordLength",out.minimum),out.maximum);
    }catch(const Unreachable11&){throw;}catch(const runtime_error&){}
    try{
        for(auto& path:members06(c,accountRoot06+"/Roles",32)){
            auto role=path.substr(path.rfind('/')+1);
            if(role!="NoAccess"&&role!="None")out.roles.push_back(role);
        }
    }catch(const Unreachable11&){throw;}catch(const runtime_error&){}
    if(out.roles.empty())out.roles={"Administrator","Operator","ReadOnly"};
}
// Rejected、Unsupported 與 Stale 表示沒有寫入。Unknown 由讀回判斷，不重送。
enum class Sent06 {Accepted,Rejected,Unsupported,Stale,Unknown};
Sent06 send06(Client& c,const string& path,const char* method,const char* payload,const string& etag,string& reason){
    try{c.request(path,method,payload,false,etag);return Sent06::Accepted;}
    catch(const Denied& e){reason=e.detail;return Sent06::Rejected;}
    catch(const RequestError& e){
        reason=e.detail;
        auto is=[&](const char* code){return e.detail.rfind(code,0)==0;};
        return is("HTTP 405")||is("HTTP 501")?Sent06::Unsupported:is("HTTP 412")?Sent06::Stale:is("HTTP 4")?Sent06::Rejected:Sent06::Unknown;
    }catch(const Unreachable11&){return Sent06::Unknown;}
}
bool unsent06(Sent06 s){return s==Sent06::Rejected||s==Sent06::Unsupported||s==Sent06::Stale;}
// 帳號欄位數量固定的 BMC 不接受 POST，改寫入未使用的欄位。部分欄位由 BMC 保留，最多嘗試 3 個。
Sent06 fillSlot06(Client& c,const char* payload,string& reason){
    auto sent=Sent06::Unsupported;
    int tries=0;
    for(auto& path:members06(c,accountRoot06+"/Accounts",32)){
        string tag;
        auto slot=tagged06(c,path,tag);
        auto name=prop06(slot.get(),"UserName");
        if(!cJSON_IsString(name)||*name->valuestring||cJSON_IsTrue(prop06(slot.get(),"Enabled"))||tag.empty())continue;
        sent=send06(c,path,"PATCH",payload,tag,reason);
        if(!unsent06(sent)||++tries==3)return sent;
    }
    if(!tries)reason="No free account slot";
    return sent;
}
// 同一類 BMC 也不接受 DELETE。部分機型不允許同時修改兩個欄位，因此先停用再清除名稱。
Sent06 clearSlot06(Client& c,const Option06& row,string& reason,bool& disabled){
    string tag=row.etag;
    if(row.current=="Enabled"){
        auto sent=send06(c,row.path,"PATCH",R"({"Enabled":false})",tag,reason);
        if(sent!=Sent06::Accepted)return sent;
        disabled=true;
    }
    try{
        auto now=tagged06(c,row.path,tag);
        if(field(now.get(),"UserName")!=row.name||tag.empty()){reason="Account changed";return Sent06::Rejected;}
    }catch(const runtime_error&){return Sent06::Unknown;}
    return send06(c,row.path,"PATCH",R"({"UserName":""})",tag,reason);
}
// done 回傳是否已生效。
template<class Done> Config06 confirmAccounts06(Client& c,const string& user,bool accepted,Done done){
    Config06 out;
    int lost=0;
    for(int i=0;i<6&&lost<2;i++){
        if(i)this_thread::sleep_for(chrono::milliseconds(500));
        try{
            auto now=readConfig06(c,user,2);
            if(done(now)){now.result="Verified by readback.";return now;}
        }catch(const Denied&){
            out.result=string(accepted?"Accepted":"Unknown result")+", not verified. Sign in again and reload.";return out;
        }catch(const Unreachable11&){lost++;}
        catch(const runtime_error&){}
    }
    out.result=accepted?"Accepted, not verified. Reload before retrying.":"Unknown result. Check device before retrying.";
    return out;
}
// 變更 BIOS 密碼。有標準動作時需核對目前密碼，否則寫入待生效設定。結果無法讀回。
Config06 changeSecret06(Client& c,const Option06& chosen,const string& value){
    auto out=readBios06(c);
    auto it=find_if(out.rows.begin(),out.rows.end(),[&](auto& r){return r.path==chosen.path&&r.property==chosen.property;});
    if(it==out.rows.end()||!it->secret||it->action!=chosen.action||it->low!=chosen.low||it->high!=chosen.high||it->pattern!=chosen.pattern||
       (it->action.empty()&&(it->etag.empty()||it->etag!=chosen.etag)))throw runtime_error("Settings changed or ETag unavailable. Reload.");
    auto problem=secretProblem06(chosen,value);
    if(!problem.empty())throw runtime_error(problem);
    Json body(cJSON_CreateObject(),cJSON_Delete);
    const bool act=!it->action.empty();
    if(act){
        cJSON_AddStringToObject(body.get(),"PasswordName",it->property.c_str());
        cJSON_AddStringToObject(body.get(),"OldPassword",chosen.old.c_str());
        cJSON_AddStringToObject(body.get(),"NewPassword",value.c_str());
    }else cJSON_AddStringToObject(cJSON_AddObjectToObject(body.get(),"Attributes"),it->property.c_str(),value.c_str());
    unique_ptr<char,decltype(&cJSON_free)> payload(cJSON_PrintUnformatted(body.get()),cJSON_free);
    if(!payload)throw bad_alloc();
    string reason;
    auto sent=send06(c,act?it->action:it->path,act?"POST":"PATCH",payload.get(),act?"":it->etag,reason);
    if(unsent06(sent)){out.keep=true;out.result=sent==Sent06::Stale?"Rejected: stale ETag":"Rejected: "+reason;return out;}
    if(sent==Sent06::Unknown){out.result="Unknown result. Check device before retrying.";return out;}
    // 寫入後 ETag 可能改變，重新讀取清單才能繼續修改其他項目。
    Config06 now;
    try{now=readBios06(c);now.keep=true;}catch(const runtime_error&){now={};}
    now.note.clear();now.result=secretSent06;
    return now;
}
Config06 addAccount06(Client& c,const string& user,const Option06& wanted,const string& password){
    auto before=readConfig06(c,user,2);
    if(!before.accounts.add)throw runtime_error("Protected account or no other active administrator");
    auto problem=accountProblem06(before,wanted.name,password,wanted.info);
    if(!problem.empty())throw runtime_error(problem);
    Json body(cJSON_CreateObject(),cJSON_Delete);
    cJSON_AddStringToObject(body.get(),"UserName",wanted.name.c_str());
    cJSON_AddStringToObject(body.get(),"Password",password.c_str());
    cJSON_AddStringToObject(body.get(),"RoleId",wanted.info.c_str());
    cJSON_AddBoolToObject(body.get(),"Enabled",true);
    unique_ptr<char,decltype(&cJSON_free)> payload(cJSON_PrintUnformatted(body.get()),cJSON_free);
    if(!payload)throw bad_alloc();
    string reason;
    auto sent=send06(c,accountRoot06+"/Accounts","POST",payload.get(),"",reason);
    if(sent==Sent06::Unsupported)sent=fillSlot06(c,payload.get(),reason);
    Config06 out;
    if(unsent06(sent)){out.result="Rejected: "+reason;return out;}
    bool differs=false;
    out=confirmAccounts06(c,user,sent==Sent06::Accepted,[&](const Config06& now){
        for(auto& r:now.rows)if(sameAccount06(r.name,wanted.name)){
            differs=r.info!=wanted.info||r.current!="Enabled";
            return !differs;
        }
        return false;
    });
    if(differs)out.result="Accepted, but the role or state differs. Reload and check.";
    return out;
}
Config06 deleteAccount06(Client& c,const string& user,const Option06& chosen,const string& typed){
    if(typed!=chosen.name)throw runtime_error("Type the account name to confirm.");
    string reason;
    bool disabled=false;
    auto sent=Sent06::Unknown;
    for(int attempt=0;;attempt++){
        // 送出前重新核對名稱、角色與狀態，避免編號已由其他帳號使用。
        auto now=readConfig06(c,user,2);
        auto it=find_if(now.rows.begin(),now.rows.end(),[&](auto& r){return r.path==chosen.path&&r.name==chosen.name;});
        if(it==now.rows.end()||it->etag.empty()||it->info!=chosen.info||it->current!=chosen.current)
            throw runtime_error("Settings changed or ETag unavailable. Reload.");
        if(it->choices.empty())throw runtime_error("Protected account or no other active administrator");
        sent=send06(c,it->path,"DELETE",nullptr,it->etag,reason);
        if(sent==Sent06::Stale&&!attempt)continue;
        if(sent==Sent06::Unsupported)sent=clearSlot06(c,*it,reason,disabled);
        break;
    }
    if(unsent06(sent)){
        Config06 out;out.result=(disabled?"Disabled, not deleted: ":"Rejected: ")+reason;return out;
    }
    return confirmAccounts06(c,user,sent==Sent06::Accepted,[&](const Config06& now){
        return none_of(now.rows.begin(),now.rows.end(),[&](auto& r){return r.path==chosen.path&&r.name==chosen.name;});
    });
}
}
