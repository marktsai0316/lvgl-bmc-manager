#pragma once
#include "cJSON.h"
#include <regex>
#include <string>
namespace dashboardPower {
inline std::string value(cJSON* object,const char* key){
    auto p=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(object,key));
    return p?p:"";
}
// 回傳唯一一台主機的資源路徑。沒有主機、有多台或連結不符時為空。
template<class Fetch>
std::string locate(cJSON* root,Fetch fetch){
    auto uri=value(cJSON_GetObjectItemCaseSensitive(root,"Systems"),"@odata.id");
    if(uri!="/redfish/v1/Systems"&&uri!="/redfish/v1/Systems/")return {};
    auto collection=fetch(uri);
    auto members=cJSON_GetObjectItemCaseSensitive(collection.get(),"Members");
    auto count=cJSON_GetObjectItemCaseSensitive(collection.get(),"Members@odata.count");
    if(!cJSON_IsArray(members)||cJSON_GetArraySize(members)!=1||
       cJSON_GetObjectItemCaseSensitive(collection.get(),"Members@odata.nextLink")||
       (count&&(!cJSON_IsNumber(count)||count->valuedouble!=1)))return {};
    auto path=value(cJSON_GetArrayItem(members,0),"@odata.id");
    static const std::regex host("/redfish/v1/Systems/[A-Za-z0-9_~-][A-Za-z0-9_.~-]*/?");
    if(!std::regex_match(path,host))return {};
    return path;
}
inline std::string power(cJSON* system){
    auto state=value(system,"PowerState");
    return state=="On"||state=="Off"?state:"";
}
// 識別指示燈：Lit、Blinking 或 Off。其他內容照原樣回傳以便辨識，未提供時為空。新版規格以 LocationIndicatorActive 取代 IndicatorLED。
inline std::string indicator(cJSON* resource){
    auto state=value(resource,"IndicatorLED");
    if(state=="Lit"||state=="Blinking"||state=="Off")return state;
    auto active=cJSON_GetObjectItemCaseSensitive(resource,"LocationIndicatorActive");
    return cJSON_IsBool(active)?cJSON_IsTrue(active)?"Lit":"Off":state.substr(0,32);
}
// 可寫入的指示燈欄位，與 indicator() 讀取的欄位一致。沒有指示燈時為空。
inline std::string indicatorKey(cJSON* resource){
    auto state=value(resource,"IndicatorLED");
    if(state=="Lit"||state=="Blinking"||state=="Off")return "IndicatorLED";
    if(cJSON_IsBool(cJSON_GetObjectItemCaseSensitive(resource,"LocationIndicatorActive")))return "LocationIndicatorActive";
    auto led=cJSON_GetObjectItemCaseSensitive(resource,"IndicatorLED");
    return cJSON_IsString(led)||cJSON_IsNull(led)?"IndicatorLED":"";
}
template<class Fetch>
std::string state(const std::string& path,Fetch fetch){
    auto system=fetch(path);
    return power(system.get());
}
template<class Fetch>
std::string read(cJSON* root,Fetch fetch){
    auto path=locate(root,fetch);
    return path.empty()?"":state(path,fetch);
}
}
