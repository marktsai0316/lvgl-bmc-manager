#pragma once
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <ctime>
#include <cstdint>
struct PowerResult {
    std::string result, state;
    std::string mark={}; // LastResetTime，用於確認重新啟動。BMC 不一定提供
};
using PowerCall=std::function<PowerResult(const std::string&)>;
struct Assignment {std::string group,tags;};
struct Target {std::string uuid,endpoint,account;};
struct Schedule {
    long long id=0;
    std::string action;
    std::vector<Target> targets;
    time_t due=0;
    int repeat=0,gap=5;
    bool enabled=true;
};
using Groups=std::map<std::string,Assignment>;
using Plans=std::map<long long,Schedule>;
using LogRows=std::vector<std::vector<std::string>>;
void powerTables();
Groups getGroups();
void assignGroup(const std::string&,const Assignment&);
void moveGroup(const std::string&,const std::string&);
Plans loadPlans();
void savePlan(const Schedule&);
void removePlan(long long);
void logPower(long long,const Target&,const std::string&,const std::string&);
// 稽核清單的篩選條件，空白或 0 表示不限。outcome 為結果分類，since 為秒。
struct AuditFilter {
    std::string device,group,outcome;
    long long since=0;
};
LogRows powerLogs(int offset,const AuditFilter& ={},int count=9); // count 為 -1 時讀取全部
int powerLogCount(const AuditFilter& ={});
inline const std::vector<std::string> actions={"On","GracefulShutdown","GracefulRestart","ForceOff","ForceRestart","PowerCycle","Nmi","BMC Reset"};
