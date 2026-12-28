#include "preferences.h"
#define SDL_MAIN_HANDLED
#include "language.h"
#include <iostream>
#include <codecvt>
#include <locale>
#include "build_info.h"
#include <sstream>
using namespace std;
using lang10::tr;
extern "C" const char* OpenSSL_version(int);
#include "widgets.inc"
#include "discovery.h"
#include "trust_ui.inc"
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
    auto check=[](bool ok){if(!ok)throw std::runtime_error("UI check failed");};
    check(detect("zh_Hant")=="zh-TW"&&detect("zh_CN")=="zh-CN"&&detect("fr")=="en-US");
    auto tmp=filesystem::temp_directory_path()/("ui-check-"+to_string(SDL_GetPerformanceCounter()));
    check(filesystem::create_directory(tmp));
    pref=tmp/"language.txt";
    prefs::file=prefs::location(tmp.u8string(),"local:tester");
    prefs::saved=prefs::defaults;
    prefs::changes=prefs::saved;
    prefs::changes[prefs::Retention]=2;
    check(!prefs::save(prefs::changes));
    prefs::changes=prefs::saved;
    prefs::changes[prefs::Language]=7;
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
        for(int i=0;i<6;i++){
            lv_obj_send_event(about::nav[i],LV_EVENT_CLICKED,nullptr);
            lv_refr_now(display);
            check(about::current==i);
            bounds(bounds,pane);
            if(i==4){
                auto list=lv_obj_get_child(about::body,3);
                bool bundled=filesystem::exists(base()/"sbom.cdx.json");
                check(lv_obj_get_child_count(list)>=(bundled?3u:1u));
            }
        }
        lv_obj_send_event(about::closeButton,LV_EVENT_CLICKED,nullptr);
        lv_timer_handler();check(!about10);
        openAbout10(true);lv_refr_now(display);
        auto dialog=lv_obj_get_child(about10,0);
        bounds(bounds,dialog);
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
            bounds(bounds,dash11::rail);bounds(bounds,dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"dashboard-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            exitDialog::open();auto shade=exitDialog::shade;
            exitDialog::open();check(shade==exitDialog::shade&&lv_obj_is_clickable(shade));
            lv_refr_now(display);bounds(bounds,shade);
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
                auto top=trustDialog::shade;lv_refr_now(display);bounds(bounds,top);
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
            testDashboard11();
            lv_refr_now(display);bounds(bounds,dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"rack-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            dash11::go(dash11::InventoryView,0);lv_refr_now(display);
            bounds(bounds,dash11::area);
            if(argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                check(image&&SDL_SaveBMP(image,"devices-zh-TW.bmp")==0);
                SDL_FreeSurface(image);
            }
            dash11::go(dash11::Home);
            settings::identity="local:tester";settings::role="Administrator";settings::group="Lab";settings::range="Loopback lab";
            prefs::saved[prefs::Language]=int(find(codes.begin(),codes.end(),id)-codes.begin())+1;
            settings::open();
            auto clickSetting=[](lv_obj_t* o){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);};
            check(!lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
            for(int n=0;n<9;n++){
                clickSetting(settings::nav[n]);settings::render();lv_refr_now(display);
                check(settings::tab==n);
                bounds(bounds,settings::overlay);
                if(n==0&&argc==2&&string(argv[1])=="--preview"&&id=="zh-TW"&&width==1440){
                    auto image=SDL_CreateRGBSurfaceWithFormatFrom(screen,width,height,32,1440*4,SDL_PIXELFORMAT_RGB888);
                    check(image&&SDL_SaveBMP(image,"settings-zh-TW.bmp")==0);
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
            settings::open(3);lv_refr_now(display);bounds(bounds,settings::overlay);settings::close();
            prefs::saved=prefs::defaults;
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
