namespace {
void decodeEvent(cJSON* e,string source,EventBatch& out){
    auto id=field(e,"EventId");
    if(id.empty())id=field(e,"Id");
    auto origin=field(cJSON_GetObjectItem(e,"OriginOfCondition"),"@odata.id");
    if(origin.empty())origin=field(e,"SensorNumber");
    string level=field(e,"Severity"),message=field(e,"Message");
    if(level.empty())level=field(e,"MessageSeverity");
    auto when=field(e,"EventTimestamp");
    if(when.empty())when=field(e,"Created");
    auto code=field(e,"MessageId");
    if(message.empty())message=code;
    if(origin.empty())origin=code.empty()?message:code;
    if(level!="Warning"&&level!="Critical"&&level!="OK")level="Info";
    if(id.empty()||message.empty()||out.entries.size()>=512)return;
    out.entries.push_back({id+"|"+when,origin,level,message,source,when});
}
void decodeStream(const string& bytes,EventBatch& out){
    istringstream lines(bytes);string line,data;
    while(getline(lines,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.rfind("data:",0)==0)data+=line.substr(5)+"\n";
        if(!line.empty()||data.empty())continue;
        Json doc(cJSON_Parse(data.c_str()),cJSON_Delete);data.clear();
        if(!doc)continue;
        auto entries=cJSON_GetObjectItem(doc.get(),"Events");
        cJSON* e=nullptr;
        cJSON_ArrayForEach(e,entries)decodeEvent(e,"SSE",out);
    }
}
EventBatch receiveEvents(Client& c,const string& manager,bool stream,bool poll){
    EventBatch out;
    if(stream)try{
        auto svc=c.get("/redfish/v1/EventService");
        auto uri=field(svc.get(),"ServerSentEventUri");
        if(uri.rfind("/redfish/v1/",0)==0&&!cJSON_IsFalse(cJSON_GetObjectItem(svc.get(),"ServiceEnabled"))){
            auto r=c.request(uri,"GET",nullptr,true);
            decodeStream(r.body,out);
            out.stream=true;
        }
    }catch(const exception&){}
    if(poll||!out.stream)try{
        auto prefix=manager+"/LogServices";
        auto logs=c.get(prefix);
        auto list=cJSON_GetObjectItem(logs.get(),"Members");
        if(!cJSON_IsArray(list))return out;
        cJSON* service=nullptr;int services=0;
        cJSON_ArrayForEach(service,list){
            if(++services>4)break;
            auto url=field(service,"@odata.id");
            if(url.find(prefix+"/")!=0)continue;
            auto log=c.get(url);
            auto path=field(cJSON_GetObjectItem(log.get(),"Entries"),"@odata.id");
            if(path.find(url+"/")!=0)continue;
            auto page=c.get(path);
            auto rows=cJSON_GetObjectItem(page.get(),"Members");
            if(!cJSON_IsArray(rows))continue;
            cJSON* row=nullptr;
            cJSON_ArrayForEach(row,rows)decodeEvent(row,"Log",out);
            out.polled=true;
        }
    }catch(const exception&){}
    stable_sort(out.entries.begin(),out.entries.end(),[](auto& a,auto& b){return a.created<b.created;});
    return out;
}
}
