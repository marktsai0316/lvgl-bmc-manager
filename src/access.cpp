#include "access.h"
#include <array>
#include <memory>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#else
#include <unistd.h>
#endif
#ifdef BMC_CRYPTO_RUNTIME
extern "C" {
struct param09 {const char* key;unsigned type;void* data;size_t size,returned;};
void* EVP_KDF_fetch(void*,const char*,const char*);
void EVP_KDF_free(void*);
void* EVP_KDF_CTX_new(void*);
void EVP_KDF_CTX_free(void*);
int EVP_KDF_derive(void*,unsigned char*,size_t,const param09*);
param09 OSSL_PARAM_construct_octet_string(const char*,void*,size_t);
param09 OSSL_PARAM_construct_uint(const char*,unsigned*);
param09 OSSL_PARAM_construct_end();
int RAND_bytes(unsigned char*,int);
int CRYPTO_memcmp(const void*,const void*,size_t);
}
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/kdf.h>
#include <openssl/params.h>
#endif
namespace access09 {
string osIdentity(){
#ifdef _WIN32
    HANDLE token;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))throw runtime_error("Cannot read OS identity");
    DWORD n=0;
    GetTokenInformation(token,TokenUser,nullptr,0,&n);
    vector<unsigned char> buf(n);
    bool ok=GetTokenInformation(token,TokenUser,buf.data(),n,&n);
    CloseHandle(token);
    LPSTR sid=nullptr;
    if(!ok||!ConvertSidToStringSidA(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid,&sid))
        throw runtime_error("Cannot read user SID");
    string id=sid;LocalFree(sid);
    return "os:"+id;
#else
    return "os:"+to_string(getuid());
#endif
}
void initialize(const string& dir){
    auto folder=filesystem::u8path(dir)/"access09";
    policy=folder/"users.txt";
    if(filesystem::create_directory(folder)){
#ifndef _WIN32
        filesystem::permissions(folder,filesystem::perms::owner_all);
#endif
        auto id=osIdentity();
        ofstream out(policy);
        out<<id<<" Administrator * -\n";
        out.close();
        if(!out)throw runtime_error("Cannot initialize access policy");
    }
}
static string hex09(const unsigned char* data,size_t n){
    string out;
    for(size_t i=0;i<n;i++)for(int shift:{4,0})out+="0123456789abcdef"[(data[i]>>shift)&15];
    return out;
}
static string derive(string password,array<unsigned char,16> salt){
#if defined(BMC_CRYPTO_RUNTIME) || OPENSSL_VERSION_NUMBER >= 0x30200000L
    auto k=EVP_KDF_fetch(nullptr,"ARGON2ID",nullptr);
    unique_ptr<remove_pointer_t<decltype(k)>,decltype(&EVP_KDF_free)> alg(k,EVP_KDF_free);
    if(!k)throw runtime_error("Argon2id unavailable");
    auto c=EVP_KDF_CTX_new(k);
    unique_ptr<remove_pointer_t<decltype(c)>,decltype(&EVP_KDF_CTX_free)> ctx(c,EVP_KDF_CTX_free);
    unsigned mem=65536,iterations=3,lanes=1;
    decltype(OSSL_PARAM_construct_end()) params[]={
        OSSL_PARAM_construct_octet_string("pass",password.data(),password.size()),
        OSSL_PARAM_construct_octet_string("salt",salt.data(),salt.size()),
        OSSL_PARAM_construct_uint("memcost",&mem),OSSL_PARAM_construct_uint("iter",&iterations),
        OSSL_PARAM_construct_uint("lanes",&lanes),OSSL_PARAM_construct_end()};
    unsigned char result[32];
    if(!c||EVP_KDF_derive(c,result,sizeof result,params)!=1)throw runtime_error("Argon2id failed");
    return hex09(salt.data(),salt.size())+":"+hex09(result,sizeof result);
#else
    throw runtime_error("Local login requires OpenSSL 3.2+");
#endif
}
string enroll(const string& password){
    array<unsigned char,16> salt{};
    if(password.size()<12||password.size()>128||RAND_bytes(salt.data(),16)!=1)throw runtime_error("Require 12-128 characters and a secure random source");
    return derive(password,salt);
}
bool verify(const string& password,const string& stored){
    if(stored.size()!=97||password.empty()||password.size()>128)return false;
    array<unsigned char,16> salt{};
    for(size_t i=0;i<16;i++)salt[i]=static_cast<unsigned char>(stoul(stored.substr(i*2,2),nullptr,16));
    auto actual=derive(password,salt);
    return CRYPTO_memcmp(actual.data(),stored.data(),stored.size())==0;
}
}
