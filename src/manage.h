#pragma once
#include "firmware.h"
#include "sensors.h"
#include "events.h"
#include "config.h"
#include "discovery.h"
#include <map>
#include "rack.h"
enum class SavedState { Missing, Saved, Unavailable };
SavedState savedState(const std::string&,const std::string&);
void forgetPassword(const std::string&,const std::string&);
std::string vault(std::string,std::string,const std::string&);
struct Remote08 {
    std::string console,image,boot,revision;
};
using RemoteCall=std::function<Remote08(std::string,std::string)>;
struct Device {
    Node node;
    std::string profile,user,model,firmware,health;
    Reader sample;
    PowerCall power;
    EventReader events;
    Configure configure;
    fw::Call firmwareCall;
    RemoteCall remote;
    std::string hostPower;
};
using Inventory=std::map<std::string,Device>;
void openInventory(const std::string& path,bool lab);
Inventory loadDevices();
void forgetDevice(const std::string& uuid);
void closeInventory();
void snapshot09(const std::string& path);
void restore09(const std::string& path);
Device authenticate(Node node,bool lab,std::string profile,std::string user,std::string password,bool remember);
bool verifyRoot(const Node&,bool);
void storeDevice(const Device&);
