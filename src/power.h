#pragma once
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <ctime>
#include <cstdint>
struct PowerResult {
    std::string result, state;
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
LogRows powerLogs(int);
inline const std::vector<std::string> actions={"On","GracefulShutdown","GracefulRestart","ForceOff","ForceRestart","PowerCycle","Nmi","BMC Reset"};
