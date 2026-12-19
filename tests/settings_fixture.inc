// 測試實際套用及偏好儲存流程，不修改系統啟動設定或連線裝置。
#include <functional>
namespace access09 {string osIdentity(){return "os:offline";}}
namespace fixture113 {
string exportDir,local09;
bool testing=false,finished=false,desktop05=true,sound05=false,quitting=false;
atomic_bool minimized113{false},wantExit{false};
atomic<Uint32> activity113{0};
Scope scope;
int period=5;
void ui(){dash11::create();}
bool startup113(bool write,bool){if(write)throw runtime_error("Unexpected startup change");return false;}
void minimize113(){throw runtime_error("Unexpected minimize");}
string save09(bool){throw runtime_error("Unexpected backup");}
void sensitive09(char,function<void()>){throw runtime_error("Unexpected request");}
#include "settings_runtime.inc"
}
void testSettingsRuntime(const filesystem::path& tmp){
    using namespace fixture113;
    auto check=[](bool ok){if(!ok)throw runtime_error("Settings runtime check failed");};

    SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    check(SDL_InitSubSystem(SDL_INIT_VIDEO)==0);

    auto w=SDL_CreateWindow("Test",0,0,1440,900,SDL_WINDOW_HIDDEN);
    check(w);

    exportDir=tmp.u8string()+"/";
    access09::policy=tmp/"policy.txt";
    ofstream(access09::policy)<<"os:offline Viewer Lab -\n";
    access09::user=access09::lookup(access09::policy,"os:offline");
    prefs::startAllowed=false;

    initSettings113(w);ui();openSettings113();

    prefs::changes[prefs::Backup]=1;
    settings::request=settings::Apply;tickSettings113(w);
    check(!prefs::saved[prefs::Backup]&&!filesystem::exists(prefs::file));
    prefs::changes=prefs::saved;

    settings::choose(prefs::Language,2);settings::choose(prefs::Temp,1);
    settings::choose(prefs::Theme,1);settings::choose(prefs::Poll,2);
    settings::choose(prefs::Size,0);
    settings::request=settings::Apply;tickSettings113(w);

    lv_refr_now(lv_display_get_default());
    check(settings::overlay&&lang10::code=="zh-TW"&&prefs::temperature(0)==32&&period==10);

    settings::choose(prefs::Clock,1);
    settings::request=settings::Accept;tickSettings113(w);
    check(!settings::overlay&&prefs::saved[prefs::Clock]);

    saveWindow113(w);

    lv_obj_clean(lv_screen_active());
    prefs::saved=prefs::defaults;initSettings113(w);ui();
    int width,height;SDL_GetWindowSize(w,&width,&height);
    check(width==1280&&height==800&&prefs::saved[prefs::Theme]&&prefs::saved[prefs::Clock]);

    openSettings113();settings::request=settings::Diagnostic;tickSettings113(w);
    ifstream in(tmp/"diagnostics.txt");string text((istreambuf_iterator<char>(in)),{});
    check(text.find(APP_VERSION)!=string::npos&&text.find("os:offline")==string::npos);
    in.close();settings::close();lv_obj_clean(lv_screen_active());

    SDL_DestroyWindow(w);SDL_QuitSubSystem(SDL_INIT_VIDEO);
    auto window=prefs::file;window+=".window";
    for(auto& f:{window,prefs::file,access09::policy,tmp/"diagnostics.txt"})filesystem::remove(f);
    cout<<"Settings: scoped access, apply, reload, diagnostics OK"<<endl;
}
