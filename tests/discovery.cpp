#include "manage.h"
#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <thread>
using namespace std;
string vault(string,string,const string&){return "";}
void storeDevice(const Device&){}
// 位址數 取消時間（毫秒，0 為不取消）。輸出耗時與探索結果，只使用本機測試端點。
int main(int argc,char** argv){
    // --range 文字：只檢查掃描範圍的解析，不連線。
    if(argc==3&&string(argv[1])=="--range"){
        string text=argv[2];
        try{
            if(!startNetwork())return 2;
            auto s=typedScope(text);
            cout<<text<<" "<<s.lab<<" "<<s.first<<" "<<s.count<<endl;endNetwork();return 0;
        }catch(const invalid_argument&){endNetwork();return 3;}
    }
    // --local 位址：輸出連往該位址時使用的本機位址。
    if(argc==3&&string(argv[1])=="--local"){
        if(!startNetwork())return 2;
        cout<<localAddress(parseScope(string(argv[2])+"/32").first)<<endl;endNetwork();return 0;
    }
    // --announce 端點：由標準輸入讀取一則 SSDP 回應，判斷是否為該端點的 Redfish 服務。
    if(argc==3&&string(argv[1])=="--announce"){
        string packet{istreambuf_iterator<char>(cin),{}};
        cout<<announces(packet,argv[2])<<endl;return 0;
    }
    if(argc!=3||!startNetwork())return 2;
    int rc=1;
    try{
        atomic_bool cancel{false};
        int wait=stoi(argv[2]);
        auto start=chrono::steady_clock::now();
        auto job=async(launch::async,discover,Scope{true,0,unsigned(stoul(argv[1]))},ref(cancel));
        if(wait){this_thread::sleep_for(chrono::milliseconds(wait));cancel=true;}
        auto r=job.get();
        cout<<chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now()-start).count()
            <<" "<<r.failed<<" "<<r.conflicts<<" "<<r.issues.size();
        for(auto& n:r.nodes)cout<<" "<<n.endpoint<<(n.announced?"+":"");
        cout<<endl;
        for(auto& n:r.nodes)cout<<n.name<<"|"<<n.maker<<"|"<<n.model<<endl;
        rc=0;
    }catch(const exception& e){cerr<<e.what()<<endl;}
    endNetwork();
    return rc;
}
