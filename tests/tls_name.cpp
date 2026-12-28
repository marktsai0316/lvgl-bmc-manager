#include "manage.h"
#include <cstdlib>
#include <iostream>
using namespace std;
string vault(string,string,const string&){return "";}
void storeDevice(const Device&){}
// 參數：UUID、端點、預期結果（ok 或 fail）。通過時一併登入，確認後續請求沿用相同核對方式。
int main(int argc,char** argv){
    if(argc!=4||!getenv("BMC_LAB_ONETIME")||!startNetwork())return 2;
    int rc=1;
    try{
        Node n{argv[1],"Lab",argv[2],false};
        bool expected=string(argv[3])=="ok";
        if(verifyRoot(n,true)!=expected)throw runtime_error("Unexpected identity result");
        bool signedIn=false;
        try{
            auto d=authenticate(n,true,"Tls","operator",getenv("BMC_LAB_ONETIME"),false);
            signedIn=!d.sample().empty();
        }catch(const exception&){if(expected)throw;}
        if(signedIn!=expected)throw runtime_error("Unexpected sign-in result");
        rc=0;
    }catch(const exception& e){cerr<<e.what()<<endl;}
    endNetwork();
    return rc;
}
