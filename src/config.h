#pragma once
#include <atomic>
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
    long long low=0,high=0,step=1;   // 數字的下限、上限與間隔，或文字的長度範圍，由 BMC 提供
    std::string wire;                // 送出格式和項目種類不同時：number 為選項以數字送出，text 為數字以文字送出
    bool text=false;                 // BIOS 的文字項目
    std::string pattern;             // 文字的格式規則，沒有時為空
    bool secret=false;               // BIOS 密碼，只能設定新值，不讀取也不顯示
    std::string action;              // 變更密碼的動作，沒有時改寫入待生效設定
    std::string old;                 // 變更密碼時輸入的目前密碼，只用於送出
};
inline bool editable06(const Option06& r){return r.number||r.text||r.secret||!r.choices.empty();}
// 輸入欄的上限，較長的文字不能修改。
inline constexpr int textLimit06=120;
// 格式規則由 BMC 提供。只接受沒有群組與分支、可變重複不超過三處的寫法，避免比對時卡住畫面。
inline bool safePattern06(const std::string& pattern){
    if(pattern.size()>200)return false;
    static const std::regex atom(R"((\\[dwsDWS]|\\[^A-Za-z0-9]|\[(\\.|[^\]\\])+\]|[^\\()\[\]{}|*+?^$])([*+?]|\{[0-9]{1,3}(,[0-9]{0,3})?\})?)");
    size_t at=pattern.rfind("^",0)==0?1:0,end=pattern.size();
    if(end>at&&pattern[end-1]=='$'&&(end<2||pattern[end-2]!='\\'))end--;
    int open=0;
    while(at<end){
        std::smatch m;
        if(!std::regex_search(pattern.begin()+at,pattern.begin()+end,m,atom,std::regex_constants::match_continuous))return false;
        auto repeat=m[3].str();
        if(repeat=="*"||repeat=="+"||repeat.find(',')!=std::string::npos)open++;
        at+=m.length();
    }
    if(open>3)return false;
    try{std::regex test(pattern,std::regex::ECMAScript);}catch(const std::regex_error&){return false;}
    return true;
}
inline std::string textProblem06(const Option06& r,const std::string& value){
    if(value.empty()||value.front()==' '||value.back()==' '||value.find_first_not_of(
        " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~")!=std::string::npos)
        return "Use English letters, digits and symbols only, with no space at either end.";
    if((long long)value.size()<r.low||(long long)value.size()>r.high)return "The text length is outside the allowed range.";
    return r.pattern.empty()||(safePattern06(r.pattern)&&std::regex_match(value,std::regex(r.pattern)))?"":"The text does not match the format required by the BMC.";
}
inline std::string secretProblem06(const Option06& r,const std::string& value){
    if(!r.action.empty()&&value==r.old)return "The new password is the same as the current one.";
    auto problem=textProblem06(r,value);
    return problem=="The text length is outside the allowed range."?"The password length is outside the allowed range.":problem;
}
// 密碼無法讀回，只能確認 BMC 是否接受。
inline constexpr const char* secretSent06="The BMC accepted the new password. It cannot be read back. Restart the host, then test it in BIOS setup.";
// 位數上限為 15，超過時 JSON 數字可能失去精確度。
inline std::string numberProblem06(const Option06& r,const std::string& value){
    static const std::regex whole("0|-?[1-9][0-9]{0,14}");
    if(!std::regex_match(value,whole))return "Enter a whole number.";
    auto n=std::strtoll(value.c_str(),nullptr,10);
    if(n<r.low||n>r.high)return "The number is outside the allowed range.";
    return (n-r.low)%r.step?"The number does not match the allowed step.":"";
}
inline std::string valueProblem06(const Option06& r,const std::string& value){return r.text?textProblem06(r,value):numberProblem06(r,value);}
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
    bool keep=false; // 送出後 rows 仍可直接使用
    Accounts06 accounts;
};
using Configure=std::function<Config06(int,Option06,std::string)>;
// 目前執行緒之後送出的要求在 stop 為 true 時中止。只用於讀取，寫入不可中途停止。
void stopReading(const std::atomic_bool* stop);
void backup06(const Target&,int,const Config06&,long long);
