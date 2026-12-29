// 逐頁讀取集合。連結離開原集合、重複、超過頁數或數量不足時回傳 false。
template<class Visit>
static bool readMembers(Client& c,const string& collection,Visit visit){
    set<string> visited;
    size_t total=0;
    double expected=0;
    string query;
    while(true){
        if(visited.size()>=32||!visited.insert(query).second)return false;
        auto page=c.get(collection,query);
        auto count=cJSON_GetObjectItemCaseSensitive(page.get(),"Members@odata.count");
        if(cJSON_IsNumber(count))expected=max(expected,count->valuedouble);
        cJSON* item=nullptr;
        cJSON_ArrayForEach(item,cJSON_GetObjectItem(page.get(),"Members")){total++;visit(item);}
        auto next=cJSON_GetObjectItemCaseSensitive(page.get(),"Members@odata.nextLink");
        if(!next||cJSON_IsNull(next))return double(total)>=expected;
        auto text=cJSON_GetStringValue(next);
        if(!text||string(text).rfind(collection+"?",0)!=0)return false;
        query=string(text).substr(collection.size()+1);
        if(!Client::pageQuery(query))return false;
    }
}
// 支援集合內嵌讀值及逐筆資源。缺失值不當作 0。
static Samples collectSensors(Client& c,const string& path){
    Samples out;
    set<string> known;
    auto num=[](cJSON* obj){
        auto v=cJSON_GetObjectItem(obj,"Reading");
        return cJSON_IsNumber(v)?v->valuedouble:double(NAN);
    };
    bool complete=readMembers(c,path,[&](cJSON* item){
        auto link=field(item,"@odata.id");
        if(link.find("/redfish/v1/Chassis/")!=0){out.partial=true;return;}
        auto board=c.get(link);
        if(out.led.empty())out.led=dashboardPower::indicator(board.get());
        auto uri=field(cJSON_GetObjectItem(board.get(),"Sensors"),"@odata.id");
        if(uri.empty()) return;
        bool all=readMembers(c,uri,[&](cJSON* entry){
            string id=field(entry,"@odata.id");
            if(id.find(uri+"/")!=0 || id.size()>126){out.partial=true;return;}
            if(!known.insert(id).second)return;
            Json doc(nullptr,cJSON_Delete);
            auto obj=entry;
            if(!cJSON_GetObjectItem(entry,"Reading")){
                doc=c.get(id);obj=doc.get();
            }
            auto th=cJSON_GetObjectItem(obj,"Thresholds");
            auto threshold=[&](const char* name){return num(cJSON_GetObjectItem(th,name));};
            Sensor s{id,field(obj,"Name"),field(obj,"ReadingUnits"),num(obj)};
            if(s.name.empty()) s.name=field(obj,"Id");
            if(s.unit=="Cel") s.unit="C";
            s.warn=threshold("UpperCaution");s.critical=threshold("UpperCritical");
            s.lowWarn=threshold("LowerCaution");s.lowCritical=threshold("LowerCritical");
            if(isnan(s.warn)&&isnan(s.critical)){
                swap(s.warn,s.lowWarn);swap(s.critical,s.lowCritical);
                s.low=isfinite(s.warn)||isfinite(s.critical);
            }
            auto condition=cJSON_GetObjectItem(obj,"Status");
            auto status=field(condition,"State"),health=field(condition,"Health");
            bool limited=isfinite(s.warn)||isfinite(s.critical)||isfinite(s.lowWarn)||isfinite(s.lowCritical);
            if(status=="Absent"||status=="Disabled")s.fixed=status;
            else if(isfinite(s.value)&&s.unit.empty()&&field(obj,"ReadingType").empty()&&!cJSON_IsObject(th))
                s.fixed="Code"; // 沒有單位、類型及門檻的數字是狀態代碼。
            else if(!isfinite(s.value)&&s.unit.empty()&&field(obj,"ReadingType").empty()&&!limited)
                // 機殼入侵等狀態型感測器沒有讀值，只有 BMC 回報異常時才影響健康。
                s.fixed=health=="Warning"||health=="Critical"?health:"Code";
            out.push_back(s);
        });
        if(!all)out.partial=true;
    });
    if(!complete)out.partial=true;
    if(out.empty()) throw runtime_error("No supported chassis sensors");
    return out;
}
