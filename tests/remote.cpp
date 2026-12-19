#include "manage.h"
#include <iostream>
#include <cstdlib>
using namespace std;
string vault(string,string,const string&){throw runtime_error("Unexpected vault access");}
void check(bool ok){if(!ok)throw runtime_error("Remote assertion failed");}
template<class F> void denied(F fn,string message){
    try{fn();}catch(const runtime_error& e){
        if(string(e.what()).find(message)!=string::npos)return;
        throw;
    }
    throw runtime_error("Unexpected success");
}
int main(int argc,char** argv){
    if(argc!=4||!getenv("BMC_LAB_ONETIME")||!startNetwork())return 2;
    try{
        auto login=[&](int i){
            Node n{argv[i],"Lab","127.0.0.1:"+to_string(18440+i),false};
            return authenticate(n,true,"Test08","operator",getenv("BMC_LAB_ONETIME"),false);
        };
        auto device=login(1);
        auto call=device.remote;
        auto start=call("KVM","");
        check(regex_match(start.console,regex("http://127[.]0[.]0[.]1:[0-9]+/1")));
        cout<<start.console<<endl;
        denied([&]{call("Continuous",start.revision);},"Unsupported");
        denied([&]{call("Eject",start.revision);},"No mounted");
        auto iso=call("ISO",start.revision);
        check(iso.image=="https://media.invalid/rescue.iso");
        denied([&]{call("Eject",start.revision);},"State changed");
        denied([&]{call("IMG",iso.revision);},"Eject current");
        auto cd=call("Cd",iso.revision);
        check(cd.boot=="Cd");
        check(device.power("GracefulRestart").result.find("Verified")==0);
        auto reset=call("Reload","");
        check(reset.boot.empty() && reset.image==iso.image);
        auto empty=call("Eject",reset.revision);
        auto img=call("IMG",empty.revision);
        check(img.image=="https://media.invalid/boot.img");
        auto usb=call("Usb",img.revision);
        check(usb.boot=="Usb");
        auto pxe=call("Pxe",usb.revision);
        check(pxe.boot=="Pxe" && call("Eject",pxe.revision).image.empty());
        auto other=login(2).remote("Reload","");
        check(other.image.empty() && other.boot.empty());
        denied([&]{login(3).remote("Reload","");},"Unsupported model");
    }catch(const exception& e){cerr<<e.what()<<endl;endNetwork();return 1;}
    endNetwork();
}
