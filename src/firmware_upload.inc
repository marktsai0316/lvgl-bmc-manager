// 以 Redfish 標準的 multipart 方式安裝韌體。上傳只送一次，結果不明時不重送。
#ifdef CURL_RUNTIME_ONLY
constexpr size_t CURL_READFUNC_ABORT=0x10000000;
#endif
namespace {
struct UploadBody {
    string head,tail,want;
    ifstream file;
    unsigned long long size=0,sent=0;
    size_t at=0;
    fw::Sha256 sha;
    bool checked=false,changed=false;
    fw::Progress& progress;
    explicit UploadBody(fw::Progress& p):progress(p){}
};
// 檔案送完後先核對雜湊，再送出結尾。內容改變時中止，BMC 不會收到完整的要求。
static size_t uploadRead(char* out,size_t a,size_t b,void* data){
    auto& u=*static_cast<UploadBody*>(data);
    auto room=a*b;
    if(u.progress.stop)return CURL_READFUNC_ABORT;
    auto text=[&](const string& s){
        auto n=min(room,s.size()-u.at);
        memcpy(out,s.data()+u.at,n);u.at+=n;return n;
    };
    if(!u.sent&&u.at<u.head.size())return text(u.head);
    try{
        if(u.sent<u.size){
            u.file.read(out,streamsize(min<unsigned long long>(room,u.size-u.sent)));
            auto n=size_t(u.file.gcount());
            if(!n){u.changed=true;return CURL_READFUNC_ABORT;}
            u.sha.add(out,n);u.sent+=n;
            u.progress.percent=int(u.sent*100/u.size);
            return n;
        }
        if(!u.checked){
            u.changed=u.file.peek()!=ifstream::traits_type::eof()||u.sha.hex()!=u.want;
            if(u.changed)return CURL_READFUNC_ABORT;
            u.checked=true;u.at=0;
        }
    }catch(const exception&){u.changed=true;return CURL_READFUNC_ABORT;}
    return text(u.tail);
}
Reply Client::upload(const string& path,const string& type,UploadBody& data,unsigned long long length){
    string url=base+path;
    Reply r;
    unique_ptr<curl_slist,decltype(&curl_slist_free_all)> list(nullptr,curl_slist_free_all);
    // 部分 BMC 不支援 100-continue，因此不送出 Expect。
    for(auto& line:{"Content-Type: "+type,string("Expect:"),"X-Auth-Token: "+key()}){
        auto next=curl_slist_append(list.get(),line.c_str());
        if(!next)throw bad_alloc();
        list.release();list.reset(next);
    }
    unique_ptr<remove_pointer_t<decltype(curl_easy_init())>,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);
    auto set=[&](const char* name,auto value){
        auto opt=curl_easy_option_by_name(name);
        if(!c || !opt || curl_easy_setopt(c.get(),opt->id,value)) throw runtime_error("HTTPS setup failed");
    };
    set("URL",url.c_str());set("PROXY","");set("NOSIGNAL",1L);
    // 大檔案需要數分鐘。連續 5 分鐘沒有進展才放棄，最長 30 分鐘。
    set("CONNECTTIMEOUT_MS",5000L);set("TIMEOUT_MS",1800000L);
    set("LOW_SPEED_LIMIT",1L);set("LOW_SPEED_TIME",300L);
    set("HEADERFUNCTION",&header);set("HEADERDATA",&r);
    set("WRITEFUNCTION",&::body);set("WRITEDATA",&r);
    set("HTTPHEADER",list.get());secure(set);
    set("POST",1L);set("READFUNCTION",&uploadRead);set("READDATA",&data);
    set("POSTFIELDSIZE_LARGE",static_cast<long long>(length));
    auto rc=curl_easy_perform(c.get());
    // BMC 可能在收完檔案前就拒絕並中斷連線，已收到錯誤狀態碼時以它為準。
    if(rc&&r.code<400){
        if(rc==7||rc==28)throw Unreachable11("Endpoint unreachable or timed out",(rc==28?"timeout at ":"unreachable at ")+path);
        throw RequestError("Connection or certificate failed","connection "+to_string(int(rc)),path);
    }
    return accepted(move(r),path);
}
// 只保留路徑，後續查詢一律送往同一台已驗證的 BMC。
static string samePath(const string& url){
    auto path=regex_replace(url,regex("^https?://[^/]+",regex::icase),"");
    return path.rfind("/redfish/v1/",0)==0?path:"";
}
static bool pauseInstall(fw::Progress& p,int ms){
    for(;ms>0&&!p.stop;ms-=50)this_thread::sleep_for(chrono::milliseconds(min(ms,50)));
    return !p.stop;
}
static string partVersion(Client& c,const string& path){
    auto part=c.get(path);
    return field(part.get(),"Version");
}
static fw::Outcome installFirmware(Client& c,const Node& node,const fw::Order& order,fw::Progress& p){
    auto rejected=[](const string& why){return fw::Outcome{false,false,"Rejected: "+why};};
    p.phase=fw::Checking;
    UploadBody body(p);
    // 送出前重新核對裝置身分、目前版本與上傳位址。
    try{
        if(!verifyRoot(node,c.lab))return rejected("identity or TLS");
        auto now=readSupport(c,node,p.stop);
        auto reason=fw::blocked(now);
        if(!reason.empty())return rejected(reason);
        auto part=find_if(now.parts.begin(),now.parts.end(),[&](auto& x){return x.path==order.part;});
        if(now.upload.empty()||now.upload!=order.upload||part==now.parts.end()||part->updateable!="Yes")return rejected("update target changed");
        if(part->version!=order.from)return rejected("current version changed");
        auto problem=fw::versionProblem(order.from,order.version);
        if(!problem.empty())return rejected(problem);
        if(now.limit>0&&double(order.file.size)>now.limit)return rejected("file too large");
        body.file.open(order.file.path,ios::binary);
        if(!body.file)return rejected("file unavailable");
    }catch(const exception& e){return rejected(e.what());}
    // 分隔字串以亂數產生，避免與韌體內容重複。
    random_device random;
    string boundary="----lvglbmc";
    for(int i=0;i<32;i++)boundary+="0123456789abcdef"[random()&15];
    string name;
    for(char x:order.file.name)name+=isalnum((unsigned char)x)||x=='.'||x=='-'||x=='_'?x:'_';
    body.head="--"+boundary+"\r\nContent-Disposition: form-data; name=\"UpdateParameters\"\r\nContent-Type: application/json\r\n\r\n{\"Targets\":[\""+order.part+
        "\"]}\r\n--"+boundary+"\r\nContent-Disposition: form-data; name=\"UpdateFile\"; filename=\""+name+"\"\r\nContent-Type: application/octet-stream\r\n\r\n";
    body.tail="\r\n--"+boundary+"--\r\n";
    body.want=order.file.sha;body.size=order.file.size;
    p.phase=fw::Uploading;p.percent=0;
    string monitor,lost;
    try{
        auto reply=c.upload(order.upload,"multipart/form-data; boundary="+boundary,body,body.head.size()+body.size+body.tail.size());
        Json doc(cJSON_Parse(reply.body.c_str()),cJSON_Delete);
        if(!field(doc.get(),"TaskState").empty())monitor=samePath(field(doc.get(),"@odata.id"));
        if(monitor.empty())monitor=samePath(reply.location);
    }catch(const Denied& e){return rejected(e.detail);}
    catch(const Unreachable11& e){
        if(!body.sent)return rejected("could not connect");
        lost="connection lost during upload";
    }catch(const RequestError& e){
        if(body.changed)return rejected("the file changed after it was checked");
        if(p.stop)return {false,false,"Unknown: upload stopped"};
        if(e.detail.rfind("HTTP 4",0)==0||e.detail.rfind("HTTP 503",0)==0)return rejected(e.detail);
        if(!body.sent)return rejected(e.detail);
        lost=e.detail;
    }catch(const exception& e){return body.sent?fw::Outcome{false,false,string("Unknown: ")+e.what()}:rejected(e.what());}
    p.phase=fw::Applying;p.percent=-1;
    auto until=chrono::steady_clock::now()+chrono::seconds(order.wait);
    auto waiting=[&]{return pauseInstall(p,order.poll)&&chrono::steady_clock::now()<until;};
    while(!monitor.empty()&&waiting()){
        try{
            auto reply=c.request(monitor);
            Json doc(cJSON_Parse(reply.body.c_str()),cJSON_Delete);
            auto state=field(doc.get(),"TaskState");
            auto percent=cJSON_GetObjectItemCaseSensitive(doc.get(),"PercentComplete");
            if(cJSON_IsNumber(percent))p.percent=clamp(percent->valueint,0,100);
            bool failed=state=="Exception"||state=="Killed"||state=="Cancelled"||
                (state=="Completed"&&field(doc.get(),"TaskStatus")=="Critical");
            if(failed){
                auto messages=cJSON_GetObjectItemCaseSensitive(doc.get(),"Messages");
                auto id=field(cJSON_GetArrayItem(messages,cJSON_GetArraySize(messages)-1),"MessageId");
                id.erase(0,id.rfind('.')+1);
                if(!regex_match(id,regex("[A-Za-z0-9_-]{1,64}")))id.clear();
                return {false,false,"Failed: BMC task "+state+(id.empty()?"":" "+id)};
            }
            if(state=="Completed"||(state.empty()&&reply.code!=202))break;
        }catch(const RequestError& e){
            // BMC 重新啟動後工作紀錄可能消失，連線也會中斷，改由版本確認結果。
            if(e.detail.rfind("HTTP 404",0)==0||e.detail.rfind("connection",0)==0)break;
        }catch(const Denied&){break;}
        catch(const Unreachable11&){break;}
    }
    p.phase=fw::Restarting;p.percent=-1;
    string seen;
    bool denied=false;
    do{
        try{
            seen=partVersion(c,order.part);denied=false;
            if(fw::sameVersion(seen,order.version))return {true,false,"Verified "+seen};
            if(!lost.empty())break; // 上傳中斷，只確認一次目前版本
        }catch(const Denied&){
            denied=true;
            // 重新啟動後登入會失效。確認仍是同一台裝置，再請使用者登入。
            if(verifyRoot(node,c.lab))return {false,true,"Sign in again to confirm the version"};
        }catch(const RequestError&){}
        catch(const Unreachable11&){}
        catch(const exception&){}
    }while(waiting());
    if(!lost.empty())return {false,false,"Unknown: "+lost+(seen.empty()?"":", version is "+seen)};
    if(p.stop)return {false,false,"Unknown: closed before the version was checked"};
    if(denied)return {false,false,"Unknown: identity or TLS changed after the update"};
    return {false,false,seen.empty()?"Unknown: the BMC did not come back in time":"Failed: version is still "+seen};
}
}
