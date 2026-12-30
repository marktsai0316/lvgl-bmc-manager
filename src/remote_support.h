#pragma once
#include <atomic>
#include <functional>
#include <string>
// BMC 以標準 Redfish 回報的遠端功能。只用於顯示，不寫入資料庫。
namespace rc {
struct Feature {
    std::string state="Not reported",detail;
};
struct Report {
    Feature console,media,boot;
};
using Read=std::function<Report(const std::atomic_bool&)>;
}
