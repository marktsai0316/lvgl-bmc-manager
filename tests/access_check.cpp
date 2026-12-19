#include "access.h"
#include <iostream>
using namespace access09;
void check(bool value){if(!value)throw runtime_error("Access assertion failed");}
int main(){
    try{
        auto viewer=parse("os:test Viewer Lab/A -");
        auto op=parse("os:test Operator Lab/A -");
        auto admin=parse("os:test Administrator * -");
        auto custom=parse("os:test Custom:vk Lab -");
        for(char right:string("vdmpkcfsga")){
            check(admin.allows(right,""));
            check(viewer.allows(right,"Lab/A")== (right=='v'));
            check(op.allows(right,"Lab/A/Child")== (string("vdmpk").find(right)!=string::npos));
            check(custom.allows(right,"Lab/A")== (right=='v'||right=='k'));
            for(auto other:{"","Lab","Lab/AB","Lab/A/../B","Lab/A//B","Lab/B","lab/A"})
                check(!op.allows(right,other));
        }
        for(auto line:{"os:x Root * -","os:x Custom:vz * -","os:x Viewer ../Lab -","local:a Administrator * -"}){
            try{parse(line);return 2;}catch(const runtime_error&){}
        }
        auto value=enroll("temporary-policy-check");
        check(verify("temporary-policy-check",value)&&!verify("other",value));
        check(enroll("temporary-policy-check")!=value);
        auto dir=filesystem::temp_directory_path()/("bmc09-"+value.substr(0,24));
        if(!filesystem::create_directory(dir))return 3;
        initialize(dir.string());
        user=lookup(policy,osIdentity());
        require('a');
        ofstream(policy)<<osIdentity()<<" Viewer * -\n";
        check(!unchanged());
        try{require('a');return 4;}catch(const runtime_error&){}
        ofstream(policy)<<osIdentity()<<" Viewer * -\n"<<osIdentity()<<" Administrator * -\n";
        check(!unchanged());
        filesystem::remove(policy);filesystem::remove(policy.parent_path());filesystem::remove(dir);
        cout<<"PASS role matrix, scope boundaries, Argon2id, OS enrollment, revocation, duplicates\n";
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
}
