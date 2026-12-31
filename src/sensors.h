#pragma once
#include <stdexcept>
#include <vector>
#include <array>
#include <string>
// what() 供畫面顯示，detail 記下錯誤碼與路徑，寫入稽核。
struct Unreachable11:std::runtime_error {
    std::string detail;
    Unreachable11(const std::string& text,const std::string& more=""):std::runtime_error(text),detail(more){}
};
// retry 表示登入仍有效，可以略過這一輪後繼續取樣。renewed 表示登入已失效，但已自動重新登入。
struct SampleError:std::runtime_error {
    std::string detail;
    bool retry;
    bool renewed;
    SampleError(const std::string& text,const std::string& more,bool again,bool fresh=false):
        std::runtime_error(text),detail(more),retry(again),renewed(fresh){}
};
// 登入結束時中止等待中的取樣，不算錯誤。
struct SampleHalted:std::runtime_error {
    SampleHalted():std::runtime_error("Monitoring stopped"){}
};
#include <functional>
#include <cmath>
#include <limits>
struct Sensor {
    std::string id,name,unit;
    double value=NAN,warn=NAN,critical=NAN;
    bool low=false;
    // 同時公告上下限時，warn 與 critical 為上限，以下兩欄為下限。
    double lowWarn=NAN,lowCritical=NAN;
    // 非空時直接採用：Absent、Disabled、Code，或已儲存讀值當時的狀態。
    std::string fixed={};
    bool inactive() const {return fixed=="Absent"||fixed=="Disabled";}
    // 未安裝、停用與狀態代碼不是量測值，不參與門檻及健康判斷。
    bool measured() const {return !inactive()&&fixed!="Code";}
    std::string state() const {
        if(!fixed.empty()) return fixed;
        if(!std::isfinite(value)) return "Unknown";
        if((low?value<=critical:value>=critical)||value<=lowCritical) return "Critical";
        if((low?value<=warn:value>=warn)||value<=lowWarn) return "Warning";
        return "OK";
    }
};
struct Samples:std::vector<Sensor> {
    using std::vector<Sensor>::vector;
    // BMC 公告的集合未能完整讀取。
    bool partial=false;
    // 這批讀值的儲存時間，Unix 毫秒。0 表示尚未儲存。
    long long taken=0;
    // 同一輪讀到的主機電源，On 或 Off。讀不到或過渡中為空。
    std::string power;
    // 同一輪讀到的識別指示燈，通常是 Lit、Blinking 或 Off。讀不到時為空。
    std::string led;
};
// 清單預設略過未安裝與停用的感測器。沒有其他感測器時仍全部列出。
inline std::vector<size_t> listedSensors(const Samples& all,bool showInactive){
    std::vector<size_t> out;
    for(size_t i=0;i<all.size();i++)if(showInactive||!all[i].inactive())out.push_back(i);
    if(out.empty())for(size_t i=0;i<all.size();i++)out.push_back(i);
    return out;
}
struct Point {long long ms; double value; std::string state;};
using Series=std::vector<Point>;
using Reader=std::function<Samples()>;
void record(const std::string&,Samples&,long long);
Series history(const std::string&,const std::string&,long long,long long);
Samples lastSamples(const std::string&);
// lower 為真時儲存 lowWarn 與 lowCritical，否則儲存 warn 與 critical。reset 清除兩側。
void limitsFor(const std::string&,Sensor&,bool reset,bool lower=false);
void sensorTables();
constexpr long long slot112=900000;
using Trend112=std::array<int,97>;
void observe112(const std::string&,long long,bool);
Trend112 trend112(long long);
