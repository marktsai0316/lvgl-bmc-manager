// 匯入只形成差異清單，不會自動送出 PATCH。
string exportBios06(){
    if(area06!=0||snapshot06.rows.empty())throw runtime_error("Read BIOS first");
    string name="bios-"+to_string(nowMs())+".json";
    ofstream out(filesystem::u8path(exportDir+name),ios::binary);
    out.exceptions(ios::failbit|ios::badbit);
    out<<"{\n  \"UUID\": "<<quote05(target06.uuid,true)<<",\n  \"Attributes\": {";
    bool first=true;
    for(auto& row:snapshot06.rows){
        out<<(first?"\n":",\n")<<"    "<<quote05(row.name,true)<<": "<<quote05(row.current,true);
        first=false;
    }
    out<<"\n  },\n  \"Pending\": {";
    first=true;
    for(auto& row:snapshot06.rows)if(!row.pending.empty()){
        out<<(first?"\n":",\n")<<"    "<<quote05(row.name,true)<<": "<<quote05(row.pending,true);
        first=false;
    }
    out<<"\n  }\n}\n";out.close();
    powerMessage=tr("Saved in the data directory.")+"   /   "+name;
    return name;
}
void compareBios06(){
    if(area06!=0||snapshot06.rows.empty())throw runtime_error("Read BIOS first");
    ifstream file(filesystem::u8path(exportDir+"bios-import.json"),ios::binary);
    if(!file)throw runtime_error("Place bios-import.json in the data directory first.");
    string raw(262145,'\0');file.read(raw.data(),raw.size());raw.resize(file.gcount());
    if(raw.size()>262144||raw.find('\0')!=string::npos||raw.find("\\u0000")!=string::npos)
        throw runtime_error("Invalid or oversized import");
    unique_ptr<cJSON,decltype(&cJSON_Delete)> doc(cJSON_ParseWithOpts(raw.c_str(),nullptr,1),cJSON_Delete);
    auto uuid=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc.get(),"UUID"));
    auto attrs=cJSON_GetObjectItemCaseSensitive(doc.get(),"Attributes");
    if(!uuid||uuid!=target06.uuid||!cJSON_IsObject(attrs))throw runtime_error("Expected matching UUID and Attributes");
    Config06 diff;
    diff.title="Imported differences";
    map<string,bool> seen;
    cJSON* v=nullptr;
    cJSON_ArrayForEach(v,attrs){
        if(!v->string||!cJSON_IsString(v)||seen[v->string])throw runtime_error("Duplicate or malformed setting");
        seen[v->string]=true;
        auto it=find_if(snapshot06.rows.begin(),snapshot06.rows.end(),[&](auto& row){return row.name==v->string;});
        // 唯讀項目沒有變更時略過，匯出的檔案可以直接用來比對。
        if(it!=snapshot06.rows.end()&&!editable06(*it)&&it->current==v->valuestring)continue;
        if(it==snapshot06.rows.end()||(it->number?!numberProblem06(*it,v->valuestring).empty():
            find(it->choices.begin(),it->choices.end(),v->valuestring)==it->choices.end()))
            throw runtime_error("Unknown attribute or value outside the registry");
        if((it->pending.empty()?it->current:it->pending)!=v->valuestring)diff.rows.push_back(*it);
    }
    if(diff.rows.empty()){powerMessage="No differences from the effective settings.";return;}
    auto all=move(snapshot06);
    reset06();original06=move(all);
    snapshot06=move(diff);
    for(auto& r:snapshot06.rows)imported06[r.name]=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(attrs,r.name.c_str()));
    powerMessage="Only differing settings shown. Review one change at a time. Reload to exit comparison.";
}
