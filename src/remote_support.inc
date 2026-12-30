// 唯讀偵測遠端主控台、虛擬媒體與單次開機，只送出 GET。
static rc::Report readRemoteSupport(Client& c,const Node& node,const atomic_bool& stop){
    if(!verifyRoot(node,c.lab))throw runtime_error("Device identity or TLS changed");
    rc::Report out;
    const auto until=chrono::steady_clock::now()+chrono::seconds(60);
    bool halted=false;
    set<string> known;
    auto item=[](cJSON* obj,const char* key){return cJSON_GetObjectItemCaseSensitive(obj,key);};
    auto link=[&](cJSON* obj,const char* key){
        auto path=field(item(obj,key),"@odata.id");
        if(path.size()>1&&path.back()=='/')path.pop_back();
        return path;
    };
    // 多個資源都有回報時，保留最明確的結果。
    auto keep=[](rc::Feature& f,const string& state,const string& detail=""){
        static const vector<string> order={"Not reported","Read failed","No permission or license","No standard insert action","Options not listed","Disabled on the BMC","Supported"};
        auto rank=[&](const string& s){return find(order.begin(),order.end(),s)-order.begin();};
        if(rank(state)>rank(f.state))f={state,detail};
    };
    // 只接受列舉值，不顯示 BMC 的自由文字。
    auto names=[](cJSON* list,vector<string>& all){
        static const regex word("[A-Za-z0-9_.-]{1,32}");
        cJSON* e=nullptr;
        if(cJSON_IsArray(list))cJSON_ArrayForEach(e,list){
            auto s=cJSON_GetStringValue(e);
            if(s&&all.size()<16&&string(s)!="None"&&regex_match(s,word)&&find(all.begin(),all.end(),s)==all.end())all.push_back(s);
        }
    };
    auto join=[](const vector<string>& all){
        string text;
        for(auto& s:all)text+=(text.empty()?"":", ")+s;
        return text;
    };
    // 登入失效時停止。其他失敗只影響該項目，沒有提供的資源不算失敗。
    auto attempt=[&](const vector<rc::Feature*>& affected,const function<void()>& work){
        if(stop)return;
        auto fail=[&](const char* state){for(auto f:affected)keep(*f,state);};
        if(halted||chrono::steady_clock::now()>until){fail("Read failed");return;}
        try{work();}
        catch(const Denied& e){
            if(e.detail.rfind("HTTP 401",0)==0)throw;
            fail("No permission or license");
        }catch(const Unreachable11&){halted=true;fail("Read failed");}
        catch(const RequestError& e){
            if(e.detail.rfind("HTTP 404",0)&&e.detail.rfind("HTTP 501",0))fail("Read failed");
        }catch(const runtime_error&){fail("Read failed");}
    };
    using Visit=function<void(cJSON*)>;
    auto members=[&](const string& path,const vector<rc::Feature*>& affected,const Visit& visit){
        if(path.empty()||!known.insert(path).second)return;
        attempt(affected,[&]{
            if(!readMembers(c,path,[&](cJSON* e){
                auto id=field(e,"@odata.id");
                if(id.empty()||known.size()>=64||!known.insert(id).second)return;
                attempt(affected,[&]{auto doc=c.get(id);visit(doc.get());});
            }))for(auto f:affected)keep(*f,"Read failed");
        });
    };
    auto console=[&](cJSON* parent){
        auto g=item(parent,"GraphicalConsole");
        if(!cJSON_IsObject(g))return;
        vector<string> types;names(item(g,"ConnectTypesSupported"),types);
        auto enabled=item(g,"ServiceEnabled");
        if(cJSON_IsFalse(enabled))keep(out.console,"Disabled on the BMC",join(types));
        else if(cJSON_IsTrue(enabled)||!types.empty())keep(out.console,"Supported",join(types));
    };
    vector<string> kinds,protocols;
    auto media=[&](cJSON* parent){
        members(link(parent,"VirtualMedia"),{&out.media},[&](cJSON* o){
            names(item(o,"MediaTypes"),kinds);
            auto insert=item(item(o,"Actions"),"#VirtualMedia.InsertMedia");
            names(item(insert,"TransferProtocolType@Redfish.AllowableValues"),protocols);
            keep(out.media,field(insert,"target").empty()?"No standard insert action":"Supported");
        });
    };
    try{
        auto root=c.get("/redfish/v1/");
        members(link(root.get(),"Managers"),{&out.console,&out.media},[&](cJSON* m){console(m);media(m);});
        members(link(root.get(),"Systems"),{&out.console,&out.media,&out.boot},[&](cJSON* s){
            console(s);media(s);
            auto boot=item(s,"Boot");
            vector<string> targets;names(item(boot,"BootSourceOverrideTarget@Redfish.AllowableValues"),targets);
            if(!targets.empty())keep(out.boot,"Supported",join(targets));
            else if(item(boot,"BootSourceOverrideTarget"))keep(out.boot,"Options not listed");
        });
    }catch(const Denied& e){throw runtime_error("The BMC denied access: "+e.detail);}
    if(out.media.state=="Supported"||out.media.state=="No standard insert action"){
        out.media.detail=join(kinds);
        if(!protocols.empty())out.media.detail+=(kinds.empty()?"":" / ")+join(protocols);
    }
    return out;
}
