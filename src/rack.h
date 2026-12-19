#pragma once
#include <map>
#include <string>

struct RackSlot {
    int rack,base,height;
    int top()const{return base+height-1;}
};
using RackLayout=std::map<std::string,RackSlot>;
RackLayout rackLayout();
void placeRack(const std::string& id,RackSlot slot);
void unplaceRack(const std::string& id);
bool canEditRack();
