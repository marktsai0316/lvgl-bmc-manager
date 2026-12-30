#pragma once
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
#include <memory>
