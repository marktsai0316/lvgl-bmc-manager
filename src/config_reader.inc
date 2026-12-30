namespace {
cJSON* prop06(cJSON* obj,const char* k){return cJSON_GetObjectItemCaseSensitive(obj,k);}
string ref06(cJSON* obj){return field(obj,"@odata.id");}
vector<string> members06(Client& c,string path,size_t limit){
    auto doc=c.get(path);
    auto members=prop06(doc.get(),"Members");
    if(!cJSON_IsArray(members)||prop06(doc.get(),"Members@odata.nextLink")||size_t(cJSON_GetArraySize(members))>limit)
        throw runtime_error("Collection incomplete or too large");
    vector<string> links;
    cJSON* item=nullptr;
    cJSON_ArrayForEach(item,members){
        auto url=ref06(item);
        if(url.find(path+"/")!=0||!regex_match(url.substr(path.size()+1),regex("[a-zA-Z0-9_~.-]+"))||
           find(links.begin(),links.end(),url)!=links.end())throw runtime_error("Invalid resource reference");
        links.push_back(url);
    }
    if(links.empty())throw runtime_error("No resources");
    return links;
}
bool available06(cJSON* a){
    return field(a,"RoleId")=="Administrator"&&cJSON_IsTrue(prop06(a,"Enabled"))&&
        cJSON_IsFalse(prop06(a,"Locked"))&&!cJSON_IsTrue(prop06(a,"PasswordChangeRequired"))&&
        !cJSON_IsTrue(prop06(a,"PasswordExpired"));
}
// ETag 優先取自回應標頭，沒有時才用內容中的欄位。
Json tagged06(Client& c,const string& path,string& tag){
    auto reply=c.request(path);
    Json doc(cJSON_Parse(reply.body.c_str()),cJSON_Delete);
    if(!doc)throw runtime_error("Invalid Redfish response");
    tag=reply.etag.empty()?field(doc.get(),"@odata.etag"):reply.etag;
    return doc;
}
void readRules06(Client&,Accounts06&);
Config06 addAccount06(Client&,const string&,const Option06&,const string&);
Config06 deleteAccount06(Client&,const string&,const Option06&,const string&);
Config06 readTime06(Client&);
Config06 writeTime06(Client&,const Option06&,const string&);
Config06 readConfig06(Client& c,const string& user,int area){
    if(area==3)return readTime06(c);
    Config06 out;
    if(area==0){
        auto sys=members06(c,"/redfish/v1/Systems",1).front();
        auto host=c.get(sys);
        out.title="BIOS   /   "+field(host.get(),"BiosVersion");
        auto path=ref06(prop06(host.get(),"Bios"));
        if(path!=sys+"/Bios")throw runtime_error("BIOS resource not advertised");
        auto bios=c.get(path);
        auto settings=ref06(prop06(prop06(bios.get(),"@Redfish.Settings"),"SettingsObject"));
        if(settings!=path+"/Settings")throw runtime_error("No standard pending settings");
        auto staged=c.get(settings);
        auto reg=field(bios.get(),"AttributeRegistry");
        if(!regex_match(reg,regex("[A-Za-z0-9_.-]+")))throw runtime_error("Missing BIOS registry");
        auto file=c.get("/redfish/v1/Registries/"+reg);
        string uri=field(cJSON_GetArrayItem(prop06(file.get(),"Location"),0),"Uri");
        if(uri.find("/redfish/v1/Registries/")!=0)throw runtime_error("Unsupported registry location");
        auto schema=c.get(uri);
        cJSON* attr=nullptr;
        auto defs=prop06(prop06(schema.get(),"RegistryEntries"),"Attributes");
        cJSON_ArrayForEach(attr,defs){
            string key=field(attr,"AttributeName");
            if(!regex_match(key,regex("[A-Za-z0-9_.-]+"))||field(attr,"Type")!="Enumeration"||
               !cJSON_IsFalse(prop06(attr,"ReadOnly"))||cJSON_IsTrue(prop06(attr,"Hidden"))||
               cJSON_IsTrue(prop06(attr,"GrayOut"))||cJSON_IsTrue(prop06(attr,"Immutable")))continue;
            Option06 r{key,field(prop06(bios.get(),"Attributes"),key.c_str()),field(prop06(staged.get(),"Attributes"),key.c_str()),
                settings,field(staged.get(),"@odata.etag"),key,"Pending until host restart"};
            cJSON* v=nullptr;
            cJSON_ArrayForEach(v,prop06(attr,"Value")){
                auto name=field(v,"ValueName");
                if(regex_match(name,regex("[A-Za-z0-9_ .+/-]{1,60}")))r.choices.push_back(name);
            }
            if(!r.current.empty()&&!r.choices.empty())out.rows.push_back(r);
        }
    }else if(area==1){
        auto manager=members06(c,"/redfish/v1/Managers",1).front();
        out.title="Management network";
        for(auto path:members06(c,manager+"/EthernetInterfaces",8)){
            auto doc=c.get(path);auto a=doc.get();
            string mac=field(a,"MACAddress"),tag=field(a,"@odata.etag");
            auto ip=prop06(a,"IPv4StaticAddresses");
            auto first=cJSON_GetArrayItem(ip,0);
            auto host=field(a,"HostName");
            if(!host.empty())out.rows.push_back({"Host name",host,"",path,tag,"HostName",mac});
            if(cJSON_IsFalse(prop06(prop06(a,"DHCPv4"),"DHCPEnabled"))&&cJSON_GetArraySize(ip)==1&&
                !field(first,"Address").empty()){
                auto mask=field(first,"SubnetMask"),gateway=field(first,"Gateway");
                out.rows.push_back({"Static IPv4",field(first,"Address"),"",path,tag,"IPv4StaticAddresses",mac+"   "+mask+"   "+gateway,{mask,gateway}});
            }
        }
    }else if(area==2){
        out.title="Local BMC accounts";
        bool admin=false;
        for(auto path:members06(c,"/redfish/v1/AccountService/Accounts",32)){
            string tag;
            auto account=tagged06(c,path,tag);auto a=account.get();
            string name=field(a,"UserName"),role=field(a,"RoleId");
            if(name.empty()||!cJSON_IsBool(prop06(a,"Enabled")))continue;
            if(name==user&&available06(a))admin=true;
            string state=cJSON_IsTrue(prop06(a,"Enabled"))?"Enabled":"Disabled";
            string info=role+(cJSON_IsTrue(prop06(a,"Locked"))?" / Locked":"");
            Option06 row{name,state,"",path,tag,"Enabled",info};
            if(!sameAccount06(name,user))row.choices={state=="Enabled"?"Disabled":"Enabled"};
            out.rows.push_back(row);
        }
        if(!admin)for(auto& r:out.rows)r.choices.clear();
        else{out.accounts.add=true;readRules06(c,out.accounts);}
    }else throw runtime_error("Invalid configuration area");
    if(out.rows.empty())throw runtime_error("No supported settings");
    return out;
}
Config06 configure06(Client& c,Node node,string user,int area,const Option06& selectedRow,const string& value){
    if(!verifyRoot(node,c.lab))throw runtime_error("Device identity or TLS changed");
    if(area==3&&!value.empty())return writeTime06(c,selectedRow,value);
    if(area==2&&selectedRow.property=="Create")return addAccount06(c,user,selectedRow,value);
    if(area==2&&selectedRow.property=="Delete")return deleteAccount06(c,user,selectedRow,value);
    auto out=readConfig06(c,user,area);
    if(value.empty())return out;
    auto it=find_if(out.rows.begin(),out.rows.end(),[&](auto& r){
        return r.path==selectedRow.path&&r.name==selectedRow.name&&r.property==selectedRow.property;
    });
    if(it==out.rows.end()||it->etag.empty()||it->etag!=selectedRow.etag||it->current!=selectedRow.current||
        it->pending!=selectedRow.pending||it->info!=selectedRow.info||it->choices!=selectedRow.choices)
        throw runtime_error("Settings changed or ETag unavailable. Reload.");
    auto r=*it;
    if(value==(r.pending.empty()?r.current:r.pending))throw runtime_error("No change");
    if(area!=1&&find(r.choices.begin(),r.choices.end(),value)==r.choices.end())
        throw runtime_error(area==2?"Protected account or no other active administrator":"Not allowed by BIOS registry");
    Json body(cJSON_CreateObject(),cJSON_Delete);
    bool changeIP=r.property=="IPv4StaticAddresses";
    if(area==0)cJSON_AddStringToObject(cJSON_AddObjectToObject(body.get(),"Attributes"),r.property.c_str(),value.c_str());
    else if(area==2)cJSON_AddBoolToObject(body.get(),"Enabled",value=="Enabled");
    else if(changeIP){
        if(r.current!=node.endpoint.substr(0,node.endpoint.find(':'))||r.choices.size()!=2||
            r.choices[0].empty()||r.choices[1].empty())throw runtime_error("Only the active static interface can be moved");
        if(c.lab){
            if(value!="127.0.0.2"&&value!="127.0.0.1")throw runtime_error("Lab allows 127.0.0.1 and 127.0.0.2 only");
        }else{
            auto ip=parseScope(value+"/32").first;
            auto old=parseScope(r.current+"/32").first;
            unsigned mask=0;istringstream parts(r.choices[0]);
            for(int i=0;i<4;i++){
                unsigned part;char dot;
                if(!(parts>>part)||part>255||(i<3&&(!(parts>>dot)||dot!='.')))throw runtime_error("Invalid mask");
                mask=(mask<<8)|part;
            }
            if(!mask||(~mask&(~mask+1))||((old^ip)&mask)||ip==(old&mask)||ip==(old|~mask)||value==r.choices[1])
                throw runtime_error("Not a usable host address in the current subnet");
        }
        auto list=cJSON_AddArrayToObject(body.get(),r.property.c_str());auto a=cJSON_CreateObject();
        cJSON_AddItemToArray(list,a);
        cJSON_AddStringToObject(a,"Address",value.c_str());
        cJSON_AddStringToObject(a,"SubnetMask",r.choices[0].c_str());
        cJSON_AddStringToObject(a,"Gateway",r.choices[1].c_str());
    }else{
        if(!regex_match(value,regex("[A-Za-z0-9]([A-Za-z0-9-]{0,38}[A-Za-z0-9])?")))throw runtime_error("Invalid host name");
        cJSON_AddStringToObject(body.get(),"HostName",value.c_str());
    }
    unique_ptr<char,decltype(&cJSON_free)> payload(cJSON_PrintUnformatted(body.get()),cJSON_free);
    if(!payload)throw bad_alloc();
    try{
        c.request(r.path,"PATCH",payload.get(),false,r.etag);
        if(changeIP){
            node.endpoint=value+(c.lab?node.endpoint.substr(node.endpoint.find(':')):"");
            for(int i=0;i<4;i++){
                if(i)this_thread::sleep_for(chrono::milliseconds(500));
                if(verifyRoot(node,c.lab)){
                    out.newEndpoint=node.endpoint;out.result="Verified TLS + UUID. Discover and sign in again.";return out;
                }
            }
            out.result="Unverified address. Inventory unchanged. Check device.";return out;
        }
        auto updated=readConfig06(c,user,area);
        for(auto& entry:updated.rows)if(entry.path==r.path&&entry.property==r.property&&
            entry.name==r.name&&(area==0?entry.pending:entry.current)==value){
            updated.result=area==0?"Verified pending. No reboot sent.":"Verified by readback.";return updated;
        }
        out.result="Accepted, not verified. Reload before retrying.";
    }catch(const exception& e){
        string reason=e.what();
        out.result=reason.find("412")!=string::npos?"Rejected: stale ETag":"Unknown result. Check device before retrying.";
    }
    return out;
}
}
