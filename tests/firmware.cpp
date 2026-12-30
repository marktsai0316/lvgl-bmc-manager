#include "manage.h"
#include <cstdlib>
#include <iostream>
#include <random>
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
    {
        // 唯讀偵測：每台模擬不同的支援程度。
        atomic_bool stop{false};
        auto detect=[&](int i){return authenticate(report.nodes[i-1],true,"Lab","operator",getenv("BMC_LAB_ONETIME"),false).detect(stop);};
        auto full=detect(1);
        require(full.offered&&!full.partial&&full.service=="Enabled"&&full.state=="Enabled"&&full.health=="OK"&&full.limit==134217728);
        require(full.methods==vector<string>{"MultipartHttpPushUri","SimpleUpdate (HTTP, HTTPS)","HttpPushUri"}&&full.vendor.empty()&&fw::blocked(full).empty());
        // 第二頁的項目也要列出，沒有回報的欄位保持空白。
        require(full.parts.size()==4&&full.parts[0].name=="BMC firmware"&&full.parts[0].version=="2.1.0"&&full.parts[0].updateable=="Yes");
        require(full.parts[2].updateable=="No"&&full.parts[3].id=="PSU1"&&full.parts[3].updateable.empty());
        require(fw::blocked(detect(3)).find("disabled")!=string::npos);
        auto locked=detect(4);
        require(!locked.methods.empty()&&fw::blocked(locked).find("not updatable")!=string::npos);
        auto missing=detect(5);
        require(!missing.offered&&missing.parts.empty()&&fw::blocked(missing).find("does not offer")!=string::npos);
        auto vendor=detect(6);
        require(vendor.methods.empty()&&vendor.vendor==vector<string>{"LabUpdate.Install"}&&fw::blocked(vendor).find("vendor-specific")!=string::npos);
        reject([&]{detect(7);},"denied access: HTTP 403");
        auto simple=detect(8);
        require(simple.methods.size()==1&&!simple.limit&&fw::blocked(simple).empty());
        // 單一項目讀取失敗時保留其餘項目，並標示不完整。
        auto partial=detect(9);
        require(partial.partial&&partial.parts.size()==3&&fw::blocked(partial).empty());
        stop=true;
        require(detect(1).parts.empty());
        fw::Support odd;
        odd.offered=true;odd.methods={"HttpPushUri"};odd.state="Updating";
        require(fw::blocked(odd).find("not ready")!=string::npos);
        odd.state.clear();require(fw::blocked(odd).empty());
        odd.methods.clear();require(fw::blocked(odd).find("no update method")!=string::npos);
    }
    {
        // 版本與雜湊檢查。
        require(fw::sameVersion("03.07.02","3.7.2")&&!fw::sameVersion("1.2","1.2.0")&&fw::sameVersion("F1","F1"));
        require(fw::versionProblem("2.0.1","2.0.10").empty()&&fw::versionProblem("0.10.20260101","0.10.20260102").empty());
        require(fw::versionProblem("2.0.1","2.00.01").find("already")!=string::npos&&fw::versionProblem("2.0.10","2.0.9").find("Downgrade")!=string::npos);
        require(!fw::versionProblem("2.0.1","").empty()&&!fw::versionProblem("2.0.1","2.0.2\n").empty());
        require(!fw::comparable("F1","F2")&&fw::versionProblem("F1","F2").empty()&&!fw::comparable("1.2","1.2.3"));
        // 段數不同時，前面的數字仍可判斷新舊。
        require(fw::versionProblem("2.2.0","2.1").find("Downgrade")!=string::npos&&fw::versionProblem("2.1","2.0.9").find("Downgrade")!=string::npos);
        require(fw::versionProblem("2.2.0","2.3").empty()&&fw::comparable("2.2.0","2.3")&&fw::versionProblem("1.2.3","1.2").empty());
        string upper(64,'A');
        require(fw::cleanHash(" "+upper+"\r\n")==string(64,'a')&&fw::cleanHash(upper+"0").empty()&&fw::cleanHash("xyz").empty());
    }
    {
        // 單台安裝：檔案超過一次傳送的大小，並含有類似分隔線的內容。
        atomic_bool stop{false};
        auto make=[&](const string& version){
            string data="LAB-BMC-"+version+"\n--boundary\r\n\r\n";
            mt19937 random(7);
            while(data.size()<3500000)data+=char(random());
            auto path=filesystem::path("image-"+version+".bin");
            ofstream(path,ios::binary)<<data;
            auto package=fw::inspect(path,0,stop);
            require(package.size==data.size()&&package.sha.size()==64);
            return package;
        };
        reject([&]{fw::inspect("missing.bin",0,stop);},"could not be read");
        auto small=make("2.2.0");
        reject([&]{fw::inspect(small.path,1000,stop);},"larger than");
        auto outcome=[](const string& kind){if(!kind.empty())ofstream("install.txt")<<kind;};
        auto login=[&](int i){return authenticate(report.nodes[i-1],true,"Lab","operator",getenv("BMC_LAB_ONETIME"),false);};
        auto run=[&](Device& d,const fw::Package& file,const string& version,const string& kind){
            auto found=d.detect(stop);
            require(!found.upload.empty()&&found.parts[0].path.find("FirmwareInventory/BMC")!=string::npos);
            fw::Order order{file,found.upload,found.parts[0].path,found.parts[0].version,version,50,4};
            fw::Progress progress;
            outcome(kind);
            auto result=d.install(order,progress);
            cout<<(kind.empty()?"normal":kind)<<": "<<result.text<<endl;
            return result;
        };
        auto d=login(10);
        for(auto [kind,expected]:{pair<string,string>{"reject","Rejected: HTTP 400 ImageNotSupported"},{"busy","Rejected: HTTP 503 ServiceTemporarilyUnavailable"},
            {"failed","Failed: BMC task Exception VerificationFailed"}}){
            auto result=run(d,small,"2.2.0",kind);
            require(!result.verified&&!result.signIn&&result.text==expected);
        }
        // 上傳中斷時不重送，只讀回目前版本。
        auto lost=run(d,small,"2.2.0","drop");
        require(!lost.verified&&lost.text.rfind("Unknown: connection",0)==0&&lost.text.find("version is 2.0.1")!=string::npos);
        // 核對後內容改變，BMC 不會收到完整的要求。
        auto changed=make("2.2.1");
        {fstream edit(changed.path,ios::in|ios::out|ios::binary);edit.seekp(2000000);edit<<"changed";}
        require(run(d,changed,"2.2.1","").text.find("file changed")!=string::npos);
        auto grown=make("2.2.2");
        ofstream(grown.path,ios::app|ios::binary)<<"x";
        require(run(d,grown,"2.2.2","").text.find("file changed")!=string::npos);
        // 送出前重新核對目標。
        auto found=d.detect(stop);
        fw::Progress idle;
        fw::Order wrong{small,found.upload,found.parts[2].path,found.parts[2].version,"2.2.0",50,1};
        require(d.install(wrong,idle).text.find("target changed")!=string::npos);
        wrong.part=found.parts[0].path;wrong.from="1.0.0";
        require(d.install(wrong,idle).text.find("current version changed")!=string::npos);
        wrong.from="2.0.1";wrong.version="2.0.0";
        require(d.install(wrong,idle).text.find("Downgrade")!=string::npos);
        idle.stop=true;wrong.version="2.2.0";
        require(!d.install(wrong,idle).verified);
        // 重新啟動後登入仍有效時，直接讀回版本。
        auto stale=run(d,small,"2.2.0","stale");
        require(stale.text=="Failed: version is still 2.0.1");
        require(run(d,small,"2.2.0","keep").verified);
        // 一般情況登入會失效，重新登入後確認。
        auto next=make("2.3.0");
        auto normal=run(d,next,"2.3.0","");
        require(normal.signIn&&!normal.verified);
        require(login(10).partVersion(found.parts[0].path)=="2.3.0");
        // 非模擬模式的登入可以偵測，但沒有安裝功能。
#ifdef _WIN32
        _putenv_s("BMC_CA_FILE","test.pem");
#else
        setenv("BMC_CA_FILE","test.pem",1);
#endif
        // 已移除的環境變數不可讓未確認的憑證通過。
        auto& target=report.nodes[9];
        bool refused=false;
        try{authenticate(target,false,"Lab","operator",getenv("BMC_LAB_ONETIME"),false);}catch(const exception&){refused=true;}
        require(refused);
        trust::open("");
        trust::remember(target.endpoint,trust::inspect(target.endpoint));
        auto live=authenticate(target,false,"Lab","operator",getenv("BMC_LAB_ONETIME"),false);
        require(!live.install&&!live.firmwareCall&&live.detect(stop).offered);
    }
    endNetwork();
}
