// 單機管理：從裝置畫面開啟的功能頁，蓋在裝置畫面上，只處理這一台。按返回回到裝置畫面。
// 開啟前保留側欄頁面的選取與篩選條件，返回時還原。
struct Kept04 {
    Schedule draft;
    int mode=0,level=0,age=0;
    string gap,when,term,device,group;
    bool support=false;
} kept04;
bool busy11();
void loadSolo04(int page){
    auto& d=devices.at(single04);
    const Target t{single04,d.node.endpoint,d.user};
    if(page==0){draft={};draft.targets={t};mode04=0;gap04="5";when04.clear();refreshOptions04(t.uuid);}
    if(page==4){eventTerm.clear();eventGroup.clear();eventDevice=t.uuid;level05=age05=0;}
    if(page==5){target06=t;load06(0);}
    if(page==6){leave07();support07.open=true;check07(t);}
    if(page==7&&!scope.lab)check08(t);
    if(page==7&&scope.lab){remotePanel=RemotePanel{};remotePanel.configurationTarget=t;execute08("Reload");}
    if(page==8)read15(t);
}
void restoreSolo04(){
    if(single04.empty())return;
    single04.clear();raised04=false;
    auto text=powerMessage;
    draft=kept04.draft;mode04=kept04.mode;gap04=kept04.gap;when04=kept04.when;
    eventTerm=kept04.term;eventDevice=kept04.device;eventGroup=kept04.group;level05=kept04.level;age05=kept04.age;
    dropRead06();target06={};reset06();area06=0;
    leave07();support07.open=kept04.support;
    leaveSupport08();leave15();
    if(!remotePanel.work.valid())remotePanel=RemotePanel{};
    powerMessage=runs.empty()?"":text;
}
void openSolo04(int page){
    // 其他裝置正在更新時，韌體頁顯示的是那一台的進度。
    auto& busy=install07;
    if(page==6&&busy.open&&busy.target.uuid!=selected.uuid){
        if(busy.task.valid()||busy.confirming||busy.check.valid()||busy.reading.valid())throw runtime_error("Finish the previous firmware update first");
        busy.open=false;busy.result.clear();
    }
    kept04={draft,mode04,level05,age05,gap04,when04,eventTerm,eventDevice,eventGroup,support07.open};
    if(runs.empty())powerMessage.clear();
    single04=selected.uuid;raised04=true;
    navigate04(page);
    try{loadSolo04(page);}catch(...){restoreSolo04();throw;}
    powerPanel=host04=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x091626,0);
}
// 讀寫尚未完成時不能離開，原因顯示在頁面下方。
bool leaveSolo04(){
    if(busy11())return false;
    lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;
    listBar::events=groupBar::events=groupBar::held=false;
    restoreSolo04();
    auto it=devices.find(selected.uuid);
    if(it!=devices.end()&&it->second.node.endpoint!=selected.endpoint){ // 已改用新的位址
        auto node=it->second.node;
        int page=returnPage;returnPage=0;
        closeDetail();openDetail(node);returnPage=page;
    }else{showSummary();lv_label_set_text(note,"");}
    return true;
}
// 左上角的返回鍵，各頁的位置與規則相同：一次只退一步。
// 依序為審核或輸入步驟、單機管理的功能頁、側欄頁面中選取的裝置。沒有上一步時回傳空白。
function<void()> back04(){
    if(section==0&&reviewing)return []{navigate04(0);};
    if(section==0&&planBack04&&single04.empty())return []{draft={};mode04=0;gap04="5";when04.clear();powerMessage.clear();navigate04(2);};
    if(section==5&&reviewMode06)return []{reviewMode06=false;confirm06.clear();editing=nullptr;if(proposed06==hostClock06)choose06(index06);};
    if(section==6&&installOpen07()&&!install07.task.valid()&&!install07.confirming)return []{
        if(install07.stopRead)*install07.stopRead=true;
        install07.open=false;install07.result.clear();
    };
    if(section==7&&!(scope.lab?remotePanel.review:support08.review).empty())return []{
        remotePanel.review.clear();support08.review.clear();powerMessage="Cancelled";
    };
    if(!single04.empty())return []{leaveSolo04();};
    if(raised04)return []{lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;raised04=false;};
    auto shown=[](const Target& t){auto it=devices.find(t.uuid);return it!=devices.end()&&it->second.node.endpoint==t.endpoint;};
    auto leave=[](void(*fn)()){return [fn]{if(!busy11())fn();};};
    if(section==5&&!target06.uuid.empty())return leave(open06);
    if(section==6&&!installOpen07()&&shown(support07.target))return leave(leave07);
    if(section==7&&!scope.lab&&shown(support08.target))return leave(leaveSupport08);
    if(section==7&&scope.lab&&!remotePanel.configurationTarget.uuid.empty())
        return leave([]{remotePanel=RemotePanel{};offset04=0;powerMessage.clear();});
    if(section==8&&shown(hardware15.target))return leave(leave15);
    return {};
}
// Esc 與返回鍵相同。輸入中先結束輸入，確認步驟則直接返回。
void escape04(){
    const bool step=(section==0&&reviewing)||(section==5&&reviewMode06);
    powerDirty=true;
    if(editing&&!step){editing=nullptr;return;}
    editing=nullptr;
    try{if(auto back=back04()){failure04.clear();back();}}
    catch(const exception& e){(section==4?eventStatus:powerMessage)=failure04=e.what();}
}
// 尚未登入時先登入，成功後直接開啟該功能。已輸入密碼就直接送出。
void askSignIn(int page){
    if(!permitted09('m',selected.uuid)){lv_label_set_text(note,tr("Sign in to this device first.").c_str());return;}
    nextPage=page;resumeSensors=false;
    if(*lv_textarea_get_text(passwordInput)){signIn();return;}
    string name;
    for(auto& f:features)if(f.page==page)name=tr(f.title);
    lv_label_set_text(note,(tr("Sign in to open:")+" "+name+(scope.lab?"   /   "+labCode():"")).c_str());
    focusLoginField(passwordInput);
}
void startFeature(int page){
    nextPage=-1;
    try{if(page==9)openLed();else openSolo04(page);}
    catch(const exception& e){notice(e.what());}
}
// 感測器歷史與事件保存在本機，不必登入。
void pressFeature(int page){
    if(pending.valid())return;
    nextPage=-1;
    if(page==10){fromList=false;openSensors();return;}
    if(!devices.count(selected.uuid))return;
    if(page!=4&&!signedIn())askSignIn(page);else startFeature(page);
}
// 讀取失敗或位址改變後，頁面沒有這台裝置的資料。
bool lostSolo04(){
    if(single04.empty())return false;
    auto it=devices.find(single04);
    if(it==devices.end())return true;
    auto other=[&](const Target& t){return t.uuid!=single04||t.endpoint!=it->second.node.endpoint;};
    return section==5?!work06.valid()&&other(target06):
        section==6?!installOpen07()&&other(support07.target):
        section==7?other(scope.lab?remotePanel.configurationTarget:support08.target):
        section==8&&other(hardware15.target);
}
void signInSolo04(int x,int y){
    act(x,y,200,"Sign in",[]{int page=section;if(leaveSolo04())askSignIn(page);},true);
}
void renderLost04(){
    label(host04,22,125,"This page could not be loaded.",ink,20);
    if(!signedIn())signInSolo04(22,170);
    else act(22,170,200,"Try again",[]{loadSolo04(section);},true);
}
// 紀錄由新到舊排列。同一次操作只留下最新的一筆，略過排入佇列與送出的過程。
// 排程重複執行時編號相同，以送出的紀錄區分每一次。指示燈沒有編號，改以動作名稱配對。
void mergeRuns04(LogRows& logs){
    set<string> shown,seen;
    LogRows kept;
    for(auto& r:logs){
        const bool led=r[4].rfind("Indicator LED ",0)==0;
        if(r[1]=="0"&&!led){kept.push_back(r);continue;}
        const auto key=led?r[4]:r[1];
        auto is=[&](const char* s){return r[5].rfind(s,0)==0;};
        const bool start=is("Dispatching")||is("Requested"),queued=is("Queued"),plan=is("Scheduled")||is("Paused")||is("Deleted");
        if(plan)kept.push_back(r);
        else if(queued){if(!seen.count(key))kept.push_back(r);shown.erase(key);}
        else{
            if(!shown.count(key))kept.push_back(r);
            if(start)shown.erase(key);else shown.insert(key);
        }
        if(!plan)seen.insert(key);
    }
    logs=move(kept);
}
// 這台裝置最近的操作紀錄，需要稽核權限。
void recent04(lv_obj_t* parent,int x,int y,int w,int rows,const string& uuid){
    if(!access09::user.can('a'))return;
    LogRows logs;
    try{logs=powerLogs(0,{uuid},60);}catch(const exception&){return;}
    // 只列出操作，不含讀取。
    logs.erase(remove_if(logs.begin(),logs.end(),[](auto& r){
        return (r[4].rfind("Remote ",0)==0&&r[4].substr(7)=="Reload")||(r[4].size()>7&&r[4].compare(r[4].size()-7,7," / Read")==0);
    }),logs.end());
    mergeRuns04(logs);
    if(int(logs.size())>rows)logs.resize(rows);
    label(parent,x,y,"Recent operations",teal);
    if(logs.empty())label(parent,x,y+30,"No operations yet.",muted);
    for(int n=0;n<int(logs.size());n++){
        auto row=box(parent,x,y+28+40*n,w,38,n%2?panel:0x192e45,6);
        auto cell=[&](int at,int width,const string& s,int color){
            auto t=label(row,at,9,s,color);
            lv_obj_set_size(t,width,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        };
        const auto result=outcome04(logs[n][5]); // 最後一段是操作者，這裡不顯示
        cell(10,144,dateText(stoll(logs[n][0])),muted);
        cell(162,160,action04(logs[n][4]),ink);
        cell(330,w-340,result.substr(0,result.rfind(" / ")),teal);
    }
}
// 包含這台裝置的排程，回傳列數。完整清單在側欄的排程頁。
bool canSchedule04();
int plans04(int x,int y,const string& uuid){
    if(!canSchedule04())return 0;
    vector<Schedule> items;
    for(auto& [id,j]:plans)if(any_of(j.targets.begin(),j.targets.end(),[&](auto& t){return t.uuid==uuid;}))items.push_back(j);
    if(items.empty())return 0;
    sort(items.begin(),items.end(),[](auto& a,auto& b){return make_pair(!a.enabled,a.due)<make_pair(!b.enabled,b.due);});
    label(host04,x,y,tr("Schedules")+"   "+to_string(items.size()),teal);
    const int count=min(3,int(items.size()));
    for(int i=0;i<count;i++){
        auto j=items[i];const int at=y+28+40*i;
        box(host04,x,at,580,38,i%2?panel:0x192e45,6);
        line04(x+10,at+9,144,dateText(j.due),j.enabled?ink:muted);
        line04(x+162,at+9,130,tr(j.action));
        line04(x+300,at+9,68,tr(modes[j.repeat+1]),muted);
        const bool shared=j.targets.size()>1;
        // 包含其他裝置的排程只能在這裡暫停，編輯要到排程頁。
        if(!j.enabled&&shared){line04(x+372,at+9,206,tr("Paused")+"   /   "+tr("DEVICES")+": "+to_string(j.targets.size()),muted);continue;}
        auto b=lv_obj_get_parent(act(x+412,at+2,164,j.enabled?"Pause":"Edit / enable",[j]()mutable{
            if(!j.enabled){editJob(j);return;}
            j.enabled=false;savePlan(j);plans[j.id]=j;stamp(j,"Paused");
        }));
        lv_obj_set_height(b,34);lv_obj_center(lv_obj_get_child(b,0));
    }
    return count;
}
// 電源控制的左側：目前狀態與最近的操作，取代裝置清單。
void soloPower04(){
    auto& t=draft.targets.front();
    const auto status=checkTarget(t);
    const auto state=status.empty()?lastPower[t.uuid]:"";
    listsPower04=true;
    label(host04,22,108,"Host power",muted);
    label(host04,22,130,status.empty()?tr(state.empty()?"Unknown":state):"-",powerTint(state),28);
    label(host04,222,108,"Connection",muted);
    line04(222,138,status=="Skipped: sign in required"?160:370,session04(t),status.empty()?teal:muted,20);
    if(status=="Skipped: sign in required")signInSolo04(392,118);
    int y=190,rows=10;
    if(const int used=plans04(22,y,t.uuid)){y+=used*40+42;rows-=used+1;}
    recent04(host04,22,y,580,rows,t.uuid);
}
