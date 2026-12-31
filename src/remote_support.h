#pragma once
#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
// BMC 以標準 Redfish 回報的遠端功能。只用於顯示，不寫入資料庫。
namespace rc {
struct Feature {
    std::string state="Not reported",detail;
};
// 單次開機的目前設定。path 是可以寫入的資源，讀不到主機時為空。
struct Boot {
    std::string path,enabled,target,mode;
    std::vector<std::string> options;
};
struct Report {
    Feature console,media,boot;
    Boot once;
    Feature serial; // 序列主控台（SOL）
    std::string services; // BMC 已啟用的連線服務與埠號，不代表能連到主機的序列主控台
};
using Read=std::function<Report(const std::atomic_bool&)>;
struct BootResult {
    std::string result;
    Boot now;
};
using SetBoot=std::function<BootResult(const Boot&,const std::string&)>;
// 開放設定的來源。UefiBootNext 等需要另外指定項目的不在此列。
inline const std::vector<std::string> choices={"Pxe","Cd","Usb","Hdd","BiosSetup"};
inline bool has(const std::vector<std::string>& all,const std::string& s){return std::find(all.begin(),all.end(),s)!=all.end();}
// 送出前的檢查，可以送出時為空。choice 為 Disabled 時清除單次開機。
inline std::string refuse(const Boot& now,const Boot& seen,const std::string& choice){
    if(now.path.empty()||now.path!=seen.path)return "Skipped: unsupported";
    if(now.enabled!=seen.enabled||now.target!=seen.target)return "Skipped: state changed";
    if(now.enabled=="Continuous")return "Skipped: permanent override";
    if(choice=="Disabled")return now.enabled=="Once"?"":"Skipped: already set";
    if(!has(choices,choice)||!has(now.options,choice))return "Skipped: unsupported";
    return now.enabled=="Once"&&now.target==choice?"Skipped: already set":"";
}
}
