#pragma once
#include "firmware.h"
#include "firmware_support.h"
#include "firmware_install.h"
#include "hardware.h"
#include "remote_support.h"
#include "sensors.h"
#include "events.h"
#include "config.h"
#include "discovery.h"
#include <atomic>
#include <map>
#include <memory>
#include "rack.h"
enum class SavedState { Missing, Saved, Unavailable };
SavedState savedState(const std::string&,const std::string&);
void forgetPassword(const std::string&,const std::string&);
std::string vault(std::string,std::string,const std::string&);
struct Remote08 {
    std::string console,image,boot,revision;
};
using RemoteCall=std::function<Remote08(std::string,std::string)>;
// Manager 資源回報的識別資料，UUID 可能與服務根的不同。
struct ManagerInfo {
    std::string type,name,uuid,mac;
};
// 主機（ComputerSystem 資源）的識別資料。
struct HostInfo {
    std::string manufacturer,model,uuid,bios;
};
struct Device {
    Node node;
    std::string profile,user,model,firmware,health;
    Reader sample;
    PowerCall power,indicate; // indicate 設定主機指示燈
    std::function<PowerResult()> powerState; // 只讀取主機電源狀態與 LastResetTime
    std::function<PowerOptions()> powerOptions; // 只讀取 BMC 公告的電源動作
    EventReader events;
    Configure configure;
    fw::Call firmwareCall;
    fw::Detect detect; // 唯讀偵測更新能力，實機也可使用
    hw::Read hardware; // 唯讀硬體清單
    rc::Read remoteSupport; // 唯讀偵測遠端功能
    rc::SetBoot setBoot; // 單次開機，送出前核對狀態，送出後讀回
    fw::Install install; // 只有模擬器的登入才會提供
    std::function<std::string(const std::string&)> partVersion;
    RemoteCall remote;
    std::string hostPower,led; // led 隨取樣更新，不寫入資料庫
    ManagerInfo manager;
    std::string alias;
    HostInfo host;
    bool hostRead=false; // 舊版納管的裝置要重新登入才會讀取
    bool macRead=false,biosRead=false;
    std::shared_ptr<std::atomic_bool> halt; // 每次登入各自一個，設為 true 時取樣不再等待
    std::shared_ptr<std::atomic_bool> renew; // 為 true 時，登入失效後可用已儲存的密碼自動重新登入
};
inline void haltSampling(const Device& d){if(d.halt)*d.halt=true;}
// 登入結束後停用所有需要工作階段的功能，保留已儲存的裝置資料。
inline void endSession(Device& d){
    haltSampling(d);
    d.sample={};d.power={};d.powerState={};d.powerOptions={};d.indicate={};d.events={};d.configure={};d.firmwareCall={};d.remote={};
    d.detect={};d.hardware={};d.remoteSupport={};d.setBoot={};d.install={};d.partVersion={};
}
// 有自訂名稱時優先顯示，node.name 保留裝置回報的名稱。
inline const std::string& displayName(const Device& d){return d.alias.empty()?d.node.name:d.alias;}
using Inventory=std::map<std::string,Device>;
void openInventory(const std::string& path,bool lab);
Inventory loadDevices();
void forgetDevice(const std::string& uuid);
// 所有自訂名稱，包含尚未納管的裝置。
std::map<std::string,std::string> loadNames();
// 空白名稱會恢復為裝置回報的名稱。尚未納管的裝置也可命名。
void renameDevice(const std::string& uuid,const std::string& name);
void forgetName(const std::string& uuid);
void closeInventory();
void snapshot09(const std::string& path);
void restore09(const std::string& path);
inline const std::string certificateChanged="The certificate is not confirmed or has changed. Confirm it in Discovery.";
Device authenticate(Node node,bool lab,std::string profile,std::string user,std::string password,bool remember);
bool verifyRoot(const Node&,bool);
// 空字串表示身分相符。身分或憑證不符時為 "identity or TLS"，其他為連線原因。
std::string rootProblem(const Node&,bool);
void storeDevice(const Device&);
