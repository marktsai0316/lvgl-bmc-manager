#include "preferences.h"
#define SDL_MAIN_HANDLED
#include "language.h"
#include "open_external.h"
#include <atomic>
#include <memory>
#include <thread>
#include <iostream>
#include <codecvt>
#include <locale>
#include <set>
#include "build_info.h"
#include <sstream>
using namespace std;
using lang10::tr;
extern "C" const char* OpenSSL_version(int);
#include "widgets.inc"
#include "contrast_test.inc"
#include "discovery.h"
#include "trust_ui.inc"
#include "manage.h"
int hue(string);
#include "controller_ui.inc"
#include "rename_ui.inc"
#include "led_ui.inc"
#include "account_rules.h"
#include "account_ui.inc"
#include "scroll_ui.inc"
#include "ime_ui.inc"
#include "about.inc"
#include "dashboard_fixture.inc"
#include "settings.inc"
#include "settings_fixture.inc"
#include "config_entry_fixture.inc"
int main(int argc,char** argv){
    SDL_SetMainReady();
    lv_init();
    auto display=lv_display_create(1280,800);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_XRGB8888);
    static uint32_t buf[1440*64],screen[900][1440];
    lv_display_set_buffers(display,buf,nullptr,sizeof(buf),LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display,[](lv_display_t* d,const lv_area_t* a,uint8_t* pixels){
        auto bytes=(a->x2-a->x1+1)*4;
        for(int y=a->y1;y<=a->y2;y++,pixels+=bytes)memcpy(&screen[y][a->x1],pixels,bytes);
        lv_display_flush_ready(d);});
    using namespace lang10;
    auto check=[](bool ok,int line=__builtin_LINE()){if(!ok)throw std::runtime_error("UI check failed "+to_string(line));};
    check(detect("zh_Hant")=="zh-TW"&&detect("zh_CN")=="zh-CN"&&detect("fr")=="fr-FR"&&detect("fr_CA")=="fr-FR"&&detect("de")=="en-US"&&detect("frr")=="en-US");
    auto tmp=filesystem::temp_directory_path()/("ui-check-"+to_string(SDL_GetPerformanceCounter()));
    check(filesystem::create_directory(tmp));
    pref=tmp/"language.txt";
    prefs::file=prefs::location(tmp.u8string(),"local:tester");
    prefs::saved=prefs::defaults;
    prefs::changes=prefs::saved;
    prefs::changes[prefs::Retention]=2;
    check(!prefs::save(prefs::changes));
    prefs::changes=prefs::saved;
    prefs::changes[prefs::Language]=int(codes.size())+1;
    check(!prefs::save(prefs::changes));
    prefs::changes[prefs::Language]=2;
    check(prefs::save(prefs::changes));
    prefs::Values reload=prefs::defaults;
    check(prefs::read(reload)&&reload==prefs::changes);
    check(prefs::save(prefs::defaults));
    ofstream(prefs::file)<<"BMC-PREFS-1 99999\n";
    check(!prefs::read(reload)&&reload==prefs::changes);
    filesystem::remove(prefs::file);
    prefs::windows=prefs::startAllowed=prefs::admin=prefs::discover=true;
    map<string,string> keys;
    for(auto& id:codes){
        check(load(id)&&code==id);
        if(keys.empty())keys=words;
        check(words.size()==keys.size()&&words.size()>=110);
        int missing=0;
        for(auto& item:keys){
            auto value=words.at(item.first);
            for(auto c:wstring_convert<codecvt_utf8<char32_t>,char32_t>().from_bytes(value)){
                lv_font_glyph_dsc_t d{};
                if(!lv_font_get_glyph_dsc(font(14),&d,c,0)||d.is_placeholder)missing++;
                // 重音字母須來自同一字型，不能落到中日韓字型。
                if(id=="fr-FR"&&c<0x250&&d.resolved_font!=font(14)&&d.resolved_font!=fonts->accent[0])missing++;
            }
        }
        for(auto key:{"About","Power & groups","Events","Settings"})
            {lv_point_t sz;lv_text_get_size(&sz,tr(key).c_str(),font(14),0,0,1000,LV_TEXT_FLAG_NONE);check(sz.x<=180);}
        int above=0,below=0;
        for(int size:{14,16,20,28})for(auto& item:words)
            for(auto c:wstring_convert<codecvt_utf8<char32_t>,char32_t>().from_bytes(item.second)){
                if(c<0x3040||c>=0xFF00)continue; // Letters only, full-width punctuation may reach further.
                lv_font_glyph_dsc_t d{};
                auto f=font(size);
                if(!lv_font_get_glyph_dsc(f,&d,c,0)||d.resolved_font==f||!d.box_h)continue;
                int top=f->line_height-f->base_line-d.box_h-d.ofs_y;
                above=max(above,-top);below=max(below,top+d.box_h-1-f->line_height);
            }
        cout<<id<<" glyph overflow above="<<above<<" below="<<below<<endl;
        check(above<=1&&below<=1);
        cout<<id<<" "<<words.size()<<" missing="<<missing<<endl;
        check(!missing&&save());
        auto group=lv_group_create();
        auto user=lv_textarea_create(lv_screen_active());
        auto pass=lv_textarea_create(lv_screen_active());
        lv_textarea_set_one_line(pass,true);lv_textarea_set_password_mode(pass,true);
        lv_textarea_set_max_length(pass,128);
        bindLoginField(group,user);bindLoginField(group,pass);
        lv_obj_send_event(pass,LV_EVENT_PRESSED,nullptr);
        check(lv_group_get_focused(group)==pass);
        SDL_Event typed{};typed.type=SDL_TEXTINPUT;SDL_strlcpy(typed.text.text,"Ab9!",sizeof typed.text.text);
        loginKey(lv_group_get_focused(group),typed);
        check(string(lv_textarea_get_text(pass))=="Ab9!"&&!*lv_textarea_get_text(user));
        SDL_Event k{};k.type=SDL_KEYDOWN;k.key.keysym.sym=SDLK_BACKSPACE;
        loginKey(pass,k);
        exitDialog::open();k.key.keysym.sym=SDLK_ESCAPE;exitDialog::key(k);
        check(exitDialog::poll()==exitDialog::Cancel&&lv_group_get_focused(group)==pass);
        k.key.keysym.sym=SDLK_v;k.key.keysym.mod=KMOD_CTRL;
        loginKey(pass,k,[](){return SDL_strdup("X#\r\nignored");});
        check(string(lv_textarea_get_text(pass))=="Ab9X#");
        k.key.keysym.sym=SDLK_TAB;k.key.keysym.mod=KMOD_SHIFT;loginKey(pass,k);
        check(lv_group_get_focused(group)==user);
        k.key.keysym.mod=0;loginKey(user,k);check(lv_group_get_focused(group)==pass);
        k.key.keysym.sym=SDLK_KP_ENTER;check(loginKey(pass,k));
        lv_obj_delete(pass);lv_obj_delete(user);lv_group_delete(group);
        auto row=lv_obj_create(lv_screen_active());
        auto sw=passwordSwitch(row,0,0,true);
        auto checkCaption=[&](bool enabled){
            lv_obj_update_layout(row);
            auto caption=lv_obj_get_child(row,0);
            check(lv_obj_get_width(caption)<156);
            check(lv_obj_has_state(sw,LV_STATE_CHECKED)==enabled);
            check(tr(enabled?"Save password":"Don't save password")==lv_label_get_text(caption));
        };
        checkCaption(false);
        for(bool enabled:{true,false,true}){
            if(enabled)lv_obj_add_state(sw,LV_STATE_CHECKED);
            else lv_obj_remove_state(sw,LV_STATE_CHECKED);
            lv_obj_send_event(sw,LV_EVENT_VALUE_CHANGED,nullptr);
            checkCaption(enabled);
        }
        resetPasswordSwitch(sw);checkCaption(false);
        check(lv_obj_has_state(passwordSwitch(row,0,48,false),LV_STATE_DISABLED));
        auto checkLive=[&](const char* state){
            lv_obj_update_layout(row);
            auto caption=lv_obj_get_child(row,-2);
            check(tr(state)==lv_label_get_text(caption)&&lv_obj_get_width(caption)<102);
        };
        auto live=liveSwitch(row,true,true,[](lv_event_t*){});
        checkLive("Live");
        check(lv_obj_has_state(live,LV_STATE_CHECKED));
        auto history=liveSwitch(row,false,false,[](lv_event_t*){});
        checkLive("Stopped");
        check(!lv_obj_has_state(history,LV_STATE_CHECKED)&&lv_obj_has_state(history,LV_STATE_DISABLED));
        lv_obj_delete(row);
        openAbout10(false);lv_refr_now(display);
        if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"){
            auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[80][160],960,640,32,1440*4,SDL_PIXELFORMAT_RGB888);
            check(image&&SDL_SaveBMP(image,"about-zh-TW.bmp")==0);
            SDL_FreeSurface(image);
        }
        check(info10().find(APP_VERSION)!=string::npos);
        auto pane=lv_obj_get_child(about10,0);
        check(lv_obj_get_width(pane)==960&&lv_obj_get_height(pane)==640);
        auto bounds=[](auto self,lv_obj_t* obj)->void{
            for(uint32_t n=0;n<lv_obj_get_child_count(obj);n++){
                auto child=lv_obj_get_child(obj,n);
                if(lv_obj_check_type(child,&lv_label_class)&&
                   lv_obj_get_x(child)+lv_obj_get_width(child)>lv_obj_get_width(obj))
                    throw runtime_error(string(lv_label_get_text(child))+" x="+to_string(lv_obj_get_x(child))+" width="+to_string(lv_obj_get_width(child))+" parent="+to_string(lv_obj_get_width(obj)));
                self(self,child);
            }
        };
        auto layout=[&](lv_obj_t* obj){bounds(bounds,obj);if(auto poor=lowContrast(obj);!poor.empty())throw runtime_error(id+" low contrast\n"+poor);};
        {
            // 對照組：漏換底色、選取列上的文字與停用的文字。
            auto probe=box(lv_screen_active(),0,0,200,120,panel);
            auto row=box(probe,0,0,200,30,0x192e46);label(row,4,4,"Row");
            check(lowContrast(probe).rfind("light",0)==0);
            lv_obj_set_style_bg_color(row,lv_color_hex(0x192e45),0);check(lowContrast(probe).empty());
            box(probe,0,40,200,30,0x192e46);auto over=label(probe,4,44,"Over");
            check(lowContrast(probe).find("Over")!=string::npos);
            lv_obj_add_state(over,LV_STATE_DISABLED);check(lowContrast(probe).empty());
            label(probe,4,84,"Dim",0x304760);check(lowContrast(probe).rfind("dark",0)==0);
            lv_obj_delete(probe);
        }
        for(int i=0;i<6;i++){
            lv_obj_send_event(about::nav[i],LV_EVENT_CLICKED,nullptr);
            lv_refr_now(display);
            check(about::current==i);
            layout(pane);
#ifdef _WIN32
            if(i==3&&filesystem::exists(base()/"licenses")){
                // 開啟資料夾時畫面不等待，給 Windows 的是路徑而不是 file:// 網址。
                static vector<string> asked;static atomic<bool> release;
                auto kept=opener10;
                auto press=[]{lv_obj_send_event(lv_obj_get_child(about::body,-1),LV_EVENT_CLICKED,nullptr);};
                auto finish=[]{release=true;while(opening10){pollOpen10();SDL_Delay(1);}};
                asked.clear();release=false;
                opener10=[](const string& t){asked.push_back(t);while(!release)SDL_Delay(1);return true;};
                auto begin=SDL_GetTicks();press();
                check(SDL_GetTicks()-begin<200&&opening10&&string(lv_label_get_text(feedback10))==tr("Opening..."));
                press();pollOpen10();check(opening10!=nullptr);
                layout(pane);finish();
                check(asked.size()==1&&asked[0]==(base()/"licenses").make_preferred().u8string()&&asked[0].find("file:")==string::npos);
                check(string(lv_label_get_text(feedback10)).empty());
                opener10=[](const string&){return false;};
                press();finish();
                check(string(lv_label_get_text(feedback10))==tr("Cannot open link"));
                opener10=kept;
            }
#endif
            if(i==4){
                auto list=lv_obj_get_child(about::body,3);
                bool bundled=filesystem::exists(base()/"sbom.cdx.json");
                check(lv_obj_get_child_count(list)>=(bundled?3u:1u));
                if(bundled){
                    auto shows=[&](const char* part){
                        for(uint32_t n=0;n<lv_obj_get_child_count(list);n++)
                            if(string(lv_label_get_text(lv_obj_get_child(list,n))).find(part)!=string::npos)return true;
                        return false;
                    };
                    check(shows("LVGL   9.")&&shows("OFL-1.1")&&shows("FontAwesome"));
                    // 捲軸可拖曳與滾輪捲動，並停在清單兩端。
                    using namespace about;
                    check(bomTrack&&bomRoom()>0&&lv_obj_get_y(bomThumb)==0);
                    static lv_point_t mouse;static bool down;
                    auto pointer=lv_indev_create();
                    lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_display(pointer,display);
                    lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* d){d->point=mouse;d->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
                    lv_area_t bar;lv_obj_get_coords(bomTrack,&bar);
                    auto at=[&](int y,bool press){mouse={bar.x1+4,y};down=press;lv_indev_read(pointer);};
                    auto place=[]{lv_obj_update_layout(bomTrack);return int(lv_obj_get_y(bomThumb));};
                    const int free=lv_obj_get_height(bomTrack)-lv_obj_get_height(bomThumb);
                    at(bar.y1+2,true);check(lv_obj_get_scroll_top(list)==0);
                    at(bar.y1+2+free/2,true);
                    check(abs(lv_obj_get_scroll_top(list)-bomRoom()/2)<=bomRoom()/free+1&&abs(place()-free/2)<=1);
                    at(5000,true);check(lv_obj_get_scroll_bottom(list)==0&&place()==free);
                    at(5000,false);wheelBom(1);check(lv_obj_get_scroll_bottom(list)==72);
                    wheelBom(-9);check(lv_obj_get_scroll_bottom(list)==0);
                    scrollBom(-50);check(lv_obj_get_scroll_top(list)==0&&place()==0);
                    lv_indev_delete(pointer);
                    scrollBom(bomRoom()/3);
                    if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"){
                        lv_refr_now(display);
                        auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[80][160],960,640,32,1440*4,SDL_PIXELFORMAT_RGB888);
                        check(image&&SDL_SaveBMP(image,"sbom-zh-TW.bmp")==0);
                        SDL_FreeSurface(image);
                    }
                }
            }
        }
        lv_obj_send_event(about::closeButton,LV_EVENT_CLICKED,nullptr);
        lv_timer_handler();check(!about10);
        openAbout10(true);lv_refr_now(display);
        auto dialog=lv_obj_get_child(about10,0);
        layout(dialog);
        lv_obj_send_event(lv_obj_get_child(dialog,3),LV_EVENT_CLICKED,nullptr);
        check(pending=="zh-TW");pending.clear();
        lv_obj_send_event(about::closeButton,LV_EVENT_CLICKED,nullptr);
        lv_timer_handler();check(!about10);
        lv_obj_clean(lv_screen_active());
        for(int width:{1280,1440}){
            int height=width==1280?800:900;
            lv_display_set_resolution(display,width,height);
            dash11::view=dash11::Home;dash11::filter=0;
            dash11::picked.clear();page=0;filterMode=0;
            dash11::create();
            lv_refr_now(display);
            layout(dash11::rail);layout(dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"dashboard-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            exitDialog::open();auto shade=exitDialog::shade;
            exitDialog::open();check(shade==exitDialog::shade&&lv_obj_is_clickable(shade));
            lv_refr_now(display);layout(shade);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[324][410],620,252,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"exit-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            SDL_Event key{};key.type=SDL_KEYDOWN;key.key.keysym.sym=SDLK_RETURN;
            exitDialog::key(key);check(exitDialog::poll()==exitDialog::Waiting);
            key.key.keysym.sym=SDLK_ESCAPE;exitDialog::key(key);
            check(exitDialog::poll()==exitDialog::Cancel&&!exitDialog::shade);
            exitDialog::open();lv_obj_send_event(exitDialog::cancelButton,LV_EVENT_CLICKED,nullptr);
            check(exitDialog::poll()==exitDialog::Cancel&&!exitDialog::shade);
            exitDialog::open();lv_obj_send_event(exitDialog::exitButton,LV_EVENT_CLICKED,nullptr);
            check(exitDialog::poll()==exitDialog::Exit&&!exitDialog::shade);
            for(bool changed:{false,true})for(bool allowed:{true,false}){
                string mark;for(int n=0;n<32;n++)mark+=n?":D4":"D4";
                trustDialog::open({"192.0.2.254",{mark,"",string(150,'W'),string(150,'W'),"Dec 18 16:08:32 2026 GMT","Dec 15 16:08:32 2036 GMT"},changed?mark:""},allowed);
                auto top=trustDialog::shade;lv_refr_now(display);layout(top);
                // 說明文字換行後不可蓋到下方內容。
                auto card=lv_obj_get_child(top,0);
                check(lv_obj_get_y(lv_obj_get_child(card,2))+lv_obj_get_height(lv_obj_get_child(card,2))<=lv_obj_get_y(lv_obj_get_child(card,3)));
                check(lv_obj_get_height(card)<=height&&bool(trustDialog::confirmButton)==allowed);
                if(argc==2&&string(argv[1])=="--preview"&&width==1440&&allowed){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,((changed?"trust-changed-":"trust-")+id+".bmp").c_str())==0);
                    SDL_FreeSurface(image);
                }
                // Enter 不會確認，避免未核對就通過。
                key.key.keysym.sym=SDLK_RETURN;trustDialog::key(key);check(trustDialog::poll()==trustDialog::Waiting);
                if(allowed){
                    lv_obj_send_event(trustDialog::confirmButton,LV_EVENT_CLICKED,nullptr);
                    check(trustDialog::poll()==trustDialog::Confirm&&!trustDialog::shade&&trustDialog::issue.endpoint=="192.0.2.254");
                }else{
                    key.key.keysym.sym=SDLK_ESCAPE;trustDialog::key(key);
                    check(trustDialog::poll()==trustDialog::Cancel&&!trustDialog::shade);
                }
            }
            for(int state=0;state<5;state++){
                // 檢視憑證：相符、沒有確認過、不同、讀不到、讀不到但確認過。只能關閉，文字不互相重疊。
                const string mark(95,'D'),other(95,'B'),wide(150,'W');
                const CertInfo live{mark,"a",wide,wide,"Dec 18 16:08:32 2026 GMT","Dec 15 16:08:32 2036 GMT"},none;
                trustDialog::openView("192.0.2.254",state>2?none:live,state==0?CertInfo{mark,"a"}:state==2||state==4?CertInfo{other,"b"}:none);
                auto top=trustDialog::shade;lv_obj_update_layout(top);lv_refr_now(display);layout(top);
                auto card=lv_obj_get_child(top,0);
                check(!trustDialog::confirmButton&&!trustDialog::removing&&lv_obj_get_height(card)<=height);
                check(lv_obj_get_y(lv_obj_get_child(card,2))+lv_obj_get_height(lv_obj_get_child(card,2))<=lv_obj_get_y(lv_obj_get_child(card,3)));
                check(int(lv_obj_get_child_count(card))==(state<3?13:state==4?7:5)+(state==2?2:0));
                if(argc==2&&string(argv[1])=="--preview"&&width==1440){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,("trust-view"+to_string(state)+"-"+id+".bmp").c_str())==0);
                    SDL_FreeSurface(image);
                }
                key.key.keysym.sym=SDLK_RETURN;trustDialog::key(key);check(trustDialog::poll()==trustDialog::Waiting);
                key.key.keysym.sym=SDLK_ESCAPE;trustDialog::key(key);check(trustDialog::poll()==trustDialog::Cancel&&!trustDialog::shade);
            }
            {
                // 取消確認的視窗：說明不蓋到指紋，按鈕文字不超出，Enter 不會執行。
                trustDialog::openRemoval("192.0.2.254",{string(95,'D')});
                auto top=trustDialog::shade;lv_obj_update_layout(top);lv_refr_now(display);layout(top);
                auto card=lv_obj_get_child(top,0);
                check(trustDialog::removing&&lv_obj_get_y(lv_obj_get_child(card,2))+lv_obj_get_height(lv_obj_get_child(card,2))<=lv_obj_get_y(lv_obj_get_child(card,3)));
                // 詳情頁的按鈕寬 250，左右各留 8。
                check(lv_obj_get_width(lv_obj_get_child(trustDialog::confirmButton,0))<=234);
                key.key.keysym.sym=SDLK_RETURN;trustDialog::key(key);check(trustDialog::poll()==trustDialog::Waiting);
                key.key.keysym.sym=SDLK_ESCAPE;trustDialog::key(key);check(trustDialog::poll()==trustDialog::Cancel&&!trustDialog::shade);
                trustDialog::openRemoval("192.0.2.254",{string(95,'D')});
                lv_obj_send_event(trustDialog::confirmButton,LV_EVENT_CLICKED,nullptr);
                check(trustDialog::poll()==trustDialog::Confirm&&trustDialog::removing&&trustDialog::issue.endpoint=="192.0.2.254");
            }
            {
                check(clip(u8"機房A",2)==u8"機房"&&clip("abc",9)=="abc"&&cleanName("  a\tb\n ")=="a b"&&cleanName(" \n").empty());
                renameDialog::open("AMI",u8"機房 A 伺服器");
                auto top=renameDialog::shade;lv_refr_now(display);layout(top);
                auto card=lv_obj_get_child(top,0);
                auto hint=lv_obj_get_child(card,2);
                check(lv_obj_get_y(hint)+lv_obj_get_height(hint)<=lv_obj_get_y(lv_obj_get_child(card,3)));
                if(argc==2&&string(argv[1])=="--preview"&&width==1440){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[305][410],620,290,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,("rename-"+id+".bmp").c_str())==0);
                    SDL_FreeSurface(image);
                }
                // 組字內容接在游標後，不可超出欄位，也不寫入欄位。
                for(string text:{string(u8"ㄨㄛˇ"),[]{string s;for(int n=0;n<60;n++)s+=u8"我";return s;}()}){
                    imeView::update(renameDialog::field,text);lv_refr_now(display);
                    lv_area_t f,b;lv_obj_get_coords(renameDialog::field,&f);lv_obj_get_coords(imeView::bar,&b);
                    check(b.x1>f.x1&&b.x2<f.x2&&b.y1>f.y1&&b.y2<f.y2&&!lv_obj_is_clickable(imeView::bar));
                    check(lv_textarea_get_text(renameDialog::field)==string(u8"機房 A 伺服器"));
                }
                {auto same=imeView::bar;imeView::update(renameDialog::field,imeView::drawn);check(same==imeView::bar);}
                imeView::update(renameDialog::field,"");check(!imeView::bar);
                imeView::update(renameDialog::field,"a");imeView::update(nullptr,"");check(!imeView::bar);
                SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_BACKSPACE;
                renameDialog::key(e);check(renameDialog::poll()==renameDialog::Waiting);
                e.key.keysym.sym=SDLK_RETURN;renameDialog::key(e);
                check(renameDialog::poll()==renameDialog::Save&&!renameDialog::shade&&renameDialog::text==u8"機房 A 伺服");
                renameDialog::open("AMI","");
                e.key.keysym.sym=SDLK_ESCAPE;renameDialog::key(e);
                check(renameDialog::poll()==renameDialog::Cancel&&!renameDialog::shade);
                renameDialog::open("AMI","");
                e={};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,u8"機",sizeof e.text.text);
                for(int n=0;n<50;n++)renameDialog::key(e);
                lv_obj_send_event(renameDialog::saveButton,LV_EVENT_CLICKED,nullptr);
                check(renameDialog::poll()==renameDialog::Save&&renameDialog::text.size()==120);
            }
            {
                Accounts06 rules{true,8,20,{"Administrator","Operator","ReadOnly"}};
                Option06 row{"backup-tool","Enabled","","/redfish/v1/AccountService/Accounts/4","1","Enabled","Operator"};
                auto below=[](lv_obj_t* o){return lv_obj_get_y(o)+lv_obj_get_height(o);};
                auto right=[](lv_obj_t* o){return lv_obj_get_x(o)+lv_obj_get_width(o);};
                for(bool removing:{false,true}){
                    if(removing)accountDialog::openRemove(u8"機房 A 伺服器   /   192.0.2.10",row);
                    else accountDialog::openAdd(u8"機房 A 伺服器   /   192.0.2.10",rules);
                    auto top=accountDialog::shade;
                    // 最長的錯誤訊息也不能蓋到按鈕。
                    accountDialog::fail("Use 1 to 16 letters, digits, dots, hyphens or underscores. Start with a letter or underscore.");
                    lv_refr_now(display);layout(top);
                    auto card=lv_obj_get_child(top,0);
                    check(below(accountDialog::problem)<=lv_obj_get_y(accountDialog::saveButton)-18);
                    check(right(accountDialog::cancelButton)<=lv_obj_get_x(accountDialog::saveButton));
                    for(uint32_t i=0;i<lv_obj_get_child_count(card);i++)for(uint32_t j=i+1;j<lv_obj_get_child_count(card);j++){
                        auto a=lv_obj_get_child(card,int(i)),b=lv_obj_get_child(card,int(j));
                        if(a==accountDialog::roleList||b==accountDialog::roleList)continue;
                        check(below(a)<=lv_obj_get_y(b)||below(b)<=lv_obj_get_y(a)||right(a)<=lv_obj_get_x(b)||right(b)<=lv_obj_get_x(a));
                    }
                    if(argc==2&&string(argv[1])=="--preview"&&width==1440){
                        int h=lv_obj_get_height(card);
                        auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[(900-h)/2][410],620,h,32,1440*4,SDL_PIXELFORMAT_RGB888);
                        check(image&&SDL_SaveBMP(image,(string(removing?"account-delete-":"account-add-")+id+".bmp").c_str())==0);
                        SDL_FreeSurface(image);
                    }
                    SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,"a",sizeof e.text.text);
                    accountDialog::key(e);
                    check(accountDialog::name()=="a"&&accountDialog::poll()==accountDialog::Waiting);
                    if(!removing){
                        check(accountDialog::role()=="ReadOnly");
                        lv_textarea_set_text(accountDialog::passwordField,"secret");check(!accountDialog::matches());
                        lv_textarea_set_text(accountDialog::repeatField,"secret");check(accountDialog::matches());
                    }
                    lv_obj_send_event(accountDialog::saveButton,LV_EVENT_CLICKED,nullptr);
                    check(accountDialog::poll()==accountDialog::Save&&accountDialog::shade);
                    e={};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;accountDialog::key(e);
                    check(accountDialog::poll()==accountDialog::Cancel&&!accountDialog::shade&&!accountDialog::passwordField);
                }
                check(accountProblem06({},"root","Abcdefg1","Operator")=="Choose a role from the list.");
                check(accountMessage06("Rejected: HTTP 400 X",true).find("HTTP 400 X")!=string::npos);
            }
            {
                for(string current:{"Lit","","VendorSpecific"}){
                    ledDialog::open(u8"機房 A 伺服器","192.0.2.10",current);
                    auto top=ledDialog::shade;lv_refr_now(display);layout(top);
                    auto card=lv_obj_get_child(top,0),hint=lv_obj_get_child(card,7);
                    check(lv_obj_get_child_count(card)==10&&lv_obj_get_y(hint)+lv_obj_get_height(hint)<=lv_obj_get_y(lv_obj_get_child(card,8)));
                    if(argc==2&&string(argv[1])=="--preview"&&width==1440&&current=="Lit"){
                        auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[287][410],620,326,32,1440*4,SDL_PIXELFORMAT_RGB888);
                        check(image&&SDL_SaveBMP(image,("led-"+id+".bmp").c_str())==0);
                        SDL_FreeSurface(image);
                    }
                    check(ledDialog::poll().empty()&&ledDialog::shade);
                    if(current.empty())lv_obj_send_event(ledDialog::cancelButton,LV_EVENT_CLICKED,nullptr);
                    else if(current=="Lit")lv_obj_send_event(ledDialog::choices.at("Off"),LV_EVENT_CLICKED,nullptr);
                    else{SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;ledDialog::key(e);}
                    check(ledDialog::poll()==(current=="Lit"?"Off":"")&&!ledDialog::shade&&ledDialog::poll().empty());
                }
                set<string> messages;
                for(auto result:{"Verified: Off > Lit","Skipped: already set","Skipped: unsupported","Skipped: sign in required","Skipped: not discovered",
                    "Skipped: preflight failed","Rejected: access denied","Rejected: HTTP 405","Accepted: not verified","Unknown: check device"})messages.insert(ledMessage(result));
                check(messages.size()==10&&ledMessage("Rejected: HTTP 405").find("HTTP 405")!=string::npos);
            }
            {
                // 以模擬滑鼠拖曳捲軸。
                static lv_point_t mouse;static bool down;
                auto pointer=lv_indev_create();
                lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_display(pointer,display);
                lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* d){d->point=mouse;d->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
                auto at=[&](int y,bool press){mouse={481,y};down=press;lv_indev_read(pointer);};
                auto page=box(lv_layer_top(),0,0,width,height,0x0a1525,0);
                int redraws=0;listBar::top=0;
                listBar::create(page,477,164,513,45,8,[&]{redraws++;});
                lv_refr_now(display);
                at(170,true);check(listBar::held&&listBar::top==0&&!redraws);
                at(170+206,true);check(listBar::top>15&&listBar::top<21&&redraws==1);
                at(2000,true);check(listBar::top==37);
                lv_refr_now(display);
                check(lv_obj_get_y(listBar::thumb)+lv_obj_get_height(listBar::thumb)==513);
                at(2000,false);check(!listBar::held);
                at(166,true);at(166,false);check(listBar::top==0);
                listBar::move(-9);check(listBar::top==0);listBar::move(99);check(listBar::top==37);
                listBar::reveal(5);check(listBar::top==5);listBar::reveal(20);check(listBar::top==13);
                // 數量減少時留在範圍內，不需捲動時不顯示。
                listBar::create(page,477,164,513,10,8,{});check(listBar::top==2);
                listBar::create(page,477,164,513,8,8,{});check(listBar::top==0&&!listBar::track);
                lv_indev_delete(pointer);lv_obj_delete(page);
            }
            {
                // 與裝置詳情頁相同的位置與大小。
                auto page=box(lv_screen_active(),0,0,1280,800,0x0a1525,0);
                auto area=box(page,680,172,540,518,panel);
                auto removal=lv_obj_get_parent(button(page,977,634,215,"Remove from list",[](lv_event_t*){}));
                Device d{{"00000000-0000-4000-8000-000000000001","AMI","192.0.2.30",false},"Lab","operator","Lab Controller","2.0.1","OK"};
                vector<string> texts;
                // 文字不可超出面板或彼此重疊，也不可碰到下方按鈕。
                auto view=[&](const Device* device,const char* power,bool live){
                    controllerRows(area,device,power,live);
                    lv_refr_now(display);layout(page);
                    lv_area_t limit;lv_obj_get_coords(removal,&limit);
                    vector<lv_area_t> used;texts.clear();
                    auto walk=[&](auto& self,lv_obj_t* parent)->void{
                        for(uint32_t n=0;n<lv_obj_get_child_count(parent);n++){
                            auto o=lv_obj_get_child(parent,n);self(self,o);
                            if(!lv_obj_check_type(o,&lv_label_class))continue;
                            lv_area_t c,outer;lv_obj_get_coords(o,&c);lv_obj_get_coords(parent,&outer);
                            check(c.x1>=outer.x1&&c.x2<=outer.x2&&c.y1>=outer.y1&&c.y2<=outer.y2&&c.y2<limit.y1);
                            for(auto& other:used)check(c.x2<other.x1||c.x1>other.x2||c.y2<other.y1+3||c.y1+3>other.y2);
                            used.push_back(c);texts.push_back(lv_label_get_text(o));
                        }
                    };
                    walk(walk,area);
                    // 狀態卡的文字不可碰到右側圖示。
                    if(device)for(int n=2;n<5;n++){
                        auto tile=lv_obj_get_child(area,n);check(lv_obj_get_child_count(tile)==3);
                        auto icon=lv_obj_get_child(tile,2);
                        check(lv_obj_get_x(lv_obj_get_child(tile,1))+lv_obj_get_width(lv_obj_get_child(tile,1))+3<=lv_obj_get_x(icon));
                    }
                };
                auto shown=[&](const string& s){return count(texts.begin(),texts.end(),s);};
                auto save=[&](const string& name){
                    if(argc!=2||string(argv[1])!="--preview"||width!=1280)return;
                    lv_refr_now(display);
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(&screen[172][680],540,518,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,(name+"-"+id+".bmp").c_str())==0);
                    SDL_FreeSurface(image);
                };
                view(nullptr,"",false);check(shown(tr("Not managed yet"))==1);save("controller-empty");
                // 舊版納管的裝置：MAC 與四個主機欄位尚未讀取。
                view(&d,"",false);check(shown(tr("Sign in again to read"))==5&&shown("-")==3&&!shown(tr("Unknown"))&&shown(tr("Sign in first"))==2);
                save("controller-signin");
                d.manager={"BMC","Manager","A0B0C0D0-A0B0-4C0D-8A0B-A0B0C0D0A0B0"};
                d.host={"Lab Systems Co., Ltd.","Lab Server",d.manager.uuid,"1.6.0"};d.hostRead=true;
                d.led="Blinking";
                view(&d,"On",false);check(shown(tr("Sign in again to read"))==2&&shown(tr("Last successful read"))==1&&shown("-")==0);
                save("controller-unread");
                d.macRead=d.biosRead=true;
                view(&d,"On",true);check(shown("-")==1&&shown(tr("Power and LED update live"))==1&&!shown(tr("Last successful read"))&&!shown(tr("Sign in again to read")));
                d.manager.mac="02:00:00:00:00:0A / 02:00:00:00:00:0B";
                for(string health:{"Warning","Critical","","OK"}){
                    d.health=health;d.led=health=="Critical"?"Blinking":health=="OK"?"Lit":health.empty()?"":"Off";
                    view(&d,health.empty()?"":health=="Critical"?"Off":"On",health!="Warning");
                    check(shown(tr(health=="OK"?"Normal":health.empty()?"Unknown":health))==1&&!shown(tr("Sign in first"))&&shown("-")==(health.empty()?2:0));
                    if(health=="Critical")save("controller-critical");
                }
                d.led="OEM";view(&d,"On",true);check(shown("OEM")==1);d.led="VendorSpecificIndicatorState";view(&d,"On",true);d.led="Unknown";view(&d,"On",true);check(shown(tr("Unknown"))==1);
                d.led="Lit";view(&d,"On",true);
                check(shown(tr("On"))+shown(tr("Lit"))==(tr("On")==tr("Lit")?4:2)&&shown(d.manager.uuid)==2&&shown(d.manager.mac)==1&&shown("1.6.0")==1); // 省略時文字會改變
                save("controller");
                {
                    auto theme=prefs::saved[prefs::Theme];prefs::saved[prefs::Theme]=!theme;
                    lv_obj_set_style_bg_color(area,lv_color_hex(prefs::color(panel)),0);
                    view(&d,"On",true);save("controller-other");
                    prefs::saved[prefs::Theme]=theme;
                }
                lv_obj_delete(page);
            }
            canRange=false;scans=0;lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();testRange();
            canRange=true;labFixture=false;rangeName="192.0.2.0/24";
            lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();testRange();
            lv_refr_now(display);layout(dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,("scan-"+id+".bmp").c_str())==0);
                SDL_FreeSurface(image);
            }
            canRange=false;labFixture=true;rangeName="Local demo";scans=0;status="Ready";
            lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();dash11::go(dash11::Home);
            if(argc==2&&string(argv[1])=="--preview"&&width==1440)linkedPreview=[&]{
                for(int theme:{1,0}){
                    prefs::saved[prefs::Theme]=theme;
                    lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();lv_refr_now(display);
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,((theme?"linked-light-":"linked-")+id+".bmp").c_str())==0);
                    SDL_FreeSurface(image);
                }
            };
            scrollPreview=[&](const char* name){
                layout(dash11::area);
                if(argc!=2||string(argv[1])!="--preview"||width!=1440)return;
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,(name+id+".bmp").c_str())==0);
                SDL_FreeSurface(image);
            };
            // 韌體更新的警告與步驟不可退回英文。
            if(id!="en-US")for(string key:{"Start update","Published SHA-256","Previous version","BMC installs the firmware",
                "The upload is sent once and cannot be cancelled. A failed update may need local recovery."})check(tr(key)!=key);
            testDashboard11();linkedPreview={};scrollPreview={};
            {
                auto theme=prefs::saved[prefs::Theme];prefs::saved[prefs::Theme]=1;
                lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();dash11::go(dash11::Home);lv_refr_now(display);
                layout(dash11::rail);layout(dash11::area);
                if(argc==2&&string(argv[1])=="--preview"&&width==1440&&id=="zh-TW"){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,"light-home.bmp")==0);
                    SDL_FreeSurface(image);
                }
                prefs::saved[prefs::Theme]=theme;
                lv_obj_delete(dash11::rail);lv_obj_delete(dash11::area);dash11::create();
            }
            dash11::go(dash11::Rack);lv_refr_now(display);layout(dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"rack-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            dash11::go(dash11::InventoryView,0);lv_refr_now(display);
            layout(dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"devices-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            dash11::go(dash11::Home);
            settings::identity="local:tester";settings::role="Administrator";settings::group="Lab";settings::range="Loopback lab";
            prefs::saved[prefs::Language]=int(find(codes.begin(),codes.end(),id)-codes.begin())+1;
            settings::dataFolder="C:\\Users\\operator\\AppData\\Roaming\\LVGL\\BMCManager\\";
            if(width==1440)prefs::folderDraft=prefs::savedFolder="D:\\"+string(120,'x');
            settings::open();
            auto clickSetting=[](lv_obj_t* o){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);};
            check(!lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
            for(int n=0;n<9;n++){
                prefs::rangeAllowed=width==1440;
                clickSetting(settings::nav[n]);settings::render();lv_refr_now(display);
                check(settings::tab==n);
                layout(settings::overlay);
                if((n==0||n==2)&&argc==2&&string(argv[1])=="--preview"&&(id=="zh-TW"||(id=="fr-FR"&&!n))){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,id=="fr-FR"?"settings-fr-FR.bmp":n?width==1440?"settings-range-zh-TW.bmp":"settings-locked-zh-TW.bmp":"settings-zh-TW.bmp")==0);
                    SDL_FreeSurface(image);
                }
                if(n==0){
                    auto dd=settings::controls[prefs::Temp];
                    lv_dropdown_set_selected(dd,1);lv_obj_send_event(dd,LV_EVENT_VALUE_CHANGED,nullptr);
                    check(lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
                }else check(prefs::changes[prefs::Temp]==1);
            }
            clickSetting(lv_obj_get_parent(settings::resetButton));check(prefs::changes==prefs::defaults);
            clickSetting(lv_obj_get_parent(settings::cancel));lv_timer_handler();
            check(!settings::overlay&&prefs::saved==prefs::changes&&prefs::saved[prefs::Temp]==0);
            prefs::saved[prefs::Theme]=1;
            prefs::rangeAllowed=false;settings::open(3);lv_refr_now(display);layout(settings::overlay);settings::close();
            prefs::saved=prefs::defaults;prefs::savedFolder.clear();prefs::revert();
            lv_obj_clean(lv_screen_active());
        }
        lv_display_set_resolution(display,1280,800);
        init(tmp.u8string(),false);check(choice==id);
    }
    check(!load("../bad")&&tr("unknown")=="unknown");
    fixtureConfig113::test();
    testSettingsRuntime(tmp);
    filesystem::remove(pref);filesystem::remove(tmp);
    fonts.reset();lv_deinit();
}
