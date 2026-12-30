namespace {
// 事件訊息可能很長，不套用一般欄位的長度限制。截斷時不切開多位元組字元。
string eventText(cJSON* e){
    auto p=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(e,"Message"));
    string s=p?p:"";
    if(s.size()<=4096)return s;
    size_t n=4096;
    while(n&&(static_cast<unsigned char>(s[n])&192)==128)n--;
    return s.substr(0,n);
}
void decodeEvent(cJSON* e,string source,EventBatch& out){
    auto id=field(e,"EventId");
    if(id.empty())id=field(e,"Id");
    auto origin=field(cJSON_GetObjectItem(e,"OriginOfCondition"),"@odata.id");
    if(origin.empty())origin=field(e,"SensorNumber");
    string level=field(e,"Severity"),message=eventText(e);
    if(level.empty())level=field(e,"MessageSeverity");
    auto when=field(e,"EventTimestamp");
    if(when.empty())when=field(e,"Created");
    auto code=field(e,"MessageId");
    if(message.empty())message=code;
    if(origin.empty())origin=code.empty()?field(e,"Message"):code;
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
// 記住日誌讀到哪一頁。日誌會持續增加，每次都從頭讀會加重 BMC 負擔。
struct LogMark {
    double count=0;
    string query;
};
// 每次讀第一頁與上次最後一頁之後的內容，兩種排序都能取得新紀錄。筆數較多時分次補齊。
void readLog(Client& c,const string& path,LogMark& mark,EventBatch& out){
    double count=0;
    auto take=[&](const string& query,bool& valid){
        auto page=c.get(path,query);
        auto rows=cJSON_GetObjectItemCaseSensitive(page.get(),"Members");
        valid=cJSON_IsArray(rows);
        cJSON* row=nullptr;
        cJSON_ArrayForEach(row,rows)decodeEvent(row,"Log",out);
        auto total=cJSON_GetObjectItemCaseSensitive(page.get(),"Members@odata.count");
        if(cJSON_IsNumber(total))count=total->valuedouble;
        auto next=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(page.get(),"Members@odata.nextLink"));
        string link=next?next:"";
        if(link.rfind(path+"?",0)!=0)return string();
        link.erase(0,path.size()+1);
        return Client::pageQuery(link)?link:string();
    };
    bool valid=false;
    auto query=take("",valid);
    if(!valid)return;
    out.polled=true;
    if(count<mark.count)mark={}; // 日誌已清除，重新讀取
    if(!query.empty()&&!mark.query.empty())query=mark.query;
    set<string> visited;
    try{
        while(!query.empty()&&visited.size()<32&&visited.insert(query).second){
            auto next=take(query,valid);
            if(!valid)break;
            mark.query=query;
            query=next;
            if(out.entries.size()>=200){if(!next.empty())mark.query=next;break;}
        }
        mark.count=count;
    }catch(const RequestError&){mark={};throw;}
}
EventBatch receiveEvents(Client& c,const string& manager,bool stream,bool poll,map<string,LogMark>& marks){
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
            readLog(c,path,marks[path],out);
        }
    }catch(const exception&){}
    stable_sort(out.entries.begin(),out.entries.end(),[](auto& a,auto& b){return a.created<b.created;});
    return out;
}
}
