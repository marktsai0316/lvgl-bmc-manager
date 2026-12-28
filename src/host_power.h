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
