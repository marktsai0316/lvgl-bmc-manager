#include "manage.h"
#include <cstdlib>
#include <iostream>
using namespace std;
string vault(string,string,const string&){return "";}
void storeDevice(const Device&){}
// inspect 端點：輸出指紋。remember 端點：模擬使用者確認。forget 端點：取消確認。probe 端點：確認目前憑證可讀取服務根。
// issue 端點：輸出探索清單在確認前會顯示的內容。
// login UUID 端點 ok|fail：核對身分並登入，確認所有請求都比對已確認的公鑰。
int main(int argc,char** argv){
    if(argc<3||!getenv("BMC_LAB_ONETIME")||!startNetwork())return 2;
    int rc=1;
    try{
        trust::open("");
        string mode=argv[1],endpoint=argv[argc>3?3:2];
        if(mode=="login"){
            if(argc!=5)throw runtime_error("Arguments");
            Node n{argv[2],"Lab",endpoint,false};
            bool expected=string(argv[4])=="ok";
            if(verifyRoot(n,true)!=expected)throw runtime_error("Unexpected identity result");
            bool signedIn=false;
            try{
                auto d=authenticate(n,true,"Trust","operator",getenv("BMC_LAB_ONETIME"),false);
                signedIn=!d.sample().empty();
                if(d.manager.type!="BMC"||d.manager.name!="Lab Manager"||d.manager.uuid.size()!=36)throw runtime_error("Manager fields missing");
            }catch(const exception&){if(expected)throw;}
            if(signedIn!=expected)throw runtime_error("Unexpected sign-in result");
        }else if(mode=="issue"){
            auto c=untrusted(endpoint);
            // 憑證未確認時不送出密碼，並說明原因。
            string why;
            try{authenticate(Node{"00000000-0000-0000-0000-000000000001","Lab",endpoint,false},false,"Trust","operator","unused",false);}
            catch(const exception& e){why=e.what();}
            if(why!=certificateChanged)throw runtime_error("Wrong reason: "+why);
            // 重新檢查與確認憑證後，都保留先前的 SSDP 結果。
            for(bool announced:{true,false}){
                auto r=recheck(endpoint,false,announced);
                Node n;
                if(!r.nodes.empty()||r.issues.size()!=1||r.issues[0].announced!=announced||
                   !probeCertificate(r.issues[0],n)||n.announced!=announced)throw runtime_error("SSDP result lost");
            }
            cout<<c.endpoint<<"|"<<c.cert.fingerprint<<"|"<<c.previous<<"|"<<c.maker<<"|"<<c.model<<endl;
        }else{
            auto cert=trust::inspect(endpoint);
            if(cert.pin.empty())throw runtime_error("No certificate");
            if(mode=="remember")trust::remember(endpoint,cert);
            else if(mode=="forget"){trust::forget(endpoint);trust::forget("127.0.0.1:1");}
            else if(mode=="probe"){
                Node n;
                if(!probeCertificate({endpoint,cert,""},n)||n.uuid.empty())throw runtime_error("Probe failed");
                // 公鑰不同時，試連也必須失敗。
                cert.pin="sha256//AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=";
                Node other;
                if(probeCertificate({endpoint,cert,""},other))throw runtime_error("Wrong key accepted");
                cout<<n.uuid<<endl;
            }else cout<<cert.fingerprint<<"|"<<cert.subject<<"|"<<cert.until<<"|"<<trust::find(endpoint).fingerprint<<endl;
        }
        rc=0;
    }catch(const exception& e){cerr<<e.what()<<endl;}
    endNetwork();
    return rc;
}
