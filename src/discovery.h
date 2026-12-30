#pragma once
#include <atomic>
#include <string>
#include <vector>
#include "trust.h"
struct Node {
    std::string uuid, name, endpoint;
    bool announced;
    std::string maker{}, model{}; // 廠商自訂的 HTTPS 回應標頭，沒有提供時為空
};
struct Report {
    std::vector<Node> nodes;
    std::vector<CertIssue> issues; // 等待核對憑證，已計入 failed
    int failed=0, conflicts=0;
    std::string error;
};
struct Scope {
    bool lab=true;
    unsigned first=0, count=10;
};
Scope parseScope(std::string cidr);
// 解析畫面輸入的範圍，並寫回標準 CIDR：單一位址補上 /32，主機位元歸零。
Scope typedScope(std::string& text);
Report discover(Scope scope, std::atomic_bool& cancel);
// 判斷 SSDP 回應是否為 Redfish 服務，且服務網址指向 endpoint。
bool announces(const std::string& packet,const std::string& endpoint);
// 憑證未通過時，取得待核對的憑證與可讀到的製造商及型號。不送出帳號密碼，不儲存任何資料。
CertIssue untrusted(const std::string& endpoint);
// 只重新檢查一個端點，結果格式與 discover 相同。不送出 SSDP，沿用先前的 SSDP 結果。
Report recheck(const std::string& endpoint,bool lab,bool announced);
// 以待確認的憑證試連，確認對方是 Redfish 服務。不儲存任何資料。
bool probeCertificate(const CertIssue& issue,Node& node);
// 連往 target 時使用的本機 IPv4 位址，沒有路由時為空。只查詢路由表，不送出封包。
std::string localAddress(unsigned target);
bool startNetwork();
void endNetwork();
