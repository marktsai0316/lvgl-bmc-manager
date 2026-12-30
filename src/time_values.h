#pragma once
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>
// 時間設定的格式檢查，畫面與寫入前都使用同一份規則。
// ISO 8601 轉成 UTC 秒數，沒有時區的內容不接受。
inline bool parseTime06(const std::string& text,long long& seconds){
    static const std::regex form(R"((\d{4})-(\d\d)-(\d\d)T(\d\d):(\d\d):(\d\d)(\.\d+)?(Z|([+-])(\d\d):(\d\d)))");
    std::smatch m;
    if(!std::regex_match(text,m,form))return false;
    long long y=std::stoi(m[1]),month=std::stoi(m[2]),day=std::stoi(m[3]);
    if(month<1||month>12||day<1||day>31)return false;
    y-=month<=2;
    long long era=y/400,yoe=y-era*400,doy=(153*(month+(month>2?-3:9))+2)/5+day-1;
    seconds=(era*146097+yoe*365+yoe/4-yoe/100+doy-719468)*86400+std::stoi(m[4])*3600+std::stoi(m[5])*60+std::stoi(m[6]);
    if(m[8]!="Z")seconds-=(m[9]=="-"?-1:1)*(std::stoi(m[10])*3600+std::stoi(m[11])*60);
    return true;
}
inline std::string offsetValue06(const std::string& text){
    static const std::regex form("([+-]?)(\\d{1,2})(?::?([0-5]\\d))?");
    std::smatch m;
    if(text=="Z")return "+00:00";
    if(!std::regex_match(text,m,form))throw std::runtime_error("Enter a UTC offset such as +08:00");
    int minutes=std::stoi(m[2])*60+(m[3].matched?std::stoi(m[3]):0);
    bool west=m[1]=="-"&&minutes;
    if(minutes>(west?12*60:14*60))throw std::runtime_error("Enter a UTC offset such as +08:00");
    char out[8];
    std::snprintf(out,sizeof out,"%c%02d:%02d",west?'-':'+',minutes/60%100,minutes%60);
    return out;
}
inline std::vector<std::string> splitServers06(const std::string& text){
    // 名稱、IPv4 或 IPv6，以逗號或空白分隔。
    static const std::regex host("[A-Za-z0-9]([A-Za-z0-9.-]{0,251}[A-Za-z0-9])?|[0-9A-Fa-f:]{2,39}");
    std::vector<std::string> all;
    std::string name;
    for(char c:text+","){
        if(c!=','&&c!=' '){name+=c;continue;}
        if(name.empty())continue;
        if(!std::regex_match(name,host)||name.find("..")!=std::string::npos)throw std::runtime_error("Invalid NTP server name");
        if(std::find(all.begin(),all.end(),name)==all.end())all.push_back(name);
        name.clear();
    }
    if(all.empty()||all.size()>8)throw std::runtime_error("Enter 1 to 8 NTP servers separated by commas");
    return all;
}
inline std::string timeValue06(const std::string& property,const std::string& text){
    if(property=="DateTimeLocalOffset")return offsetValue06(text);
    if(property=="NTPServers"){
        std::string all;
        for(auto& name:splitServers06(text))all+=(all.empty()?"":", ")+name;
        return all;
    }
    if(property=="TimeZoneName"){
        if(!std::regex_match(text,std::regex("[A-Za-z0-9][A-Za-z0-9_+/-]{0,63}")))throw std::runtime_error("Enter a time zone name such as Asia/Taipei");
        return text;
    }
    if(property=="ProtocolEnabled"&&(text=="Enabled"||text=="Disabled"))return text;
    throw std::runtime_error("Unsupported time setting");
}
// BMC 可能以不同寫法回報同一個值，例如 -00:00 與 +00:00。
inline bool sameTime06(const std::string& property,const std::string& wanted,const std::string& current){
    try{return timeValue06(property,wanted)==timeValue06(property,current);}
    catch(const std::exception&){return wanted==current;}
}
// 送出時才換算成這台電腦的時間，避免確認期間產生落差。
inline const char hostClock06[]="This computer's time";
// 沿用 BMC 回報的時區寫法。
inline std::string zoneSuffix06(const std::string& current){
    if(!current.empty()&&current.back()=='Z')return "Z";
    long long seconds=0;
    return parseTime06(current,seconds)?current.substr(current.size()-6):"+00:00";
}
inline std::string isoTime06(long long seconds,const std::string& zone){
    if(zone!="Z")seconds+=(zone[0]=='-'?-1:1)*(std::stoi(zone.substr(1,2))*3600+std::stoi(zone.substr(4,2))*60);
    time_t shifted=time_t(seconds);
    tm parts=*gmtime(&shifted);
    char out[32];
    std::snprintf(out,sizeof out,"%04d-%02d-%02dT%02d:%02d:%02d",(parts.tm_year+1900)%10000,parts.tm_mon+1,parts.tm_mday,parts.tm_hour,parts.tm_min,parts.tm_sec);
    return out+zone;
}
// 省略時區時使用 BMC 的時區。以換算後的結果核對，排除 2 月 30 日或 25 時。
inline std::string clockValue06(const std::string& text,const std::string& current){
    static const std::regex form(R"((20\d\d-\d\d-\d\d)[T ](\d\d:\d\d)(:\d\d)?(Z|[+-]\d\d:\d\d)?)");
    std::smatch m;
    long long seconds=0;
    auto zone=zoneSuffix06(current);
    if(text==hostClock06)return isoTime06(time(nullptr),zone);
    if(std::regex_match(text,m,form)){
        auto typed=m[4].matched?m[4].str():zone;
        auto full=m[1].str()+"T"+m[2].str()+(m[3].matched?m[3].str():":00")+typed;
        if(parseTime06(full,seconds)&&isoTime06(seconds,typed)==full)return isoTime06(seconds,zone);
    }
    throw std::runtime_error("Enter the time as YYYY-MM-DD HH:MM:SS");
}
// 這台電腦目前的時區。
inline std::string localOffset06(){
    time_t now=time(nullptr);
    tm local=*localtime(&now),utc=*gmtime(&now);
    utc.tm_isdst=local.tm_isdst;
    long minutes=long(difftime(mktime(&local),mktime(&utc)))/60;
    char out[16];
    std::snprintf(out,sizeof out,"%c%02ld:%02ld",minutes<0?'-':'+',std::labs(minutes)/60,std::labs(minutes)%60);
    return out;
}
