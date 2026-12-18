#pragma once
#include "sensors.h"
#include "events.h"
#include "config.h"
#include "discovery.h"
#include <map>
struct Device {
    Node node;
    std::string profile,user,model,firmware,health;
    Reader sample;
    PowerCall power;
    EventReader events;
    Configure configure;
};
using Inventory=std::map<std::string,Device>;
void openInventory(const std::string& path,bool lab);
Inventory loadDevices();
void forgetDevice(const std::string& uuid);
void closeInventory();
Device authenticate(Node node,bool lab,std::string profile,std::string user,std::string password,bool remember);
bool verifyRoot(const Node&,bool);
void storeDevice(const Device&);
