// 測試實際套用及偏好儲存流程，不修改系統啟動設定或連線裝置。
#include <functional>
namespace access09 {string osIdentity(){return "os:offline";}}
namespace fixture113 {
string exportDir,local09;
// 代替系統的選擇資料夾視窗。
struct FilePick {atomic_bool done{false};filesystem::path path;};
filesystem::path picked;
shared_ptr<FilePick> chooseFile(bool folder,const filesystem::path&){
    if(!folder)throw runtime_error("Unexpected file dialog");
    auto pick=make_shared<FilePick>();pick->path=picked;pick->done=true;return pick;
}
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
// 以滑鼠事件點選元件中央，確認焦點由實際點擊取得。
void pressAt(lv_obj_t* o){
    static lv_point_t at;static bool down;
    lv_area_t a;lv_obj_update_layout(o);lv_obj_get_coords(o,&a);
    at={(a.x1+a.x2)/2,(a.y1+a.y2)/2};
    auto mouse=lv_indev_create();
    lv_indev_set_type(mouse,LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(mouse,[](lv_indev_t*,lv_indev_data_t* d){d->point=at;d->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
    down=true;lv_indev_read(mouse);down=false;lv_indev_read(mouse);
    lv_indev_delete(mouse);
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

    {
        // 沒有製造商選項的舊版偏好檔仍可讀取，其他偏好不受影響。
        auto stored=[]{ifstream in(prefs::file);string tag;int n=-1;while(in>>tag)n++;return n;};
        auto kept=prefs::saved;
        check(!kept[prefs::Maker]&&stored()==prefs::Maker);
        openSettings113();settings::tab=2;settings::render();
        check(settings::controls[prefs::Maker]&&!lv_obj_has_state(settings::controls[prefs::Maker],LV_STATE_CHECKED));
        pressAt(settings::controls[prefs::Maker]);check(prefs::changes[prefs::Maker]==1);
        settings::request=settings::Accept;tickSettings113(w);
        check(prefs::saved[prefs::Maker]&&stored()==prefs::Count);
        auto on=kept;on[prefs::Maker]=1;
        settings::close();prefs::saved=prefs::defaults;initSettings113(w);check(prefs::saved==on);
        prefs::Values out=prefs::defaults;
        for(auto bad:{"BMC-PREFS-1\n0 0 0","BMC-PREFS-1\n0 0 0 0 0 0 1 1 1 0 0 1 0 1 0 1 0 1 1 0 1 0 x","BMC-PREFS-1\n0 0 0 0 0 0 1 1 1 0 0 1 0 1 0 1 0 1 1 0 1 0 2",
            "BMC-PREFS-1\n0 0 0 0 0 0 1 1 1 0 0 1 0 1 0 1 0 1 1 0 1 0 1 1"}){ofstream(prefs::file)<<bad;check(!prefs::read(out)&&out==prefs::defaults);}
        prefs::saved=kept;check(prefs::save(kept)&&stored()==prefs::Maker);
        lv_obj_clean(lv_screen_active());ui();
    }
    openSettings113();settings::request=settings::Diagnostic;tickSettings113(w);
    ifstream in(tmp/"diagnostics.txt");string text((istreambuf_iterator<char>(in)),{});
    check(text.find(APP_VERSION)!=string::npos&&text.find("os:offline")==string::npos);
    in.close();settings::close();lv_obj_clean(lv_screen_active());

    {
        // 儲存資料夾：選擇、取消、套用、重新載入、恢復預設，以及資料夾不存在。
        auto place=filesystem::absolute(tmp/filesystem::u8path(u8"匯出 files"));
        filesystem::create_directory(place);
        auto run=[&](settings::Request r){settings::request=r;tickSettings113(w);tickSettings113(w);};
        auto shown=[]{return string(lv_label_get_text(settings::folderText));};
        ui();openSettings113();
        check(prefs::savedFolder.empty()&&prefs::exportFile("base/","a.csv")=="base/a.csv"&&!shown().empty());
        picked.clear();run(settings::PickFolder);check(!prefs::edited());
        picked=place;run(settings::PickFolder);
        check(prefs::folderDraft==place.u8string()&&prefs::edited()&&prefs::savedFolder.empty()&&lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
        run(settings::Apply);
        check(settings::overlay&&prefs::savedFolder==place.u8string()&&!prefs::edited()&&filesystem::is_empty(place));
        run(settings::Diagnostic);check(filesystem::exists(place/"diagnostics.txt"));
        check(string(lv_label_get_text(settings::message)).find("diagnostics.txt")!=string::npos);
        settings::close();prefs::savedFolder.clear();initSettings113(w);check(prefs::savedFolder==place.u8string());
        // 資料夾被移除後不改存到別處，新選的資料夾無法使用時也不套用。
        filesystem::remove_all(place);
        try{prefs::exportFile("base/","a.csv");check(false);}catch(const runtime_error& e){check(string(e.what()).find("Save folder not found")==0);}
        openSettings113();picked=place/"none";run(settings::PickFolder);run(settings::Apply);
        check(prefs::savedFolder==place.u8string()&&tr("Cannot write to the save folder.")==lv_label_get_text(settings::message));
        prefs::reset();check(prefs::folderDraft.empty());prefs::revert();
        prefs::folderDraft.clear();run(settings::Accept);
        check(!settings::overlay&&prefs::savedFolder.empty()&&!filesystem::exists(prefs::folderFile()));
        for(auto bad:{"relative/path\n","","..\n"}){ofstream(prefs::folderFile())<<bad;prefs::loadFolder();check(prefs::savedFolder.empty());}
        filesystem::remove(prefs::folderFile());lv_obj_clean(lv_screen_active());
    }
    check(!prefs::rangeAllowed&&!filesystem::exists(prefs::rangeFile()));
    // 預設掃描範圍：儲存、重新載入、拒絕無效內容，啟動參數優先。
    auto before=rangeName;
    ofstream(access09::policy)<<"os:offline Administrator * -\n";
    access09::user=access09::lookup(access09::policy,"os:offline");
    scope.lab=false;initSettings113(w);
    check(prefs::rangeAllowed&&rangeName==prefs::builtinRange);
    ui();dash11::go(dash11::Scan);pressAt(dash11::rangeInput);check(dash11::typingRange==canRange11());
    openSettings113();settings::tab=2;settings::render();
    auto type=[](const char* s){SDL_Event e{};e.type=SDL_TEXTINPUT;SDL_strlcpy(e.text.text,s,sizeof e.text.text);settings::key(e);};
    auto press=[](SDL_Keycode k,int mod=0){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=k;e.key.keysym.mod=Uint16(mod);settings::key(e);};
    type("9");check(!prefs::edited()); // 尚未點選欄位
    auto focus=[]{pressAt(settings::rangeField);};
    focus();press(SDLK_a,KMOD_CTRL);type("192.0.2.0/16");
    check(prefs::edited()&&lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
    press(SDLK_RETURN);tickSettings113(w);
    check(settings::overlay&&!filesystem::exists(prefs::rangeFile())&&rangeName==prefs::builtinRange);
    check(tr("Enter one IPv4 address or a range from /24 to /32")==lv_label_get_text(settings::message));
    press(SDLK_ESCAPE);check(!prefs::edited()&&!lv_obj_is_clickable(lv_obj_get_parent(settings::apply)));
    press(SDLK_a,KMOD_CTRL);type("192.0.2.0/26");
    settings::request=settings::Apply;tickSettings113(w);
    check(settings::overlay&&settings::tab==2&&prefs::savedRange=="192.0.2.0/26"&&rangeName==prefs::savedRange&&settings::range==rangeName);
    settings::close();rangeName="";initSettings113(w);check(rangeName=="192.0.2.0/26");
    rangeFixed=true;rangeName="198.51.100.0/24";initSettings113(w);check(rangeName=="198.51.100.0/24");
    openSettings113();settings::tab=2;settings::render();focus();
    press(SDLK_a,KMOD_CTRL);type("203.0.113.9");
    settings::request=settings::Accept;tickSettings113(w);
    check(!settings::overlay&&prefs::savedRange=="203.0.113.9/32"&&rangeName=="198.51.100.0/24");
    prefs::reset();check(prefs::rangeDraft==prefs::builtinRange&&prefs::edited());prefs::revert();
    ofstream(prefs::rangeFile())<<"broken\n";loadRange();check(prefs::savedRange==prefs::builtinRange);
    scope.lab=true;initSettings113(w);check(!prefs::rangeAllowed&&!prefs::saveRange("192.0.2.0/24"));
    rangeFixed=false;rangeName=before;lv_obj_clean(lv_screen_active());

    SDL_DestroyWindow(w);SDL_QuitSubSystem(SDL_INIT_VIDEO);
    auto window=prefs::file;window+=".window";
    for(auto& f:{window,prefs::rangeFile(),prefs::file,access09::policy,tmp/"diagnostics.txt"})filesystem::remove(f);
    cout<<"Settings: scoped access, apply, reload, diagnostics OK"<<endl;
}
