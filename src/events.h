#pragma once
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
LogRows eventRows(std::string,std::string,std::string,long long,int,int);
int eventCount(std::string,std::string,std::string,long long);
void acknowledge(const std::string&);
void cleanEvents(long long);
void bindNotificationWindow(unsigned);
void desktopNotice(const std::string&,bool);
void closeNotifications();
bool startup113(bool,bool);
void minimize113();
void allowIme(bool);
std::string imeComposition();
bool externalEnabled();
bool deliverNotice(std::string,bool);
