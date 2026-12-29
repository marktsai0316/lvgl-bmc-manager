// 設定主機的識別指示燈。先寫主機資源，讀回未改變時才改寫同一台主機的機箱，各送一次。
// 部分 BMC 的主機資源可以讀取指示燈，但只有機箱允許寫入。是否生效一律以主機資源讀回為準。
static string ledBody(cJSON* resource,const string& wanted){
    auto key=dashboardPower::indicatorKey(resource);
    bool flag=key=="LocationIndicatorActive"; // 只能開或關
    if(key.empty()||(flag&&wanted=="Blinking"))return "";
    auto allowed=cJSON_GetObjectItemCaseSensitive(resource,(key+"@Redfish.AllowableValues").c_str());
    if(!flag&&cJSON_IsArray(allowed)){
        bool listed=false;
        cJSON* item=nullptr;
        cJSON_ArrayForEach(item,allowed)if(cJSON_IsString(item)&&wanted==item->valuestring)listed=true;
        if(!listed)return "";
    }
    return "{\""+key+"\":"+(flag?wanted=="Lit"?"true":"false":"\""+wanted+"\"")+"}";
}
// 主機所屬的機箱。有多個時只採用與主機同名的一個，無法判斷時為空。
static string ledChassis(Client& c,cJSON* system,const string& host){
    auto name=[](string path){
        if(!path.empty()&&path.back()=='/')path.pop_back();
        return path.substr(path.rfind('/')+1);
    };
    auto pick=[&](cJSON* list){
        string only,same;
        cJSON* item=nullptr;
        cJSON_ArrayForEach(item,list){
            auto path=field(item,"@odata.id");
            if(!regex_match(path,regex("/redfish/v1/Chassis/[A-Za-z0-9_~-][A-Za-z0-9_.~-]*/?")))continue;
            only=path;
            if(name(path)==name(host))same=path;
        }
        return cJSON_GetArraySize(list)==1?only:same;
    };
    auto linked=cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(system,"Links"),"Chassis");
    if(cJSON_GetArraySize(linked)>0)return pick(linked);
    auto root=c.get("/redfish/v1/");
    auto all=c.get(field(cJSON_GetObjectItemCaseSensitive(root.get(),"Chassis"),"@odata.id"));
    return pick(cJSON_GetObjectItemCaseSensitive(all.get(),"Members"));
}
static PowerResult ledRequest(Client& c,const Node& node,const string& host,const string& wanted){
    string before,current,why;
    bool sent=false,accepted=false,lost=false;
    // 送出一次並記下原因。拒絕存取時往外拋出，不改試其他資源。
    auto write=[&](const char* place,const string& path,cJSON* resource,const string& etag,const string& body){
        if(!why.empty())why+=", ";
        why+=place;
        sent=true;
        try{
            c.request(path,"PATCH",body.c_str(),false,etag.empty()?field(resource,"@odata.etag"):etag);
            accepted=true;why+=" accepted";
        }catch(const RequestError& e){
            lost=lost||e.detail.rfind("connection",0)==0;
            why+=" "+e.detail;
        }catch(const Unreachable11&){lost=true;why+=" timeout";}
    };
    // 連線中斷時指令仍可能已生效，所以失敗後也要讀回。
    auto settled=[&]{
        current.clear();
        for(int i=0;i<6;i++){
            if(i)this_thread::sleep_for(chrono::milliseconds(500));
            try{
                auto after=c.get(host);
                current=dashboardPower::indicator(after.get());
            }catch(const Unreachable11&){return false;}
            catch(const RequestError&){continue;}
            if(current==wanted)return true;
            if(!accepted&&!lost)break;
        }
        return false;
    };
    auto verified=[&]{
        // 直接成功時不需要原因，其餘保留經過。
        return PowerResult{"Verified: "+(before.empty()?string("Unknown"):before)+" > "+current+(why=="Systems accepted"?"":" ("+why+")"),current};
    };
    try{
        if(wanted!="Lit"&&wanted!="Blinking"&&wanted!="Off")return {"Skipped: invalid state",{}};
        if(host.empty())return {"Skipped: unsupported",{}};
        if(!verifyRoot(node,c.lab))return {"Skipped: identity or TLS",{}};
        auto reply=c.request(host);
        Json system(cJSON_Parse(reply.body.c_str()),cJSON_Delete);
        if(!system)throw runtime_error("Invalid Redfish response");
        before=dashboardPower::indicator(system.get());
        auto body=ledBody(system.get(),wanted);
        if(body.empty())return {"Skipped: unsupported",before};
        if(before==wanted)return {"Skipped: already set",before};
        write("Systems",host,system.get(),reply.etag,body);
        if(settled())return verified();
        // 讀不到主機狀態時不再送出。
        if(!current.empty())try{
            auto path=ledChassis(c,system.get(),host);
            if(!path.empty()){
                auto answer=c.request(path);
                Json chassis(cJSON_Parse(answer.body.c_str()),cJSON_Delete);
                body=ledBody(chassis.get(),wanted);
                if(!body.empty()&&dashboardPower::indicator(chassis.get())!=wanted){
                    write("Chassis",path,chassis.get(),answer.etag,body);
                    if(settled())return verified();
                }
            }
        }catch(const RequestError&){}
        catch(const Unreachable11&){}
        return {(accepted?"Accepted: not verified, ":lost||current.empty()?"Unknown: ":"Rejected: ")+why,current};
    }catch(const exception& e){
        if(string(e.what()).find("denied")!=string::npos)return {"Rejected: access denied",current};
        return {sent?"Unknown: "+why:"Skipped: preflight failed",current};
    }
}
