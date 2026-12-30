#pragma once
#include <memory>
#include <filesystem>
#include <atomic>
#include "power.h"
struct Notice {
    std::string key,origin,level,message,source,created;
};
struct EventBatch {
    std::vector<Notice> entries;
    bool stream=false,polled=false;
};
using EventReader=std::function<EventBatch(bool,bool)>;
void eventTables();
LogRows recentAlerts111();
bool saveNotice(const std::string&,const Notice&,long long);
std::string lastLevel(const std::string&,const std::string&);
// 最後的 UUID 只查單一裝置，空白為全部。
LogRows eventRows(std::string,std::string,std::string,long long,int,int,std::string={});
int eventCount(std::string,std::string,std::string,long long,std::string={});
void acknowledge(const std::string&);
long long newestEvent();
int clearEvents(std::string,std::string,std::string,long long,long long,std::string={});
void cleanEvents(long long);
void bindNotificationWindow(unsigned);
// 系統的開啟檔案視窗。在背景執行，不影響主畫面的輪詢。不支援時回傳空指標。
struct FilePick {
    std::atomic_bool done{false};
    std::filesystem::path path; // done 之後才可讀取，取消時為空
};
std::shared_ptr<FilePick> chooseFile();
void desktopNotice(const std::string&,bool);
// Windows 專注輔助是否開啟。開啟時通知只收進通知中心，不會跳出。
bool quietNotices();
void closeNotifications();
bool startup113(bool,bool);
void minimize113();
void allowIme(bool);
std::string imeComposition();
bool externalEnabled();
bool deliverNotice(std::string,bool);
