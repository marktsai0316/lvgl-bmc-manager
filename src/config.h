#pragma once
#include <cstdlib>
#include <map>
#include <regex>
#include "power.h"
#include "time_values.h"
struct Option06 {
    std::string name,current,pending,path,etag,property,info;
    std::vector<std::string> choices;
    std::string title; // BIOS 設定的顯示名稱，沒有時使用 name
    std::map<std::string,std::string> labels; // BIOS 選項值的顯示文字
    std::string why;                 // BIOS 設定唯讀的原因
    bool number=false,logical=false; // 送出時使用數字或布林值，其他為文字
    long long low=0,high=0,step=1;   // 數字的下限、上限與間隔，由 BMC 提供
};
inline bool editable06(const Option06& r){return r.number||!r.choices.empty();}
// 位數上限為 15，超過時 JSON 數字可能失去精確度。
inline std::string numberProblem06(const Option06& r,const std::string& value){
    static const std::regex whole("0|-?[1-9][0-9]{0,14}");
    if(!std::regex_match(value,whole))return "Enter a whole number.";
    auto n=std::strtoll(value.c_str(),nullptr,10);
    if(n<r.low||n>r.high)return "The number is outside the allowed range.";
    return (n-r.low)%r.step?"The number does not match the allowed step.":"";
}
// 新增帳號的條件。只有已啟用且未鎖定的管理員可以新增。
struct Accounts06 {
    bool add=false;
    int minimum=8,maximum=20;
    std::vector<std::string> roles;
};
struct Config06 {
    std::string title,result,newEndpoint;
    std::string note; // 只寫入稽核，說明 BIOS 設定為何唯讀
    std::vector<Option06> rows;
    Accounts06 accounts;
};
using Configure=std::function<Config06(int,Option06,std::string)>;
void backup06(const Target&,int,const Config06&,long long);
