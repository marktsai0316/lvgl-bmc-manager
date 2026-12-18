#pragma once
#include <atomic>
#include <string>
#include <vector>
struct Node {
    std::string uuid, name, endpoint;
    bool announced;
};
struct Report {
    std::vector<Node> nodes;
    int failed=0, conflicts=0;
    std::string error;
};
struct Scope {
    bool lab=true;
    unsigned first=0, count=10;
};
Scope parseScope(std::string cidr);
Report discover(Scope scope, std::atomic_bool& cancel);
bool startNetwork();
void endNetwork();
