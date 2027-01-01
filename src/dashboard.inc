// \u9996\u9801\u8207\u6e05\u55ae\u5171\u7528\u540c\u4e00\u4efd\u5df2\u6388\u6b0a\u7684\u88dd\u7f6e\u6458\u8981\u3002
namespace dash11 {
enum View {Home,Scan,InventoryView,Monitoring,Rack};
struct Summary {
    Node node;
    string link="Unknown",health="Unknown",cpu="-",fan="-",power="-",fw="-";
    long long sampled=0;
    string group,tags,account;
    string session="Not signed in"; // 登入狀態，與感測器是否讀得到無關
    string state="Skipped: sign in required"; // 連線狀態，內容與硬體清單相同
    bool signIn=false; // 尚未登入，且目前的帳號可以登入
};
Summary summarize(const Node& n,const string& firmware,const string& power,
                  bool live,bool offline,const string& health,const Samples& samples,long long stamp){
    Summary r{n};
    if(!firmware.empty())r.fw=firmware;
    if(!power.empty())r.power=power;
    r.sampled=stamp;
    if(offline)r.session="Offline";
    else if(live)r.session="Signed in";
    if(offline)r.link="Offline";
    if(!live||offline||!stamp)return r;
    r.link="Online";
    bool known=false,missing=samples.partial;
    int level=health=="Critical"?2:health=="Warning"?1:0;
    double cpu=-INFINITY,fan=INFINITY;
    for(auto& s:samples){
        if(!s.measured())continue;
        string state=s.state();
        if(state=="Unknown"){missing=true;continue;}
        known=true;
        level=max(level,state=="Critical"?2:state=="Warning"?1:0);
        string key=s.name+" "+s.id;
        for(auto& c:key)c=char(toupper((unsigned char)c));
        if(s.unit=="C"&&key.find("CPU")!=string::npos)cpu=max(cpu,s.value);
        if(s.unit=="RPM"&&key.find("FAN")!=string::npos)fan=min(fan,s.value);
    }
    if(isfinite(cpu))r.cpu=fmt(prefs::temperature(cpu))+" "+prefs::unit();
    if(isfinite(fan))r.fan=fmt(fan);
    r.health=level==2?"Critical":level?"Warning":known&&!missing?"Normal":"Unknown";
    return r;
}
const char* titles[]={"Total devices","Online","Offline","Warning","Critical","Unknown"};
const int colors[]={ink,0x65e3ac,muted,0xffc467,0xff818a,0xb7c5dc};
const char* navText[]={"Dashboard","Discovery","Devices","Groups","Monitoring","Power control","Firmware","Remote console","Events","Settings","About","Rack View","Audit","Configuration","Schedules","Inventory","Locator LED"};
const char* symbols[]={LV_SYMBOL_HOME,LV_SYMBOL_REFRESH,LV_SYMBOL_LIST,LV_SYMBOL_DIRECTORY,LV_SYMBOL_CHARGE,LV_SYMBOL_POWER,LV_SYMBOL_DOWNLOAD,LV_SYMBOL_KEYBOARD,LV_SYMBOL_BELL,LV_SYMBOL_SETTINGS,"i",LV_SYMBOL_BARS,LV_SYMBOL_FILE,LV_SYMBOL_EDIT,LV_SYMBOL_LOOP,LV_SYMBOL_DRIVE,LV_SYMBOL_GPS};
// 側欄由上到下的項目，分成裝置、操作、紀錄與系統四組，組間以細線隔開。
const int navCount=17,navStep=31,navGap=7,navGroups=4,navOrder[navCount]={0,1,2,3,4,15,5,16,13,7,6,8,14,12,11,9,10};
int navGroup(int i){return i==9||i==10?3:i==8||i==11||i==12||i==14?2:i<3?0:1;}
bool match(const Summary& r,int i){
    return i==0||(i<3?r.link:r.health)==titles[i];
}
View view=Home;
int pages[5]={},filter=0;
bool folded=false;
vector<string> picked;
vector<Summary> visible;
lv_obj_t *area,*rail,*nav[navCount],*navLabel[navCount],*navIcon[navCount],*navRing,*divider[navGroups],*railBase,*stats[6],*numbers[6],*heading,*caption,*mode,*head,*clearBtn,*batch,*signBtn,*foldBtn,*brand,*scopeText,*mark,*foot,*environment,*rule,*clockText,*dateLabel,*ipName,*ipText;
int currentView(){return view==Rack?11:view==Monitoring?4:int(view);}
// 事件與稽核頁開啟時，側欄標示該頁。
int painted=-1;
int currentNav(){return page11()>=0?page11():currentView();}
void paintNav(){
    painted=currentNav();
    for(int i=0;i<navCount;i++){
        lv_obj_set_style_bg_color(nav[i],lv_color_hex(prefs::color(i==painted?0x193d49:0x101f32)),0);
        auto color=lv_color_hex(prefs::color(i==painted?teal:muted));
        lv_obj_set_style_text_color(navLabel[i],color,0);lv_obj_set_style_text_color(navIcon[i],color,0);
        if(i==10)lv_obj_set_style_border_color(navRing,color,0);
    }
}
void render();
void cell(lv_obj_t*,int,int,const string&,int);
#include "query112.inc"
#include "watch_filter.inc"
#include "scan_range.inc"
void go(View v,int which=-1){
    pages[view]=page;
    typing112=false;resetRange();
    if(which==0||(which>0&&view!=InventoryView))resetQuery112();
    if(which>=3)query112.health.clear();
    view=v;
    page=pages[v];
    if(which>=0){if(filter!=which)picked.clear();filter=which;page=0;}
    render();
}
// 連往掃描範圍的本機位址，由主迴圈定期更新。
void showIp(){
    auto ip=localIp11();
    lv_label_set_text(ipText,ip.empty()?"-":ip.c_str());
}
// 沿用設定頁的 12 或 24 小時制。
void showClock(time_t now){
    char date[16],text[16];
    auto t=localtime(&now);
    strftime(date,sizeof date,"%Y-%m-%d",t);
    strftime(text,sizeof text,prefs::saved[prefs::Clock]?"%I:%M:%S %p":"%H:%M:%S",t);
    lv_label_set_text(dateLabel,date);lv_label_set_text(clockText,text);
}
const int navIconWidth=24;
void sidebar(){
    int w=folded?76:220;
    lv_obj_set_width(rail,w);
    lv_obj_align(area,LV_ALIGN_CENTER,w/2,0);
    for(auto o:{brand,mark,foot,railBase})lv_obj_set_hidden(o,folded);
    lv_label_set_text(foldBtn,folded?LV_SYMBOL_RIGHT:LV_SYMBOL_LEFT);
    lv_obj_set_x(lv_obj_get_parent(foldBtn),folded?18:168);
    for(int i=0;i<navCount;i++){
        lv_obj_set_width(nav[i],w-24);
        // 圖示置中於固定寬度的欄位，文字從同一直線開始。
        lv_obj_align(navIcon[i],LV_ALIGN_LEFT_MID,folded?(w-24-navIconWidth)/2:8,0);
        lv_obj_align(navLabel[i],LV_ALIGN_LEFT_MID,42,0);
        lv_obj_set_hidden(navLabel[i],folded);
    }
    lv_obj_align(navRing,LV_ALIGN_LEFT_MID,(folded?(w-24-navIconWidth)/2:8)+(navIconWidth-16)/2,0);
    for(auto o:divider)if(o)lv_obj_set_width(o,w-48);
}
void cellAt(lv_obj_t* parent,int x,int y,int width,const string& text,int color){
    if(text=="-"){box(parent,x,y+8,14,1,muted,0);return;}
    auto t=label(parent,x,y,text,color,prefs::saved[prefs::Font]?16:14);
    lv_obj_set_width(t,width);
    lv_label_set_long_mode(t,LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(t,22);
}
void cell(lv_obj_t* parent,int x,int width,const string& text,int color=ink){cellAt(parent,x,12,width,text,color);}
// 一次登入多台的進度或結果，顯示在清單下方。
string signNote;
bool signing=false;
void selection(){
    const int guests=view==InventoryView&&canPick11()?needSignIn11(picked):0;
    lv_label_set_text(signBtn,(tr("Sign in to selected")+"  ("+to_string(guests)+")").c_str());
    lv_obj_set_hidden(lv_obj_get_parent(signBtn),!guests||signing);
    lv_label_set_text(batch,(tr("Batch Power Control")+"  ("+to_string(picked.size())+")").c_str());
    lv_obj_set_hidden(lv_obj_get_parent(batch),!canBatch11()||view!=InventoryView||picked.empty());
    lv_obj_set_hidden(lv_obj_get_parent(clearBtn),!canPick11()||view!=InventoryView||picked.empty());
}
#include "overview.inc"
#include "rack.inc"
// 清單以捲軸瀏覽，page 是第一列的索引。
lv_obj_t* listTrack=nullptr;
vector<string> signedIn; // 已納管且目前登入中
// 裝置清單的欄位，由左到右。id 供排序辨識，7 是連線狀態。
// 名稱與 IP 位址（含帳號）顯示在同一欄的上下兩行，標題分開以便各自排序。
struct Column11 {int id,x;const char* title;};
const Column11 columns11[]={{0,56,"NAME"},{1,136,"IP address"},{7,246,"SESSION"},{2,358,"Host power"},{3,470,"Health"},{4,564,"CPU temp"},{5,662,"Fan RPM"},{6,770,"BMC FW"}};
const int columnCount11=8,columnEnd11=876; // 右側留給登入按鈕
int columnWidth11(int i){return (i+1<columnCount11?columns11[i+1].x:columnEnd11)-columns11[i].x;}
// 監控清單的裝置欄與 Groups 頁相同：名稱在上、端點與帳號在下，旁邊是群組與標籤。
const int monitorX[]={56,262,386,500,598,682,768,880,994};
struct ScanColumns {bool maker;int endpoint,endpointWidth,source,sourceWidth;};
ScanColumns scanColumns(){return prefs::saved[prefs::Maker]?ScanColumns{true,270,170,670,155}:ScanColumns{false,338,280,628,198};}
int shownRows(){return view==Home?3:view==Monitoring?8:10;}
int rowHeight(){return view==Monitoring?51:41;}
bool menuOpen(){
    return view==Monitoring?watchOpen():view==InventoryView&&(lv_dropdown_is_open(group112)||lv_dropdown_is_open(health112));
}
// 選項較多時，以滾輪捲動展開的選單。
void scrollMenu(int turns){
    for(auto o:{group112,health112,watchMenus[0],watchMenus[1],watchMenus[2],watchMenus[3]})
        if(lv_dropdown_is_open(o))lv_obj_scroll_by_bounded(lv_dropdown_get_list(o),0,turns*60,LV_ANIM_OFF);
}
void drawList(){
    lv_obj_clean(tableBox);
    for(int i=0;i<shownRows()&&page+i<int(rows.size());i++){
        int index=page+i;
        auto& n=rows[index];
        auto row=box(tableBox,0,i*rowHeight(),1000,rowHeight(),i%2?0x162a40:panel,0);
        auto data=reinterpret_cast<void*>(uintptr_t(index));
        if(view==Scan){
            auto at=scanColumns();
            cell(row,28,at.endpoint-38,name11(n));cell(row,at.endpoint,at.endpointWidth,n.endpoint);
            cell(row,at.source,at.sourceWidth,n.announced?"SSDP + HTTPS":"HTTPS",teal);
            if(n.uuid.empty()){
                bool changed=any_of(report.issues.begin(),report.issues.end(),[&](auto& c){return c.endpoint==n.endpoint&&!c.previous.empty();});
                cell(row,833,156,tr(changed?"Certificate changed":"Confirm certificate"),changed?0xff818a:0xffc467);
            }else{
                bool managed=saved11(n.uuid),live=managed&&find(signedIn.begin(),signedIn.end(),n.uuid)!=signedIn.end();
                auto state=tr(live?"Signed in":managed?"Managed":"Discovered");
                int shade=live?0x00d15a:managed?0x5aa9ff:0xb7c5dc;
                cell(row,833,156,state,shade);
                // 字型沒有粗體，已納管的裝置錯開 1 像素再畫一次讓筆畫加粗。
                if(managed)cell(row,834,155,state,shade);
            }
            if(at.maker){
                auto maker=n.maker+(n.maker.empty()||n.model.empty()?"":" / ")+n.model;
                cell(row,450,210,maker.empty()?"-":maker);
            }
        }else{
            auto& r=visible[index];
            if(view==InventoryView&&canPick11()){
                bool chosen=find(picked.begin(),picked.end(),n.uuid)!=picked.end();
                auto b=button(row,5,1,40,chosen?LV_SYMBOL_OK:"+",[](lv_event_t*){},chosen);
                lv_obj_add_event_cb(lv_obj_get_parent(b),[](lv_event_t* e){
                    auto k=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
                    if(k>=rows.size())return;
                    auto& id=rows[k].uuid;
                    if(!signing&&!signNote.empty()){signNote.clear();update112=true;}
                    auto it=find(picked.begin(),picked.end(),id);
                    bool add=it==picked.end();
                    if(add)picked.push_back(id);else picked.erase(it);
                    auto obj=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
                    lv_label_set_text(lv_obj_get_child(obj,0),add?LV_SYMBOL_OK:"+");
                    lv_obj_set_style_bg_color(obj,lv_color_hex(prefs::color(add?teal:0x203851)),0);
                    lv_obj_set_style_text_color(lv_obj_get_child(obj,0),lv_color_hex(prefs::color(add?panel:ink)),0);
                    selection();
                },LV_EVENT_CLICKED,data);
            }else label(row,18,view==Monitoring?17:12,r.link=="Online"?LV_SYMBOL_OK:r.link=="Offline"?LV_SYMBOL_CLOSE:"?",r.link=="Online"?teal:muted);
            string fields[]={n.name,n.endpoint,tr(r.power),tr(r.health),r.cpu,r.fan,r.fw,tr(r.state)};
            // 沒有持續讀取的裝置以灰色顯示電源，表示是最後已知狀態。
            bool wide=view==Monitoring;
            const bool enter=r.signIn&&view!=Monitoring; // 儀表板與已納管裝置另有登入按鈕，監控點選該列登入
            const int device=(wide?monitorX[1]-monitorX[0]:columns11[2].x-columns11[0].x)-6;
            cellAt(row,56,wide?6:1,device,n.name,ink);
            cellAt(row,56,wide?25:19,device,n.endpoint+(r.account.empty()?"":" / "+r.account),muted);
            if(wide){
                const int group=monitorX[2]-monitorX[1]-6;
                cellAt(row,monitorX[1],6,group,r.group.empty()?"-":r.group,ink);
                if(!r.tags.empty())cellAt(row,monitorX[1],25,group,r.tags,muted);
            }
            auto shade=[&](int j){
                if(j==7)return r.state=="Ready"?teal:muted;
                return j==3?hue(r.health=="Normal"?"OK":r.health):j==2?r.link=="Online"?powerTint(r.power):muted:ink;
            };
            // 連線狀態的原因較長時分成兩行。
            auto stateCell=[&](int x,int y,int width){
                cellAt(row,x,y,width,fields[7],shade(7));
                lv_point_t size;
                lv_text_get_size(&size,fields[7].c_str(),lang10::font(prefs::saved[prefs::Font]?16:14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
                if(size.x>width){auto t=lv_obj_get_child(row,-1);lv_obj_set_y(t,y-11);lv_obj_set_height(t,40);}
            };
            if(wide){
                stateCell(monitorX[2],17,monitorX[3]-monitorX[2]-6);
                for(int j=2;j<7;j++)cellAt(row,monitorX[j+1],17,monitorX[j+2]-monitorX[j+1]-6,fields[j],shade(j));
            }else for(int i=2;i<columnCount11;i++){
                int id=columns11[i].id,width=columnWidth11(i)-6;
                if(id==7)stateCell(columns11[i].x,12,width);
                else cell(row,columns11[i].x,width,fields[id],shade(id));
            }
            // 尚未登入時，登入按鈕顯示在最右側，點選該列也會進入登入畫面。
            if(enter){
                auto b=lv_obj_get_parent(button(row,876,4,110,"Sign in",[](lv_event_t*){},true));
                lv_obj_set_height(b,33);
                lv_obj_add_event_cb(b,[](lv_event_t* e){
                    auto k=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
                    if(k<rows.size())detail11(rows[k],false,true);
                },LV_EVENT_CLICKED,data);
            }
        }
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto k=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(k>=rows.size())return;
            if(rows[k].uuid.empty())certificate11(rows[k].endpoint);
            else detail11(rows[k],view==Monitoring,view!=Scan);
        },LV_EVENT_CLICKED,data);
    }
    int last=min(page+shownRows(),int(rows.size()));
    lv_label_set_text(pager,rows.empty()?"":(to_string(page+1)+" - "+to_string(last)+"   /   "+to_string(rows.size())).c_str());
}
void render(){
    // 拖曳捲軸時先不重建清單，放開後再更新。
    if((listTrack&&listBar::held)||listBar::events){update112=true;return;}
    update112=false;
    managedOnly=view!=Scan;
    lv_obj_set_hidden(tools112,view!=InventoryView);
    lv_obj_set_hidden(watchBar,view!=Monitoring);
    lv_obj_set_hidden(rangeTools,view!=Scan);
    lv_obj_set_width(caption,view==Scan?540:590);
    paintRange();
    paintNav();
    lv_label_set_text(heading,tr(navText[currentView()]).c_str());
    lv_label_set_text(caption,(tr("Scope")+"   /   "+scopeName11()+"   /   "+tr(rangeName)).c_str());
    lv_obj_set_hidden(lv_obj_get_parent(actionLabel),view!=Scan);
    lv_obj_set_hidden(environment,view==Scan||view==InventoryView);
    lv_obj_set_hidden(lv_obj_get_parent(filterLabel),view==Rack||view==Monitoring||view==InventoryView);
    lv_label_set_text(actionLabel,tr(!canScan11()?"Read only":active?"Cancel":"Discover").c_str());
    lv_label_set_text(filterLabel,tr(view==Home?"Select devices":view==Scan?
        (filterMode==0?"All sources":filterMode==1?"SSDP only":"HTTPS only"):filter?"All":"Discovery").c_str());
    lv_obj_clean(tableBox);lv_obj_clean(head);
    rows.clear();visible.clear();
    int values[6]={};
    long long last=0;
    signedIn.clear();
    if(listTrack){lv_obj_delete(listTrack);listTrack=listBar::track=listBar::thumb=nullptr;}
    if(view==Scan){
        for(auto& r:snapshot11())if(r.session=="Signed in")signedIn.push_back(r.node.uuid);
        for(auto& n:report.nodes){
            values[0]++;values[n.announced?1:2]++;
            if(!filterMode||(filterMode==1)==n.announced)rows.push_back(n);
        }
        // 待核對憑證的端點沒有 UUID，點選後開啟確認視窗。
        for(auto& c:report.issues)if(!filterMode||(filterMode==1)==c.announced)
            rows.push_back({"",tr("Unconfirmed device"),c.endpoint,c.announced,c.maker,c.model});
        values[3]=report.failed+report.conflicts;
    }else{
        auto all=snapshot11();
        if(view==InventoryView)groupOptions112(all);
        if(view==Monitoring)watchOptions(all);
        picked.erase(remove_if(picked.begin(),picked.end(),[&](auto& id){
            return none_of(all.begin(),all.end(),[&](auto& r){return r.node.uuid==id;});
        }),picked.end());
        for(auto& r:all){
            for(int i=0;i<6;i++)values[i]+=match(r,i);
            last=max(last,r.sampled);
            if(view==InventoryView&&(!match(r,filter)||!satisfies112(r)))continue;
            if(view==Monitoring&&!watched(r))continue;
            visible.push_back(move(r));
        }
        if(view==InventoryView&&query112.column>=0)sort(visible.begin(),visible.end(),less112);
        for(auto& r:visible)rows.push_back(r.node);
    }
    if(view==Home&&!values[0])lv_label_set_text(filterLabel,tr("Discovery").c_str());
    if(view==InventoryView){
        picked.erase(remove_if(picked.begin(),picked.end(),[](auto& id){
            return none_of(rows.begin(),rows.end(),[&](auto& n){return n.uuid==id;});
        }),picked.end());
    }
    selection();
    lv_obj_set_hidden(rack12::root,view!=Rack);
    if(view==Rack){
        rack12::refresh();
        return;
    }
    const char* discovery[]={"Discovered","SSDP + HTTPS","HTTPS only","Unverified"};
    for(int i=0;i<6;i++){
        bool scan=view==Scan;
        lv_obj_set_hidden(stats[i],scan&&i>=4);
        if(scan&&i>=4)continue;
        lv_obj_set_x(stats[i],i*(scan?254:169));
        lv_obj_set_width(stats[i],scan?238:155);
        lv_obj_set_clickable(stats[i],!scan);
        lv_label_set_text(lv_obj_get_child(stats[i],0),tr(scan?discovery[i]:titles[i]).c_str());
        lv_label_set_text_fmt(numbers[i],"%d",values[i]);
        lv_obj_set_style_text_color(numbers[i],lv_color_hex(prefs::color(scan?ink:colors[i])),0);
        lv_obj_set_style_bg_color(stats[i],lv_color_hex(prefs::color(view==InventoryView&&filter==i?0x214453:panel)),0);
    }
    string line=view==Scan?lang10::say(rangeBad?rangeError:status):tr("Last sample")+"   /   "+(last?time11(last):tr("Not sampled"));
    if(view!=Scan)line+="     /     "+tr("Connection")+" "+tr("Unknown")+"   "+to_string(values[0]-values[1]-values[2]);
    const bool told=view==InventoryView&&!signNote.empty();
    lv_label_set_text(statusLabel,(told?signNote:line).c_str());
    lv_obj_set_style_text_color(statusLabel,lv_color_hex(prefs::color(told?teal:muted)),0);
    string title=tr(view==Scan?"Device nodes":view==Monitoring?"Select a device for sensor history":
        view==InventoryView?titles[filter]:"Managed devices")+"   /   "+to_string(rows.size());
    lv_label_set_text(mode,title.c_str());
    if(view==Monitoring)lv_label_set_text(caption,title.c_str());
    if(view==InventoryView)lv_label_set_text(caption,(title+"    /    "+scopeName11()).c_str());
    const char* cols[]={"Device","Group / tags","SESSION","Host power","Health","CPU temp","Fan RPM","BMC FW"};
    if(view==Scan){
        auto at=scanColumns();
        label(head,28,12,"NAME",muted);label(head,at.endpoint,12,"ENDPOINT",muted);
        if(at.maker)label(head,450,12,"MANUFACTURER / MODEL",muted);
        label(head,at.source,12,"SOURCE",muted);label(head,833,12,"STATE",muted);
    }else if(view==Monitoring)for(int j=0;j<8;j++)cell(head,monitorX[j],monitorX[j+1]-monitorX[j]-6,tr(cols[j]),muted);
    else for(int i=0;i<columnCount11;i++){
        auto& c=columns11[i];
        if(view==InventoryView)sortable112(c.id,c.x,columnWidth11(i),c.title);
        else if(i!=1)cell(head,c.x,columnWidth11(i)-6,tr(i?c.title:"Device"),muted);
    }
    overview111();
    listBar::top=page;
    // 捲軸與清單同高，儀表板的清單較矮。
    int y=lv_obj_get_style_y(tableBox,LV_PART_MAIN)+2,height=shownRows()*rowHeight()-4;
    listBar::create(area,990,y,height,int(rows.size()),shownRows(),[]{page=listBar::top;drawList();});
    listTrack=listBar::track;page=listBar::top;
    drawList();
    if(rows.empty()){
        auto t=label(tableBox,0,0,view==Scan&&active?"Discovering Redfish services...":
            view!=Scan&&!values[0]?"No managed devices":"No matching nodes",muted,20);
        lv_obj_center(t);
    }
}

void create(){
    auto root=lv_screen_active();
    lv_obj_set_style_bg_color(root,lv_color_hex(prefs::color(0x0a1525)),0);
    rail=box(root,0,0,220,lv_pct(100),0x101f32,0);
    mark=box(rail,9,15,64,64,0x101f32,0);
    about::chip(mark,0,0);
    brand=label(rail,80,21,"BMC",ink,20);
    foot=label(rail,80,49,"v" APP_VERSION,muted);
    foldBtn=button(rail,168,26,40,LV_SYMBOL_LEFT,[](lv_event_t*){folded=!folded;sidebar();});
    int y=92,group=-1;
    for(auto& o:divider)o=nullptr;
    for(int i:navOrder){
        if(canOpen11(i)){
            if(group>=0&&navGroup(i)!=group){y+=navGap;divider[navGroup(i)]=box(rail,24,y-5,172,1,0x254058,0);}
            group=navGroup(i);
        }
        navLabel[i]=button(rail,12,y,196,navText[i],[](lv_event_t* e){
            for(int j=0;j<navCount;j++)if(lv_event_get_current_target(e)==nav[j]){
                if(!leavePage11(j))return;
                if(j<3)go(View(j));
                else if(j==4)go(Monitoring);
                else if(j==11)go(Rack);
                else navigate11(j);
                return;
            }
        });
        nav[i]=lv_obj_get_parent(navLabel[i]);
        lv_obj_set_height(nav[i],navStep-2);
        navIcon[i]=label(nav[i],0,0,string(symbols[i]),muted);
        lv_obj_set_width(navIcon[i],navIconWidth);lv_obj_set_style_text_align(navIcon[i],LV_TEXT_ALIGN_CENTER,0);
        if(i==10){
            navRing=box(nav[i],0,0,16,16,0,8);
            lv_obj_set_style_bg_opa(navRing,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(navRing,1,0);
        }
        if(canOpen11(i))y+=navStep;
        else lv_obj_set_hidden(nav[i],true);
    }
    listBtn=navLabel[2];
    // 權限範圍、事件提示與時間固定在側欄底部。
    railBase=box(rail,0,0,220,144,0x101f32,0);
    lv_obj_align(railBase,LV_ALIGN_BOTTOM_LEFT,0,0);
    scopeText=label(railBase,24,2,scopeName11(),muted);
    lv_obj_set_width(scopeText,180);lv_obj_set_height(scopeText,38);
    eventBadge=label(railBase,24,42,"",teal);lv_obj_set_width(eventBadge,182);
    // 目前時間與本機 IP 排成兩列，右側對齊。
    rule=box(railBase,24,85,182,1,0x254058,0);
    clockText=label(railBase,24,92,"",ink,16);
    dateLabel=label(railBase,0,94,"",muted);
    ipName=label(railBase,24,118,"Local IP",muted);
    ipText=label(railBase,0,118,"",ink);
    for(auto o:{dateLabel,ipText}){
        int y=lv_obj_get_style_y(o,LV_PART_MAIN);
        lv_obj_align(o,LV_ALIGN_TOP_RIGHT,-14,y);
    }
    showClock(time(nullptr));showIp();
    area=box(root,0,0,1000,800,0x0a1525,0);
    sidebar();
    heading=label(area,0,28,"Dashboard",ink,28);
    caption=label(area,0,72,"",muted);
    lv_obj_set_width(caption,590);lv_obj_set_height(caption,24);
    actionLabel=button(area,814,35,186,"Discover",[](lv_event_t*){
        if(active)discovery11();else applyRange();
    },true);
    for(int i=0;i<6;i++){
        auto b=stats[i]=box(area,i*169,110,155,99,panel);
        label(b,14,15,titles[i],muted);
        numbers[i]=label(b,14,48,"0",colors[i],28);
        lv_obj_set_style_bg_color(b,lv_color_hex(prefs::color(0x254760)),LV_STATE_PRESSED);
        lv_obj_add_event_cb(b,[](lv_event_t* e){
            for(int j=0;j<6;j++)if(lv_event_get_current_target(e)==stats[j]){go(InventoryView,j);return;}
        },LV_EVENT_CLICKED,nullptr);
    }
    environment=box(area,814,40,186,32,0x193d49,16);
    lv_obj_center(label(environment,0,0,lab11()?"Simulator":"Management",teal));
    toolsCreate112();watchCreate();rangeCreate();
    overview=box(area,0,225,1000,344,0x0a1525,0);
    mode=label(area,0,241,"",ink,20);
    clearBtn=button(area,604,27,106,"Clear",[](lv_event_t*){picked.clear();if(!signing)signNote.clear();render();});
    signBtn=button(area,340,27,250,"Sign in to selected",[](lv_event_t*){signIn11(picked);},true);
    batch=button(area,725,27,275,"Batch Power Control",[](lv_event_t*){batch11(picked);},true);
    filterLabel=button(area,814,232,186,"All sources",[](lv_event_t*){
        if(view==Scan){filterMode=(filterMode+1)%3;page=0;render();}
        else if(view==Home&&rows.empty())go(Scan);
        else if(view==Home||filter)go(InventoryView,0);
        else go(Scan);
    });
    head=box(area,0,288,1000,42,0x1c324a,0);
    tableBox=box(area,0,330,1000,410,panel,0);
    statusLabel=label(area,0,762,"",muted);
    lv_obj_set_width(statusLabel,710);lv_obj_set_height(statusLabel,24);
    pager=label(area,758,762,"");lv_obj_set_width(pager,242);
    lv_obj_set_style_text_align(pager,LV_TEXT_ALIGN_RIGHT,0);
    listTrack=nullptr;
    rack12::create();
    render();
}
}
