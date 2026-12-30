// 唯讀讀取硬體清單，只送出 GET。BMC 沒有提供的類別略過，單項失敗時標示為不完整。
static hw::Report readHardware(Client& c,const Node& node,const atomic_bool& stop){
    if(!verifyRoot(node,c.lab))throw runtime_error("Device identity or TLS changed");
    hw::Report out;
    const auto until=chrono::steady_clock::now()+chrono::seconds(90);
    bool halted=false;
    set<string> known;
    auto item=[](cJSON* obj,const char* key){return cJSON_GetObjectItemCaseSensitive(obj,key);};
    auto link=[&](cJSON* obj,const char* key){
        auto path=field(item(obj,key),"@odata.id");
        if(path.size()>1&&path.back()=='/')path.pop_back();
        return path;
    };
    auto text=[&](cJSON* obj,const char* key){
        auto s=field(obj,key);
        auto a=s.find_first_not_of(" \t\r\n"),b=s.find_last_not_of(" \t\r\n");
        return a==string::npos?string():s.substr(a,b-a+1);
    };
    auto number=[&](cJSON* obj,const char* key,const char* unit){
        auto v=item(obj,key);
        return cJSON_IsNumber(v)&&v->valuedouble>0&&v->valuedouble<1e9?to_string((long long)llround(v->valuedouble))+unit:string();
    };
    auto join=[](initializer_list<string> parts){
        string all;
        for(auto& p:parts)if(!p.empty())all+=(all.empty()?"":", ")+p;
        return all;
    };
    auto done=[&]{
        if(!halted&&(out.items.size()>=400||chrono::steady_clock::now()>until))halted=out.partial=true;
        return halted||stop;
    };
    // 登入失效時停止。沒有權限或讀取失敗只影響該項目，BMC 沒有回應時不再逐一嘗試。
    auto attempt=[&](const function<void()>& work){
        if(done())return;
        try{work();}
        catch(const Denied& e){
            if(e.detail.rfind("HTTP 401",0)==0)throw;
            out.partial=true;
        }catch(const Unreachable11&){halted=out.partial=true;}
        catch(const RequestError& e){
            if(e.detail.rfind("HTTP 404",0)&&e.detail.rfind("HTTP 501",0))out.partial=true;
        }catch(const runtime_error&){out.partial=true;}
    };
    auto load=[&](const string& path){
        Json doc(nullptr,cJSON_Delete);
        if(!path.empty())attempt([&]{doc=c.get(path);});
        return doc;
    };
    // 集合可能直接內嵌內容，只有連結時才逐筆讀取。
    using Visit=function<void(cJSON*)>;
    auto entry=[&](cJSON* e,const Visit& visit){
        auto id=field(e,"@odata.id");
        if(done()||(!id.empty()&&!known.insert(id).second))return;
        if(item(e,"Name")||item(e,"Status")){visit(e);return;}
        auto doc=load(id);
        if(doc)visit(doc.get());
    };
    auto members=[&](const string& path,const Visit& visit){
        if(!path.empty())attempt([&]{if(!readMembers(c,path,[&](cJSON* e){entry(e,visit);}))out.partial=true;});
    };
    auto listed=[&](cJSON* list,const Visit& visit){
        cJSON* e=nullptr;
        if(cJSON_IsArray(list))cJSON_ArrayForEach(e,list)entry(e,visit);
    };
    // 空插槽不列出。
    auto add=[&](const char* kind,cJSON* obj,const string& detail,string name="",string model=""){
        auto status=item(obj,"Status");
        if(field(status,"State")=="Absent")return;
        if(name.empty())name=text(obj,"Name");
        if(name.empty())name=text(obj,"Id");
        if(name.empty())name=kind;
        if(model.empty())model=text(obj,"Model");
        if(model.empty())model=text(obj,"PartNumber");
        out.items.push_back({kind,name,text(obj,"Manufacturer"),model,text(obj,"SerialNumber"),detail,field(status,"Health"),field(status,"State")});
    };
    auto size=[&](cJSON* obj){
        auto v=item(obj,"CapacityBytes");
        if(!cJSON_IsNumber(v)||v->valuedouble<=0)return string();
        char s[32];
        if(v->valuedouble>=1e12)snprintf(s,sizeof s,"%.2f TB",v->valuedouble/1e12);
        else snprintf(s,sizeof s,"%.0f GB",v->valuedouble/1e9);
        return string(s);
    };
    auto pcie=[&](cJSON* o){add("PCIe",o,join({text(o,"DeviceType"),text(o,"FirmwareVersion")}));};
    try{
        auto root=c.get("/redfish/v1/");
        members(link(root.get(),"Systems"),[&](cJSON* s){
            add("Server",s,text(s,"BiosVersion").empty()?"":"BIOS "+text(s,"BiosVersion"));
            members(link(s,"Processors"),[&](cJSON* o){
                add("Processor",o,join({number(o,"TotalCores"," cores"),number(o,"TotalThreads"," threads"),number(o,"MaxSpeedMHz"," MHz")}),text(o,"Socket"));
            });
            members(link(s,"Memory"),[&](cJSON* o){
                auto mib=item(o,"CapacityMiB");
                auto capacity=cJSON_IsNumber(mib)&&mib->valuedouble>=1024?to_string((long long)llround(mib->valuedouble/1024))+" GB":"";
                add("Memory",o,join({capacity,text(o,"MemoryDeviceType"),number(o,"OperatingSpeedMhz"," MT/s")}),text(o,"DeviceLocator"),text(o,"PartNumber"));
            });
            members(link(s,"Storage"),[&](cJSON* o){
                listed(item(o,"Drives"),[&](cJSON* d){add("Drive",d,join({size(d),text(d,"MediaType"),text(d,"Protocol")}));});
            });
            members(link(s,"EthernetInterfaces"),[&](cJSON* o){
                auto mac=text(o,"MACAddress");
                if(mac.empty())mac=text(o,"PermanentMACAddress");
                add("Network",o,join({mac,number(o,"SpeedMbps"," Mbps"),text(o,"LinkStatus")}));
            });
            listed(item(s,"PCIeDevices"),pcie);
        });
        members(link(root.get(),"Chassis"),[&](cJSON* b){
            if(!text(b,"Model").empty()||!text(b,"SerialNumber").empty()||!text(b,"PartNumber").empty())add("Chassis",b,text(b,"ChassisType"));
            members(link(b,"NetworkAdapters"),[&](cJSON* o){add("Network",o,"");});
            auto supply=[&](cJSON* o){add("Power supply",o,number(o,"PowerCapacityWatts"," W"));};
            // 新版以 PowerSubsystem 提供電源供應器，舊版內嵌在 Power。
            auto before=out.items.size();
            auto subsystem=load(link(b,"PowerSubsystem"));
            if(subsystem)members(link(subsystem.get(),"PowerSupplies"),supply);
            if(out.items.size()==before){
                auto power=load(link(b,"Power"));
                if(power)listed(item(power.get(),"PowerSupplies"),supply);
            }
            members(link(b,"PCIeDevices"),pcie);
        });
    }catch(const Denied& e){throw runtime_error("The BMC denied access: "+e.detail);}
    auto rank=[](const hw::Item& i){return find(hw::kinds.begin(),hw::kinds.end(),i.kind)-hw::kinds.begin();};
    stable_sort(out.items.begin(),out.items.end(),[&](auto& a,auto& b){return rank(a)<rank(b);});
    return out;
}
