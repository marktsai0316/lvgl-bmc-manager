#pragma once
#include <string>
// 由管理員核對指紋後記住的 BMC 憑證。每個端點一筆，公鑰不符就拒絕連線。
struct CertInfo {
    std::string fingerprint,pin,subject,issuer,from,until;
};
struct CertIssue {
    std::string endpoint;
    CertInfo cert;
    std::string previous; // 先前確認的指紋，首次連線時為空
    std::string maker{}, model{}; // 對方身分尚未確認，只供探索清單顯示
    bool announced=false; // 是否回應過 SSDP
};
namespace trust {
void open(const std::string& dir);
CertInfo find(const std::string& endpoint);
void remember(const std::string& endpoint,const CertInfo& cert);
// 取消確認，之後的連線恢復為一般的憑證驗證。
void forget(const std::string& endpoint);
// 只完成 TLS 交握以取得憑證，不送出 HTTP 請求。失敗時 pin 為空。
CertInfo inspect(const std::string& endpoint);
}
