#pragma once
#include "firmware.h"
#include <atomic>
// 單台韌體安裝的檔案檢查、版本比對與進度。目前只有模擬器的登入會提供安裝功能。
namespace fw {
class Sha256 {
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx{EVP_MD_CTX_new(),EVP_MD_CTX_free};
public:
    Sha256(){if(!ctx||EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)!=1)throw std::runtime_error("Digest unavailable");}
    void add(const char* data,size_t size){
        if(EVP_DigestUpdate(ctx.get(),data,size)!=1)throw std::runtime_error("Digest unavailable");
    }
    string hex(){
        unsigned char digest[32];unsigned len=0;
        if(EVP_DigestFinal_ex(ctx.get(),digest,&len)!=1||len!=32)throw std::runtime_error("Digest unavailable");
        string out;
        for(unsigned char b:digest){out+="0123456789abcdef"[b>>4];out+="0123456789abcdef"[b&15];}
        return out;
    }
};
struct Package {
    fs::path path;
    string name,sha;
    unsigned long long size=0;
};
// 只讀取一次，不把整個檔案載入記憶體。limit 為 BMC 回報的上限，0 為未回報。
inline Package inspect(const fs::path& path,double limit,const std::atomic_bool& stop){
    Package out{path,path.filename().u8string()};
    std::error_code ec;
    out.size=fs::file_size(path,ec);
    std::ifstream in(path,std::ios::binary);
    if(ec||!in)throw std::runtime_error("The file could not be read.");
    if(!out.size)throw std::runtime_error("The file is empty.");
    if(limit>0&&double(out.size)>limit)throw std::runtime_error("The file is larger than the BMC accepts.");
    Sha256 sha;
    std::vector<char> block(1<<20);
    unsigned long long total=0;
    while(in&&!stop){
        in.read(block.data(),std::streamsize(block.size()));
        sha.add(block.data(),size_t(in.gcount()));total+=in.gcount();
    }
    if(in.bad()||stop||total!=out.size)throw std::runtime_error("The file could not be read.");
    out.sha=sha.hex();
    return out;
}
// 貼上的雜湊可能含空白或大寫，不是 64 個十六進位字元時回傳空白。
inline string cleanHash(const string& text){
    string out;
    for(unsigned char c:text)if(!std::isspace(c))out+=char(std::tolower(c));
    return std::regex_match(out,std::regex("[0-9a-f]{64}"))?out:"";
}
// 以句點分隔的純數字版本，其他格式回傳空白。
inline std::vector<long> versionNumbers(const string& v){
    std::vector<long> out;
    if(!std::regex_match(v,std::regex(R"([0-9]{1,9}(\.[0-9]{1,9}){1,5})")))return out;
    std::istringstream in(v);
    for(string part;std::getline(in,part,'.');)out.push_back(std::stol(part));
    return out;
}
inline bool sameVersion(const string& a,const string& b){
    auto x=versionNumbers(a),y=versionNumbers(b);
    return x.empty()||y.empty()?a==b:x==y;
}
// 段數不同但前面的數字已分出大小時仍可判斷，例如 2.1 比 2.2.0 舊。
// 格式不同，或像 1.2 與 1.2.3 這樣前段相同時無法判斷，要由使用者確認。
inline bool comparable(const string& a,const string& b){
    auto x=versionNumbers(a),y=versionNumbers(b);
    if(x.empty()||y.empty())return false;
    auto shared=std::min(x.size(),y.size());
    return x.size()==y.size()||!std::equal(x.begin(),x.begin()+shared,y.begin());
}
inline string versionProblem(const string& from,const string& to){
    if(!std::regex_match(to,std::regex("[A-Za-z0-9][A-Za-z0-9._-]{0,31}")))return "Enter the new version shown in the release notes.";
    if(sameVersion(from,to))return "This version is already installed.";
    if(comparable(from,to)&&versionNumbers(to)<versionNumbers(from))return "Downgrade is blocked.";
    return "";
}
enum Phase {Waiting,Checking,Uploading,Applying,Restarting};
struct Progress {
    std::atomic_int phase{Waiting},percent{-1};
    std::atomic_bool stop{false};
};
struct Order {
    Package file;
    string upload,part,from,version; // upload 與 part 為 BMC 提供的資源路徑
    int poll=3000,wait=900;          // 查詢間隔（毫秒）與等待上限（秒）
};
struct Outcome {
    bool verified=false,signIn=false;  // signIn 表示要重新登入才能確認版本
    string text;
};
using Install=std::function<Outcome(const Order&,Progress&)>;
}
