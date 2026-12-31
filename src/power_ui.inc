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
// 各分頁都從側欄開啟，並保留側欄。
lv_obj_t* host04=nullptr; // 目前放置元件的容器
lv_obj_t* rail11();
int railWidth11();
void arrange11();
bool covered11();
bool raised04=false; // 暫時蓋在裝置詳情或其他視窗上，按 Back 返回
bool paged04(){return powerPanel&&!raised04;}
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
    const int x=753;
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
// 稽核保存英文原文，顯示時翻譯認得的部分。裝置與帳號名稱、代碼與數值保留原文。
string action04(const string& raw){
    for(const string start:{"Indicator LED","Boot once","Remote"})
        if(raw.rfind(start+" ",0)==0){
            auto rest=raw.substr(start.size()+1);
            return tr(start)+" "+tr(rest=="Cd"?"CD / DVD":rest=="Hdd"?"Hard disk":rest=="BiosSetup"?"BIOS setup":rest=="Pxe"?"PXE":rest);
        }
    string text;
    for(size_t at=0;;){
        auto next=raw.find(" / ",at);
        auto part=raw.substr(at,next==string::npos?next:next-at);
        // 新增與刪除後面是帳號名稱。
        for(const string start:{"Add ","Delete ","Firmware "})if(part.rfind(start,0)==0&&tr(part)==part){
            text+=tr(start.substr(0,start.size()-1))+" "+part.substr(start.size());part.clear();break;
        }
        text+=tr(part);
        if(next==string::npos)return text;
        text+=" / ";at=next+3;
    }
}
// 結果的最後一段是操作者。
string outcome04(const string& raw){
    // BIOS 讀取紀錄以逗號分段，「原因 數量」只翻譯原因。
    if(raw.rfind("editable ",0)==0||raw.rfind("read only, ",0)==0){
        auto tail=raw.rfind(" / ");
        string text;
        for(size_t at=0;at<tail;){
            auto next=min(raw.find(", ",at),tail);
            auto part=raw.substr(at,next-at),count=string();
            if(part.rfind("read only: ",0)==0){text+=tr("read only: ");part.erase(0,11);}
            auto space=part.rfind(' ');
            if(space!=string::npos&&part.find_first_not_of("0123456789",space+1)==string::npos&&tr(part.substr(0,space))!=part.substr(0,space)){
                count=part.substr(space);part.resize(space);
            }
            text+=(count.empty()?lang10::say(part):tr(part))+count;
            if(next<tail)text+=", ";
            at=next+2;
        }
        return tail==string::npos?raw:text+raw.substr(tail);
    }
    string text;
    for(size_t at=0;;){
        auto next=raw.find(" / ",at);
        if(next==string::npos)return text+raw.substr(at);
        text+=lang10::say(raw.substr(at,next-at))+" / ";at=next+3;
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
        const string texts[]={dateText(stoll(cells[0])),cells[1],"",cells[3],action04(cells[4]),outcome04(cells[5])};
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
vector<Target> managed04();
// 連線狀態的文字，各頁一致。
string session04(const Target& t){
    auto status=checkTarget(t);
    return tr(status.empty()?"Ready":status);
}
#include "event_ui.inc"
#include "config_ui.inc"
#include "firmware_ui.inc"
#include "firmware_install_ui.inc"
bool installOpen07(){return install07.open;}
string* pasteField07(){return &install07.hash;}
// 選擇一台裝置，供需要單一裝置的頁面使用。always 表示未登入也能選，second 是登入後才有的第二個按鈕。
void chooseDevice04(const char* verb,function<void(const Target&)> pick,bool always=false,const char* second=nullptr,function<void(const Target&)> other={}){
    auto p=host04;
    label(p,22,112,"Choose a device",ink,20);
    label(p,22,165,"DEVICE",muted);label(p,340,165,"ACCOUNT",muted);label(p,540,165,"SESSION",muted);
    auto items=managed04();
    items.erase(remove_if(items.begin(),items.end(),[](auto& t){return !permitted09('v',t.uuid);}),items.end());
    pages04(int(items.size()));
    if(items.empty())label(p,22,211,"Sign in from Discovery first.",teal);
    for(int i=offset04;i<min(offset04+9,int(items.size()));i++){
        const Target t=items[i];int y=192+51*(i-offset04);
        deviceCell04(p,22,y+2,300,t.uuid,t.endpoint);line04(340,y+11,184,t.account);
        auto status=checkTarget(t);
        line04(540,y+11,second&&status.empty()?100:236,session04(t),status.empty()?teal:muted);
        if(second&&status.empty())act(648,y,136,second,[t,other]{other(t);});
        if(always||status.empty())act(792,y,186,verb,[t,pick]{pick(t);},true);
    }
}
#include "remote_ui.inc"
#include "hardware_ui.inc"
void renderAudit(){
    auto p=host04;
    act(780,34,220,"Backup inventory",[]{
        sensitive09('a',[]{powerMessage="Backup created: "+save09(false);});
    });
    const char* names[]={"TIME","JOB","DEVICE","ACCOUNT","ACTION","OUTCOME"};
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
// 群組與電源控制共用的裝置清單，點 + 依序選取。
void deviceList04(){
    auto p=host04;
    auto items=managed04();
    pages04(int(items.size()));
    label(p,22,112,tr("Managed devices")+"   /   "+to_string(draft.targets.size())+" "+tr("selected"),ink,20);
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
        auto status=session04(t);
        auto power=ok?tr(lastPower[t.uuid]):"";
        lv_point_t size;
        lv_text_get_size(&size,status.c_str(),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        // 原因較長時分成兩行。可用時第二行為電源狀態。
        bool tall=!ok&&size.x>130;
        line04(484,tall||!power.empty()?y+2:y+11,130,status,ok?teal:muted,tall?40:20);
        if(!power.empty())line04(484,y+20,130,power,muted,20);
    }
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
    deviceList04();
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
    act(x,494,half,"Select matching",[]{
        draft.targets.clear();
        for(auto& t:managed04()){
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
    line04(x,598,w,tr("Rename and detach apply to the path above and its subgroups. Devices and tags are kept."),muted,36);
    line04(0,702,740,tr("Select devices in order, then open Power control. Ctrl+A clears a field."),muted);
}
// 狀態訊息的顏色，操作失敗時改用警示色。
int tone04(const string& text){return !text.empty()&&text==failure04?0xffbb76:teal;}
void renderPower(){
    auto p=host04;
    if(reviewing){
        line04(22,108,956,tr("Review")+"   /   "+tr(draft.action)+"   /   "+tr(modes[mode04])+(draft.due?"   /   "+dateText(draft.due):""));
        line04(22,138,956,tr("May interrupt service or cause data loss.")+"   "+tr("Gap between devices (seconds)")+": "+gap04+"   /   "+tr("DEVICES")+": "+to_string(draft.targets.size()),0xffbb76);
        label(p,22,165,"ORDER",muted);label(p,94,165,"DEVICE",muted);label(p,390,165,"ACCOUNT",muted);label(p,590,165,"STATUS",muted);
        pages04(int(draft.targets.size()));
        for(int i=offset04;i<min(offset04+9,int(draft.targets.size()));i++){
            auto& t=draft.targets[i];int y=192+51*(i-offset04);
            line04(22,y+11,60,to_string(i+1));
            deviceCell04(p,94,y+2,280,t.uuid,t.endpoint);line04(390,y+11,190,t.account);
            auto problem=checkTarget(t);
            line04(590,y+11,388,tr(problem.empty()?"Check capabilities at dispatch":problem),muted);
        }
        act(0,690,120,"Edit",[]{navigate04(0);});
        edit04(132,690,200,confirm04,"Type YES");
        act(344,690,260,draft.due?"Confirm schedule":"Confirm and run",[]{sensitive09('p',approve04);},true);
        return;
    }
    deviceList04();
    const int x=622,w=356,half=172;
    if(!access09::user.can('p')){label(p,x,112,"Power controls restricted",muted);return;}
    label(p,x,112,draft.id?"Edit schedule":"Choose action",ink,20);
    for(int i=0;i<8;i++)act(x+(w-half)*(i%2),146+46*(i/2),half,actions[i],[i]{draft.action=actions[i];},draft.action==actions[i]);
    label(p,x,342,"Timing   /   local time",muted);
    const int modeX[]={0,108,190,280},modeW[]={104,78,86,76};
    for(int i=0;i<4;i++)if(i||!draft.id)act(x+modeX[i],368,modeW[i],modes[i],[i]{
        mode04=i;if(when04.empty())when04=dateText(time(nullptr)+300);
    },mode04==i);
    if(mode04)edit04(x,416,w,when04,"YYYY-MM-DD HH:MM:SS");
    label(p,x,482,"Gap between devices (seconds)",muted);
    edit04(x+w-90,470,90,gap04,"0");
    act(x,540,100,"New",[]{draft={};mode04=0;gap04="5";when04.clear();});
    act(x+112,540,w-112,"Review targets",review04,true);
    line04(0,702,740,tr("Select devices in execution order. Ctrl+A clears the active field."),muted);
}
bool canSchedule04(){return access09::user.can('p')&&access09::user.global();}
// 排程由電源控制頁建立，這裡檢視、暫停與刪除。
void renderSchedules(){
    auto p=host04;
    line04(22,112,956,tr("Pause before editing. To resume, review and confirm again. A running batch must be stopped separately."),muted);
    const char* heads[]={"TIME","REPEAT","ACTION","DEVICES","STATUS"};
    const int x[]={22,200,300,460,560},w[]={170,90,150,90,106};
    for(int i=0;i<5;i++)label(p,x[i],165,heads[i],muted);
    pages04(int(plans.size()));
    if(plans.empty())label(p,22,211,"No schedules. Create one in Power control by choosing devices, an action and a time.",teal);
    int i=0;
    for(auto& [id,j]:plans){
        if(i++<offset04||i>offset04+9)continue;
        int y=192+(i-offset04-1)*51;
        const string cells[]={dateText(j.due),tr(modes[j.repeat+1]),tr(j.action),to_string(j.targets.size()),tr(j.enabled?"Active":"Paused")};
        for(int k=0;k<5;k++)line04(x[k],y+11,w[k],cells[k],k<4?ink:j.enabled?teal:muted);
        act(676,y,166,j.enabled?"Pause":"Edit / enable",[j]()mutable{
            if(!j.enabled){editJob(j);return;}
            j.enabled=false;savePlan(j);plans[j.id]=j;stamp(j,"Paused");
        });
        if(!j.enabled)act(852,y,126,"Delete",[j]{
            removePlan(j.id);plans.erase(j.id);if(draft.id==j.id){draft={};mode04=0;}
            stamp(j,"Deleted");
        });
    }
}
void renderPage04(){
    const bool power=section==0,planning=section==2,remote=section==7,inventory=section==8;
    const bool grouping=section==1,events=section==4,config=section==5,firmware=section==6;
    const bool allowed=planning?canSchedule04():access09::user.can(power||remote||inventory?'v':grouping?'g':events?'v':config?'c':firmware?'f':'a');
    host04=box(powerPanel,0,0,1000,800,0x091626,0);
    lv_obj_align(host04,LV_ALIGN_CENTER,raised04?0:railWidth11()/2,0);
    if(raised04)act(888,30,112,"Back",[]{lv_obj_delete_async(powerPanel);powerPanel=host04=nullptr;raised04=false;});
    label(host04,0,24,power?"Power control":inventory?"Inventory":planning?"Schedules":remote?"Remote console":grouping?"Groups":events?"Events":config?"Configuration":firmware?"Firmware":"Audit",ink,28);
    if(power)label(host04,0,64,tr(scope.lab?"Simulator":"Management")+"   /   "+tr("Commands run in the selected order after confirmation."),muted);
    else if(config)label(host04,0,64,tr(scope.lab?"Simulator":"Management")+"   /   "+tr("One change at a time, reviewed before it is sent."),muted);
    else if(!firmware)label(host04,0,64,inventory?"Read-only. Read from the BMC and not saved.":planning?"Schedules run only while this application stays open.":remote?scope.lab?"HTML5 console, virtual media and one-time boot source.":"Open the BMC web page in your browser to use its remote console.":grouping?"For batch actions, filters and limiting account access.":events?"Click a row to show the full text.":"Click an outcome to show the full text below.",muted);
    else if(allowed)label(host04,0,64,note07(),muted);
    box(host04,0,88,1000,578,panel);
    if(!allowed)label(host04,22,125,"Access denied for this role or group.",muted,20);
    else if(power)renderPower();
    else if(planning)renderSchedules();
    else if(inventory)render15();
    else if(remote)render08();
    else if(grouping)renderGroups();
    else if(events)renderEvents();
    else if(config)renderConfig();
    else if(firmware)render07();
    else renderAudit();
    auto page=host04;
    line04(0,757,runs.empty()?1000:750,events?lang10::say(eventStatus):config||remote?say06(powerMessage):lang10::say(powerMessage),tone04(events?eventStatus:powerMessage));
    if(!runs.empty())act(770,747,230,"Stop pending",[]{for(auto& r:runs)r.cancel=true;});
    if(events)eventDialogs();
    host04=page;
}
void render04(){
    powerDirty=false;listBar::events=false;lv_obj_clean(powerPanel);handlers.clear();
    host04=powerPanel;
    arrange11();
    renderPage04();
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
        poll06();tick07();pollSupport07();poll15();tickInstall07();poll08();pollSupport08();pollBoot08();if(!update07.id&&!work06.valid()&&!remotePanel.work.valid()&&!support08.write.valid())pumpPower();
        if(powerPanel&&powerDirty&&!(listBar::events&&listBar::held)&&!menuOpen05())render04();
    }catch(const exception& e){
        for(auto& r:runs)r.cancel=true;
        powerMessage=e.what();powerDirty=true;
    }
}
