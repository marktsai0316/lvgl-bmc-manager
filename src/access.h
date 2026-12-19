#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <regex>
namespace access09 {
using namespace std;
inline bool pathOK(const string& s){
    if(s.empty()||s.size()>128||s.front()=='/'||s.back()=='/'||s.find("//")!=string::npos)return false;
    istringstream in(s);
    string part;
    while(getline(in,part,'/'))if(part=="."||part==".."||part.front()==' '||part.back()==' '||
        part.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ")!=string::npos)return false;
    return true;
}
struct Grant {
    string principal,role,scope,rights,verifier;
    bool global()const{return scope=="*";}
    bool covers(const string& folder)const{
        return global()||(pathOK(folder)&&(folder==scope||folder.rfind(scope+"/",0)==0));
    }
    bool can(char right)const{
        return rights.find(right)!=string::npos && (global()||string("ags").find(right)==string::npos);
    }
    bool allows(char right,const string& folder)const{return can(right)&&covers(folder);}
};
inline Grant parse(const string& line){
    istringstream in(line);
    Grant g;
    string extra;
    if(!(in>>g.principal>>g.role>>g.scope>>g.verifier)||in>>extra||
        (!g.global()&&!pathOK(g.scope)))throw runtime_error("Invalid access rule");
    if(g.role=="Administrator")g.rights="vdmpkcfsga";
    else if(g.role=="Viewer")g.rights="v";
    else if(g.role=="Operator")g.rights="vdmpk";
    else if(g.role.rfind("Custom:",0)==0){
        g.rights=g.role.substr(7);
        if(!g.can('v')||g.rights.find_first_not_of("vdmpkcfsga")!=string::npos)
            throw runtime_error("Invalid custom permissions");
    }else throw runtime_error("Unknown role");
    if(g.principal.rfind("local:",0)==0){
        if(!regex_match(g.principal,regex("local:[a-zA-Z0-9_.-]{1,40}"))||
           !regex_match(g.verifier,regex("[0-9a-f]{32}:[0-9a-f]{64}")))throw runtime_error("Invalid local login");
    }else if(g.principal.rfind("os:",0)!=0||g.verifier!="-")throw runtime_error("Invalid OS login");
    return g;
}
inline Grant lookup(const filesystem::path& file,const string& id){
    ifstream in(file);
    map<string,Grant> rules;
    string line;
    while(getline(in,line)){
        if(line.empty()||line[0]=='#')continue;
        auto g=parse(line);
        if(!rules.emplace(g.principal,g).second)throw runtime_error("Duplicate access rule");
    }
    if(in.bad()||!in.eof()||!rules.count(id))throw runtime_error("No valid access rule for this user");
    return rules.at(id);
}
inline Grant user;
inline filesystem::path policy;
inline bool unchanged(){
    try{
        auto g=lookup(policy,user.principal);
        return g.role==user.role&&g.scope==user.scope&&g.verifier==user.verifier;
    }catch(...){return false;}
}
string osIdentity();
inline void require(char right){
    if(!user.can(right)||!unchanged()||(user.verifier=="-"&&osIdentity()!=user.principal))throw runtime_error("Access denied. Check your role or sign in again.");
}
string enroll(const string& password);
bool verify(const string& password,const string& stored);
void initialize(const string& dir);
}
