// 唯讀偵測韌體更新能力，只送出 GET，不建立工作也不改變 BMC 設定。
static fw::Support readSupport(Client& c,const Node& node,const atomic_bool& stop){
    if(!verifyRoot(node,c.lab))throw runtime_error("Device identity or TLS changed");
    auto item=[](cJSON* obj,const char* key){return cJSON_GetObjectItemCaseSensitive(obj,key);};
    // 登入仍有效但帳號權限不足時，也會收到拒絕存取。
    auto denied=[](const Denied& e){return runtime_error("The BMC denied access: "+e.detail);};
    fw::Support out;
    Json service(nullptr,cJSON_Delete);
    try{
        auto root=c.get("/redfish/v1/");
        auto path=field(item(root.get(),"UpdateService"),"@odata.id");
        if(path.empty())return out;
        service=c.get(path);
    }catch(const RequestError& e){
        if(e.detail.rfind("HTTP 404",0)==0||e.detail.rfind("HTTP 501",0)==0)return out;
        throw runtime_error("The update service could not be read: "+e.detail);
    }catch(const Denied& e){throw denied(e);}
    out.offered=true;
    auto s=service.get();
    auto enabled=item(s,"ServiceEnabled");
    if(cJSON_IsBool(enabled))out.service=cJSON_IsTrue(enabled)?"Enabled":"Disabled";
    out.state=field(item(s,"Status"),"State");out.health=field(item(s,"Status"),"Health");
    auto size=item(s,"MaxImageSizeBytes");
    if(cJSON_IsNumber(size)&&size->valuedouble>0)out.limit=size->valuedouble;
    // 依建議的優先順序列出。
    auto push=field(s,"MultipartHttpPushUri");
    if(!push.empty())out.methods.push_back("MultipartHttpPushUri");
    // 只接受同一台 BMC 上的 Redfish 路徑。
    if(regex_match(push,regex("/redfish/v1/[A-Za-z0-9_./~-]{1,100}"))&&push.find("..")==string::npos)out.upload=push;
    auto actions=item(s,"Actions"),simple=item(actions,"#UpdateService.SimpleUpdate");
    if(!field(simple,"target").empty()){
        string protocols;
        cJSON* value=nullptr;
        cJSON_ArrayForEach(value,item(simple,"TransferProtocol@Redfish.AllowableValues"))
            if(cJSON_IsString(value)&&regex_match(value->valuestring,regex("[A-Za-z0-9]{1,12}")))protocols+=(protocols.empty()?"":", ")+string(value->valuestring);
        out.methods.push_back("SimpleUpdate"+(protocols.empty()?"":" ("+protocols+")"));
    }
    if(!field(s,"HttpPushUri").empty())out.methods.push_back("HttpPushUri");
    cJSON* action=nullptr;
    cJSON_ArrayForEach(action,item(actions,"Oem"))
        if(action->string&&regex_match(action->string,regex("#?[A-Za-z0-9_.-]{1,80}"))&&!field(action,"target").empty()&&out.vendor.size()<8)
            out.vendor.push_back(action->string+(action->string[0]=='#'));
    auto collection=field(item(s,"FirmwareInventory"),"@odata.id");
    if(collection.empty())return out;
    if(collection.back()=='/')collection.pop_back();
    // 清單逐筆讀取，限制筆數與總時間，避免長時間占用 BMC。
    auto until=chrono::steady_clock::now()+chrono::seconds(60);
    bool halted=false;
    set<string> known;
    try{
        bool all=readMembers(c,collection,[&](cJSON* entry){
            if(halted||stop)return;
            auto id=field(entry,"@odata.id");
            if(id.rfind(collection+"/",0)!=0||id.size()>126){out.partial=true;return;}
            if(!known.insert(id).second)return;
            if(out.parts.size()>=64||chrono::steady_clock::now()>until){halted=out.partial=true;return;}
            Json doc(nullptr,cJSON_Delete);
            auto obj=entry;
            if(!item(entry,"Version")&&!item(entry,"Updateable")){
                try{doc=c.get(id);obj=doc.get();}
                catch(const RequestError&){out.partial=true;return;}
            }
            auto updateable=item(obj,"Updateable");
            fw::Part part{field(obj,"Name"),field(obj,"Version"),cJSON_IsBool(updateable)?cJSON_IsTrue(updateable)?"Yes":"No":"",id.substr(collection.size()+1),id};
            if(part.name.empty())part.name=part.id;
            out.parts.push_back(part);
        });
        if(!all)out.partial=true;
    }catch(const Denied& e){
        // 可以讀取服務但不能讀取清單時，仍顯示更新方式。
        if(e.detail.rfind("HTTP 401",0)==0)throw denied(e);
        out.partial=true;
    }catch(const Unreachable11&){out.partial=true;}
    catch(const RequestError&){out.partial=true;}
    return out;
}
