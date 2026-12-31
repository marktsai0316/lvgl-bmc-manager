// 唯讀偵測遠端主控台、序列主控台、虛擬媒體與單次開機，只送出 GET。
static rc::Report readRemoteSupport(Client& c,const Node& node,const string& host,const atomic_bool& stop){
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
    auto names=bootWords;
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
    // 序列主控台：Manager 列出連線方式，System 逐項列出是否啟用與埠號。
    const vector<string> methods={"SSH","IPMI","Telnet","WebSocket"};
    auto port=[&](cJSON* o){
        auto v=item(o,"Port");
        return cJSON_IsNumber(v)&&v->valuedouble>=1&&v->valuedouble<=65535?" "+to_string(int(v->valuedouble)):string();
    };
    auto serial=[&](cJSON* parent){
        auto s=item(parent,"SerialConsole");
        if(!cJSON_IsObject(s))return;
        vector<string> types,on,off;names(item(s,"ConnectTypesSupported"),types);
        for(auto& name:methods){
            auto one=item(s,name.c_str());
            if(cJSON_IsObject(one))(cJSON_IsFalse(item(one,"ServiceEnabled"))?off:on).push_back(name+port(one));
        }
        // 兩種寫法都有時，以逐項列出的啟用狀態與埠號為準。
        for(auto& name:types)if(!cJSON_IsObject(item(s,name.c_str())))on.push_back(name);
        auto enabled=item(s,"ServiceEnabled");
        if(cJSON_IsFalse(enabled)||(on.empty()&&!off.empty())){
            on.insert(on.end(),off.begin(),off.end());
            keep(out.serial,"Disabled on the BMC",join(on));
        }else if(cJSON_IsTrue(enabled)||!on.empty())keep(out.serial,"Supported",join(on));
    };
    auto services=[&](cJSON* manager){
        auto path=link(manager,"NetworkProtocol");
        if(path.empty()||!out.services.empty())return;
        attempt({},[&]{
            auto doc=c.get(path);vector<string> open;
            for(auto name:{"SSH","IPMI","Telnet"}){
                auto one=item(doc.get(),name);
                if(cJSON_IsTrue(item(one,"ProtocolEnabled")))open.push_back(name+port(one));
            }
            out.services=join(open);
        });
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
        members(link(root.get(),"Managers"),{&out.console,&out.media,&out.serial},[&](cJSON* m){console(m);serial(m);media(m);services(m);});
        members(link(root.get(),"Systems"),{&out.console,&out.media,&out.boot,&out.serial},[&](cJSON* s){
            console(s);serial(s);media(s);
            auto boot=item(s,"Boot");
            vector<string> targets;names(item(boot,"BootSourceOverrideTarget@Redfish.AllowableValues"),targets);
            if(!targets.empty())keep(out.boot,"Supported",join(targets));
            else if(item(boot,"BootSourceOverrideTarget"))keep(out.boot,"Options not listed");
        });
        // 只有一台主機時才讀取可設定的內容，包含待生效設定列出的來源。
        if(!host.empty())attempt({&out.boot},[&]{
            out.once=readBoot(c,host);
            if(!out.once.options.empty())keep(out.boot,"Supported",join(out.once.options));
        });
    }catch(const Denied& e){throw runtime_error("The BMC denied access: "+e.detail);}
    if(out.media.state=="Supported"||out.media.state=="No standard insert action"){
        out.media.detail=join(kinds);
        if(!protocols.empty())out.media.detail+=(kinds.empty()?"":" / ")+join(protocols);
    }
    return out;
}
