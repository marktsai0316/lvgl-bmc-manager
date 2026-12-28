#pragma once
#include <algorithm>
#include <new>
// 離線建置可選用既有 libcurl DLL，只使用公開的 easy API。
#ifdef CURL_RUNTIME_ONLY
extern "C" {
struct curl_easyoption { const char *name; int id, type; unsigned flags; };
const curl_easyoption* curl_easy_option_by_name(const char*);
int curl_global_init(long);
void curl_global_cleanup();
void* curl_easy_init();
int curl_easy_setopt(void*,int,...);
int curl_easy_perform(void*);
int curl_easy_getinfo(void*,int,...);
struct curl_slist {char* data;curl_slist* next;};
struct curl_certinfo {int num_of_certs;curl_slist** certinfo;};
curl_slist* curl_slist_append(curl_slist*,const char*);
void curl_slist_free_all(curl_slist*);
void curl_easy_cleanup(void*);
}
constexpr int CURLINFO_CERTINFO=0x400000+34;
#else
#include <curl/curl.h>
#include <curl/options.h>
#endif
#include <cstdlib>
#include <memory>
#include <regex>
#include <string>
#include "trust.h"

// 憑證未列出 BMC 位址時，以 BMC_TLS_NAMES="位址=憑證名稱,..." 指定要核對的名稱。
// 連線仍直接送往原位址，憑證鏈與名稱檢查都不關閉。格式不符的項目不生效。
struct TlsRoute {
    std::string authority; // 用於網址與憑證核對
    std::string pin; // 已確認的公鑰，存在時取代憑證鏈與名稱檢查
    std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> connect{nullptr,curl_slist_free_all};
};
inline TlsRoute tlsRoute(const std::string& endpoint){
    TlsRoute out;
    out.authority=endpoint;
    out.pin=trust::find(endpoint).pin;
    if(!out.pin.empty()) return out;
    auto names=std::getenv("BMC_TLS_NAMES");
    if(!names) return out;
    auto colon=endpoint.find(':');
    std::string host=endpoint.substr(0,colon),port=colon==std::string::npos?"443":endpoint.substr(colon+1),list=names;
    static const std::regex name("[A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?");
    for(size_t at=0;at<=list.size();){
        auto end=std::min(list.find(',',at),list.size());
        auto item=list.substr(at,end-at);
        at=end+1;
        if(item.compare(0,host.size()+1,host+"=")) continue;
        auto target=item.substr(host.size()+1);
        if(!std::regex_match(target,name)) continue;
        out.connect.reset(curl_slist_append(nullptr,(target+":"+port+":"+host+":"+port).c_str()));
        if(!out.connect) throw std::bad_alloc();
        out.authority=target+":"+port;
        break;
    }
    return out;
}

