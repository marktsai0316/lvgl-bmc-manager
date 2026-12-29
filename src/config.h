#pragma once
#include "power.h"
#include "time_values.h"
struct Option06 {
    std::string name,current,pending,path,etag,property,info;
    std::vector<std::string> choices;
};
struct Config06 {
    std::string title,result,newEndpoint;
    std::vector<Option06> rows;
};
using Configure=std::function<Config06(int,Option06,std::string)>;
void backup06(const Target&,int,const Config06&,long long);
