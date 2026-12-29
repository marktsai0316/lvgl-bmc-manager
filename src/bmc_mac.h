#pragma once
#include "cJSON.h"
#include <algorithm>
#include <cctype>
#include <regex>
#include <string>
#include <vector>
namespace bmcMac {
inline cJSON* item(cJSON* object,const char* key){return cJSON_GetObjectItemCaseSensitive(object,key);}
inline std::string value(cJSON* object,const char* key){
    auto p=cJSON_GetStringValue(item(object,key));
    return p?p:"";
}
// 統一成大寫、冒號分隔。格式不符或全為 0 時為空。
inline std::string normal(std::string text){
    static const std::regex format("([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}");
    if(!std::regex_match(text,format))return {};
    for(auto& c:text)c=c=='-'?':':char(std::toupper((unsigned char)c));
    return text=="00:00:00:00:00:00"?"":text;
}
// 介面回報的 MAC，沒有時改用出廠位址。
inline std::string of(cJSON* port){
    auto mac=normal(value(port,"MACAddress"));
    return mac.empty()?normal(value(port,"PermanentMACAddress")):mac;
}
// 讀取 BMC 的 MAC，固定取自 Manager 的 EthernetInterfaces/eth0。
// 沒有 eth0 時採用目前連線位址所在的介面，無法判斷時列出全部。
// fetch 讀取單一資源，失敗時可回傳空指標以略過該介面。
template<class Fetch>
std::string read(cJSON* manager,std::string link,const std::string& ip,Fetch fetch){
    while(!link.empty()&&link.back()=='/')link.pop_back();
    const auto net=link+"/EthernetInterfaces";
    auto eth0=of(fetch(net+"/eth0").get());
    if(!eth0.empty())return eth0;
    auto uri=value(item(manager,"EthernetInterfaces"),"@odata.id");
    while(!uri.empty()&&uri.back()=='/')uri.pop_back();
    if(uri!=net)return {};
    auto collection=fetch(uri);
    std::vector<std::string> found;
    int left=8;
    cJSON* member=nullptr;
    cJSON_ArrayForEach(member,item(collection.get(),"Members")){
        if(!left--)break;
        auto path=value(member,"@odata.id");
        static const std::regex name("[A-Za-z0-9_~-][A-Za-z0-9_.~-]*/?");
        if(path.find(uri+"/")!=0||!std::regex_match(path.substr(uri.size()+1),name))continue;
        auto port=fetch(path);
        auto mac=of(port.get());
        if(mac.empty())continue;
        cJSON* address=nullptr;
        cJSON_ArrayForEach(address,item(port.get(),"IPv4Addresses"))if(value(address,"Address")==ip)return mac;
        if(std::find(found.begin(),found.end(),mac)==found.end())found.push_back(mac);
    }
    std::string all;
    for(auto& mac:found)all+=(all.empty()?"":" / ")+mac;
    return all;
}
}
