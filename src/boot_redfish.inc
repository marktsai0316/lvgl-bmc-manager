// 單次開機。只改 BootSourceOverrideEnabled 與 BootSourceOverrideTarget，不改開機模式，也不重新啟動主機。
static void bootWords(cJSON* list,vector<string>& all){
    // 只接受列舉值，不顯示 BMC 的自由文字。
    static const regex word("[A-Za-z0-9_.-]{1,32}");
    cJSON* e=nullptr;
    if(cJSON_IsArray(list))cJSON_ArrayForEach(e,list){
        auto s=cJSON_GetStringValue(e);
        if(s&&all.size()<16&&string(s)!="None"&&regex_match(s,word)&&!rc::has(all,s))all.push_back(s);
    }
}
static rc::Boot readBoot(Client& c,const string& host,string* tag=nullptr){
    auto item=[](cJSON* obj,const char* key){return cJSON_GetObjectItemCaseSensitive(obj,key);};
    rc::Boot out;
    auto load=[&](const string& path){
        auto reply=c.request(path);
        Json doc(cJSON_Parse(reply.body.c_str()),cJSON_Delete);
        if(!doc)throw runtime_error("Invalid Redfish response");
        auto boot=item(doc.get(),"Boot");
        if(!cJSON_IsObject(boot))return doc;
        vector<string> found,modes;
        bootWords(item(boot,"BootSourceOverrideTarget@Redfish.AllowableValues"),found);
        bootWords(item(boot,"BootSourceOverrideEnabled@Redfish.AllowableValues"),modes);
        // 列出的模式不含單次時不能使用。
        if(!modes.empty()&&!rc::has(modes,"Once"))found.clear();
        if(out.path.empty()||!found.empty()){
            out={path,field(boot,"BootSourceOverrideEnabled"),field(boot,"BootSourceOverrideTarget"),field(boot,"BootSourceOverrideMode"),found};
            if(tag)*tag=reply.etag.empty()?field(doc.get(),"@odata.etag"):reply.etag;
        }
        return doc;
    };
    auto system=load(host);
    // 部分 BMC 只在待生效設定列出來源，這時讀寫都使用該資源。
    if(out.options.empty()){
        auto path=field(item(item(system.get(),"@Redfish.Settings"),"SettingsObject"),"@odata.id");
        auto base=host.back()=='/'?host:host+"/";
        if(path.rfind(base,0)==0&&regex_match(path.substr(base.size()),regex("[A-Za-z0-9_~-]+/?")))
            try{load(path);}catch(const RequestError& e){if(e.detail.rfind("HTTP 404",0))throw;}
    }
    return out;
}
static rc::BootResult writeBoot(Client& c,const Node& node,const string& host,const rc::Boot& seen,const string& choice){
    rc::Boot now;
    string why;
    bool sent=false,accepted=false;
    try{
        if(host.empty())return {"Skipped: unsupported",{}};
        if(!verifyRoot(node,c.lab))return {"Skipped: identity or TLS",{}};
        const bool off=choice=="Disabled";
        const string body=off?R"({"Boot":{"BootSourceOverrideEnabled":"Disabled"}})":
            R"({"Boot":{"BootSourceOverrideEnabled":"Once","BootSourceOverrideTarget":")"+choice+R"("}})";
        string before;
        for(int attempt=0;;attempt++){
            string tag;
            now=readBoot(c,host,&tag);
            auto refused=rc::refuse(now,seen,choice);
            if(!refused.empty())return {refused,now};
            before=now.enabled=="Once"?"Once "+now.target:now.enabled.empty()?"Unknown":now.enabled;
            sent=true;
            try{c.request(now.path,"PATCH",body.c_str(),false,tag);accepted=true;break;}
            catch(const RequestError& e){
                // 412 表示沒有寫入。重新讀取，原值未變時再送一次。
                if(!attempt&&e.detail.rfind("HTTP 412",0)==0)continue;
                if(e.detail.rfind("HTTP 4",0)==0)return {"Rejected: "+e.detail,now};
                why=e.detail;break;
            }catch(const Denied& e){return {"Rejected: "+e.detail,now};}
            catch(const Unreachable11&){why="timeout";break;}
        }
        // 連線中斷時指令仍可能已生效，所以失敗後也要讀回。
        for(int i=0;i<8;i++){
            if(i)this_thread::sleep_for(chrono::milliseconds(500));
            try{now=readBoot(c,host);}
            catch(const RequestError&){continue;}
            catch(const Unreachable11&){continue;}
            if(off?now.enabled=="Disabled":now.enabled=="Once"&&now.target==choice)
                return {"Verified: "+before+" > "+(off?now.enabled:"Once "+now.target)+(why.empty()?"":" ("+why+")"),now};
        }
        return {accepted?"Accepted: not verified":"Unknown: "+why,now};
    }catch(const exception& e){return {sent?"Unknown: "+string(e.what()):"Skipped: preflight failed",now};}
}
