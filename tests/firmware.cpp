#include "manage.h"
#include <cstdlib>
#include <iostream>
using namespace std;
string vault(string,string,const string&){throw runtime_error("Unexpected vault access");}
void require(bool ok){if(!ok)throw runtime_error("Regression");}
template<class F> void reject(F fn,string expected){
    try{fn();}catch(const exception& e){
        cout<<e.what()<<endl;
        if(string(e.what()).find(expected)!=string::npos)return;
        throw;
    }
    throw runtime_error("Expected rejection");
}
int main(){
    require(startNetwork());
    atomic_bool cancel{false};
    auto report=discover(Scope{},cancel);
    require(report.nodes.size()==10);
    auto key=fw::read("lab-signing.pub",4096);
    auto b=fw::verify("firmware/BMC",key),h=fw::verify("firmware/BIOS",key);
    for(string name:{"image.bin","signature","manifest"}){
        auto path=filesystem::path("firmware/BMC")/name;
        auto size=filesystem::file_size(path);
        ofstream(path,ios::app|ios::binary)<<"x";
        reject([&]{fw::verify("firmware/BMC",key);},name=="image.bin"?"SHA-256":"Signature");
        filesystem::resize_file(path,size);
    }
    {
        vector<fw::Call> devices;
        for(int i=0;i<4;i++)devices.push_back(authenticate(report.nodes[i],true,"Lab","operator",getenv("BMC_LAB_ONETIME"),false).firmwareCall);
        auto log=[](size_t i,string s){cout<<i<<" "<<s<<endl;};
        reject([&]{fw::run(b,{devices[0],devices[3]},log);},"Wrong model");
        reject([&]{fw::run(b,{devices[2],devices[1]},log);},"503");
        require(devices[1](b,false).version=="2.0.1");
        fw::run(b,{devices[0],devices[1]},log);
        fw::run(h,{devices[0]},log);
        require(devices[0](h,false).version=="1.7.0");
        reject([&]{fw::run(b,{devices[0]},log);},"Downgrade");
        int sends=0;
        fw::Call unchanged=[&](const fw::Image&,bool write){sends+=write;return fw::Inventory{b.model,"1.0.0"};};
        reject([&]{fw::run(b,{unchanged,unchanged},log);},"Version not verified");
        require(sends==1);
    }
    endNetwork();
}
