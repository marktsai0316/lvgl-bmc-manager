void debug113(const char* message){
    if(prefs::saved[prefs::Debug]&&prefs::admin&&!testing)
        ofstream(filesystem::u8path(exportDir)/"manager-debug.log",ios::app)<<time(nullptr)<<" "<<message<<"\n";
}
void saveWindow113(SDL_Window* window){
    if(!prefs::saved[prefs::Remember]||prefs::file.empty())return;
    int w,h;SDL_GetWindowSize(window,&w,&h);
    if(w>=1280&&h>=800&&w<=8192&&h<=8192){
        auto file=prefs::file;file+=".window";ofstream(file)<<w<<" "<<h<<"\n";
    }
    debug113("Exit");
}
void sync113(SDL_Window* window,bool initial,bool resize){
    using namespace prefs;
    period=periods[saved[Poll]];
    desktop05=saved[Desktop];sound05=saved[Sound];
    dash11::folded=saved[Fold];timeoutMs=timeouts[saved[Timeout]];
    mail=saved[Mail];hook=saved[Hook];
    if(initial||resize){
        int w=widths[saved[Size]],h=heights[saved[Size]];
        auto path=file;path+=".window";
        if(initial&&saved[Remember]){
            int a,b;
            if(ifstream(path)>>a>>b&&a>=1280&&b>=800&&a<=8192&&b<=8192){w=a;h=b;}
        }
        SDL_SetWindowSize(window,w,h);
    }
}
// 檔案遺失或內容無效時使用內建範圍。
void loadRange(){
    string text;
    prefs::savedRange=ifstream(prefs::rangeFile())>>text&&rangeOK(text)?text:prefs::builtinRange;
    prefs::rangeDraft=prefs::savedRange;
}
void initSettings113(SDL_Window* window){
    using namespace prefs;
    if(testing)return;
    auto& u=access09::user;
    admin=u.global()&&u.can('a');prefs::discover=u.can('d');
#ifdef _WIN32
    windows=true;
    startAllowed=admin&&local09.empty()&&!SDL_getenv("BMC_DATA_DIR")&&scope.lab;
#endif
    file=location(exportDir,u.principal);
    auto it=find(lang10::codes.begin(),lang10::codes.end(),lang10::choice);
    if(it!=lang10::codes.end())saved[Language]=1+int(it-lang10::codes.begin());
    if(read(saved)&&!lang10::load(settings::lang(saved[Language]))){saved[Language]=1;lang10::load("en-US");}
    saved[Start]=startup113(false,false);
    if(!windows)saved[Tray]=0;
    if(!admin){saved[Mail]=0;saved[Hook]=0;saved[Backup]=0;}
    if(!prefs::discover)saved[AutoScan]=0;
    rangeAllowed=u.global()&&prefs::discover&&!scope.lab;
    loadRange();loadFolder();
    if(rangeAllowed&&!rangeFixed)useRange(savedRange);
    sync113(window,true,false);debug113("Startup");
}
void openSettings113(){
    if(testing||settings::overlay)return;
    auto& u=access09::user;
    settings::range=rangeName;settings::identity=u.principal;
    settings::role=u.role;settings::group=u.scope;settings::simulation=scope.lab;
    settings::users.clear();
    if(prefs::admin){
        try{
            access09::require('a');
            ifstream in(access09::policy);string line;
            while(getline(in,line))if(!line.empty()&&line[0]!='#'){
                auto g=access09::parse(line);
                settings::users.push_back(g.principal+"   /   "+g.role+"   /   "+g.scope);
            }
        }catch(...){settings::users.clear();}
    }
    settings::dataFolder=filesystem::u8path(exportDir).make_preferred().u8string();
    settings::open();
}
void commit113(SDL_Window* window,bool done){
    using namespace prefs;
    access09::require('v');
    if(!permitted(changes))throw runtime_error("Invalid settings");
    for(int i=0;i<Count;i++)if(fields[i].right&&changes[i]!=saved[i])access09::require(fields[i].right);
    auto range=rangeDraft;
    if(range!=savedRange){
        access09::require('d');
        if(!rangeAllowed||!rangeOK(range))throw runtime_error("Enter one IPv4 address or a range from /24 to /32");
        rangeDraft=range;
    }
    auto folder=folderDraft;
    if(folder!=savedFolder&&!folder.empty()&&!folderReady(folder))throw runtime_error("Cannot write to the save folder.");
    if(!edited()){if(done)settings::close();else settings::dirty=true;return;}
    if(range!=savedRange){
        if(!saveRange(range))throw runtime_error("Cannot save preference");
        savedRange=range;
        // 啟動參數優先，否則後續探索立即改用新的預設範圍。
        if(!rangeFixed)useRange(range);
        settings::range=rangeName;
    }
    if(folder!=savedFolder){
        if(!saveFolder(folder))throw runtime_error("Cannot save preference");
        savedFolder=folder;
    }
    auto before=saved;
    auto next=changes;
    auto oldChoice=lang10::choice;
    auto oldCode=lang10::code;
    auto oldWords=lang10::words;
    auto oldFonts=move(lang10::fonts);
    bool startupChange=next[Start]!=before[Start];
    if(!lang10::load(settings::lang(next[Language]))){
        lang10::fonts=move(oldFonts);throw runtime_error("Language pack or font unavailable");
    }
    bool enabled=!startupChange||startup113(true,next[Start]);
    if(!enabled||!save(next)){
        if(enabled&&startupChange)startup113(true,before[Start]);
        lang10::fonts=move(oldFonts);lang10::choice=oldChoice;lang10::code=oldCode;
        lang10::words=move(oldWords);throw runtime_error("Cannot save preference");
    }
    int tab=settings::tab;
    // 重建畫面前先關閉事件或稽核頁，完成後重新開啟。
    int page=page11();leavePage11(0);
    settings::close();lv_obj_clean(lv_screen_active());
    saved=changes=next;
    sync113(window,false,before[Size]!=saved[Size]);
    if(!saved[Remember]){
        auto path=file;path+=".window";error_code ec;filesystem::remove(path,ec);
    }
    if(!before[AutoScan]&&saved[AutoScan])finished=true;
    ui();debug113("Preferences saved");
    if(page>=0)navigate11(page);
    if(!done){settings::open(tab);settings::feedback("Saved");}
}
// 有不能中斷的工作時回傳 true。asked 表示使用者正要關閉程式，否則為閒置自動關閉。
bool (*busy113)(bool asked)=nullptr;
shared_ptr<FilePick> folderPick; // 選擇資料夾視窗，開啟時不自動關閉程式
void tickSettings113(SDL_Window* window){
    using namespace settings;
    if(minimized113.exchange(false)&&saved[Tray])minimize113();
    if(wantExit.exchange(false)){
        if(busy113&&busy113(true))return;
        if(!saved[Confirm]){quitting=true;return;}
        exitDialog::open();
        activity113=SDL_GetTicks();
    }
    if(exitDialog::poll()==exitDialog::Exit){quitting=true;return;}
    auto limit=prefs::minutes[saved[Idle]];
    if(limit&&!folderPick&&!(busy113&&busy113(false))&&SDL_GetTicks()-activity113.load()>=Uint32(limit)*60000){quitting=true;return;}
    if(folderPick&&folderPick->done){
        auto path=folderPick->path;folderPick.reset();activity113=SDL_GetTicks();
        if(overlay&&!path.empty()){folderDraft=path.u8string();settings::dirty=true;settings::feedback("");}
    }
    if(exitDialog::shade||!overlay)return;
    if(settings::dirty)render();
    auto op=request;request=None;
    try{
        if(op==Diagnostic){
            access09::require('v');
            auto path=exportFile(exportDir,"diagnostics.txt");
            auto out=openExport(path);
            out<<info10()<<"\nLanguage "<<lang10::code<<"\n";out.close();
            settings::feedback(tr("Saved: ")+path);
        }else if(op==PickFolder){
            if(folderPick)return;
            folderPick=chooseFile(true,filesystem::u8path(folderDraft.empty()?exportDir:folderDraft).make_preferred());
            if(!folderPick)throw runtime_error("File selection is not available on this system");
        }else if(op==ToDevices||op==ToSensors){
            if(edited()){settings::feedback("Apply changes first");return;}
            settings::close();leavePage11(0);
            dash11::go(op==ToDevices?dash11::InventoryView:dash11::Monitoring,0);
        }else if(op==BackupNow){
            sensitive09('a',[]{settings::feedback(save09(false));});
        }else if(op==Apply||op==Accept)commit113(window,op==Accept);
    }catch(const exception& e){if(overlay)settings::feedback(e.what());}
}
