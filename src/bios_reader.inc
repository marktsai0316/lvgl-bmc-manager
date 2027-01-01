// BIOS 設定。目前值取自 BMC 的 Attributes，說明資料只用來補上名稱與選項，讀不到時仍顯示目前值。
namespace {
// 選項型以外的設定可能是數字或布林值，一律轉成文字顯示。
string biosText(cJSON* v){
    if(cJSON_IsBool(v))return cJSON_IsTrue(v)?"True":"False";
    if(cJSON_IsNumber(v)){ostringstream s;s<<setprecision(15)<<v->valuedouble;return s.str();}
    auto p=cJSON_GetStringValue(v);
    string s=p?p:"";
    if(s.size()<=128)return s;
    size_t n=128;
    while(n&&(static_cast<unsigned char>(s[n])&192)==128)n--;
    return s.substr(0,n);
}
// 只接受整數，且位數不超過 JSON 能精確表示的範圍。
bool biosWhole(cJSON* v,long long& out){
    if(!cJSON_IsNumber(v)||!(fabs(v->valuedouble)<1e15)||floor(v->valuedouble)!=v->valuedouble)return false;
    out=static_cast<long long>(v->valuedouble);
    return true;
}
// 以文字表示的整數，不接受多餘的零或符號。
bool biosDigits(const string& s,long long& out){
    static const regex whole("0|-?[1-9][0-9]{0,14}");
    if(!regex_match(s,whole))return false;
    out=stoll(s);
    return true;
}
// 開關值的大小寫隨 BMC 而異，回傳相同寫法的兩個值。不是開關值時回傳空白。
vector<string> biosFlags(const string& s){
    for(const vector<string>& pair:{vector<string>{"True","False"},{"true","false"},{"TRUE","FALSE"}})
        if(s==pair[0]||s==pair[1])return pair;
    return {};
}
const char* biosKind(cJSON* v){
    return cJSON_IsBool(v)?"boolean":cJSON_IsNumber(v)?"number":cJSON_IsString(v)?*v->valuestring?"text":"empty text":"other";
}
// 說明資料可能直接放在 Registries 的成員中，或由 Location 指向另一個檔案。優先使用英文版本。
Json biosFile(Client& c,Json doc){
    if(prop06(doc.get(),"RegistryEntries"))return doc;
    cJSON *item=nullptr,*best=nullptr;
    cJSON_ArrayForEach(item,prop06(doc.get(),"Location"))
        if(!best||(field(best,"Language").rfind("en",0)&&!field(item,"Language").rfind("en",0)))best=item;
    auto uri=field(best,"Uri");
    if(uri.empty())uri=ref06(prop06(best,"Uri"));
    return c.get(uri,"",true);
}
// 名稱可能多了版本或副檔名，直接讀取失敗時改從清單尋找。
Json biosRegistry(Client& c,const string& name){
    const string root="/redfish/v1/Registries";
    if(!regex_match(name,regex("[A-Za-z0-9_.~-]{1,128}")))throw runtime_error("Missing BIOS registry");
    Json direct(nullptr,cJSON_Delete);
    try{direct=c.get(root+"/"+name,"",true);}
    catch(const RequestError&){}
    if(direct)return biosFile(c,move(direct));
    string best;
    readMembers(c,root,[&](cJSON* item){
        auto link=ref06(item);
        if(link.rfind(root+"/",0)!=0)return;
        auto id=link.substr(root.size()+1);
        if((id.rfind(name,0)==0||(id.size()>=8&&name.rfind(id,0)==0))&&link.size()>best.size())best=link;
    });
    if(best.empty())throw runtime_error("Missing BIOS registry");
    return biosFile(c,c.get(best,"",true));
}
// 必要資源讀取失敗時，保留 BMC 回覆的代碼與路徑，才能分辨授權、權限或不支援。
Json biosResource(Client& c,const string& path){
    try{return c.get(path,"",true);}
    catch(const Denied& e){
        throw runtime_error((e.detail.find("icense")==string::npos?"The BMC denied access: ":"The BMC needs a license for BIOS settings: ")+e.detail+" at "+e.path);
    }catch(const RequestError& e){
        throw runtime_error((e.detail.find("icense")==string::npos?"The BMC did not return BIOS settings: ":"The BMC needs a license for BIOS settings: ")+e.detail+" at "+e.path);
    }catch(const Unreachable11& e){throw runtime_error("The BMC did not return BIOS settings: "+e.detail);}
}
// 送出後待生效值可能稍晚才更新，先輕量確認，再由呼叫端完整讀回。
void settleBios(Client& c,const Option06& r,const string& value){
    for(int i=0;i<5;i++){
        if(i)this_thread::sleep_for(chrono::milliseconds(c.lab?50:1000));
        auto doc=c.get(r.path,"",true);
        if(biosText(prop06(prop06(doc.get(),"Attributes"),r.property.c_str()))==value)return;
    }
}
Config06 readBios06(Client& c){
    Config06 out;
    auto systems=members06(c,"/redfish/v1/Systems",8);
    Json host(nullptr,cJSON_Delete);
    string sys,path;
    for(auto& link:systems){
        host=biosResource(c,link);path=ref06(prop06(host.get(),"Bios"));
        if(path.rfind(link+"/",0)==0){sys=link;break;}
    }
    // 主機沒有列出連結時，直接試標準位置，只用來讀取。
    bool linked=!sys.empty();
    if(!linked){
        sys=systems.front();path=sys+"/Bios";
        if(systems.size()>1)host=biosResource(c,sys);
    }
    out.title="BIOS   /   "+field(host.get(),"BiosVersion");
    auto bios=biosResource(c,path);
    auto values=prop06(bios.get(),"Attributes");
    if(cJSON_GetArraySize(values)<1)throw runtime_error("The BMC lists no BIOS settings. Start the host, wait until it has booted, then reload.");
    // 只有已知的待生效資源可以修改，部分 BMC 使用 SD 這個名稱，其他位置只讀取。待生效值與說明資料都是選讀。
    auto settings=ref06(prop06(prop06(bios.get(),"@Redfish.Settings"),"SettingsObject"));
    bool standard=linked&&systems.size()==1&&path==sys+"/Bios"&&(settings==path+"/Settings"||settings==path+"/SD");
    bool header=false;
    Json staged(nullptr,cJSON_Delete),schema(nullptr,cJSON_Delete);
    if(settings.rfind(path+"/",0)==0)try{
        auto reply=c.request(settings,"GET",nullptr,false,"","",true);
        staged.reset(cJSON_Parse(reply.body.c_str()));
        header=!reply.etag.empty();
    }catch(const runtime_error&){}
    string missing;
    try{schema=biosRegistry(c,field(bios.get(),"AttributeRegistry"));}
    catch(const Denied& e){missing=e.detail;}
    catch(const RequestError& e){missing=e.detail;}
    catch(const runtime_error& e){missing=e.what();}
    auto pending=prop06(staged.get(),"Attributes");
    auto tag=field(staged.get(),"@odata.etag");
    set<string> known;
    bool editable=false;
    // 整頁都不能改時，各列只標示唯讀。
    const bool writable=standard&&staged&&!tag.empty();
    // 標準的變更密碼動作。BMC 有列出可用的密碼名稱時，只用於清單中的項目。
    string changer;
    set<string> changeable;
    if(linked&&systems.size()==1&&path==sys+"/Bios"){
        auto action=prop06(prop06(bios.get(),"Actions"),"#Bios.ChangePassword");
        if(field(action,"target")==path+"/Actions/Bios.ChangePassword")changer=field(action,"target");
        cJSON* name=nullptr;
        cJSON_ArrayForEach(name,prop06(action,"PasswordName@Redfish.AllowableValues"))
            if(cJSON_IsString(name))changeable.insert(name->valuestring);
    }
    map<string,int> locked;
    map<string,pair<int,string>> odd; // 格式不符的組合，記下數量與一個例子供事後判斷
    auto add=[&](const string& key,cJSON* attr){
        auto value=prop06(values,key.c_str());
        // 密碼可能沒有列在目前值中。
        if((!value&&field(attr,"Type")!="Password")||key.empty()||key.size()>128||!known.insert(key).second)return;
        if(cJSON_IsTrue(prop06(attr,"Hidden")))return;
        Option06 r{key,biosText(value),biosText(prop06(pending,key.c_str())),settings,tag,key,"Pending until host restart"};
        r.title=biosText(prop06(attr,"DisplayName"));
        // 密碼欄位即使有值也不顯示。有些 BMC 把密碼列為一般文字，依名稱判斷。
        auto type=field(attr,"Type");
        static const regex hiddenName("password",regex::icase);
        if((type=="String"||!attr)&&(regex_search(key,hiddenName)||regex_search(r.title,hiddenName)))type="Password";
        if(type=="Password")r.current=r.pending="";
        // 說明檔沒寫類型或類型與內容對不上時，只在列出選項或上下限的情況下推斷。
        const auto declared=type;
        auto options=prop06(attr,"Value");
        long long bound=0,whole=0;
        const bool ranged=biosWhole(prop06(attr,"LowerBound"),bound)&&biosWhole(prop06(attr,"UpperBound"),bound);
        static const set<string> types={"Enumeration","String","Integer","Boolean","Password"};
        if(attr&&!cJSON_GetArraySize(options)&&ranged&&cJSON_IsNumber(value)&&(type=="Enumeration"||!types.count(type)))type="Integer";
        else if(attr&&cJSON_GetArraySize(options)&&!types.count(type))type="Enumeration";
        auto on=[&](const char* flag){return cJSON_IsTrue(prop06(attr,flag));};
        if(!attr)r.why="Not listed";
        else if(on("ReadOnly")||on("GrayOut")||on("Immutable"))r.why="Locked";
        else if(type=="Password"){
            const bool act=!changer.empty()&&(changeable.count(key)||(changeable.empty()&&field(attr,"Type")=="Password"));
            auto rule=prop06(attr,"ValueExpression");
            long long least=0;
            r.pattern=cJSON_IsString(rule)?rule->valuestring:"";
            if(!act&&!cJSON_IsFalse(prop06(attr,"ReadOnly")))r.why="Unmarked";
            else if(!regex_match(key,regex("[A-Za-z0-9_.-]+"))||(!r.pattern.empty()&&!safePattern06(r.pattern)))r.why="Unsupported";
            else if(!biosWhole(prop06(attr,"MaxLength"),r.high)||r.high<1)r.why="No length";
            else{
                r.low=biosWhole(prop06(attr,"MinLength"),least)?max(1LL,least):1;
                r.high=min(r.high,(long long)textLimit06);
                if(r.low>r.high)r.why="Unsupported";
                else if((r.secret=act||writable)&&act)r.action=changer;
            }
        }
        else if(!cJSON_IsFalse(prop06(attr,"ReadOnly")))r.why="Unmarked";
        else if(!regex_match(key,regex("[A-Za-z0-9_.-]+")))r.why="Symbols";
        else if(cJSON_IsString(value)&&!*value->valuestring&&type!="String")r.why="Empty value";
        else if(type=="String"){
            // 需有長度上限才能檢查。格式規則無法安全比對時維持唯讀。
            long long least=0;
            auto rule=prop06(attr,"ValueExpression");
            r.pattern=cJSON_IsString(rule)?rule->valuestring:"";
            if(!biosWhole(prop06(attr,"MaxLength"),r.high)||r.high<1)r.why="No length";
            else if(!cJSON_IsString(value))r.why="Wrong format";
            else if(strlen(value->valuestring)>size_t(textLimit06))r.why="Too long";
            else if(!r.pattern.empty()&&!safePattern06(r.pattern))r.why="Complex rule";
            else{
                r.low=biosWhole(prop06(attr,"MinLength"),least)?max(1LL,least):1;
                r.high=min(r.high,(long long)textLimit06);
                if(r.low>r.high)r.why="No length";
                else r.text=writable;
            }
        }
        else if(type=="Integer"){
            long long now=0,step=0;
            auto low=prop06(attr,"LowerBound"),high=prop06(attr,"UpperBound");
            const bool quoted=cJSON_IsString(value)&&biosDigits(value->valuestring,now);
            if(!quoted&&!biosWhole(value,now))r.why="Wrong format";
            else if(!biosWhole(low,r.low)||!biosWhole(high,r.high)||r.low>=r.high)r.why="No range";
            else{
                if(biosWhole(prop06(attr,"ScalarIncrement"),step)&&step>0)r.step=step;
                r.number=writable;
                if(quoted)r.wire="text";
            }
        }else if(type=="Boolean"){
            r.logical=cJSON_IsBool(value);
            auto pair=r.logical||cJSON_IsString(value)?biosFlags(biosText(value)):vector<string>{};
            if(pair.empty())r.why="Wrong format";
            else if(writable)r.choices=pair;
        }else if(type!="Enumeration")r.why="Unknown type";
        if(!value&&!r.secret)return;
        // 選項的目前值可能是開關值或數字，選項名稱則常以文字列出。
        const bool pick=r.why.empty()&&type=="Enumeration",flag=cJSON_IsBool(value),digits=biosWhole(value,whole);
        static const regex printable("[ -~]{1,100}");
        bool symbols=false;
        cJSON* v=nullptr;
        cJSON_ArrayForEach(v,options){
            auto name=biosText(prop06(v,"ValueName")),shown=biosText(prop06(v,"ValueDisplayName"));
            if(flag){auto pair=biosFlags(name);if(!pair.empty())name=name==pair[0]?"True":"False";}
            if(!name.empty()&&!shown.empty()&&shown!=name)r.labels[name]=shown;
            if(!pick||name.empty())continue;
            long long n=0;
            if(flag?biosFlags(name).empty():digits?!biosDigits(name,n):!cJSON_IsString(value))continue;
            if(!regex_match(name,printable))symbols=true;
            else if(find(r.choices.begin(),r.choices.end(),name)==r.choices.end())r.choices.push_back(name);
        }
        if(pick){
            // 型別或類型是推斷的，目前值也要在選項中才確定對得上。
            const bool sure=cJSON_IsString(value)&&declared==type;
            if(!sure&&(r.choices.size()<2||find(r.choices.begin(),r.choices.end(),r.current)==r.choices.end()))r.choices.clear();
            if(r.choices.empty())r.why=!cJSON_GetArraySize(options)?"No options":symbols?"Symbols":"Wrong format";
            else if(!writable)r.choices.clear();
            else{r.logical=flag;if(digits)r.wire="number";}
        }
        static const set<string> unclear={"Wrong format","No options","Unknown type","Symbols","Empty value"};
        if(attr&&unclear.count(r.why)){
            auto& group=odd[(declared.empty()?"no type":declared)+" as "+biosKind(value)+" ("+r.why+")"];
            if(!group.first++){
                group.second=key+(cJSON_IsBool(value)||cJSON_IsNumber(value)?"="+r.current:"");
                int n=0;
                cJSON_ArrayForEach(v,options)if(n++<3)group.second+=(n==1?" of ":"|")+biosText(prop06(v,"ValueName")).substr(0,24);
            }
        }
        if(editable06(r)){editable=true;r.why.clear();}
        else if(r.why.empty())r.why="Unsupported";
        if(!editable06(r))locked[r.why]++;
        if(!writable)r.why.clear();
        out.rows.push_back(move(r));
    };
    cJSON* item=nullptr;
    auto defs=prop06(prop06(schema.get(),"RegistryEntries"),"Attributes");
    cJSON_ArrayForEach(item,defs)add(field(item,"AttributeName"),item);
    cJSON_ArrayForEach(item,values)if(item->string)add(item->string,nullptr);
    if(!cJSON_GetArraySize(defs))out.result="Loaded, read only. The BMC did not provide setting names, so its internal names are shown.";
    else if(!editable)out.result="Loaded, read only. These BIOS settings cannot be changed here.";
    if(!editable)out.note="read only, "+to_string(out.rows.size())+" settings, pending "+(settings.empty()?"none":settings+(staged?"":" unreadable"))+
        ", ETag "+(!tag.empty()?"in body":header?"in header":"none")+", registry "+(schema?"loaded":missing.empty()?"none":missing);
    else if(!locked.empty()){
        // 記下各種唯讀原因的數量，方便查出是 BMC 還是程式的限制。
        int count=0;string text;
        for(auto& [why,n]:locked){count+=n;text+=(text.empty()?"":", ")+why+" "+to_string(n);}
        out.note="editable "+to_string(out.rows.size()-count)+" of "+to_string(out.rows.size())+", read only: "+text;
        // 稽核以逗號、斜線與分號分段，例子中的這些符號改為空白。
        text.clear();int groups=0;
        for(auto& [kind,found]:odd){
            if(groups++==8)break;
            auto sample=found.second;
            for(char& ch:sample)if(ch==','||ch=='/'||ch==';'||static_cast<unsigned char>(ch)<32)ch=' ';
            text+=(text.empty()?"":"; ")+kind+" "+to_string(found.first)+" ["+sample+"]";
        }
        if(!text.empty())out.note+=", details: "+text;
    }
    return out;
}
}
