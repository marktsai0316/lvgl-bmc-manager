// \u50c5\u5728\u8a18\u61b6\u9ad4\u6a21\u64ec\u8cc7\u6599\u8207\u64cd\u4f5c\uff0c\u7121\u7db2\u8def\u8207\u8a2d\u5099\u5beb\u5165\u3002
#include "discovery.h"
#include "power.h"
#include "sensors.h"
#include "access.h"
int page=0,filterMode=0;
bool active=false,managedOnly=false;
string status="Ready",rangeName="Local demo";
Report report;
vector<Node> rows;
lv_obj_t *tableBox,*statusLabel,*actionLabel,*pager,*filterLabel,*listBtn,*eventBadge;
string fmt(double v){return to_string(int(v));}
int hue(string s){return s=="OK"?teal:s=="Warning"?0xffc467:s=="Critical"?0xff818a:muted;}
bool canScan11(){return true;}
bool labFixture=true;
bool lab11(){return labFixture;}
bool canBatch11(){return true;}
bool canPick11(){return true;}
int guestFixture=0,asked11=0;
int needSignIn11(const vector<string>&){return guestFixture;}
void signIn11(const vector<string>& ids){asked11=int(ids.size());}
string name11(const Node& n){return n.name;}
bool saved11(string id){return !id.empty()&&isdigit((unsigned char)id[0]);} // A、B 等英文代號為未納管
string scopeName11(){return "Administrator / *";}
string ipFixture="198.51.100.200";
string localIp11(){return ipFixture;}
string time11(long long t){return t==3?"2026-12-19 10:00:00":t==2?"2026-12-19 09:58:12":"2026-12-19 09:56:41";}
int inspected=0,staged=0;
string inspectedId;
void detail11(Node n,bool,bool=false){inspected++;inspectedId=n.uuid;}
string certificateId;
void certificate11(const string& endpoint){certificateId=endpoint;}
void navigate11(int){}
int deniedFixture=-1;
int pageFixture=-1,left11=0;
bool canOpen11(int j){return j!=deniedFixture;}
int page11(){return pageFixture;}
bool stayFixture=false;
bool leavePage11(int){left11++;return !stayFixture;}
int stopped=0,scans=0;
bool canRange=true;
void discovery11(){stopped++;}
bool canRange11(){return canRange;}
// 格式解析由 discovery 測試涵蓋，這裡只需分辨有效與無效。
bool rangeOK(string& text){
    if(text.find('/')==string::npos)text+="/32";
    return regex_match(text,regex("[0-9.]+/(2[4-9]|3[0-2])"));
}
bool rangeFixed=false;
void useRange(string text){rangeName=text;}
string scan11(string text){
    if(!rangeOK(text))return "Enter one IPv4 address or a range from /24 to /32";
    rangeName=text;scans++;return "";
}
void batch11(const vector<string>& ids){staged=int(ids.size());}
namespace dash11 {struct Summary;vector<Summary> snapshot11();}
bool recovered111=false,empty111=false;
LogRows alerts111(){
    if(empty111)return {};
    return {{"1","3",recovered111?"OK":"Critical",recovered111?"CPU temperature normal":"CPU temperature high"},
            {"2","2","Warning","Fan speed low"},{"5","1","OK","Voltage normal"},{"13","0","Critical","Hidden device"}};
}
Trend112 online112(){
    Trend112 bins;bins.fill(-1);
    if(!empty111)for(int i=0;i<97;i++)if(i<39||i>45)
        bins[i]=i==96?10:clamp(8+i/25+int(round(1.2*sin(i*.19)))+(i%8==0?1:0),0,12);
    return bins;
}
#include "rack.h"
RackLayout demoRack;
bool editRackFixture=true;
bool canEditRack(){return editRackFixture;}
RackLayout rackLayout(){return demoRack;}
void placeRack(const string& id,RackSlot s){demoRack[id]=s;}
void unplaceRack(const string& id){demoRack.erase(id);}
#include "dashboard.inc"
vector<dash11::Summary> dash11::snapshot11(){
    vector<Summary> out;
    if(empty111)return out;
    access09::Grant grant{"local","Operator","Lab","vp","-"};
    for(int i=1;i<=13;i++){
        if(!grant.allows('v',i==13?"LabOther":"Lab/A"))continue;
        string n=to_string(i);
        Samples s={{"CPU","CPU temperature","C",i==1&&!recovered111?95.:i==2?83.:41.+i,80,90},
                   {"Fan","CPU fan","RPM",1200.+i*50,850,550,true}};
        out.push_back(summarize({n,"Server "+n,"192.0.2."+n,false},"1.0."+n,
            i==3?"Off":i==4?"":"On",i!=4,i==3,"OK",s,i==4?0:3));
        out.back().state=i==3?"Skipped: not discovered":i==4?"Skipped: sign in required":"Ready";
        out.back().signIn=i==4;out.back().account="operator";
        out.back().group=i<=6?"Lab/A":"Lab/B/West";if(i%2)out.back().tags="web";
    }
    return out;
}
// 掃描範圍：只有 Enter 或「探索」會套用，無效內容不可開始掃描。
void testRange(){
    using namespace dash11;
    auto expect=[](bool v,int line=__builtin_LINE()){if(!v)throw runtime_error("Range check failed "+to_string(line));};
    auto type=[](const char* s){SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,s,sizeof e.text.text);key112(e);};
    auto press=[](SDL_Keycode k,int mod=0){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.mod=Uint16(mod);key112(e);};
    auto text=[]{return string(lv_textarea_get_text(rangeInput));};
    auto go11=[]{lv_obj_send_event(lv_obj_get_parent(actionLabel),LV_EVENT_CLICKED,nullptr);};
    expect(lv_obj_has_state(rangeInput,LV_STATE_DISABLED)==!canRange);
    expect(lv_obj_is_hidden(rangeTools));
    go(Scan);
    expect(!lv_obj_is_hidden(rangeTools)&&lv_obj_is_hidden(tools112));
    if(!canRange){
        expect(text().empty()&&tr("Loopback lab")==lv_textarea_get_placeholder_text(rangeInput));
        lv_obj_send_event(rangeInput,LV_EVENT_CLICKED,nullptr);type("1");expect(text().empty());
        int before=stopped;go11();expect(stopped==before+1&&!scans);
        go(Home);return;
    }
    expect(text()=="192.0.2.0/24");
    type("9");expect(text()=="192.0.2.0/24"); // 尚未點選欄位
    lv_obj_send_event(rangeInput,LV_EVENT_CLICKED,nullptr);
    press(SDLK_a,KMOD_CTRL);expect(text().empty());
    type("198.51.100.7x");expect(text()=="198.51.100.7"&&rangeName=="192.0.2.0/24"&&!scans);
    press(SDLK_RETURN);expect(scans==1&&rangeName=="198.51.100.7/32"&&text()==rangeName&&!typingRange);
    lv_obj_send_event(rangeInput,LV_EVENT_CLICKED,nullptr);
    press(SDLK_BACKSPACE);press(SDLK_BACKSPACE);type("16");go11();
    expect(scans==1&&rangeBad&&text()=="198.51.100.7/16"&&rangeName=="198.51.100.7/32"&&tr(rangeError)==lv_label_get_text(statusLabel));
    lv_obj_update_layout(statusLabel);
    lv_point_t size;lv_text_get_size(&size,tr(rangeError).c_str(),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    expect(size.x<=710);
    press(SDLK_BACKSPACE);expect(!rangeBad&&update112);render();expect(tr(status)==lv_label_get_text(statusLabel));
    press(SDLK_ESCAPE);expect(text()==rangeName&&!typingRange);
    lv_obj_send_event(rangeInput,LV_EVENT_CLICKED,nullptr);type("1");go(Home);go(Scan);expect(text()==rangeName&&!typingRange);
    // 掃描中按鈕維持取消，Enter 則改用新範圍。
    active=true;int before=stopped;go11();expect(stopped==before+1&&scans==1);
    lv_obj_send_event(rangeInput,LV_EVENT_CLICKED,nullptr);press(SDLK_RETURN);expect(scans==2);
    active=false;
}
function<void()> linkedPreview;
function<void(const char*)> scrollPreview;
void testDashboard11(){
    using namespace dash11;
    auto expect=[](bool v,int line=__builtin_LINE()){if(!v)throw runtime_error("Dashboard check failed "+to_string(line));};
    // 側欄由上到下的順序：硬體清單在監控之後，韌體在遠端主控台之後，排程在事件之後，稽核與機櫃檢視在事件與設定之間，依用途分成四組，組內間距一致，不碰到下方文字。
    const int order[]={0,1,2,3,4,15,5,16,13,7,6,8,14,12,11,9,10};
    lv_obj_update_layout(rail);
    auto starts=[](int i){return i==3||i==8||i==9;}; // 各組的第一項
    for(int k=1;k<navCount;k++)expect(lv_obj_get_y(nav[order[k]])-lv_obj_get_y(nav[order[k-1]])==navStep+(starts(order[k])?navGap:0));
    // 圖示與文字各自對齊同一直線，收合時只留置中的圖示。
    for(bool fold:{true,false}){
        folded=fold;sidebar();lv_obj_update_layout(rail);
        for(int i=0;i<navCount;i++){
            expect(lv_obj_get_x(navIcon[i])==lv_obj_get_x(navIcon[0])&&lv_obj_get_width(navIcon[i])==navIconWidth);
            expect(lv_obj_is_hidden(navLabel[i])==fold);
            if(fold)expect(lv_obj_get_x(navIcon[i])*2+navIconWidth==lv_obj_get_width(nav[i]));
            else expect(lv_obj_get_x(navLabel[i])==42&&lv_obj_get_x(navLabel[i])+lv_obj_get_width(navLabel[i])<=lv_obj_get_width(nav[i])-6);
        }
        for(int g=1;g<navGroups;g++){
            int first=g==1?3:g==2?8:9,line=lv_obj_get_y(divider[g]);
            expect(line<lv_obj_get_y(nav[first])&&line>=lv_obj_get_y(nav[first])-navGap&&lv_obj_get_x(divider[g])*2+lv_obj_get_width(divider[g])==lv_obj_get_width(rail));
        }
        expect(lv_obj_is_hidden(railBase)==fold);
    }
    expect(lv_obj_get_y(nav[0])>=lv_obj_get_y(mark)+lv_obj_get_height(mark));
    expect(lv_obj_get_y(nav[10])+lv_obj_get_height(nav[10])+8<=lv_obj_get_y(railBase));
    expect(lv_obj_get_y(railBase)+lv_obj_get_height(railBase)==lv_obj_get_height(rail));
    // 時間與本機 IP 分成兩列，在事件提示下方，不重疊，也不超出側欄。
    lv_label_set_text(eventBadge,"Recovered\n198.51.100.200");lv_obj_update_layout(rail);
    auto below=[&](lv_obj_t* a,lv_obj_t* b){return lv_obj_get_y(a)+lv_obj_get_height(a)<=lv_obj_get_y(b);};
    auto apart=[&](lv_obj_t* a,lv_obj_t* b){return lv_obj_get_x(a)+lv_obj_get_width(a)+6<=lv_obj_get_x(b);};
    auto shown=[](lv_obj_t* o){return string(lv_label_get_text(o));};
    expect(below(brand,foot)&&below(foot,nav[0])&&apart(foot,lv_obj_get_parent(foldBtn)));
    expect(below(scopeText,eventBadge)&&below(eventBadge,rule)&&below(rule,clockText)&&below(clockText,ipName)&&below(dateLabel,ipText));
    expect(apart(ipName,ipText)&&lv_obj_get_y(ipText)+lv_obj_get_height(ipText)<=lv_obj_get_height(railBase)-4);
    expect(lv_obj_get_x(ipText)+lv_obj_get_width(ipText)==lv_obj_get_x(dateLabel)+lv_obj_get_width(dateLabel));
    expect(shown(ipText)=="198.51.100.200");
    {
        tm t{};t.tm_year=126;t.tm_mon=11;t.tm_mday=30;t.tm_hour=22;t.tm_min=48;t.tm_sec=8;t.tm_isdst=-1;
        auto at=mktime(&t);
        int saved=prefs::saved[prefs::Clock];
        prefs::saved[prefs::Clock]=1;showClock(at);lv_obj_update_layout(rail);
        expect(shown(clockText)=="10:48:08 PM"&&shown(dateLabel)=="2026-12-30"&&apart(clockText,dateLabel));
        prefs::saved[prefs::Clock]=0;showClock(at);lv_obj_update_layout(rail);
        expect(shown(clockText)=="22:48:08"&&apart(clockText,dateLabel));
        prefs::saved[prefs::Clock]=saved;
    }
    ipFixture="208.208.208.208";showIp();lv_obj_update_layout(rail);expect(apart(ipName,ipText));
    ipFixture="";showIp();expect(shown(ipText)=="-");
    ipFixture="198.51.100.200";showIp();lv_label_set_text(eventBadge,"");
    // 沒有權限的項目不顯示，後面的項目往上補。
    for(int denied:{12,13,14,-1}){
        deniedFixture=denied;lv_obj_delete(rail);lv_obj_delete(area);create();lv_obj_update_layout(rail);
        int y=lv_obj_get_y(nav[0]);
        for(int i:order){
            if(starts(i))y+=navGap;
            expect(lv_obj_is_hidden(nav[i])==(i==denied));
            if(i!=denied){expect(lv_obj_get_y(nav[i])==y);y+=navStep;}
        }
    }
    auto click=[](lv_obj_t* o){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);};
    // 開啟側欄頁面時標示該頁，關閉後標示原本的畫面。
    pageFixture=12;paintNav();expect(painted==12);
    pageFixture=-1;paintNav();expect(painted==0);
    left11=0;click(nav[4]);expect(left11==1&&painted==4);
    stayFixture=true;click(nav[0]);expect(left11==2&&painted==4);
    stayFixture=false;click(nav[0]);expect(painted==0);
    auto unknown=summarize({"X","Test","",false},"","",false,false,"OK",{},0);
    expect(unknown.link=="Unknown"&&unknown.health=="Unknown"&&unknown.cpu=="-"&&unknown.power=="-");
    auto critical=summarize({"Y","Test","",false},"","",true,false,"OK",
        {{"Fan","Fan","RPM",400,800,500,true},{"CPU","CPU","C",85,80,90}},1);
    expect(critical.health=="Critical"&&critical.fan=="400"&&critical.cpu=="85 \u00b0C");
    Sensor cpu{"CPU","CPU","C",50,80,90},slot{"Slot","CPU slot","RPM"},silent{"Silent","Silent","C"};
    Sensor code{"Log","Fan log","",128},rail{"Rail","Rail","V",2.95,3.6,3.7,false,3,2.9};
    slot.fixed="Absent";code.fixed="Code";
    auto healthOf=[](const Samples& all){return summarize({"Z","Test","",false},"","",true,false,"OK",all,1).health;};
    expect(healthOf({cpu,slot,code})=="Normal"&&healthOf({cpu,slot,silent})=="Unknown");
    expect(healthOf({slot,code})=="Unknown"&&healthOf({cpu,rail})=="Warning");
    Samples part{cpu};part.partial=true;
    expect(healthOf(part)=="Unknown");
    part.push_back(rail);
    expect(healthOf(part)=="Warning");
    auto totals=[](){
        Distribution d;
        for(auto& r:visible)d.add(r);
        return d;
    };
    expect(shownAlerts==3&&lv_obj_get_child_count(tableBox)==3);
    auto first=totals();
    expect(first.health==array<int,4>{8,1,1,2}&&first.power==array<int,3>{10,1,1});
    page=3;render();expect(lv_obj_get_child_count(tableBox)==3&&rows[9].uuid=="10");
    page=0;recovered111=true;render();
    expect(totals().health==array<int,4>{9,1,0,2}&&totals().power==first.power);
    expect(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(overview,1),5)))==tr("Recovered"));
    empty111=true;render();expect(rows.empty()&&!shownAlerts&&totals().power==array<int,3>{});
    empty111=false;recovered111=false;render();
    int counts[]={12,10,1,1,1,2};
    for(int i=0;i<6;i++){
        expect(atoi(lv_label_get_text(numbers[i]))==counts[i]);
        click(stats[i]);expect(view==InventoryView&&int(rows.size())==counts[i]);
        if(i==4)expect(rows[0].uuid=="1"&&visible[0].link=="Online");
    }
    click(stats[0]);
    // 已納管裝置與儀表板只在尚未登入的裝置顯示登入按鈕，監控不顯示。
    auto signs=[]{
        vector<int> found;
        for(uint32_t i=0;i<lv_obj_get_child_count(tableBox);i++){
            auto row=lv_obj_get_child(tableBox,int(i));
            for(uint32_t j=0;j<lv_obj_get_child_count(row);j++){
                auto o=lv_obj_get_child(row,int(j));
                if(lv_obj_get_child_count(o)&&lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)&&lv_label_get_text(lv_obj_get_child(o,0))==tr("Sign in"))found.push_back(page+int(i));
            }
        }
        return found;
    };
    expect(view==InventoryView&&signs().size()==1&&visible[signs()[0]].signIn);
    go(Monitoring);expect(signs().empty());
    {
        // 監控的篩選列：每個條件的結果不重複也不遺漏，重設後恢復全部。
        const int all=int(rows.size());
        auto choose=[](int i,int n){lv_dropdown_set_selected(watchMenus[i],n);lv_obj_send_event(watchMenus[i],LV_EVENT_VALUE_CHANGED,nullptr);render();};
        auto reset=[&]{click(lv_obj_get_child(watchBar,-1));render();};
        expect(all==12&&!lv_obj_is_hidden(watchBar)&&lv_obj_is_hidden(tools112));
        for(int i:{2,3}){
            int sum=0;
            for(int n=1;n<(i==2?3:4);n++){choose(i,n);sum+=int(rows.size());}
            expect(sum==all);choose(i,0);
        }
        int at=int(find(watchIds.begin(),watchIds.end(),"3")-watchIds.begin());
        page=2;choose(0,at);
        expect(rows.size()==1&&rows[0].uuid=="3"&&!page&&atoi(lv_label_get_text(numbers[0]))==all);
        go(InventoryView,0);expect(int(rows.size())==all); // 已納管裝置頁不受影響
        go(Monitoring);expect(rows.size()==1&&watch.device=="3");
        reset();expect(int(rows.size())==all&&watch.device.empty());
        for(size_t i=1;i<watchFolders.size();i++){
            auto group=watchFolders[i];int members=0;
            for(auto& r:snapshot11())members+=r.group==group||r.group.rfind(group+"/",0)==0;
            choose(1,int(i));expect(watch.group==group&&members&&int(rows.size())==members);
            choose(1,0);
        }
        typing112=true;
        SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,"192.0.2.3",sizeof e.text.text);
        key112(e);render();expect(watch.term=="192.0.2.3"&&rows.size()==1&&query112.term.empty());
        SDL_strlcpy(e.text.text,u8"不存在",sizeof e.text.text);key112(e);render();expect(rows.empty());
        e={};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;key112(e);render();
        expect(watch.term.empty()&&!typing112&&int(rows.size())==all);
        lv_dropdown_open(watchMenus[0]);expect(menuOpen());scrollMenu(-1);lv_dropdown_close(watchMenus[0]);expect(!menuOpen());
        reset();
    }
    go(InventoryView,0);
    click(lv_obj_get_child(lv_obj_get_child(tableBox,0),0));
    page++;render();
    click(lv_obj_get_child(lv_obj_get_child(tableBox,0),0));
    expect(string(lv_label_get_text(batch))==tr("Batch Power Control")+"  (2)");
    click(lv_obj_get_parent(batch));expect(staged==2);
    // 選取的裝置中有可以登入的才顯示登入按鈕，登入途中隱藏。結果顯示在清單下方。
    expect(lv_obj_is_hidden(lv_obj_get_parent(signBtn)));
    guestFixture=2;selection();
    expect(!lv_obj_is_hidden(lv_obj_get_parent(signBtn))&&string(lv_label_get_text(signBtn))==tr("Sign in to selected")+"  (2)");
    lv_obj_update_layout(signBtn);expect(lv_obj_get_width(signBtn)+12<=lv_obj_get_width(lv_obj_get_parent(signBtn)));
    click(lv_obj_get_parent(signBtn));expect(asked11==2);
    signing=true;signNote="Signing in   1 / 2";render();
    expect(lv_obj_is_hidden(lv_obj_get_parent(signBtn))&&signNote==lv_label_get_text(statusLabel));
    signing=false;signNote.clear();guestFixture=0;render();
    picked.resize(1000);selection();lv_obj_update_layout(batch);
    expect(lv_obj_get_width(batch)+16<=lv_obj_get_width(lv_obj_get_parent(batch)));
    picked.resize(2);selection();
    report.nodes={{"A","Lab A","192.0.2.30",true},{"B","Lab B","192.0.2.31",false}};
    click(nav[1]);expect(rows.size()==2);
    {
        // 登入有效時顯示 Signed in，離線或登入結束維持 Managed。還沒有讀值也算已登入。
        auto before=report.nodes;
        report.nodes={{"5","S5","192.0.2.5",true,"Lab Systems","Lab-BMC"},{"2","S2","192.0.2.2",true,"Lab Systems"},{"1","S1","192.0.2.1",true,"","Lab-BMC"},
            {"3","S3","192.0.2.3",true},{"4","S4","192.0.2.4",true},{"A","Lab A","192.0.2.30",true}};
        render();
        const char* states[]={"Signed in","Signed in","Signed in","Managed","Managed","Discovered"};
        auto unread=summarize(before[0],"","",true,false,"",{},0);
        expect(unread.session=="Signed in"&&unread.health=="Unknown");
        expect(summarize(before[0],"","",true,true,"OK",{},3).session=="Offline"&&summarize(before[0],"","",false,false,"OK",{},3).session=="Not signed in");
        for(int i=0;i<6;i++)expect(tr(states[i])==lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),3)));
        // 製造商與型號預設不顯示。開啟後有提供才顯示，沒有時畫短線。
        auto headings=[&]{
            lv_obj_update_layout(head);
            for(uint32_t i=1;i<lv_obj_get_child_count(head);i++){
                auto left=lv_obj_get_child(head,i-1),right=lv_obj_get_child(head,i);
                expect(lv_obj_get_x(left)+lv_obj_get_width(left)<lv_obj_get_x(right));
            }
            return lv_obj_get_child_count(head);
        };
        expect(!prefs::defaults[prefs::Maker]&&headings()==4);
        for(int i=0;i<6;i++)for(uint32_t c=0;c<lv_obj_get_child_count(lv_obj_get_child(tableBox,i));c++)
            expect(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),c))).find("Lab-BMC")==string::npos);
        prefs::saved[prefs::Maker]=1;render();expect(headings()==5);
        auto maker=[](int i){auto row=lv_obj_get_child(tableBox,i);return lv_obj_get_child(row,lv_obj_get_child_count(row)-1);};
        lv_obj_update_layout(tableBox);
        const char* makers[]={"Lab Systems / Lab-BMC","Lab Systems","Lab-BMC"};
        for(int i=0;i<3;i++)expect(string(lv_label_get_text(maker(i)))==makers[i]);
        for(int i=3;i<6;i++)expect(!lv_obj_check_type(maker(i),&lv_label_class)&&lv_obj_get_width(maker(i))==14);
        prefs::saved[prefs::Maker]=0;
        // 三種狀態的顏色在兩種主題下都要不同。
        for(int theme:{1,0}){
            prefs::saved[prefs::Theme]=theme;render();
            auto shade=[](int i){return lv_color_to_u32(lv_obj_get_style_text_color(lv_obj_get_child(lv_obj_get_child(tableBox,i),3),LV_PART_MAIN));};
            expect(shade(0)==shade(2)&&shade(3)==shade(4)&&shade(0)!=shade(3)&&shade(3)!=shade(5)&&shade(0)!=shade(5));
        }
        lv_refr_now(nullptr);
        if(linkedPreview)linkedPreview();
        report.nodes=before;render();
    }
    {
        // 清單以捲軸瀏覽，一次顯示不完才出現捲軸。
        auto before=report.nodes;
        auto name=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),0)));};
        auto fill=[&](int n){
            report.nodes.clear();
            for(int i=0;i<n;i++)report.nodes.push_back({"N"+to_string(i),"Node "+to_string(i),"192.0.2."+to_string(i+1),i%2==0});
        };
        expect(!listTrack&&string(lv_label_get_text(pager))=="1 - 2   /   2");
        fill(10);render();expect(!listTrack&&lv_obj_get_child_count(tableBox)==10);
        fill(45);render();expect(listTrack&&listTrack==listBar::track&&name(0)=="Node 0");
        listBar::move(listBar::top+3);expect(page==3&&lv_obj_get_child_count(tableBox)==10&&name(0)=="Node 3");
        expect(string(lv_label_get_text(pager))=="4 - 13   /   45");
        inspected=0;click(lv_obj_get_child(tableBox,2));expect(inspected==1&&inspectedId=="N5");
        lv_refr_now(nullptr);
        if(scrollPreview)scrollPreview("scroll-");
        // 更新結果或切換頁面後留在原位置，拖曳途中延後更新。
        render();expect(page==3&&name(0)=="Node 3");
        click(nav[4]);expect(listTrack&&!page);
        click(nav[1]);expect(listTrack&&page==3&&name(0)=="Node 3");
        listBar::held=true;fill(12);render();expect(update112&&rows.size()==45&&name(0)=="Node 3");
        listBar::held=false;listBar::move(99);expect(page==35&&name(9)=="Node 44");
        render();expect(!update112&&rows.size()==12&&page==2&&name(9)=="Node 11");
        report.nodes=before;render();expect(!listTrack&&!page&&rows.size()==2);
    }
    CertInfo cert{string(95,'A'),"pin","CN=bmc","CN=ca","from","until"};
    report.issues={{"192.0.2.32",cert,"","Lab Systems","Lab-BMC"},{"192.0.2.33",cert,string(95,'B'),"","",true}};render();
    auto state=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),3)));};
    expect(rows.size()==4&&state(2)==tr("Confirm certificate")&&state(3)==tr("Certificate changed"));
    expect(atoi(lv_label_get_text(numbers[0]))==2);
    {
        // 憑證確認前也顯示讀到的製造商與型號，狀態維持待確認。
        prefs::saved[prefs::Maker]=1;render();
        auto maker=[](int i){auto row=lv_obj_get_child(tableBox,i);return string(lv_label_get_text(lv_obj_get_child(row,lv_obj_get_child_count(row)-1)));};
        expect(maker(2)=="Lab Systems / Lab-BMC"&&state(2)==tr("Confirm certificate")&&rows[2].uuid.empty());
        expect(rows[3].maker.empty()&&state(3)==tr("Certificate changed"));
        lv_refr_now(nullptr);
        if(scrollPreview)scrollPreview("unconfirmed-");
        prefs::saved[prefs::Maker]=0;render();
    }
    inspected=0;click(lv_obj_get_child(tableBox,2));expect(certificateId=="192.0.2.32"&&!inspected);
    // 待確認的裝置也標示來源，並依來源篩選。
    auto origin=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),2)));};
    expect(origin(2)=="HTTPS"&&origin(3)=="SSDP + HTTPS");
    auto source=lv_obj_get_parent(filterLabel);
    click(source);expect(rows.size()==2&&rows[0].uuid=="A"&&rows[1].endpoint=="192.0.2.33");
    click(source);expect(rows.size()==2&&rows[0].uuid!="A"&&rows[1].endpoint=="192.0.2.32");
    click(source);expect(rows.size()==4);
    click(source);expect(rows.size()==2);
    report.issues.clear();
    click(nav[2]);expect(page==1&&rows.size()==12);
    click(lv_obj_get_parent(clearBtn));expect(picked.empty());
    click(nav[4]);
    {
        // 監控清單一次顯示 8 列，依序為名稱、端點與帳號、群組、標籤，捲動後點選的是同一列。
        auto text=[](int row,int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,row),i)));};
        expect(rows.size()==12&&lv_obj_get_child_count(tableBox)==8&&string(lv_label_get_text(pager))=="1 - 8   /   12");
        expect(text(0,1)==rows[0].name&&text(0,2)==rows[0].endpoint+" / operator"&&text(0,3)=="Lab/A"&&text(0,4)=="web");
        expect(string(lv_label_get_text(lv_obj_get_child(head,0)))==tr("Device")&&string(lv_label_get_text(lv_obj_get_child(head,1)))==tr("Group / tags"));
        // 連線狀態與裝置清單顯示相同的內容，標題完整顯示，各欄不重疊。
        expect(string(lv_label_get_text(lv_obj_get_child(head,2)))==tr("SESSION")&&lv_obj_get_child_count(head)==8);
        for(int i=0;i<8;i++){
            auto last=lv_obj_get_child_count(lv_obj_get_child(tableBox,i));int states=0;
            for(uint32_t n=0;n<last;n++){
                auto o=lv_obj_get_child(lv_obj_get_child(tableBox,i),n);
                if(lv_obj_check_type(o,&lv_label_class)&&lv_obj_get_style_x(o,LV_PART_MAIN)==monitorX[2])states+=string(lv_label_get_text(o))==tr(visible[i].state);
            }
            expect(states==1);
            if(!i)continue;
            auto left=lv_obj_get_child(head,i-1);
            lv_point_t size;lv_text_get_size(&size,lv_label_get_text(left),lv_obj_get_style_text_font(left,LV_PART_MAIN),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
            expect(size.x<=monitorX[i]-monitorX[i-1]-6);
        }
        lv_obj_update_layout(area);
        expect(listTrack&&lv_obj_get_y(listTrack)>=lv_obj_get_y(tableBox)&&
            lv_obj_get_y(listTrack)+lv_obj_get_height(listTrack)<=lv_obj_get_y(tableBox)+lv_obj_get_height(tableBox));
        listBar::move(3);expect(page==3&&lv_obj_get_child_count(tableBox)==8&&text(0,1)==rows[3].name&&string(lv_label_get_text(pager))=="4 - 11   /   12");
        lv_refr_now(nullptr);
        if(scrollPreview)scrollPreview("scroll-monitoring-");
        // 狀態更新或切換頁面後留在原位置。
        render();expect(page==3&&text(0,1)==rows[3].name);
        click(nav[1]);click(nav[4]);expect(listTrack&&page==3&&text(0,1)==rows[3].name);
        listBar::move(99);expect(page==4&&text(7,1)==rows[11].name);
        inspected=0;click(lv_obj_get_child(tableBox,7));expect(inspected==1&&inspectedId==rows[11].uuid);
        listBar::move(0);expect(!page);
    }
    inspected=0;click(lv_obj_get_child(tableBox,0));expect(inspected==1);
    click(lv_obj_get_parent(foldBtn));expect(folded&&!lv_obj_is_visible(ipText)&&!lv_obj_is_visible(clockText));
    click(lv_obj_get_parent(foldBtn));expect(!folded&&lv_obj_is_visible(ipText)&&lv_obj_is_visible(clockText));
    click(nav[2]);resetQuery112();render();
    auto type=[](const char* s){lv_textarea_set_text(search112,s);render();};
    auto select=[](lv_obj_t* o,int n){
        lv_dropdown_set_selected(o,n);lv_obj_send_event(o,LV_EVENT_VALUE_CHANGED,nullptr);render();
    };
    auto probe=visible.front();probe.node.uuid="ABC-XYZ";
    query112.term="c-xy";expect(satisfies112(probe));
    page=1;type("SERVER 1");expect(rows.size()==4&&page==0);
    type("192.0.2.12");expect(rows.size()==1&&rows.front().uuid=="12");
    click(search112);SDL_Event esc{};esc.type=SDL_KEYDOWN;esc.key.keysym.sym=SDLK_ESCAPE;
    key112(esc);render();expect(rows.size()==12);
    select(group112,2);expect(rows.size()==6);
    select(health112,4);expect(rows.size()==2);
    select(group112,3);expect(rows.empty());select(health112,1);expect(rows.size()==6);
    type("192.0.2.1");expect(rows.size()==3);
    click(lv_obj_get_parent(reset112));render();expect(rows.size()==12);
    // 排序箭頭緊接在自己的欄名後面。
    lv_obj_update_layout(head);
    for(int i=0;i<8;i++){
        auto title=lv_obj_get_child(head,i);
        auto text=lv_obj_get_child(title,0);
        lv_point_t size;lv_text_get_size(&size,lv_label_get_text(text),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        int gap=lv_obj_get_x(lv_obj_get_child(title,1))-int(size.x);
        expect(gap>=0&&gap<=6);
    }
    click(lv_obj_get_child(head,1));render();expect(rows[1].uuid=="2"&&rows[9].uuid=="10");
    click(lv_obj_get_child(head,1));render();expect(rows.front().uuid=="12");
    {
        // 連線狀態排序：可使用的在前，其餘依原因分組，再按一次反向。欄位依序相接且不重疊。
        auto state=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),3)));};
        click(lv_obj_get_child(head,2));render();
        expect(rows[10].uuid=="3"&&rows[11].uuid=="4"&&state(0)==tr("Ready"));
        click(lv_obj_get_child(head,2));render();
        expect(rows[0].uuid=="4"&&rows[1].uuid=="3"&&state(0)==tr("Skipped: sign in required")&&state(1)==tr("Skipped: not discovered")&&state(2)==tr("Ready"));
        lv_obj_update_layout(head);expect(lv_obj_get_child_count(head)==8);
        for(int i=1;i<8;i++)expect(lv_obj_get_x(lv_obj_get_child(head,i-1))+lv_obj_get_width(lv_obj_get_child(head,i-1))<=lv_obj_get_x(lv_obj_get_child(head,i)));
        // 恢復依位址反向排序，供後續檢查使用。
        click(lv_obj_get_child(head,1));render();click(lv_obj_get_child(head,1));render();expect(rows.front().uuid=="12");
    }
    page=1;render();expect(listTrack&&page==1&&lv_obj_get_child_count(tableBox)==10);
    {
        // 排序後捲到底，列的內容、勾選與點選都對應同一台，捲回來勾選仍保留。
        auto endpoint=[](int i){string s=lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),2));auto cut=s.find(" / operator");return cut==string::npos?"no account":s.substr(0,cut);};
        auto mark=[](int i){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(lv_obj_get_child(tableBox,i),0),0)));};
        listBar::move(99);expect(page==2&&string(lv_label_get_text(pager))=="3 - 12   /   12");
        for(int i=0;i<10;i++)expect(endpoint(i)==rows[i+2].endpoint);
        picked.clear();click(lv_obj_get_child(lv_obj_get_child(tableBox,9),0));
        expect(picked==vector<string>{rows[11].uuid}&&mark(9)==LV_SYMBOL_OK&&mark(8)=="+");
        inspected=0;click(lv_obj_get_child(tableBox,3));expect(inspected==1&&inspectedId==rows[5].uuid);
        listBar::move(0);expect(!page&&mark(9)=="+");listBar::move(2);expect(mark(9)==LV_SYMBOL_OK);
        lv_refr_now(nullptr);
        if(scrollPreview)scrollPreview("scroll-devices-");
        expect(!menuOpen());lv_dropdown_open(group112);expect(menuOpen());lv_dropdown_close(group112);expect(!menuOpen());
        // 縮小結果後不需捲動。
        type("192.0.2.1");expect(!listTrack&&!page&&rows.size()==4);type("");
    }
    click(lv_obj_get_parent(reset112));render();expect(!page&&query112.column==-1&&rows.size()==12);
    click(nav[0]);expect(rows.size()==12);
    {
        // 儀表板最下方的清單一次顯示 3 台，捲軸與清單同高，捲動後點選的是同一台。
        auto endpoint=[](int i){string s=lv_label_get_text(lv_obj_get_child(lv_obj_get_child(tableBox,i),2));auto cut=s.find(" / operator");return cut==string::npos?"no account":s.substr(0,cut);};
        page=0;render();lv_obj_update_layout(area);
        expect(listTrack&&lv_obj_get_child_count(tableBox)==3);
        expect(string(lv_label_get_text(pager))=="1 - 3   /   12");
        expect(lv_obj_get_y(listTrack)>=lv_obj_get_y(tableBox)&&
            lv_obj_get_y(listTrack)+lv_obj_get_height(listTrack)<=lv_obj_get_y(tableBox)+lv_obj_get_height(tableBox));
        listBar::move(4);expect(page==4&&string(lv_label_get_text(pager))=="5 - 7   /   12");
        for(int i=0;i<3;i++)expect(endpoint(i)==rows[i+4].endpoint);
        inspected=0;click(lv_obj_get_child(tableBox,1));expect(inspected==1&&inspectedId==rows[5].uuid);
        lv_refr_now(nullptr);
        if(scrollPreview)scrollPreview("scroll-home-");
        // 狀態更新或切換頁面後留在原位置。
        render();expect(page==4&&endpoint(0)==rows[4].endpoint);
        click(nav[1]);click(nav[0]);expect(listTrack&&page==4&&endpoint(0)==rows[4].endpoint);
        listBar::move(99);expect(page==9&&endpoint(2)==rows[11].endpoint);
        listBar::move(0);expect(!page);
    }
    demoRack={{"1",{1,41,2}},{"2",{1,36,3}},{"3",{1,30,2}},{"4",{1,25,1}},{"5",{1,19,4}},
              {"6",{1,13,2}},{"7",{1,9,1}},{"8",{1,3,3}},{"13",{1,1,1}}};
    click(nav[11]);expect(view==Rack&&rack12::ids.size()==12);
    auto unit=[](int u){return lv_obj_get_child(rack12::grid,42-u);};
    expect(lv_obj_get_child_count(unit(1))==2);
    auto health=[](){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(rack12::grid,0),3)));};
    expect(health()==tr("Critical"));
    recovered111=true;render();expect(health()==tr("Normal"));
    recovered111=false;render();click(unit(41));expect(inspectedId=="1");
    select(rack12::device,8);click(unit(42-2));select(rack12::height,1);
    click(rack12::save);expect(!demoRack.count("9"));
    click(unit(15));click(rack12::save);render();expect(demoRack.at("9").top()==16);
    click(rack12::remove);render();expect(!demoRack.count("9")&&rows.size()==12);
    editRackFixture=false;render();expect(lv_obj_has_state(rack12::save,LV_STATE_DISABLED));
    click(rack12::save);expect(!demoRack.count("9"));
    editRackFixture=true;empty111=true;render();expect(rack12::ids.empty());
    empty111=false;render();select(rack12::device,0);
}
