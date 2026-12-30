#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
// BMC 回報的硬體清單。只用於顯示，不寫入資料庫。
namespace hw {
struct Item {
    std::string kind,name,maker,model,serial,detail,health,state;
};
struct Report {
    std::vector<Item> items;
    bool partial=false; // 有項目無法讀取，或超過數量與時間限制
};
using Read=std::function<Report(const std::atomic_bool&)>;
inline const std::vector<std::string> kinds={"Server","Chassis","Processor","Memory","Drive","Network","Power supply","PCIe"};
}
