#pragma once
#include <string>
#include <stdexcept>

// A blank input is read-only. Never replace a credential before authentication.
template<class Store,class Verify>
auto withPassword(const std::string& profile,const std::string& user,std::string password,
                  bool remember,Store store,Verify verify){
    if(profile.empty() || user.empty()) throw std::runtime_error("Enter profile and username");
    const bool save=remember && !password.empty();
    if(password.empty())password=store(profile,user,"");
    if(password.empty())throw std::runtime_error("Enter a password.");
    auto result=verify(password);
    if(save)store(profile,user,password);
    return result;
}
