// 只使用 BMC 公告的標準 Action；每次派送前重新驗證身分及能力。
static PowerResult powerRequest(Client& c,const Node& node,const string& action){
    bool sent=false;
    string before;
    try{
        if(find(actions.begin(),actions.end(),action)==actions.end())return {"Skipped: invalid action",{}};
        if(!verifyRoot(node,c.lab))return {"Skipped: identity or TLS",{}};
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
        auto allowed=cJSON_GetObjectItem(spec,"ResetType@Redfish.AllowableValues");
        string type=bmc?"GracefulRestart":action;
        bool supported=false;
        cJSON* item=nullptr;
        cJSON_ArrayForEach(item,allowed) if(cJSON_IsString(item)&&type==item->valuestring)supported=true;
        if(!supported || url!=link+"/Actions/"+reset)return {"Skipped: unsupported",before};
        if(!bmc){
            if(before!="On"&&before!="Off")return {"Skipped: unknown state",before};
            if(action=="On"&&before=="On")return {"Skipped: already on",before};
            if(action!="On"&&before=="Off")return {"Skipped: already off",before};
        }
        auto previous=field(obj.get(),"LastResetTime");
        string body="{\"ResetType\":\""+type+"\"}";
        sent=true;
        auto reply=c.request(url,"POST",body.c_str());
        if(action=="Nmi")return {"Accepted: NMI unverified",before};
        string current;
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
        return {"Accepted: not verified",current};
    }catch(const exception& e){
        string err=e.what();
        if(err.find("denied")!=string::npos)return {"Rejected: sign in again",before};
        return {sent?"Unknown: check device":"Skipped: preflight failed",before};
    }
}
