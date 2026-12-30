#pragma once
#ifdef BMC_CRYPTO_RUNTIME
// MinGW x64 links against the OpenSSL 4 runtime shipped with Git for Windows.
#include <cstddef>
extern "C" {
struct bio_st;
using BIO=bio_st;
struct evp_pkey_st;
using EVP_PKEY=evp_pkey_st;
struct evp_md_ctx_st;
using EVP_MD_CTX=evp_md_ctx_st;
struct evp_md_st;
struct evp_pkey_ctx_st;
struct engine_st;
BIO* BIO_new_mem_buf(const void*,int);
int BIO_free(BIO*);
EVP_PKEY* PEM_read_bio_PUBKEY(BIO*,EVP_PKEY**,int(*)(char*,int,int,void*),void*);
void EVP_PKEY_free(EVP_PKEY*);
int EVP_PKEY_get_bits(const EVP_PKEY*);
EVP_MD_CTX* EVP_MD_CTX_new();
void EVP_MD_CTX_free(EVP_MD_CTX*);
const evp_md_st* EVP_sha256();
int EVP_DigestVerifyInit(EVP_MD_CTX*,evp_pkey_ctx_st**,const evp_md_st*,engine_st*,EVP_PKEY*);
int EVP_DigestVerify(EVP_MD_CTX*,const unsigned char*,size_t,const unsigned char*,size_t);
int EVP_DigestInit_ex(EVP_MD_CTX*,const evp_md_st*,engine_st*);
int EVP_DigestUpdate(EVP_MD_CTX*,const void*,size_t);
int EVP_DigestFinal_ex(EVP_MD_CTX*,unsigned char*,unsigned*);
int EVP_Digest(const void*,size_t,unsigned char*,unsigned*,const evp_md_st*,engine_st*);
}
#define EVP_PKEY_bits EVP_PKEY_get_bits
#else
#include <openssl/evp.h>
#include <openssl/pem.h>
#endif
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fw {
using std::string;
namespace fs=std::filesystem;
struct Image {
    string component,model,version,notes,digest,bytes;
};
inline string read(const fs::path& path,size_t limit){
    std::ifstream in(path,std::ios::binary);
    if(!in||fs::file_size(path)>limit)throw std::runtime_error("Missing or oversized firmware file");
    string s(limit+1,'\0');
    in.read(s.data(),s.size());s.resize(in.gcount());
    if(in.bad()||s.empty()||s.size()>limit)throw std::runtime_error("Invalid firmware file");
    return s;
}
inline Image verify(const fs::path& dir,const string& key){
    auto manifest=read(dir/"manifest",1024),sig=read(dir/"signature",1024);
    std::unique_ptr<BIO,decltype(&BIO_free)> bio(BIO_new_mem_buf(key.data(),int(key.size())),BIO_free);
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> pub(bio?PEM_read_bio_PUBKEY(bio.get(),nullptr,nullptr,nullptr):nullptr,EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if(!pub||!ctx||EVP_PKEY_bits(pub.get())<2048||
       EVP_DigestVerifyInit(ctx.get(),nullptr,EVP_sha256(),nullptr,pub.get())!=1||
       EVP_DigestVerify(ctx.get(),(const unsigned char*)sig.data(),sig.size(),
                        (const unsigned char*)manifest.data(),manifest.size())!=1)
        throw std::runtime_error("Signature rejected");
    std::smatch m;
    if(!std::regex_match(manifest,m,std::regex(R"((BMC|BIOS)\n([A-Za-z0-9 ._-]{1,48})\n([0-9.]{5,20})\n([ -~]{1,100})\n([a-f0-9]{64})\n)")))
        throw std::runtime_error("Invalid manifest");
    Image image{m[1],m[2],m[3],m[4],m[5],read(dir/"image.bin",1024*1024)};
    unsigned char digest[32];unsigned len=0;
    if(EVP_Digest(image.bytes.data(),image.bytes.size(),digest,&len,EVP_sha256(),nullptr)!=1||len!=32)
        throw std::runtime_error("Digest unavailable");
    string hex;
    for(unsigned char b:digest){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
    if(hex!=image.digest)throw std::runtime_error("SHA-256 mismatch");
    return image;
}
inline std::array<int,3> version(const string& v){
    std::smatch m;
    if(!std::regex_match(v,m,std::regex(R"(([0-9]{1,6})\.([0-9]{1,6})\.([0-9]{1,6}))")))
        throw std::runtime_error("Unknown version format");
    return {std::stoi(m[1]),std::stoi(m[2]),std::stoi(m[3])};
}
struct Inventory {string model,version;};
using Call=std::function<Inventory(const Image&,bool)>;
inline void run(const Image& img,const std::vector<Call>& nodes,
                const std::function<void(size_t,const string&)>& progress){
    if(nodes.empty())throw std::runtime_error("Select devices first");
    auto check=[&](const Call& call){
        auto inv=call(img,false);
        if(inv.model!=img.model)throw std::runtime_error("Wrong model");
        if(version(img.version)<=version(inv.version))throw std::runtime_error("Downgrade or reinstall blocked");
    };
    for(size_t i=0;i<nodes.size();++i){progress(i,"Checking");check(nodes[i]);}
    for(size_t i=0;i<nodes.size();++i){
        progress(i,"Preflight");check(nodes[i]);
        progress(i,"Sending");nodes[i](img,true);
        auto after=nodes[i](img,false);
        if(after.model!=img.model||after.version!=img.version)throw std::runtime_error("Version not verified");
        progress(i,"Verified "+after.version);
    }
}
}
