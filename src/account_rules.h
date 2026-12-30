#pragma once
#include "config.h"
#include <algorithm>
#include <cctype>
#include <regex>
// 新增帳號前的檢查，畫面與送出前共用。通過時回傳空字串。
inline bool sameAccount06(const std::string& a,const std::string& b){
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](unsigned char x,unsigned char y){return std::tolower(x)==std::tolower(y);});
}
inline std::string accountProblem06(const Config06& now,const std::string& name,const std::string& password,const std::string& role){
    // IPMI 的帳號上限為 16 字元，超過時部分 BMC 會截斷。
    if(!std::regex_match(name,std::regex("[A-Za-z_][A-Za-z0-9_.-]{0,15}")))
        return "Use 1 to 16 letters, digits, dots, hyphens or underscores. Start with a letter or underscore.";
    for(auto& r:now.rows)if(sameAccount06(r.name,name))return "This account already exists.";
    if(int(password.size())<now.accounts.minimum||int(password.size())>now.accounts.maximum)return "The password length is outside the allowed range.";
    for(unsigned char c:password)if(c<33||c>126)return "Use printable ASCII characters without spaces in the password.";
    if(std::find(now.accounts.roles.begin(),now.accounts.roles.end(),role)==now.accounts.roles.end())return "Choose a role from the list.";
    return "";
}
