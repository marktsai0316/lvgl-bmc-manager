// 只使用 BMC 公告的標準 Action；每次派送前重新驗證身分及能力。
// 可用動作可能直接列在 Action，也可能放在 @Redfish.ActionInfo 指向的資源。沒有列出時回傳空清單。
static vector<string> resetTypes(Client& c,const string& owner,cJSON* spec){
    vector<string> found;
    auto collect=[&](cJSON* list){
        cJSON* item=nullptr;
        cJSON_ArrayForEach(item,list)if(cJSON_IsString(item)&&found.size()<16&&
            regex_match(item->valuestring,regex("[A-Za-z]{1,32}")))found.push_back(item->valuestring);
    };
    collect(cJSON_GetObjectItem(spec,"ResetType@Redfish.AllowableValues"));
    auto info=field(spec,"@Redfish.ActionInfo");
    if(!found.empty()||info.empty())return found;
    // 只接受同一資源底下的位址。
    if(info.rfind(owner+"/",0)!=0||!regex_match(info,regex("[A-Za-z0-9_./~-]+"))||info.find("..")!=string::npos)return found;
    auto reply=c.get(info);
    cJSON* item=nullptr;
    cJSON_ArrayForEach(item,cJSON_GetObjectItem(reply.get(),"Parameters"))
        if(field(item,"Name")=="ResetType")collect(cJSON_GetObjectItem(item,"AllowableValues"));
    return found;
}
// 主機或 BMC 的重置動作。找不到時 problem 說明原因。
struct ResetTarget {
    string problem,link,url;
    vector<string> allowed;
    Json resource{nullptr,cJSON_Delete};
};
static ResetTarget findReset(Client& c,bool bmc,string& state){
    ResetTarget t;
    auto fail=[&](const char* why){t.problem=why;return move(t);};
    string family=bmc?"Managers":"Systems";
    string prefix="/redfish/v1/"+family;
    auto root=c.get("/redfish/v1/");
    auto path=field(cJSON_GetObjectItem(root.get(),family.c_str()),"@odata.id");
    if(path!=prefix && path!=prefix+"/")return fail("Skipped: no collection");
    auto collection=c.get(path);
    auto members=cJSON_GetObjectItem(collection.get(),"Members");
    if(cJSON_GetArraySize(members)!=1 || cJSON_GetObjectItem(collection.get(),"Members@odata.nextLink"))
        return fail("Skipped: ambiguous target");
    t.link=field(cJSON_GetArrayItem(members,0),"@odata.id");
    if(!regex_match(t.link,regex(prefix+"/[A-Za-z0-9_.~-]+")))return fail("Skipped: invalid resource");
    t.resource=c.get(t.link);
    state=field(t.resource.get(),"PowerState");
    string reset=bmc?"Manager.Reset":"ComputerSystem.Reset";
    auto spec=cJSON_GetObjectItem(cJSON_GetObjectItem(t.resource.get(),"Actions"),("#"+reset).c_str());
    t.url=field(spec,"target");
    if(t.url.empty())return fail("Skipped: unsupported");
    if(t.url!=t.link+"/Actions/"+reset&&t.url!=t.link+"/Actions/"+reset+"/")return fail("Skipped: unexpected action address");
    t.allowed=resetTypes(c,t.link,spec);
    if(t.allowed.empty())return fail("Skipped: reset options not listed");
    return t;
}
// BMC 重新啟動優先使用 GracefulRestart。部分 BMC 只提供 ForceRestart。兩者都沒有時回傳空白。
static string bmcRestart(const vector<string>& allowed){
    for(const char* type:{"GracefulRestart","ForceRestart"})if(find(allowed.begin(),allowed.end(),type)!=allowed.end())return type;
    return "";
}
static string joined(const vector<string>& names){
    string list;
    for(auto& name:names)list+=(list.empty()?"":", ")+name;
    return list;
}
// 讀取成功但沒有可用動作時，送出也會被略過，因此視為不支援。讀取失敗則保留為未知。
static PowerOptions readPowerOptions(Client& c,const atomic_bool& halt){
    PowerOptions out;
    for(bool bmc:{false,true}){
        if(halt)break;
        string seen;
        bool lost=false;
        try{
            string state;
            auto t=findReset(c,bmc,state);
            (bmc?out.bmc:out.host)=true;
            seen=t.problem.empty()?joined(t.allowed):t.problem.substr(9); // 去掉開頭的 Skipped:
            if(!bmc)out.names=t.allowed;
            else if(auto type=bmcRestart(t.allowed);!type.empty()){out.names.push_back("BMC Reset");out.forced=type=="ForceRestart";}
        }catch(const Unreachable11& e){seen=e.detail;lost=true;}
        catch(const Denied& e){seen=e.detail;}
        catch(const RequestError& e){seen=e.detail;}
        catch(const runtime_error&){seen="Read failed";}
        out.note+=string(bmc?"; BMC: ":"Host: ")+seen;
        if(lost)break;
    }
    return out;
}
static PowerResult powerRequest(Client& c,const Node& node,const string& action){
    bool sent=false,accepted=false;
    string before,current,previous;
    try{
        if(find(actions.begin(),actions.end(),action)==actions.end())return {"Skipped: invalid action",{}};
        auto problem=rootProblem(node,c.lab);
        if(!problem.empty())return {problem=="identity or TLS"?"Skipped: "+problem:"Skipped: preflight failed; "+problem,{}};
        bool bmc=action=="BMC Reset";
        auto found=findReset(c,bmc,before);
        auto& [problemText,link,url,allowed,obj]=found;
        if(!problemText.empty())return {problemText,before};
        string type=bmc?bmcRestart(allowed):action;
        if(find(allowed.begin(),allowed.end(),type)==allowed.end())return {"Skipped: unsupported; available: "+joined(allowed),before};
        if(!bmc){
            if(before!="On"&&before!="Off")return {"Skipped: unknown state",before};
            if(action=="On"&&before=="On")return {"Skipped: already on",before};
            if(action!="On"&&before=="Off")return {"Skipped: already off",before};
        }
        previous=field(obj.get(),"LastResetTime");
        string body="{\"ResetType\":\""+type+"\"}";
        sent=true;
        c.request(url,"POST",body.c_str());
        accepted=true;
        if(action=="Nmi")return {"Accepted: NMI unverified",before};
        for(int i=0;i<4;i++){
            if(i) this_thread::sleep_for(chrono::milliseconds(500));
            auto after=c.get(link);
            current=field(after.get(),"PowerState");
            if(action=="On"||action=="ForceOff"||action=="GracefulShutdown"){
                if(current==(action=="On"?"On":"Off"))return {"Verified: "+before+" > "+current,current};
            }else if(!previous.empty()&&!field(after.get(),"LastResetTime").empty() &&
                     field(after.get(),"LastResetTime")!=previous && (bmc||current=="On"))
                return {"Verified: reset",bmc?"":current};
        }
        return {"Accepted: not verified",current,previous};
    }catch(const Denied& e){
        if(accepted)return {"Accepted: not verified",current,previous};
        return {e.detail.rfind("HTTP 401",0)==0?"Rejected: sign in again":"Rejected: "+e.detail,before};
    }catch(const RequestError& e){
        // 已接受後讀不回來，不代表指令失敗。
        if(accepted)return {"Accepted: not verified",current,previous};
        if(!sent)return {"Skipped: preflight failed; "+e.detail,before};
        return {e.detail.rfind("HTTP 4",0)==0?"Rejected: "+e.detail:"Unknown: check device; "+e.detail,before};
    }catch(const exception&){
        if(accepted)return {"Accepted: not verified",current,previous};
        return {sent?"Unknown: check device":"Skipped: preflight failed",before};
    }
}
