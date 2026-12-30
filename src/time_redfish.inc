// BMC 時間、時區與 NTP。時區在 Manager，NTP 在 NetworkProtocol，每次只改一個欄位並讀回確認。
namespace {
Config06 readTime06(Client& c){
    Config06 out;
    out.title="Time";
    auto path=members06(c,"/redfish/v1/Managers",1).front();
    string tag;
    auto manager=tagged06(c,path,tag);
    auto now=field(manager.get(),"DateTime");
    long long seconds=0;
    // info 是 BMC 比這台電腦快幾秒，由畫面換算成文字。
    if(parseTime06(now,seconds))out.rows.push_back({"BMC time",now,"",path,tag,"DateTime",to_string(seconds-static_cast<long long>(time(nullptr)))});
    auto offset=field(manager.get(),"DateTimeLocalOffset");
    if(!offset.empty())out.rows.push_back({"Time zone offset",offset,"",path,tag,"DateTimeLocalOffset",""});
    auto zone=field(manager.get(),"TimeZoneName");
    if(!zone.empty())out.rows.push_back({"Time zone name",zone,"",path,tag,"TimeZoneName",""});
    auto network=ref06(prop06(manager.get(),"NetworkProtocol"));
    if(!network.empty()&&network.back()=='/')network.pop_back();
    if(network==path+"/NetworkProtocol")try{
        auto protocols=tagged06(c,network,tag);
        auto ntp=prop06(protocols.get(),"NTP");
        auto join=[](cJSON* list){
            string all;cJSON* item=nullptr;
            cJSON_ArrayForEach(item,list)if(cJSON_IsString(item)&&*item->valuestring)all+=(all.empty()?"":", ")+string(item->valuestring);
            return all;
        };
        auto enabled=prop06(ntp,"ProtocolEnabled"),servers=prop06(ntp,"NTPServers");
        auto supplied=join(prop06(ntp,"NetworkSuppliedServers"));
        if(cJSON_IsBool(enabled))out.rows.push_back({"NTP",cJSON_IsTrue(enabled)?"Enabled":"Disabled","",network,tag,"ProtocolEnabled","",{cJSON_IsTrue(enabled)?"Disabled":"Enabled"}});
        if(cJSON_IsArray(servers))out.rows.push_back({"NTP servers",join(servers),"",network,tag,"NTPServers",supplied.empty()?"":"DHCP   "+supplied});
    }catch(const RequestError&){} // 沒有網路協定資源時仍可設定時區
    if(out.rows.empty())throw runtime_error("No supported settings");
    return out;
}
string timeBody06(const string& property,const string& value){
    Json body(cJSON_CreateObject(),cJSON_Delete);
    if(property=="ProtocolEnabled")cJSON_AddBoolToObject(cJSON_AddObjectToObject(body.get(),"NTP"),"ProtocolEnabled",value=="Enabled");
    else if(property=="NTPServers"){
        // 項目比原本少時，依標準會移除其餘項目。
        auto list=cJSON_AddArrayToObject(cJSON_AddObjectToObject(body.get(),"NTP"),"NTPServers");
        for(auto& name:splitServers06(value))cJSON_AddItemToArray(list,cJSON_CreateString(name.c_str()));
    }else cJSON_AddStringToObject(body.get(),property.c_str(),value.c_str());
    unique_ptr<char,decltype(&cJSON_free)> text(cJSON_PrintUnformatted(body.get()),cJSON_free);
    if(!text)throw bad_alloc();
    return text.get();
}
Config06 writeTime06(Client& c,const Option06& chosen,const string& wanted){
    auto match=[&](Config06& all){
        return find_if(all.rows.begin(),all.rows.end(),[&](auto& r){return r.path==chosen.path&&r.name==chosen.name&&r.property==chosen.property;});
    };
    const bool clock=chosen.property=="DateTime";
    auto value=clock?"":timeValue06(chosen.property,wanted);
    long long target=0;
    auto sent=chrono::steady_clock::now();
    // 時鐘持續前進，讀回時加上經過的時間，容許 5 秒誤差。
    auto applied=[&](const Option06& r){
        if(!clock)return sameTime06(r.property,value,r.current);
        long long seconds=0;
        return parseTime06(r.current,seconds)&&llabs(seconds-target-chrono::duration_cast<chrono::seconds>(chrono::steady_clock::now()-sent).count())<=5;
    };
    Config06 out;
    bool accepted=false;
    for(int attempt=0;;attempt++){
        auto now=readTime06(c);
        auto it=match(now);
        // 部分 BMC 的 ETag 隨時間變動，所以比對原值，寫入時使用剛讀到的 ETag。
        if(it==now.rows.end()||it->etag.empty()||(!clock&&it->current!=chosen.current))throw runtime_error("Settings changed or ETag unavailable. Reload.");
        if(clock){
            for(auto& r:now.rows)if(r.property=="ProtocolEnabled"&&r.current=="Enabled")throw runtime_error("Disable NTP before setting the BMC time.");
            value=clockValue06(wanted,it->current);
            parseTime06(value,target);sent=chrono::steady_clock::now();
        }else if(applied(*it))throw runtime_error("No change");
        try{
            c.request(it->path,"PATCH",timeBody06(it->property,value).c_str(),false,it->etag);
            accepted=true;break;
        }catch(const RequestError& e){
            // 412 表示沒有寫入。重新讀取，原值未變時再送一次。
            if(!attempt&&e.detail.rfind("HTTP 412",0)==0)continue;
            if(e.detail.rfind("HTTP 4",0)==0){out.result="Rejected: "+e.detail;return out;}
            break;
        }catch(const Denied& e){out.result="Rejected: "+e.detail;return out;}
        catch(const Unreachable11&){break;}
    }
    // 變更時間設定可能讓 BMC 短暫重啟服務，稍候再讀回。
    for(int i=0;i<6;i++){
        if(i)this_thread::sleep_for(chrono::milliseconds(500));
        try{
            auto now=readTime06(c);
            auto it=match(now);
            if(it!=now.rows.end()&&applied(*it)){now.result="Verified by readback.";return now;}
        }catch(const Denied&){out.result=string(accepted?"Accepted":"Unknown result")+", not verified. Sign in again and reload.";return out;}
        catch(const RequestError&){}
        catch(const Unreachable11&){break;}
    }
    out.result=accepted?"Accepted, not verified. Reload before retrying.":"Unknown result. Check device before retrying.";
    return out;
}
}
