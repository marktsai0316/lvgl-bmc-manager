// 監控頁的篩選列，樣式與事件頁相同。
lv_obj_t *watchBar,*watchTerm,*watchMenus[4]; // 裝置、群組、連線狀態、主機電源
vector<string> watchIds,watchFolders;
bool watchOpen(){
    return any_of(begin(watchMenus),end(watchMenus),[](auto o){return lv_dropdown_is_open(o);});
}
bool watched(const Summary& r){
    auto& q=watch;
    if(!q.device.empty()&&r.node.uuid!=q.device)return false;
    if(!q.group.empty()&&r.group!=q.group&&r.group.rfind(q.group+"/",0)!=0)return false;
    if(q.state&&(r.state=="Ready")!=(q.state==1))return false;
    // 與清單顯示的電源相同，離線的裝置以最後已知狀態比對。
    if(q.power&&(r.power=="On"?1:r.power=="Off"?2:3)!=q.power)return false;
    return fold112(r.node.name+"\n"+r.node.endpoint+"\n"+r.account+"\n"+r.node.uuid+"\n"+r.group+"\n"+r.tags).find(fold112(q.term))!=string::npos;
}
void watchSelect(int i,const string& options,int chosen,const string& shown){
    auto o=watchMenus[i];
    lv_dropdown_set_options(o,options.c_str());lv_dropdown_set_selected(o,chosen);
    lv_dropdown_set_text(o,fit05(shown,lv_obj_get_style_width(o,LV_PART_MAIN)-50).c_str());
}
// 選單展開時不更新選項，避免選取位置跳動。
void watchOptions(const vector<Summary>& all){
    if(watchOpen())return;
    vector<pair<string,string>> named;
    for(auto& r:all){
        named.push_back({r.node.name+"   "+r.node.endpoint,r.node.uuid});
        for(char& c:named.back().first)if(static_cast<unsigned char>(c)<32)c=' ';
    }
    sort(named.begin(),named.end());
    string text=tr("All devices"),shown=text;int chosen=0;
    watchIds={""};
    for(auto& [name,id]:named){
        if(id==watch.device)chosen=int(watchIds.size());
        watchIds.push_back(id);text+="\n"+name;
    }
    if(!chosen)watch.device.clear(); // 裝置已移除
    for(auto& r:all)if(chosen&&r.node.uuid==watch.device)shown=r.node.name;
    watchSelect(0,text,chosen,shown);
    watchFolders=folderList112(all);
    text=shown=tr("All groups");chosen=0;
    for(size_t i=1;i<watchFolders.size();i++){
        if(watchFolders[i]==watch.group)chosen=int(i);
        text+="\n"+watchFolders[i];
    }
    if(!chosen)watch.group.clear(); // 群組已不存在
    else shown=watch.group.size()>15?lang10::tail(watch.group,14):watch.group;
    watchSelect(1,text,chosen,shown);
    const vector<string> sets[]={{"All sessions","Ready","Not ready"},{"All power","On","Off","Unknown"}};
    for(int k=0;k<2;k++){
        int at=k?watch.power:watch.state;
        text.clear();
        for(auto& s:sets[k])text+=(text.empty()?"":"\n")+tr(s);
        watchSelect(2+k,text,at,tr(sets[k][at]));
    }
}
void clearWatch(){
    watch={};typing112=false;
    lv_textarea_set_text(watchTerm,"");
    page=0;update112=true;
}
void watchCreate(){
    watchBar=box(area,0,225,1000,51,0x0a1525,0);
    watchTerm=lv_textarea_create(watchBar);lv_textarea_set_one_line(watchTerm,true);
    lv_textarea_set_max_length(watchTerm,128);lv_obj_set_size(watchTerm,200,42);
    lv_obj_set_pos(watchTerm,0,4);style112(watchTerm);
    lv_obj_set_style_text_color(watchTerm,lv_color_hex(prefs::color(muted)),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_textarea_set_placeholder_text(watchTerm,tr("Search device / tag").c_str());
    lv_textarea_set_text(watchTerm,watch.term.c_str());
    lv_obj_add_event_cb(watchTerm,[](lv_event_t*){typing112=true;},LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(watchTerm,[](lv_event_t*){
        watch.term=lv_textarea_get_text(watchTerm);page=0;update112=true;
    },LV_EVENT_VALUE_CHANGED,nullptr);
    const int x[]={208,410,592,754},w[]={194,174,154,130};
    for(int i=0;i<4;i++){
        auto o=watchMenus[i]=lv_dropdown_create(watchBar);
        lv_obj_set_pos(o,x[i],4);lv_obj_set_size(o,w[i],42);style112(o);
        if(auto list=lv_dropdown_get_list(o))lv_obj_set_style_text_font(list,lang10::font(14),0);
        lv_obj_add_event_cb(o,[](lv_event_t*){typing112=false;},LV_EVENT_CLICKED,nullptr);
        lv_obj_add_event_cb(o,[](lv_event_t* e){
            auto i=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            auto n=lv_dropdown_get_selected(watchMenus[i]);
            if(i==0)watch.device=n<watchIds.size()?watchIds[n]:"";
            else if(i==1)watch.group=n<watchFolders.size()?watchFolders[n]:"";
            else (i==2?watch.state:watch.power)=int(n);
            page=0;update112=true;
        },LV_EVENT_VALUE_CHANGED,reinterpret_cast<void*>(uintptr_t(i)));
    }
    button(watchBar,892,4,108,"Reset",[](lv_event_t*){clearWatch();});
}
