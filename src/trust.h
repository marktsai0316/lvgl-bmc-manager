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
};
namespace trust {
void open(const std::string& dir);
CertInfo find(const std::string& endpoint);
void remember(const std::string& endpoint,const CertInfo& cert);
// 只完成 TLS 交握以取得憑證，不送出 HTTP 請求。失敗時 pin 為空。
CertInfo inspect(const std::string& endpoint);
}
