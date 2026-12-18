// 支援集合內嵌讀值及逐筆資源。缺失值不當作 0。
static Samples collectSensors(Client& c,const string& path){
    Samples out;
    auto chassis=c.get(path);
    auto num=[](cJSON* obj){
        auto v=cJSON_GetObjectItem(obj,"Reading");
        return cJSON_IsNumber(v)?v->valuedouble:double(NAN);
    };
    cJSON *item=nullptr;
    cJSON_ArrayForEach(item,cJSON_GetObjectItem(chassis.get(),"Members")){
        auto link=field(item,"@odata.id");
        if(link.find("/redfish/v1/Chassis/")!=0) continue;
        auto board=c.get(link);
        auto uri=field(cJSON_GetObjectItem(board.get(),"Sensors"),"@odata.id");
        if(uri.empty()) continue;
        auto group=c.get(uri);
        cJSON* entry=nullptr;
        cJSON_ArrayForEach(entry,cJSON_GetObjectItem(group.get(),"Members")){
            string id=field(entry,"@odata.id");
            if(id.find(uri+"/")!=0 || id.size()>126) continue;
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
            if(isnan(s.warn)&&isnan(s.critical)){
                s.warn=threshold("LowerCaution");s.critical=threshold("LowerCritical");
                s.low=isfinite(s.warn)||isfinite(s.critical);
            }
            out.push_back(s);
        }
    }
    if(out.empty()) throw runtime_error("No supported chassis sensors");
    return out;
}
