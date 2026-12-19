#include "login_password.h"
#include <map>
#include <iostream>
using namespace std;
void require(bool value){if(!value)throw logic_error("Password policy failed");}
int main(){
    map<pair<string,string>,string> db;
    int writes=0;
    string expected="first";
    auto store=[&](string p,string u,string value){
        if(value.empty())return db.at({p,u});
        ++writes;
        return db[{p,u}]=value;
    };
    auto login=[&](string value,bool save){
        return withPassword("example","test",value,save,store,[&](const string& pass){
            if(pass!=expected)throw runtime_error("Denied");
            return true;
        });
    };
    require(login(expected,false) && db.empty());
    require(login(expected,true) && writes==1);
    require(login("",false) && login("",true) && writes==1);
    try{login("invalid",true);return 1;}catch(const runtime_error&){}
    require(login("",false) && writes==1);
    expected="second";
    require(login(expected,false) && writes==1);
    require(login(expected,true) && login("",false) && writes==2);
    db.clear();
    try{login("",false);return 1;}catch(const out_of_range&){}
    cout<<"Offline login policy PASS\n";
}
