extern string eventStatus,eventTerm,imeText;
extern vector<string> openedEvent;
bool clearOpen05();
void closeClear05();
extern string proposed06;
string* pasteField07();
lv_obj_t *powerPanel=nullptr;
bool powerTestMode=false,reviewing=false;
Schedule draft;
int section=0,offset04=0,mode04=0;
string groupPath,tags04,newName,when04,gap04="5",confirm04;
string* editing=nullptr;
deque<function<void()>> handlers;
const string modes[]={"Now","Once","Daily","Weekly"};
// 群組、事件、稽核、韌體與裝置設定是側欄頁面，開啟時保留側欄。其餘分頁蓋滿視窗。
lv_obj_t* host04=nullptr; // 目前放置元件的容器
lv_obj_t* rail11();
int railWidth11();
void arrange11();
bool covered11();
bool raised04=false; // 暫時蓋在裝置詳情或其他視窗上，按 Back 返回
bool side04(){return section==1||(section>=3&&section<=6);}
bool paged04(){return powerPanel&&side04()&&!raised04;}
void navigate04(int n){
    section=n;offset04=0;editing=nullptr;openedEvent.clear();closeClear05();reviewing=false;powerDirty=true;
    // 移到側欄下層，側欄才能顯示並接受點選。
    if(paged04()&&lv_obj_get_index(powerPanel)>lv_obj_get_index(rail11()))lv_obj_move_to_index(powerPanel,lv_obj_get_index(rail11()));
}
// 從側欄離開時使用，不可在面板自己的事件中呼叫。
void closePower04(){
    if(!powerPanel)return;
    lv_obj_delete(powerPanel);powerPanel=host04=nullptr;raised04=false;
    editing=nullptr;openedEvent.clear();closeClear05();listBar::events=false;
}
void openPower(){
    raised04=false;
    powerPanel=host04=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x091626,0);
    navigate04(0);
}
bool menuOpen05();
void closeMenus05();
void powerKey(SDL_Event& e){
    if(menuOpen05()&&e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){closeMenus05();return;}
    if(clearOpen05()){
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){closeClear05();powerDirty=true;}
        return;
    }
    if(!openedEvent.empty()){
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){openedEvent.clear();powerDirty=true;}
        return;
    }
    if(!editing)return;
    if(section==4)offset04=0;
    if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_v&&(e.key.keysym.mod&KMOD_CTRL)&&editing==pasteField07()){
        if(auto text=SDL_GetClipboardText()){
            auto hash=fw::cleanHash(text);SDL_free(text);
            if(hash.empty())powerMessage="The SHA-256 must be 64 hexadecimal characters.";
            else{*editing=hash;powerMessage.clear();}
        }
        powerDirty=true;return;
    }
    if(e.type==SDL_KEYDOWN){
        if(e.key.keysym.sym==SDLK_BACKSPACE&&!editing->empty())lang10::eraseLast(*editing);
        if(e.key.keysym.sym==SDLK_RETURN)editing=nullptr;
        if(editing&&e.key.keysym.sym==SDLK_a&&(e.key.keysym.mod&KMOD_CTRL))editing->clear();
    }
    if(e.type==SDL_TEXTINPUT&&editing==&eventTerm){
        if(editing->size()+strlen(e.text.text)<=120)*editing+=e.text.text;
    }else if(e.type==SDL_TEXTINPUT)for(unsigned char c:string(e.text.text))
        if(c>=32&&c<127&&editing->size()<(editing==&proposed06||editing==pasteField07()?120:40))*editing+=char(c);
    powerDirty=true;
}
string failure04; // 最近一次操作失敗的訊息，以不同顏色顯示
lv_obj_t* act(int x,int y,int w,string text,function<void()> fn,bool highlight=false,bool translate=true){
    handlers.push_back(move(fn));
    auto t=button(host04,x,y,w,text,[](lv_event_t*){},highlight,translate);
    lv_obj_add_event_cb(lv_obj_get_parent(t),[](lv_event_t* e){
        editing=nullptr;powerDirty=true;failure04.clear();closeMenus05();
        try{(*static_cast<function<void()>*>(lv_event_get_user_data(e)))();}
        catch(const exception& ex){(section==4?eventStatus:powerMessage)=failure04=ex.what();}
    },LV_EVENT_CLICKED,&handlers.back());
    return t;
}
void edit04(int x,int y,int w,string& v,string hint){
    auto shown=v+(editing==&v?imeText:"");
    string s=shown.empty()?tr(hint):lang10::tail(shown,max(1,w/(&v==&eventTerm?16:10)-3));
    auto t=act(x,y,w,s+(editing==&v?" |":""),[&v]{editing=&v;},editing==&v,false);
    if(shown.empty())lv_obj_set_style_text_opa(t,LV_OPA_50,0); // 提示文字較淡，避免誤認為已填入
}
void line04(int x,int y,int width,string s,int color=ink,int height=0){
    auto l=label(host04,x,y,s,color);
    lv_obj_set_width(l,width);lv_label_set_long_mode(l,LV_LABEL_LONG_MODE_DOTS);
    if(height)lv_obj_set_height(l,height);
}
void pages04(int count){
    if(offset04>=count)offset04=count?((count-1)/9)*9:0;
    int x=side04()?753:997;
    act(x,690,58,LV_SYMBOL_LEFT,[]{offset04=max(0,offset04-9);});
    label(host04,x+81,702,to_string(offset04/9+1)+" / "+to_string(max(1,(count+8)/9)),muted);
    act(x+183,690,64,LV_SYMBOL_RIGHT,[count]{if(offset04+9<count)offset04+=9;});
}
void review04(){
    if(draft.targets.empty()||draft.action.empty())throw runtime_error("Choose devices and an action first.");
    if(gap04.empty()||gap04.size()>4||gap04.find_first_not_of("0123456789")!=string::npos||stoi(gap04)>3600)
        throw runtime_error("Gap must be 0 to 3600 seconds.");
    draft.gap=stoi(gap04);
    draft.due=mode04?parseLocal(when04):0;
    if(mode04&&draft.due<=time(nullptr))throw runtime_error("Choose a future local time.");
    draft.repeat=max(0,mode04-1);
    confirm04.clear();reviewing=true;offset04=0;editing=&confirm04;
    powerMessage="Check every target. Unsupported devices will be skipped.";
}
void approve04(){
    access09::require('p');
    for(auto& t:draft.targets)if(!permitted09('p',t.uuid))throw runtime_error("Outside authorized group");
    if(mode04&&!access09::user.global())throw runtime_error("Schedules require global power access");
    if(!reviewing||confirm04!="YES")throw runtime_error("Type YES to confirm.");
    if(draft.due&&draft.due<=time(nullptr))throw runtime_error("Time elapsed. Edit the start time.");
    if(!draft.id)draft.id=jobId();
    else if(plans.count(draft.id)&&plans.at(draft.id).enabled)throw runtime_error("Pause the schedule before editing.");
    draft.enabled=true;
    if(draft.due){
        savePlan(draft);plans[draft.id]=draft;stamp(draft,"Scheduled");
        powerMessage="Scheduled while this application stays open.";
    }else enqueue(draft);
    navigate04(draft.due?2:access09::user.can('a')?3:0); // 沒有稽核權限時留在電源頁
    draft={};mode04=0;
}
void editJob(Schedule j){
    draft=j;mode04=j.repeat+1;gap04=to_string(j.gap);when04=dateText(j.due);
    navigate04(0);
}
// 目前的裝置名稱。裝置移除後只剩端點可供辨識。
string deviceName04(const string& uuid){
    auto it=devices.find(uuid);
    return it==devices.end()?"-":displayName(it->second);
}
// 上行為裝置名稱，下行為端點。
void deviceCell04(lv_obj_t* row,int x,int y,int width,const string& uuid,const string& endpoint){
    const string lines[]={deviceName04(uuid),endpoint};
    for(int i=0;i<2;i++){
        auto t=label(row,x,y+18*i,lines[i],i?muted:ink);
        lv_obj_set_size(t,width,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
    }
}
// 稽核清單以捲軸瀏覽，offset04 是第一列的索引。捲動時只重畫看得到的列。
const int auditLines=10,auditX[]={8,158,276,432,532,706,962};
lv_obj_t *auditBox=nullptr,*auditPager=nullptr;
LogRows shownAudit;
int totalAudit=0;
void drawAudit(){
    try{shownAudit=powerLogs(offset04);}
    catch(const exception& ex){powerMessage=ex.what();return;}
    lv_obj_clean(auditBox);
    for(int n=0;n<int(shownAudit.size());n++){
        auto& cells=shownAudit[n];
        auto row=box(auditBox,0,52*n,964,50,n%2?panel:0x192e45,6);
        deviceCell04(row,auditX[2],7,148,cells[6],cells[2]);
        const string texts[]={dateText(stoll(cells[0])),cells[1],"",cells[3],cells[4],cells[5]};
        for(int i=0;i<6;i++){
            if(i==2)continue;
            auto t=label(row,auditX[i],7,texts[i],i==5?teal:ink);
            lv_obj_set_size(t,auditX[i+1]-auditX[i]-6,36);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        }
        // 結果常比欄位長，點選後在下方顯示全文。
        auto hit=box(row,auditX[5]-8,0,auditX[6]-auditX[5]+8,46,0,0);
        lv_obj_set_style_bg_opa(hit,LV_OPA_TRANSP,0);
        lv_obj_set_clickable(hit,true);
        lv_obj_add_event_cb(hit,[](lv_event_t* e){
            auto i=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(i>=shownAudit.size())return;
            auto& text=shownAudit[i][5];
            powerMessage=text.substr(0,text.rfind(" / "));powerDirty=true;
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(n)));
    }
    lv_label_set_text(auditPager,totalAudit?(to_string(offset04+1)+" - "+to_string(offset04+int(shownAudit.size()))+"   /   "+to_string(totalAudit)).c_str():"");
}
// 既有群組與裝置數，上層群組包含子群組的裝置。
vector<pair<string,int>> folders04;
void listGroups04(){
    map<string,int> found;
    for(auto& [id,d]:devices){
        auto it=groups.find(id);
        if(it==groups.end()||!access09::pathOK(it->second.group))continue;
        for(string folder=it->second.group;;){
            found[folder]++;
            auto cut=folder.rfind('/');
            if(cut==string::npos)break;
            folder.resize(cut);
        }
    }
    folders04.assign(found.begin(),found.end());
}
#include "event_ui.inc"
#include "config_ui.inc"
#include "firmware_ui.inc"
#include "firmware_install_ui.inc"
bool installOpen07(){return install07.open;}
string* pasteField07(){return &install07.hash;}
#include "remote_ui.inc"
void renderAudit(){
    auto p=host04;
    act(780,34,220,"Backup inventory",[]{
        sensitive09('a',[]{powerMessage="Backup created: "+save09(false);});
    });
    string names[]={"TIME","JOB","DEVICE","ACCOUNT","ACTION","OUTCOME"};
    for(int i=0;i<6;i++)label(p,14+auditX[i],108,names[i],muted);
    totalAudit=powerLogCount();
    auditBox=box(p,14,136,964,518,panel,0);
    auditPager=label(p,698,701,"",muted);
    lv_obj_set_width(auditPager,302);lv_obj_set_style_text_align(auditPager,LV_TEXT_ALIGN_RIGHT,0);
    listBar::top=offset04;
    listBar::create(p,985,136,518,totalAudit,auditLines,[]{offset04=listBar::top;drawAudit();});
    offset04=listBar::top;listBar::events=listBar::track!=nullptr;
    drawAudit();
}
// 依端點排序的已納管裝置。
vector<Target> managed04(){
    vector<Target> items;
    for(auto& [id,d]:devices)items.push_back({id,d.node.endpoint,d.user});
    sort(items.begin(),items.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
    return items;
}
// 選取按鈕，數字為執行順序。
void pick04(int x,int y,int w,const Target& t){
    auto& v=draft.targets;
    auto it=find_if(v.begin(),v.end(),[&](auto& a){return a.uuid==t.uuid;});
    int n=it==v.end()?0:int(it-v.begin()+1);
    act(x,y,w,n?to_string(n):"+",[t,n]{
        auto& a=draft.targets;
        if(n&&n<=int(a.size()))a.erase(a.begin()+n-1);else if(!n)a.push_back(t);
    },n);
}
const int groupLines=5;
int groupTop=0;
lv_obj_t* groupBox=nullptr;
void drawGroups04(){
    lv_obj_clean(groupBox);
    for(int n=0;n<min(groupLines,int(folders04.size())-groupTop);n++){
        auto& [path,count]=folders04[groupTop+n];
        bool current=path==groupPath;
        auto row=box(groupBox,0,34*n,340,32,current?0x1e4250:n%2?panel:0x192e45,6);
        auto t=label(row,10,7,path,current?teal:ink);
        lv_obj_set_size(t,260,20);lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
        t=label(row,274,7,to_string(count),muted);
        lv_obj_set_width(t,56);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_RIGHT,0);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto i=size_t(groupTop)+size_t(uintptr_t(lv_event_get_user_data(e)));
            if(i>=folders04.size())return;
            groupPath=folders04[i].first;editing=nullptr;powerDirty=true;
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(n)));
    }
}
void renderGroups(){
    auto p=host04;
    auto items=managed04();
    pages04(int(items.size()));
    label(p,22,112,"Managed devices   /   "+to_string(draft.targets.size())+" selected",ink,20);
    act(484,102,104,"Clear",[]{draft.targets.clear();});
    label(p,22,165,"ORDER",muted);label(p,94,165,"DEVICE",muted);label(p,284,165,"GROUP / TAGS",muted);label(p,484,165,"SESSION",muted);
    if(items.empty())label(p,22,220,"Sign in from Discovery to add a managed device.",teal);
    for(int i=offset04;i<min(offset04+9,int(items.size()));i++){
        auto& t=items[i];int y=192+51*(i-offset04);
        pick04(22,y,56,t);
        deviceCell04(p,94,y+2,180,t.uuid,t.endpoint);
        auto a=groups[t.uuid];
        line04(284,y+2,190,a.group.empty()?"-":a.group,a.group.empty()?muted:ink,20);
        line04(284,y+20,190,a.tags,muted,20);
        bool ok=checkTarget(t).empty();
        line04(484,y+11,110,ok?"Ready "+lastPower[t.uuid]:"Unavailable",ok?teal:muted);
    }
    const int x=622,w=356,half=172;
    label(p,x,112,"Existing groups",ink,20);
    auto total=label(p,x+w-126,117,"Devices",muted);
    lv_obj_set_width(total,100);lv_obj_set_style_text_align(total,LV_TEXT_ALIGN_RIGHT,0);
    listGroups04();
    groupBox=box(p,x,144,340,170,panel,0);
    listBar::top=groupTop;
    listBar::create(p,x+w-8,144,168,int(folders04.size()),groupLines,[]{groupTop=listBar::top;drawGroups04();});
    groupTop=listBar::top;listBar::events=listBar::track!=nullptr;
    drawGroups04();
    if(folders04.empty())lv_obj_set_width(label(p,x,152,"No groups yet. Enter a path below and assign devices.",muted),w);
    line04(x,322,w,tr("Select devices with +. Type a new path or pick a group above, then press Add to group."),muted,36);
    edit04(x,362,w,groupPath,"Group path, e.g. Lab/Rack1");
    edit04(x,406,w,tags04,"Tags, optional");
    act(x,450,half,"Add to group",[]{
        if(draft.targets.empty())throw runtime_error(tr("Select devices with + on the left first."));
        if(groupPath.empty())throw runtime_error(tr("Enter a group path, for example Lab/Rack1."));
        if(!access09::pathOK(groupPath))throw runtime_error(tr("Group paths use letters, numbers, spaces and _ - . with / between levels."));
        listGroups04();
        bool fresh=none_of(folders04.begin(),folders04.end(),[](auto& f){return f.first==groupPath;});
        int count=0;
        for(auto& t:draft.targets)if(devices.count(t.uuid)){assignGroup(t.uuid,{groupPath,tags04});count++;}
        groups=getGroups();
        powerMessage=tr(fresh?"Group created":"Added to group")+"   "+groupPath+"   /   "+to_string(count);
    },true);
    act(x+w-half,450,half,"Remove from group",[]{
        if(draft.targets.empty())throw runtime_error(tr("Select devices with + on the left first."));
        int count=0;
        for(auto& t:draft.targets){
            auto a=groups.find(t.uuid);
            if(a==groups.end()||a->second.group.empty())continue;
            assignGroup(t.uuid,{"",a->second.tags});count++;
        }
        groups=getGroups();powerMessage=tr("Removed from group")+"   /   "+to_string(count);
    });
    act(x,494,half,"Select matching",[items]{
        draft.targets.clear();
        for(auto& t:items){
            auto a=groups[t.uuid];
            if((groupPath.empty()||a.group==groupPath||a.group.find(groupPath+"/")==0)&&
                (tags04.empty()||(","+a.tags+",").find(","+tags04+",")!=string::npos))draft.targets.push_back(t);
        }
        navigate04(0);
    });
    act(x+w-half,494,half,"Detach group",[]{moveGroup(groupPath,"");groups=getGroups();});
    edit04(x,546,236,newName,"New path");
    act(x+244,546,112,"Rename",[]{
        if(newName.empty())throw runtime_error("Enter a new group path.");
        moveGroup(groupPath,newName);groups=getGroups();groupPath=newName;
    });
    line04(x,598,w,"Rename and detach apply to the path above and its subgroups. Devices and tags are kept.",muted);
    line04(0,702,740,"Select devices in order, then open Power control. Ctrl+A clears a field.",muted);
}
// 狀態訊息的顏色，操作失敗時改用警示色。
int tone04(const string& text){return !text.empty()&&text==failure04?0xffbb76:teal;}
void renderPage04(){
    const bool grouping=section==1,events=section==4,config=section==5,firmware=section==6;
    const bool allowed=access09::user.can(grouping?'g':events?'v':config?'c':firmware?'f':'a');
    host04=box(powerPanel,0,0,1000,800,0x091626,0);
    lv_obj_align(host04,LV_ALIGN_CENTER,raised04?0:railWidth11()/2,0);
    if(raised04)act(888,30,112,"Back",[]{lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;raised04=false;});
    label(host04,0,24,grouping?"Groups":events?"Events":config?"Configuration":firmware?"Firmware":"Audit",ink,28);
    if(config)label(host04,0,64,tr(scope.lab?"Simulator":"Management")+"   /   "+tr("One change at a time, reviewed before it is sent."),muted);
    else if(!firmware)label(host04,0,64,grouping?"For batch actions, filters and limiting account access.":events?"Click a row to show the full text.":"Click an outcome to show the full text below.",muted);
    else if(allowed)label(host04,0,64,note07(),muted);
    box(host04,0,88,1000,578,panel);
    if(!allowed)label(host04,22,125,"Access denied for this role or group.",muted,20);
    else if(grouping)renderGroups();
    else if(events)renderEvents();
    else if(config)renderConfig();
    else if(firmware)render07();
    else renderAudit();
    auto page=host04;
    line04(0,757,runs.empty()?1000:750,events?eventStatus:powerMessage,tone04(events?eventStatus:powerMessage));
    if(!runs.empty())act(770,747,230,"Stop pending",[]{for(auto& r:runs)r.cancel=true;});
    if(events)eventDialogs();
    host04=page;
}
void render04(){
    powerDirty=false;listBar::events=false;lv_obj_clean(powerPanel);handlers.clear();
    host04=powerPanel;
    arrange11();
    if(side04()){renderPage04();return;}
    auto p=powerPanel;
    if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())act(32,24,112,"Back",[]{update07=FirmwareJob{};lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;});
    label(p,170,31,scope.lab?"Power   /   Lab":"Power   /   Live",ink,20);
    string tabs[]={"Power","Groups","Schedules","Audit","Events","Config","Firmware","Remote"};
    if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())for(int i=0,x=366;i<8;i++){
        if(i==1||(i>=3&&i<=6))continue; // 群組、稽核、事件、裝置設定與韌體由側欄開啟
        act(x,24,286,tabs[i],[i]{remotePanel=RemotePanel{};update07=FirmwareJob{};navigate04(i);},section==i);
        x+=295;
    }
    box(p,30,88,1216,578,panel);
    const char rights[]={'v','g','p','a','v','c','f','v'};
    if(section<0||section>7||!access09::user.can(rights[section])||(section==2&&!access09::user.global()))
        label(p,52,125,"Access denied for this role or group.",muted,20);
    else if(section==7)render08();
    else if(reviewing){
        label(p,50,108,"Review   /   "+draft.action+"   /   "+modes[mode04]+"   /   "+dateText(draft.due),ink,20);
        label(p,50,151,"May interrupt service or cause data loss.   Gap "+gap04+" s   /   "+to_string(draft.targets.size())+" targets   /   Type YES to confirm.",0xffbb76);
        pages04(int(draft.targets.size()));
        for(int i=offset04;i<min(offset04+9,int(draft.targets.size()));i++){
            auto& t=draft.targets[i];int y=196+50*(i-offset04);
            line04(52,y,660,to_string(i+1)+"    "+t.account+" @ "+t.endpoint);
            line04(726,y,480,checkTarget(t).empty()?"Check capabilities at dispatch":checkTarget(t),muted);
        }
        act(32,690,132,"Edit",[]{navigate04(0);});
        edit04(184,690,150,confirm04,"YES");
        act(354,690,244,draft.due?"Confirm schedule":"Confirm and run",[]{sensitive09('p',approve04);},true);
    }else if(section==0){
        auto items=managed04();
        pages04(int(items.size()));
        label(p,52,114,"Managed devices   /   "+to_string(draft.targets.size())+" selected",ink,20);
        act(560,102,114,"Clear",[]{draft.targets.clear();});
        label(p,52,161,"ORDER          ENDPOINT                                  GROUP / TAGS                     SESSION",muted);
        if(items.empty())label(p,52,220,"Sign in from Discovery to add a managed device.",teal);
        for(int i=offset04;i<min(offset04+9,int(items.size()));i++){
            auto& t=items[i];int y=190+51*(i-offset04);
            pick04(52,y,68,t);
            auto a=groups[t.uuid];
            line04(138,y+12,222,t.endpoint);
            line04(367,y+12,184,a.group+"  "+a.tags);
            bool ok=checkTarget(t).empty();
            line04(556,y+12,140,ok?"Ready "+lastPower[t.uuid]:"Unavailable",ok?teal:muted);
        }
        const int x=716;
        if(!access09::user.can('p')){
            label(p,x,114,"Power controls restricted",muted);return;
        }
        label(p,x,114,draft.id?"Edit schedule":"Choose action",ink,20);
        for(int i=0;i<8;i++)act(x+250*(i%2),158+49*(i/2),238,actions[i],[i]{draft.action=actions[i];},draft.action==actions[i]);
        label(p,x,370,"Timing   /   local time",muted);
        for(int i=0;i<4;i++)if(i||!draft.id)act(x+i*124,400,116,modes[i],[i]{
            mode04=i;if(when04.empty())when04=dateText(time(nullptr)+300);
        },mode04==i);
        if(mode04)edit04(x,456,488,when04,"YYYY-MM-DD HH:MM:SS");
        label(p,x,526,"Gap between devices (seconds)",muted);
        edit04(x+344,514,144,gap04,"0");
        act(x,590,144,"New",[]{draft={};mode04=0;gap04="5";when04.clear();});
        act(x+160,590,328,"Review targets",review04,true);
        label(p,36,700,"Select in execution order. Schedules pause on exit. Ctrl+A clears the active field.",muted);
    }else if(section==2){
        pages04(int(plans.size()));
        label(p,52,114,"Schedules   /   local time",ink,20);
        label(p,52,156,"Pause before editing. To resume, review and confirm again. A running batch must be stopped separately.",muted);
        int i=0;
        for(auto& [id,j]:plans){
            if(i++<offset04||i>offset04+9)continue;
            int y=190+(i-offset04-1)*51;
            line04(52,y+12,790,dateText(j.due)+"     "+modes[j.repeat+1]+"     "+j.action+"     x "+to_string(j.targets.size())+(j.enabled?"     Active":"     Paused"));
            act(875,y,173,j.enabled?"Pause":"Edit / enable",[j]()mutable{
                if(!j.enabled){editJob(j);return;}
                j.enabled=false;savePlan(j);plans[j.id]=j;stamp(j,"Paused");
            });
            if(!j.enabled)act(1060,y,140,"Delete",[j]{
                removePlan(j.id);plans.erase(j.id);if(draft.id==j.id){draft={};mode04=0;}
                stamp(j,"Deleted");
            });
        }
    }
    line04(36,757,968,powerMessage,tone04(powerMessage));
    if(!runs.empty())act(1012,747,230,"Stop pending",[]{for(auto& r:runs)r.cancel=true;});
}
void tickPower(){
    static time_t last=0;
    try{
        auto now=time(nullptr);
        if(last!=now){
            last=now;scheduleTick(now);
            if(powerPanel&&section==4&&!testing){
                bool quiet=quietNotices();
                if(quiet!=quiet05){quiet05=quiet;powerDirty=true;}
            }
            if(powerPanel&&section<2&&!reviewing){
                static string prior;
                string next;
                for(auto& [id,d]:devices)next+=id+checkTarget({id,d.node.endpoint,d.user});
                if(next!=prior){prior=next;powerDirty=true;}
            }
        }
        // 收合或展開側欄後重新對齊。
        static int side=0;
        if(side!=railWidth11()){side=railWidth11();powerDirty=true;}
        poll06();tick07();pollSupport07();tickInstall07();poll08();if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())pumpPower();
        if(powerPanel&&powerDirty&&!(listBar::events&&listBar::held)&&!menuOpen05())render04();
    }catch(const exception& e){
        for(auto& r:runs)r.cancel=true;
        powerMessage=e.what();powerDirty=true;
    }
}
