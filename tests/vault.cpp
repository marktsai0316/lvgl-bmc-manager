// Offline Windows test. Only touch the newly generated lab profile.
#include "manage.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
using namespace std;
void check(bool ok){if(!ok)throw runtime_error("Vault assertion failed");}
int main(int argc,char** argv){
    if(argc!=2 || !getenv("TEST071_ID") || !getenv("TEST071_VALUE"))return 2;
    string id=getenv("TEST071_ID"), secret=getenv("TEST071_VALUE"), mode=argv[1];
    if(id.size()!=32 || id.find_first_not_of("0123456789abcdef")!=string::npos || secret.empty())return 2;
    string p="Test071-"+id,u="operator";
    try{
        openInventory("test.sqlite",true);
        auto state=[&]{
            auto result=savedState(p,u);
            if(result==SavedState::Unavailable){
                auto error=GetLastError();
                throw runtime_error("CredRead unavailable, Windows error "+to_string(error));
            }
            return result;
        };
        if(mode=="create"){
            check(state()==SavedState::Missing);
            ofstream("cleanup-needed").put('1');
            check(ifstream("cleanup-needed").good());
            vault(p,u,secret);
        }else if(mode=="replace"){
            check(vault(p,u,"")==secret);
            vault(p,u,secret+"-new");
        }else if(mode=="cleanup"){
            if(state()==SavedState::Saved){
                auto value=vault(p,u,"");
                check(value==secret || value==secret+"-new");
                forgetPassword(p,u);
            }
            check(state()==SavedState::Missing);
            try{vault(p,u,"");return 3;}catch(const runtime_error&){}
            closeInventory();return 0;
        }else if(mode!="read")return 2;
        check(state()==SavedState::Saved);
        check(vault(p,u,"")==(mode=="create"?secret:secret+"-new"));
        check(savedState(p,"other")==SavedState::Missing);
        check(savedState(p+"X",u)==SavedState::Missing);
        closeInventory();
        openInventory(":memory:",false);
        check(state()==SavedState::Missing);
        closeInventory();
    }catch(const exception& e){cerr<<mode<<": "<<e.what()<<endl;return 1;}
}
