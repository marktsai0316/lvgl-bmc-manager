#pragma once
#include "power.h"
#include "time_values.h"
struct Option06 {
    std::string name,current,pending,path,etag,property,info;
    std::vector<std::string> choices;
};
// 新增帳號的條件。只有已啟用且未鎖定的管理員可以新增。
struct Accounts06 {
    bool add=false;
    int minimum=8,maximum=20;
    std::vector<std::string> roles;
};
struct Config06 {
    std::string title,result,newEndpoint;
    std::vector<Option06> rows;
    Accounts06 accounts;
};
using Configure=std::function<Config06(int,Option06,std::string)>;
void backup06(const Target&,int,const Config06&,long long);
