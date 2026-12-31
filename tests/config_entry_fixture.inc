#include "power.h"
namespace fixtureConfig113 {
struct FakeDevice {Node node;string user;bool configure,remote;};
struct FakePending {bool valid(){return false;}} pending;
struct RemotePanel {Target configurationTarget;} remotePanel;
Target checked08;
void check08(const Target& t){checked08=t;}
Scope scope;
Node selected;
map<string,FakeDevice> devices;
lv_obj_t* note=nullptr;
bool authorized=false;
Target target06;
int reads=0,section=0;
string powerMessage;
bool permitted09(char right,const string& id){return authorized&&right=='c'&&id=="A";}
string checkTarget(const Target& t){return t.uuid=="A"?"":"Access denied";}
void check06(){if(!permitted09('c',target06.uuid))throw runtime_error("Access denied");}
void navigate04(int n){section=n;}
void closeDetail(){}
void open06(){target06={};}
void load06(int area){check06();if(area!=0)throw runtime_error("Unexpected area");reads++;}
#include "config_entry.inc"
void test(){
    auto check=[](bool ok){if(!ok)throw runtime_error("Target isolation failed");};
    note=lv_label_create(lv_screen_active());
    selected={"A","Lab A","192.0.2.1",false};
    devices["A"]={selected,"operator",true,true};
    devices["B"]={{"B","Lab B","192.0.2.2",false},"other",true,true};
    configure113();check(reads==0);
    authorized=true;selected.endpoint="192.0.2.2";configure113();check(reads==0);
    selected=devices.at("B").node;configure113();check(reads==0);
    selected=devices.at("A").node;configure113();
    check(reads==1&&target06.uuid=="A"&&target06.endpoint==selected.endpoint&&target06.account=="operator");
    // 實機改到遠端主控台頁檢查同一台裝置。
    scope.lab=false;boot113();
    check(section==7&&checked08.uuid=="A"&&remotePanel.configurationTarget.uuid.empty());
    section=0;
    scope.lab=true;boot113();
    check(section==7&&remotePanel.configurationTarget.uuid=="A");
    lv_obj_delete(note);cout<<"Configuration: scoped target and simulated boot routing OK"<<endl;
}
}
