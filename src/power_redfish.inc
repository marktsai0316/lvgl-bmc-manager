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
static PowerResult powerRequest(Client& c,const Node& node,const string& action){
    bool sent=false,accepted=false;
    string before,current,previous;
    try{
        if(find(actions.begin(),actions.end(),action)==actions.end())return {"Skipped: invalid action",{}};
        auto problem=rootProblem(node,c.lab);
        if(!problem.empty())return {problem=="identity or TLS"?"Skipped: "+problem:"Skipped: preflight failed; "+problem,{}};
        bool bmc=action=="BMC Reset";
        string family=bmc?"Managers":"Systems";
        string prefix="/redfish/v1/"+family;
        auto root=c.get("/redfish/v1/");
        auto path=field(cJSON_GetObjectItem(root.get(),family.c_str()),"@odata.id");
        if(path!=prefix && path!=prefix+"/")return {"Skipped: no collection",{}};
        auto collection=c.get(path);
        auto members=cJSON_GetObjectItem(collection.get(),"Members");
        if(cJSON_GetArraySize(members)!=1 || cJSON_GetObjectItem(collection.get(),"Members@odata.nextLink"))
            return {"Skipped: ambiguous target",{}};
        auto link=field(cJSON_GetArrayItem(members,0),"@odata.id");
        if(!regex_match(link,regex(prefix+"/[A-Za-z0-9_.~-]+")))return {"Skipped: invalid resource",{}};
        auto obj=c.get(link);
        before=field(obj.get(),"PowerState");
        string reset=bmc?"Manager.Reset":"ComputerSystem.Reset";
        auto spec=cJSON_GetObjectItem(cJSON_GetObjectItem(obj.get(),"Actions"),("#"+reset).c_str());
        auto url=field(spec,"target");
        string type=bmc?"GracefulRestart":action;
        if(url.empty())return {"Skipped: unsupported",before};
        if(url!=link+"/Actions/"+reset&&url!=link+"/Actions/"+reset+"/")return {"Skipped: unexpected action address",before};
        auto allowed=resetTypes(c,link,spec);
        if(allowed.empty())return {"Skipped: reset options not listed",before};
        if(find(allowed.begin(),allowed.end(),type)==allowed.end()){
            string list;
            for(auto& name:allowed)list+=(list.empty()?"":", ")+name;
            return {"Skipped: unsupported; available: "+list,before};
        }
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
