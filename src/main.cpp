#include <deque>
#include <iomanip>
#include <sstream>
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lvgl.h>
#include "manage.h"
#include "access.h"
#include "cJSON.h"
#include <future>
#include <mutex>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <iostream>
#include <algorithm>
using namespace std;

namespace {
Scope scope;
string labCode(){
    auto value=SDL_getenv("BMC_LAB_ONETIME");
    return scope.lab && value ? value : "";
}
string rangeName="Loopback lab";
atomic_bool cancelFlag{false};
future<Report> job;
Report report;
bool active=false, finished=false;
int page=0, filterMode=0;
string status="Ready";
lv_obj_t *tableBox,*statusLabel,*actionLabel,*cards[4],*pager,*filterLabel;
constexpr int ink=0xe8f1fb, muted=0x99adc5, teal=0x46e0bf, panel=0x132338;

lv_obj_t* box(lv_obj_t* p,int x,int y,int w,int h,int bg,int radius=10){
    auto o=lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o,x,y);
    lv_obj_set_size(o,w,h);
    lv_obj_set_style_radius(o,radius,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(bg),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_scrollable(o,false);
    return o;
}
lv_obj_t* label(lv_obj_t* p,int x,int y,string s,int color=ink,int size=14){
    auto o=lv_label_create(p);
    lv_obj_set_style_text_font(o,size==28?&lv_font_montserrat_28:
        size==20?&lv_font_montserrat_20:&lv_font_montserrat_14,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_label_set_text(o,s.c_str());
    lv_obj_set_pos(o,x,y);
    return o;
}
lv_obj_t* button(lv_obj_t* p,int x,int y,int width,string title,lv_event_cb_t cb,bool primary=false){
    auto o=box(p,x,y,width,40,primary?teal:0x203851,8);
    lv_obj_set_clickable(o,true);
    lv_obj_set_style_bg_color(o,lv_color_hex(0x3b8a93),LV_STATE_PRESSED);
    lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,nullptr);
    auto t=label(o,0,0,title,primary?0x071922:ink);
    lv_obj_center(t);
    return t;
}
int ssdp(const Report& r){
    return count_if(r.nodes.begin(),r.nodes.end(),[](auto& n){return n.announced;});
}
string local09,restoreName09,exportDir;
function<void()> deferred09;
void sensitive09(char right,function<void()> fn){
    access09::require(right);
    if(access09::user.verifier=="-"){fn();return;}
    if(deferred09)throw runtime_error("Finish the pending verification");
    deferred09=[fn,right]{access09::require(right);fn();};
}
string save09(bool daily){
    string name=scope.lab?"lab-":"devices-";
    name+=daily?"daily-"+to_string(time(nullptr)/86400):"manual-"+to_string(time(nullptr));
    name+=".sqlite";
    auto file=exportDir+name;
    if(daily&&filesystem::exists(filesystem::u8path(file)))return name;
    snapshot09(file);
    return name;
}
bool permitted09(char right,const string& uuid){
    try{access09::require(right);}catch(...){return false;}
    if(access09::user.global())return true;
    try{
        auto current=getGroups();
        return current.count(uuid)&&access09::user.covers(current.at(uuid).group);
    }catch(...){return false;}
}
void sensorEvents05(const string&,const Samples&,const Samples&,long long);
#include "detail.inc"
#include "dispatch.inc"
#include "power_ui.inc"
void draw(){
    lv_obj_clean(tableBox);
    int n=int(report.nodes.size()),a=ssdp(report);
    int values[]={n,a,n-a,report.failed+report.conflicts};
    for(int i=0;i<4;i++) lv_label_set_text_fmt(cards[i],"%d",values[i]);
    lv_label_set_text(statusLabel,status.c_str());
    lv_label_set_text(actionLabel,!access09::user.can('d')?"Read only":active?"Cancel":"Discover");
    lv_label_set_text(filterLabel,filterMode==0?"All sources":filterMode==1?"SSDP only":"HTTPS only");
    rows.clear();
    lv_label_set_text_fmt(listBtn,managedOnly?"Show discovery":"Managed  /  %d",int(devices.size()));
    if(managedOnly){
        for(auto& entry:devices) rows.push_back(entry.second.node);
        lv_label_set_text(filterLabel,"Saved list");
    }else
    for(auto& item:report.nodes)
        if(!filterMode || (filterMode==1)==item.announced) rows.push_back(item);
    int pages=max(1,(int(rows.size())+9)/10);
    page=clamp(page,0,pages-1);
    lv_label_set_text_fmt(pager,"%d / %d",page+1,pages);
    if(rows.empty()) {
        auto t=label(tableBox,0,0,active?"Discovering Redfish services...":"No matching nodes",muted,20);
        lv_obj_center(t);
    }
    for(int i=0;i<10 && page*10+i<int(rows.size());i++){
        auto& node=rows[page*10+i];
        auto row=box(tableBox,0,41*i,1000,41,i%2?0x15283e:panel,0);
        box(row,21,17,7,7,teal,4);
        label(row,40,12,node.name.substr(0,18));
        label(row,230,12,node.endpoint);
        label(row,427,12,managedOnly?"Saved":node.announced?"SSDP + HTTPS":"HTTPS",node.announced?teal:0x9fbaff);
        label(row,610,12,node.uuid.substr(0,13),muted);
        bool saved=devices.count(node.uuid);
        string state=saved?"Managed":"Discovered";
        if(saved && streams.count(node.uuid)){
            auto& live=streams.at(node.uuid);
            if(!live.error.empty())state="Stopped";
            else if(devices.at(node.uuid).sample){
                state="Live";
                for(auto& v:live.latest){
                    if(v.state()=="Critical"){state="Critical";break;}
                    if(v.state()=="Warning")state="Warning";
                }
            }
        }
        label(row,813,12,state,state=="Managed"||state=="Live"?teal:hue(state));
        label(row,966,12,LV_SYMBOL_RIGHT,muted);
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto index=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
            if(index<rows.size()) openDetail(rows[index]);
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(page*10+i)));
    }
}
void begin(){
    if(!access09::user.can('d')||!access09::unchanged()){
        managedOnly=true;status="Discovery restricted   /   Saved devices only";draw();return;
    }
    cancelFlag=false;
    active=true;
    status="Discovery in progress";
    if(access09::user.global())job=async(launch::async,discover,scope,ref(cancelFlag));
    else{
        vector<Node> allowed;
        for(auto& item:devices){
            auto& n=item.second.node;
            bool valid=false;
            if(scope.lab)valid=regex_match(n.endpoint,regex(R"(127\.0\.0\.[12]:184(4[1-9]|50))"));
            else try{
                auto ip=parseScope(n.endpoint+"/32").first;
                valid=ip>=scope.first&&ip-scope.first<scope.count;
            }catch(...){}
            if(valid&&permitted09('d',n.uuid))allowed.push_back(n);
        }
        job=async(launch::async,[allowed]{
            Report r;
            for(auto& n:allowed){
                if(cancelFlag)break;
                if(verifyRoot(n,scope.lab))r.nodes.push_back(n);
            }
            return r;
        });
    }
    draw();
}
void ui(){
    auto root=lv_screen_active();
    lv_obj_set_style_bg_color(root,lv_color_hex(0x0a1525),0);
    auto rail=box(root,0,0,214,800,0x101f32,0);
    box(rail,23,32,7,25,teal,3);
    label(rail,42,32,"BMC Manager",ink,20);
    label(rail,24,119,"WORKSPACE",muted);
    auto tab=box(rail,16,150,182,45,0x193d49);
    label(tab,15,14,LV_SYMBOL_HOME "   Dashboard",teal);
    listBtn=button(rail,16,201,182,"Managed",[](lv_event_t*){
        managedOnly=!managedOnly;page=filterMode=0;draw();
    });
    label(rail,24,265,"TARGET",muted);
    label(rail,24,355,access09::user.role.substr(0,20),teal);
    label(rail,24,377,"Scope: "+access09::user.scope.substr(0,15),muted);
    label(rail,24,294,rangeName);
    label(rail,24,324,scope.lab?"10 test endpoints":"IPv4 management",muted);
    dashLive=label(rail,24,406,"",teal);
    button(rail,16,506,182,"Power & groups",[](lv_event_t*){openPower();});
    button(rail,16,556,182,"Events",[](lv_event_t*){openPower();navigate04(4);});
    button(rail,16,606,182,"Settings",[](lv_event_t*){open06();});
    eventBadge=label(rail,24,658,"",teal);lv_obj_set_width(eventBadge,170);
    label(rail,24,712,"Desktop  /  0.9.0-dev",muted);
    label(rail,24,741,scope.lab?"Simulator":"Management",teal);
    label(root,246,32,"Device discovery",ink,28);
    label(root,246,75,"Redfish service inventory   /   Select a node for sensors and history",muted);
    actionLabel=button(root,1108,36,138,"Discover",[](lv_event_t*){
        if(!active) begin();
        else {cancelFlag=true;status="Cancelling...";draw();}
    },true);
    const char* titles[]={"Discovered","SSDP + HTTPS","HTTPS only","Unverified"};
    int colors[]={ink,teal,0x9fbaff,0xf5c979};
    for(int i=0;i<4;i++){
        auto card=box(root,246+254*i,115,238,97,panel);
        label(card,18,16,titles[i],muted);
        cards[i]=label(card,18,46,"0",colors[i],28);
        box(card,207,22,10,10,colors[i],5);
    }
    label(root,246,242,"Device nodes",ink,20);
    filterLabel=button(root,1108,234,138,"All sources",[](lv_event_t*){
        if(managedOnly) managedOnly=false; else filterMode=(filterMode+1)%3;page=0;draw();
    });
    auto head=box(root,246,288,1000,42,0x1c324a,0);
    label(head,40,12,"NAME",muted);
    label(head,230,12,"ENDPOINT",muted);
    label(head,427,12,"SOURCE",muted);
    label(head,610,12,"UUID PREFIX",muted);
    label(head,813,12,"STATE",muted);
    tableBox=box(root,246,330,1000,410,panel,0);
    statusLabel=label(root,246,762,status,muted);
    button(root,1052,750,58,LV_SYMBOL_LEFT,[](lv_event_t*){page--;draw();});
    pager=label(root,1123,762,"1 / 1");
    button(root,1188,750,58,LV_SYMBOL_RIGHT,[](lv_event_t*){page++;draw();});
}
// 攔截視窗關閉，等待背景工作結束後才釋放資源。
atomic_bool quitting{false};
// 過濾器可能在其他執行緒觸發，文字事件交給主迴圈處理。
mutex keyMutex;
vector<SDL_Event> keystrokes;
int SDLCALL onEvent(void*,SDL_Event* event){
    if(event->type==SDL_TEXTINPUT || event->type==SDL_KEYDOWN){
        lock_guard<mutex> guard(keyMutex);
        if(keystrokes.size()<256) keystrokes.push_back(*event);
        return 0;
    }
    if(event->type==SDL_QUIT || (event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_CLOSE)){
        quitting=true;return 0;
    }
    return 1;
}
string data09(bool smoke){
    if(smoke)return "";
    if(auto custom=SDL_getenv("BMC_DATA_DIR")){
        if(!*custom)throw runtime_error("Empty data path");
        return string(custom)+"/";
    }
    auto path=SDL_GetPrefPath("LVGL","BMCManager");
    if(!path)throw runtime_error("No data directory");
    string result(path);SDL_free(path);return result;
}
bool password09(const access09::Grant& g){
    auto overlay=box(lv_screen_active(),0,0,1280,800,0x0a1525,0);
    lv_obj_set_size(overlay,lv_pct(100),lv_pct(100));
    lv_obj_set_clickable(overlay,true);
    auto card=box(overlay,344,210,592,350,panel);
    label(card,42,38,"BMC Manager   /   Local sign-in",teal,20);
    label(card,42,94,g.principal,ink);
    auto field=lv_textarea_create(card);
    lv_obj_set_pos(field,42,132);lv_obj_set_size(field,505,52);
    lv_textarea_set_one_line(field,true);lv_textarea_set_password_mode(field,true);
    lv_textarea_set_max_length(field,128);
    label(card,42,220,"Enter to verify     /     Esc to cancel",muted);
    bool done=false,ok=false;
    while(!quitting&&!done){
        lv_timer_handler();
        vector<SDL_Event> events;
        {lock_guard<mutex> guard(keyMutex);events.swap(keystrokes);}
        for(auto& e:events){
            if(e.type==SDL_TEXTINPUT)lv_textarea_add_text(field,e.text.text);
            if(e.type!=SDL_KEYDOWN)continue;
            auto key=e.key.keysym.sym;
            if(key==SDLK_BACKSPACE)lv_textarea_delete_char(field);
            if(key==SDLK_ESCAPE){done=true;break;}
            if(key==SDLK_RETURN&&!e.key.repeat){
                ok=access09::verify(lv_textarea_get_text(field),g.verifier);
                done=true;break;
            }
        }
        SDL_Delay(8);
    }
    lv_textarea_set_text(field,"");lv_obj_delete(overlay);
    {lock_guard<mutex> guard(keyMutex);keystrokes.clear();}
    return ok;
}
int runGui(bool smoke){
    SDL_SetMainReady();
    lv_init();
    auto disp=lv_sdl_window_create(1280,800);
    if(!disp) return 3;
    lv_sdl_window_set_title(disp,"BMC Manager | Device discovery");
    lv_sdl_window_set_resizeable(disp,true);
    auto window=lv_sdl_window_get_window(disp);
    if(!window) return 3;
    SDL_SetWindowMinimumSize(window,1280,800);
    SDL_SetEventFilter(onEvent,nullptr);
    lv_sdl_mouse_create();
    inputs=lv_group_create();

    bindNotificationWindow(SDL_GetWindowID(window));
    SDL_StartTextInput();
    auto dir=data09(smoke);
    try{
        access09::initialize(dir);
        auto g=access09::lookup(access09::policy,local09.empty()?access09::osIdentity():"local:"+local09);
        if(!local09.empty()&&!password09(g))throw runtime_error("Sign-in failed");
        if(smoke&&(!g.global()||g.role!="Administrator"))throw runtime_error("Test access denied");
        access09::user=g;
    }catch(const exception& e){
        if(!smoke&&!quitting)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"BMC Manager",e.what(),window);
        return 12;
    }
    testing=smoke;exportDir=dir;
    string dbPath=dir+(powerTestMode?"power.sqlite":scope.lab?"lab.sqlite":"devices.sqlite");
    bool existing=filesystem::exists(filesystem::u8path(dbPath));
    try{
        if(!restoreName09.empty()){
            access09::require('a');
            if(smoke||existing||!regex_match(restoreName09,regex(string(scope.lab?"lab-":"devices-")+R"((daily|manual)-[0-9]+\.sqlite)")))
                throw runtime_error("Restore needs a matching snapshot and no existing inventory. Preserve your original first.");
        }
        if(!restoreName09.empty()){
            auto staging=dbPath+".restore-"+to_string(time(nullptr));
            if(filesystem::exists(filesystem::u8path(staging)))throw runtime_error("Restore staging path already exists");
            openInventory(staging,scope.lab);
            restore09(dir+restoreName09);
            closeInventory();
            filesystem::copy_file(filesystem::u8path(staging),filesystem::u8path(dbPath));
            filesystem::remove(filesystem::u8path(staging));
        }
        openInventory(dbPath,scope.lab);
        if(existing&&!smoke&&access09::user.can('a'))save09(true);
    }catch(const exception& e){
        if(!smoke)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Inventory",e.what(),window);
        return 13;
    }
    devices=loadDevices();initPower();
    if(!access09::user.global()){
        for(auto it=devices.begin();it!=devices.end();){
            if(!groups.count(it->first)||!access09::user.covers(groups.at(it->first).group))it=devices.erase(it);
            else ++it;
        }
    }
    if(smoke) cout<<"restored="<<devices.size()<<endl;
    ui(); begin();
    int phase=0; Uint32 next=0;
    while(!quitting){
        vector<SDL_Event> current;
        SDL_PumpEvents();
        {
            lock_guard<mutex> guard(keyMutex);
            current.swap(keystrokes);
        }
        for(auto& ev:current){
            if(powerPanel){powerKey(ev);continue;}
            if(!detail || monitor || credentialDialog || pending.valid() || !access09::user.can('m')) continue;
            auto field=lv_group_get_focused(inputs);
            if(!field) continue;
            if(ev.type==SDL_TEXTINPUT) {lv_textarea_add_text(field,ev.text.text);}
            if(ev.type==SDL_KEYDOWN){
                switch(ev.key.keysym.sym){
                    case SDLK_BACKSPACE: lv_textarea_delete_char(field);break;
                    case SDLK_LEFT: lv_textarea_cursor_left(field);break;
                    case SDLK_RIGHT: lv_textarea_cursor_right(field);break;
                    case SDLK_TAB: lv_group_focus_next(inputs);break;
                    case SDLK_RETURN: if(!ev.key.repeat) signIn();break;
                }
            }
        }
        static Uint32 nextPolicy=0;
        if(SDL_TICKS_PASSED(SDL_GetTicks(),nextPolicy)){
            nextPolicy=SDL_GetTicks()+1000;
            try{
                if(!access09::unchanged()||(!access09::user.global()&&scopeChanged09())){quitting=true;break;}
            }catch(...){quitting=true;break;}
        }
        lv_timer_handler();
        if(quitting)break;
        if(deferred09){
            auto action=move(deferred09);deferred09={};
            {lock_guard<mutex> guard(keyMutex);keystrokes.clear();}
            try{
                if(!password09(access09::user))throw runtime_error("Verification cancelled or failed");
                action();
            }catch(const exception& e){
                if(detail)lv_label_set_text(note,e.what());
                else powerMessage=e.what();
            }
            powerDirty=true;
        }
        pollLogin();pollStreams();tickFeeds();tickPower();
        if(active && job.wait_for(chrono::milliseconds(0))==future_status::ready){
            auto result=job.get();
            active=false;
            if(!cancelFlag){
                if(!access09::user.global()){
                    auto& nodes=result.nodes;
                    nodes.erase(remove_if(nodes.begin(),nodes.end(),[](const Node& n){
                        return !devices.count(n.uuid)||devices.at(n.uuid).node.endpoint!=n.endpoint;
                    }),nodes.end());
                    result.failed=result.conflicts=0;
                }
                report=move(result);
                status="Complete  /  "+to_string(report.failed)+" unverified  /  "+
                    to_string(report.conflicts)+" conflicts  "+report.error;
            }else status="Cancelled  /  Previous results retained";
            draw();finished=true;next=SDL_GetTicks()+300000;
        }
        if(smoke && finished){
            if(powerTestMode){
#include "power_test.inc"
            }
            auto click=[](lv_obj_t* t){lv_obj_send_event(lv_obj_get_parent(t),LV_EVENT_CLICKED,nullptr);};
            if(phase==0){
                click(filterLabel);
                if(lv_obj_get_child_count(tableBox)!=8) return 4;
                click(filterLabel);
                if(lv_obj_get_child_count(tableBox)!=2) return 5;
                click(filterLabel);
                click(actionLabel);
                click(actionLabel);
                phase++;
                finished=false;
                continue;
            }
            if(phase==1){
                if(report.nodes.size()!=10 || !cancelFlag) return 6;
                click(actionLabel);
                phase++;
                finished=false;
                continue;
            }
            if(scope.lab && phase==2){
                lv_obj_send_event(lv_obj_get_child(tableBox,0),LV_EVENT_CLICKED,nullptr);
                if(!detail) return 11;
                lv_textarea_set_text(passwordInput,"invalid");
                click(submitBtn);phase++;continue;
            }
            if(pending.valid()) continue;
            if(scope.lab && phase==3){
                if(string(lv_label_get_text(note)).find("denied")==string::npos) return 12;
                SDL_Event event{};
                event.type=SDL_TEXTINPUT;event.text.windowID=SDL_GetWindowID(window);
                SDL_strlcpy(event.text.text,labCode().c_str(),sizeof event.text.text);
                onEvent(nullptr,&event);
                phase=30;continue;
            }
            if(scope.lab && phase==30){
                static int tries=0;
                if(string(lv_textarea_get_text(passwordInput))!=labCode()){
                    if(++tries>100) return 14;
                    continue;
                }
                phase=3;
                click(submitBtn);phase++;continue;
            }
            if(scope.lab && phase==4){
                if(!devices.count(selected.uuid) || devices.at(selected.uuid).model!="Lab Controller"){
                    cerr<<lv_label_get_text(note)<<endl;return 13;
                }
                openSensors();
                cout<<"managed="<<devices.size()<<endl;
                phase++;
            }
            if(phase==5){
                auto& st=streams[selected.uuid];
                if(!st.error.empty()){cerr<<st.error<<endl;return 20;}
                if(st.count<16) {SDL_Delay(5);continue;}
                if(st.latest.size()!=7)return 21;
                auto h=rangeFor(st.latest[0]);
                if(h.size()<16||h.back().state!="OK")return 22;
                Stats testStats;
                for(auto& point:h)testStats.add(point.value);
                if(testStats.lo!=53 || testStats.hi!=94 || testStats.mean()!=70) return 24;
                if(!st.latest[5].low || st.latest[5].warn!=850) return 25;
                auto fan=st.latest[5];fan.value=500;
                if(fan.state()!="Critical")return 26;
                fan.value=NAN;if(fan.state()!="Unknown")return 27;
                adjust(1);if(st.latest[0].warn!=81)return 28;
                adjust(-1);adjust(0);
                frozenEnd=h.front().ms;
                if(!rangeFor(st.latest[0]).empty())return 29;
                frozenEnd=0;
                feedback.clear();comparing=true;renderSensors();exportSensor();
                if(feedback.find("Saved:")!=0)return 23;
                cout<<"sensor samples="<<st.count<<endl;
                phase++;
            }
            lv_refr_now(disp);
            if(SDL_getenv("BMC_CAPTURE")){
                auto r=SDL_GetRenderer(window);
                auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
                if(!r || !surface || SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
                    surface->pixels,surface->pitch) || SDL_SaveBMP(surface,"dashboard.bmp")) return 7;
                SDL_FreeSurface(surface);
            }
            cout<<"GUI nodes="<<report.nodes.size()<<endl;
            if(scope.lab){
                lv_obj_delete(monitor);monitor=nullptr;
                closeDetail();
                click(listBtn);
                if(!managedOnly || rows.size()!=1) return 15;
                if(SDL_getenv("BMC_TEST_REMOVE")){
                    forgetDevice(selected.uuid);
                    if(!loadDevices().empty()) return 16;
                }
            }
            break;
        }
        if(!remotePanel.work.valid() && !work06.valid() && !active && finished && SDL_TICKS_PASSED(SDL_GetTicks(),next)) begin();
        SDL_Delay(8);
    }
    cancelFlag=true;
    if(job.valid()) job.wait();
    if(pending.valid()) pending.wait();
    if(update07.task.valid()){update07.task.wait();tick07();}
    if(remotePanel.work.valid()){remotePanel.work.wait();poll08(true);}
    if(work06.valid()){work06.wait();poll06();}
    stopQueue();feeds.clear();if(sending.valid())sending.wait();closeNotifications();streams.clear();devices.clear();
    closeInventory();
    SDL_SetEventFilter(nullptr,nullptr);
    lv_deinit();
    SDL_Quit();
    return 0;
}
}

int main(int argc,char** argv){

    bool cli=false,smoke=false,stop=false;
    if(!startNetwork()) return 2;
    try {
        for(int i=1;i<argc;i++){
            string arg=argv[i];
            if(arg=="--local"&&i+1<argc){
                local09=argv[++i];
                if(!regex_match(local09,regex("[a-zA-Z0-9_.-]{1,40}")))return 2;
            }
            else if(arg=="--restore"&&i+1<argc)restoreName09=argv[++i];
            else if(arg=="--scan") cli=true;
            else if(arg=="--power-test"){powerTestMode=true;smoke=true;}
            else if(arg=="--smoke") smoke=true;
            else if(arg=="--cancel-test") stop=cli=true;
            else if(arg=="--scope" && i+1<argc) scope=parseScope(rangeName=argv[++i]);
            else throw invalid_argument("Usage: manager [--scope IPv4/prefix] [--scan]");
        }
        if(smoke && (!scope.lab || labCode().size()!=12 || !SDL_getenv("BMC_SIM_AUDIT"))) return 2;
        int rc=0;
        if(cli){
            if(!local09.empty()||!restoreName09.empty())return 2;
            access09::initialize(data09(false));
            access09::user=access09::lookup(access09::policy,access09::osIdentity());
            access09::require('d');
            if(!access09::user.global())return 2;
            auto f=async(launch::async,discover,scope,ref(cancelFlag));
            if(stop){SDL_Delay(70);cancelFlag=true;}
            auto r=f.get();
            cout<<"nodes="<<r.nodes.size()<<" ssdp="<<ssdp(r)<<" failed="<<r.failed
                <<" conflicts="<<r.conflicts<<" cancelled="<<cancelFlag<<' '<<r.error<<endl;
            for(auto& n:r.nodes) cout<<n.uuid<<" "<<n.endpoint<<endl;
        } else rc=runGui(smoke);
        endNetwork();
        return rc;
    }catch(const exception& e){cerr<<e.what()<<endl;endNetwork();return 2;}
}
