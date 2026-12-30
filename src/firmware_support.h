#pragma once
#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <vector>
// BMC 回報的韌體更新能力。只用於顯示，不代表本程式可以寫入。
namespace fw {
struct Part {
    std::string name,version,updateable,id,path; // updateable 為 Yes、No，未回報時為空
};
struct Support {
    bool offered=false,partial=false;       // partial 表示韌體清單不完整
    std::string service,state,health;       // service 為 Enabled、Disabled，未回報時為空
    std::vector<std::string> methods,vendor; // 標準方式與廠商自訂動作
    std::string upload;                     // 標準上傳位址，空白為不支援
    double limit=0;                         // 映像檔大小上限（位元組），0 為未回報
    std::vector<Part> parts;
};
using Detect=std::function<Support(const std::atomic_bool&)>;
// 不能更新的原因。空白表示 BMC 具備標準的更新方式。
inline std::string blocked(const Support& s){
    if(!s.offered)return "This BMC does not offer an update service.";
    if(s.service=="Disabled")return "The update service is disabled on the BMC.";
    if(!s.state.empty()&&s.state!="Enabled")return "The update service is not ready.";
    if(s.methods.empty())return s.vendor.empty()?"The BMC lists no update method.":"The BMC lists only a vendor-specific update method.";
    if(!s.partial&&!s.parts.empty()&&std::all_of(s.parts.begin(),s.parts.end(),[](const Part& p){return p.updateable=="No";}))
        return "The BMC marks all firmware as not updatable.";
    return "";
}
}
