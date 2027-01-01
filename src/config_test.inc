open06();target06=targets.front();
auto wait06=[]{
    work06.wait();poll06();render04();
    cout<<"Settings: "<<powerMessage<<endl;
};
// 檢查對比並存檔。
auto shot06=[&](const char* file){
    if(auto poor=lowContrast(lv_screen_active());!poor.empty()){
        cout<<file<<" low contrast\n"<<poor;
        throw runtime_error("Low contrast");
    }
    if(!SDL_getenv("BMC_CAPTURE"))return;
    lv_refr_now(disp);
    auto renderer=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!renderer||!surface||SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,
       surface->pixels,surface->pitch)||SDL_SaveBMP(surface,file))throw runtime_error("Capture failed");
    SDL_FreeSurface(surface);
};
function<void(const char*)> capture06=[&](const char* file){
    // 繁中畫面另存一份淺色主題，供人工檢視。
    if(SDL_getenv("BMC_CAPTURE")&&!prefs::saved[prefs::Theme]&&string(file).find("zh-TW")!=string::npos){
        prefs::saved[prefs::Theme]=1;render04();shot06(("light-"+string(file)).c_str());
        prefs::saved[prefs::Theme]=0;render04();
    }
    shot06(file);
};
{
    // 讀取失敗與整頁唯讀的原因都要顯示或記入稽核。
    auto& call=devices.at(target06.uuid).configure;auto keep=call;
    const string why="The BMC needs a license for BIOS settings: HTTP 403 OemLicenseNotPassed";
    call=[why](int,Option06,string)->Config06{throw runtime_error(why);};
    load06(0);wait06();
    auto log=powerLogs(0).at(0);
    if(powerMessage!=why||log[4]!="BIOS / Read"||log[5].rfind("Failed: "+why,0)!=0)return 320;
    call=[](int,Option06,string){Config06 r;r.rows.push_back({"A","1"});r.result="Loaded, read only. These BIOS settings cannot be changed here.";r.note="read only, 1 settings";return r;};
    load06(0);wait06();
    if(snapshot06.rows.size()!=1||powerMessage.rfind("Loaded, read only.",0)!=0||powerLogs(0).at(0)[5].rfind("read only, 1 settings",0)!=0)return 321;
    devices.at(target06.uuid).configure=keep;
}
load06(0);wait06();
if(snapshot06.rows.size()!=5)return 70;
auto stale06=snapshot06.rows.front();
auto conf=devices.at(target06.uuid).configure;
try{conf(0,stale06,"Invalid");return 71;}catch(const runtime_error&){}
{
    // 其他分頁與裝置清單也用捲軸。捲動後按鈕對應看得到的列，不會越積越多。
    auto keep=snapshot06;auto area=area06;auto target=target06;
    area06=1;index06=-1;snapshot06.rows.clear();
    for(int i=0;i<25;i++){
        Option06 r;
        r.name=r.property="NET"+to_string(i);r.current="A";r.path="/x";r.etag="\"1\"";r.choices={"A","B"};
        snapshot06.rows.push_back(r);
    }
    offset04=0;render04();
    auto buttons=handlers.size(),rows=listActions06.size();
    if(rows!=9)return 330;
    if(!listBar::events||listBar::total!=25||string(lv_label_get_text(listPager06))!="1 - 9   /   25")return 330;
    listBar::move(listBar::top+3);
    if(offset04!=3||handlers.size()!=buttons||listActions06.size()!=rows||string(lv_label_get_text(listPager06))!="4 - 12   /   25")return 330;
    listBar::move(99);
    if(offset04!=16||handlers.size()!=buttons||listActions06.size()!=rows)return 330;
    listActions06.back()();
    if(index06!=24||offset04!=16)return 331;
    render04();capture06("config-network-scroll.bmp");
    if(offset04!=16||listBar::top!=16)return 331;
    vector<string> added;
    for(int i=0;i<14;i++){
        auto d=devices.at(target.uuid);
        auto id="zz-scroll-"+to_string(10+i);
        d.node.uuid=id;devices[id]=d;added.push_back(id);
    }
    target06={};index06=-1;offset04=0;render04();
    if(!listBar::events||listBar::total!=int(devices.size())||listBar::last()!=int(devices.size())-9)return 332;
    listBar::move(99);
    capture06("config-devices-scroll.bmp");
    if(offset04!=listBar::last())return 332;
    for(auto& id:added)devices.erase(id);
    // 裝置變少後，捲動位置要退回有效範圍。
    render04();
    if(offset04||listBar::events!=(devices.size()>9))return 332;
    snapshot06=keep;area06=area;target06=target;index06=-1;offset04=0;render04();
}
{
    // 項目多時以捲軸瀏覽，唯讀項目沒有編輯按鈕，選項顯示名稱而不是代碼。
    auto keep=snapshot06;
    snapshot06.rows.clear();
    for(int i=0;i<40;i++){
        Option06 r{"SET"+to_string(i),"SET"+to_string(i)+"On","","/x","\"1\"","SET"+to_string(i),"Pending until host restart"};
        r.title="Setting "+to_string(i);r.labels[r.current]="On";
        if(i==12)r.choices={r.current,"SET12Off"};
        snapshot06.rows.push_back(r);
    }
    render04();
    auto text=[](int row,int cell){return string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(biosBox,row),cell)));};
    if(!listBar::events||lv_obj_get_child_count(biosBox)!=9||text(0,0)!="Setting 0"||text(0,1)!="On"||text(0,2)!="-"||text(0,3)!=tr("Read only"))return 317;
    listBar::move(5);
    if(offset04!=5||text(0,0)!="Setting 5"||string(lv_label_get_text(biosPager))!="6 - 14   /   40")return 318;
    lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(biosBox,7),3),LV_EVENT_CLICKED,nullptr);
    if(index06!=12||proposed06!="SET12Off")return 319;
    render04();capture06("config-bios-scroll.bmp");
    if(offset04!=5||listBar::top!=5)return 319;
    {
        // 新值以下拉選單挑選：展開時不重畫，滾輪可捲動，Esc 收合。
        auto& r=snapshot06.rows.at(12);
        for(int i=0;i<40;i++)r.choices.push_back("SET12Level"+to_string(i));
        r.labels["SET12Level3"]="Level three with a very long display name";
        render04();
        if(!valueMenu06||lv_dropdown_get_option_count(valueMenu06)!=42||lv_dropdown_get_selected(valueMenu06)!=1)return 322;
        lv_dropdown_open(valueMenu06);lv_obj_update_layout(lv_screen_active());
        auto open=valueMenu06;auto list=lv_dropdown_get_list(open);
        lv_area_t a;lv_obj_get_coords(list,&a);
        if(!menuOpen05()||a.y1<0||a.y2>=lv_obj_get_height(lv_screen_active()))return 323;
        auto from=lv_obj_get_scroll_y(list);scrollMenu05(-2);
        if(lv_obj_get_scroll_y(list)<=from)return 323;
        powerDirty=true;tickPower();
        if(valueMenu06!=open||!menuOpen05())return 323;
        capture06("config-value-menu.bmp");
        SDL_Event esc{};esc.type=SDL_KEYDOWN;esc.key.keysym.sym=SDLK_ESCAPE;powerKey(esc);
        if(menuOpen05())return 324;
        lv_dropdown_set_selected(valueMenu06,5);lv_obj_send_event(valueMenu06,LV_EVENT_VALUE_CHANGED,nullptr);
        if(proposed06!="SET12Level3")return 324;
        render04();
        lv_point_t wide;lv_text_get_size(&wide,lv_dropdown_get_text(valueMenu06),lang10::font(14),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        if(wide.x>234||lv_dropdown_get_selected(valueMenu06)!=5)return 324;
        index06=-1;render04();if(valueMenu06||menuOpen05())return 324;
        // 數字以文字欄輸入，超出範圍或間隔不符時不能送出。
        auto& n=snapshot06.rows.at(10);
        n.etag=r.etag;n.current="10";n.pending="10";n.choices.clear();n.number=true;n.low=0;n.high=100;n.step=5;
        snapshot06.rows.at(11).why="Locked";snapshot06.rows.at(9).why="Unmarked";
        choose06(10);render04();
        if(valueMenu06||proposed06!="10"||powerMessage.find("0 - 100")==string::npos)return 325;
        if(text(6,3)!=tr("Locked")||text(4,3)!=tr("Unmarked"))return 325;
        for(auto bad:{"","10","abc","12","105","-5","015","1.5","99999999999999999999"}){
            proposed06=bad;
            try{review06();return 326;}catch(const runtime_error&){}
            if(reviewMode06)return 326;
        }
        proposed06="15";render04();capture06("config-number.bmp");
        review06();if(!reviewMode06)return 326;
        render04();capture06("config-number-review.bmp");
        if(listBar::events)return 326; // 檢查變更時不能捲動清單
        reviewMode06=false;editing=nullptr;index06=-1;render04();
        // 文字項目依 BMC 的長度與格式檢查，檢查變更時顯示全文。
        auto& s=snapshot06.rows.at(13);
        s.etag=r.etag;s.current=s.pending="Rack A";s.choices.clear();s.text=true;s.low=2;s.high=120;
        choose06(13);render04();
        if(valueMenu06||proposed06!="Rack A"||powerMessage.find("2 - 120")==string::npos)return 338;
        for(auto bad:{string(),string("Rack A"),string("R"),string(" Rack"),string("Rack "),string("機房 A"),string("Ra\nck"),string(121,'x')}){
            proposed06=bad;
            try{review06();return 339;}catch(const runtime_error&){}
            if(reviewMode06)return 339;
        }
        s.pattern="^[A-Z]{2}[0-9]+$";proposed06="Rack B";
        try{review06();return 339;}catch(const runtime_error& e){if(string(e.what())!="The text does not match the format required by the BMC.")return 339;}
        s.pattern.clear();s.current=s.pending=string(118,'W');proposed06=string(120,'W');render04();capture06("config-text.bmp");
        review06();render04();capture06("config-text-review.bmp");
        for(uint32_t i=0,seen=0;;i++){
            if(i==lv_obj_get_child_count(host04))return 340;
            auto o=lv_obj_get_child(host04,i);
            if(!lv_obj_check_type(o,&lv_label_class)||string(lv_label_get_text(o))!=proposed06)continue;
            lv_point_t size;lv_text_get_size(&size,proposed06.c_str(),lv_obj_get_style_text_font(o,LV_PART_MAIN),0,0,828,LV_TEXT_FLAG_NONE);
            if(size.y>lv_obj_get_height(o)||++seen!=1)return 340;
            break;
        }
        reviewMode06=false;editing=nullptr;index06=-1;render04();
    }
    listBar::move(99);if(offset04!=31)return 318;
    reset06();snapshot06=keep;render04();if(listBar::events)return 317;
}
choose06(0);review06();render04();capture06("review.bmp");
try{apply06();return 72;}catch(const runtime_error&){}
confirm06="APPLY";apply06();wait06();
if(snapshot06.rows.empty()||snapshot06.rows.front().pending!="Legacy"||snapshot06.rows.front().current!="UEFI")return 73;
try{conf(0,stale06,"Legacy");return 74;}catch(const runtime_error&){}
choose06(1);render04();capture06("settings.bmp");
auto file06=exportBios06();
filesystem::copy_file(file06,"bios-import.json",filesystem::copy_options::overwrite_existing);
compareBios06();
if(snapshot06.rows.size()!=1||imported06.at("BootMode")!="UEFI")return 83;
choose06(0);if(proposed06!="UEFI"||original06.rows.size()!=5)return 84;
{
    // 比對檔案中的文字項目也依長度檢查。
    auto import=[&](const string& tag){
        ifstream in(file06,ios::binary);string raw((istreambuf_iterator<char>(in)),{});in.close();
        raw.replace(raw.find("LAB-001"),7,tag);
        ofstream("bios-import.json",ios::binary)<<raw;
        load06(0);wait06();compareBios06();
    };
    import("LAB-002");
    if(imported06.size()!=2||imported06.at("AssetTag")!="LAB-002")return 341;
    try{import(string(33,'x'));return 341;}catch(const runtime_error&){}
    import("LAB-001");choose06(0);if(imported06.size()!=1||proposed06!="UEFI")return 341;
}
{
    // 指定儲存資料夾後，匯出與比對都改用該資料夾。資料夾不存在時顯示原因，不改存到別處。
    auto place=filesystem::absolute(filesystem::u8path(u8"匯出 files"));
    filesystem::create_directory(place);
    prefs::savedFolder=place.u8string();
    load06(0);wait06();
    auto file=exportBios06();
    if(filesystem::u8path(file).parent_path()!=place||!filesystem::exists(filesystem::u8path(file))||powerMessage!="Saved: "+file)return 393;
    try{compareBios06();return 393;}catch(const runtime_error& e){if(string(e.what()).find("save folder")==string::npos)return 393;}
    export05(false);export05(true);
    if(distance(filesystem::directory_iterator(place),{})!=3||eventStatus.find(place.u8string())==string::npos)return 393;
    filesystem::remove_all(place);
    try{export05(false);return 393;}catch(const runtime_error& e){if(string(e.what()).find("Save folder not found")!=0)return 393;}
    if(filesystem::exists(place))return 393;
    prefs::savedFolder.clear();
}
ofstream("bios-import.json")<<"{}";
try{compareBios06();return 85;}catch(const runtime_error&){}
{
    // BIOS 密碼以視窗輸入兩次，送出後不顯示內容。目前密碼錯誤時說明原因，清單仍可使用。
    const string first="Lab-only-"+to_string(12345),second=first+"-b";
    auto typed=[](lv_obj_t* f,const string& text){lv_textarea_set_text(f,text.c_str());};
    auto press=[]{accountDialog::choice=accountDialog::Save;pollAccount06();};
    auto told=[](const char* text){return accountDialog::shade&&string(lv_label_get_text(accountDialog::problem))==tr(text);};
    load06(0);wait06();render04();
    auto open=[]{lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(biosBox,4),3),LV_EVENT_CLICKED,nullptr);return accountDialog::shade&&accountDialog::bios;};
    if(snapshot06.rows.size()!=5||!open()||index06>=0)return 352;
    for(auto f:{accountDialog::oldField,accountDialog::passwordField,accountDialog::repeatField})if(!f||!lv_textarea_get_password_mode(f))return 352;
    typed(accountDialog::passwordField,first);typed(accountDialog::repeatField,first+"x");press();
    if(!told("The passwords do not match."))return 353;
    typed(accountDialog::passwordField,"ab");typed(accountDialog::repeatField,"ab");press();
    if(!told("The password length is outside the allowed range.")||work06.valid())return 353;
    typed(accountDialog::passwordField,first);typed(accountDialog::repeatField,first);press();
    if(accountDialog::shade||!work06.valid())return 354;
    wait06();
    if(powerMessage!=secretSent06||snapshot06.rows.size()!=5||!snapshot06.rows[4].current.empty()||!snapshot06.rows[4].pending.empty())return 354;
    auto logged=powerLogs(0);
    if(logged.at(0)[4]!="BIOS / SetupPassword"||logged.at(0)[5].rfind(secretSent06,0)!=0||logged.at(1)[5].rfind("Dispatching: Password",0)!=0)return 355;
    render04();capture06("config-password-sent.bmp");
    if(!open())return 356;
    typed(accountDialog::oldField,second);typed(accountDialog::passwordField,second+"c");typed(accountDialog::repeatField,second+"c");press();wait06();
    if(powerMessage.find(tr("The BMC rejected the current BIOS password."))!=0||failure04!=powerMessage||snapshot06.rows.size()!=5)return 356;
    render04();if(!open())return 357;
    typed(accountDialog::oldField,first);typed(accountDialog::passwordField,second);typed(accountDialog::repeatField,second);press();wait06();
    if(powerMessage!=secretSent06)return 357;
}
load06(2);wait06();
if(snapshot06.rows.size()!=3||!snapshot06.rows.front().choices.empty())return 75;
choose06(1);review06();confirm06="APPLY";apply06();wait06();
if(snapshot06.rows.size()!=3||snapshot06.rows.at(1).current!="Disabled")return 76;
try{conf(2,snapshot06.rows.front(),"Disabled");return 77;}catch(const runtime_error&){}
capture06("accounts.bmp");
{
    // 帳號增刪：視窗檢查、讀回、拒絕、回應遺失，以及欄位數量固定的 BMC。
    const string secret="Lab-only-"+to_string(12345);
    auto typed=[](lv_obj_t* f,const string& text){lv_textarea_set_text(f,text.c_str());};
    auto press=[]{accountDialog::choice=accountDialog::Save;pollAccount06();};
    auto told=[](const char* text){return accountDialog::shade&&string(lv_label_get_text(accountDialog::problem))==tr(text);};
    auto row=[](const string& name){
        for(size_t i=0;i<snapshot06.rows.size();i++)if(snapshot06.rows[i].name==name)return int(i);
        return -1;
    };
    auto fill=[&](const string& name,const string& password,const string& role){
        openAccount06(-1);
        typed(accountDialog::nameField,name);typed(accountDialog::passwordField,password);typed(accountDialog::repeatField,password);
        auto& all=accountDialog::roles;
        lv_dropdown_set_selected(accountDialog::roleList,uint32_t(find(all.begin(),all.end(),role)-all.begin()));
    };
    auto add=[&](const string& name,const string& password,const string& role){
        load06(2);wait06();fill(name,password,role);press();
        if(!work06.valid())throw runtime_error("Account request not sent");
        wait06();
    };
    auto remove=[&](const string& name){
        load06(2);wait06();openAccount06(row(name));typed(accountDialog::nameField,name);press();
        if(!work06.valid())throw runtime_error("Account request not sent");
        wait06();
    };
    load06(2);wait06();
    if(!snapshot06.accounts.add||snapshot06.accounts.minimum!=8||snapshot06.accounts.maximum!=20||snapshot06.accounts.roles.size()!=3)return 244;
    render04();capture06("accounts-list.bmp");
    fill("backup-tool",secret,"Operator");
    if(!lv_textarea_get_password_mode(accountDialog::passwordField)||!lv_textarea_get_password_mode(accountDialog::repeatField))return 245;
    capture06("account-add.bmp");
    typed(accountDialog::repeatField,secret+"x");press();
    if(!told("The passwords do not match."))return 246;
    typed(accountDialog::nameField,"Standby");typed(accountDialog::repeatField,secret);press();
    if(!told("This account already exists."))return 247;
    typed(accountDialog::nameField,"bad name");press();
    if(!told("Use 1 to 16 letters, digits, dots, hyphens or underscores. Start with a letter or underscore."))return 248;
    typed(accountDialog::nameField,"backup-tool");typed(accountDialog::passwordField,"short");press();
    if(!told("The password length is outside the allowed range."))return 249;
    capture06("account-problem.bmp");
    accountDialog::choice=accountDialog::Cancel;pollAccount06();
    if(accountDialog::shade||work06.valid())return 250;
    add("backup-tool",secret,"Operator");
    if(powerMessage!=tr("Account added.")||row("backup-tool")<0||snapshot06.rows[row("backup-tool")].info!="Operator")return 251;
    // BMC 端的密碼規則。只試一次，並顯示 BMC 的代碼。
    add("weak","no-digits-here","ReadOnly");
    if(powerMessage.find("rejected the password.")==string::npos||powerMessage.find("HTTP 400 PropertyValueFormatError Password")==string::npos||failure04!=powerMessage)return 252;
    add("lostreply",secret,"ReadOnly");
    if(powerMessage!=tr("Account added.")||row("lostreply")<0)return 253;
    add("adjusted",secret,"Administrator");
    if(powerMessage!=tr("The account was added with a different role or state. Reload and check."))return 254;
    add("keeper",secret,"ReadOnly");
    remove("keeper");
    if(powerMessage.find("InsufficientPrivilege")==string::npos||failure04!=powerMessage)return 255;
    load06(2);wait06();
    openAccount06(row("backup-tool"));render04();capture06("account-delete.bmp");
    typed(accountDialog::nameField,"backup");press();
    if(!told("The account name does not match.")||work06.valid())return 256;
    accountDialog::choice=accountDialog::Cancel;pollAccount06();
    auto conf2=devices.at(target06.uuid).configure;
    auto own=snapshot06.rows.at(0);own.property="Delete";
    try{conf2(2,own,own.name);return 257;}catch(const runtime_error&){}
    auto old=snapshot06.rows.at(row("backup-tool"));old.property="Delete";
    try{conf2(2,old,"other");return 258;}catch(const runtime_error&){}
    old.info="Administrator";
    try{conf2(2,old,old.name);return 259;}catch(const runtime_error&){}
    // 第一次刪除時 ETag 已過期，重新讀取後只再送一次。
    remove("backup-tool");
    if(powerMessage!=tr("Account deleted.")||row("backup-tool")>=0)return 260;
    target06=targets.back();
    load06(2);wait06();
    if(snapshot06.rows.size()!=3)return 261;
    // BMC 沒有指出欄位時，提示檢查名稱與密碼。
    add("weak","no-digits-here","ReadOnly");
    if(powerMessage.find("Username or password format")==string::npos)return 270;
    add("slot-user",secret,"Operator");
    if(powerMessage!=tr("Account added.")||snapshot06.rows.at(row("slot-user")).path.back()!='5')return 262;
    add("second",secret,"ReadOnly");
    if(powerMessage!=tr("Account added.")||row("second")<0)return 263;
    add("third",secret,"ReadOnly");
    if(powerMessage.find(tr("The BMC rejected the change."))!=0)return 264;
    remove("slot-user");
    if(powerMessage!=tr("Account deleted.")||row("slot-user")>=0)return 265;
    target06=targets.front();load06(2);wait06();
}
{
    // 裝置設定整頁的五種語言：不留英文、不超出按鈕、不重疊，訊息一行放得下。
    vector<Config06> pages;
    for(int area=0;area<4;area++){load06(area);wait06();pages.push_back(snapshot06);}
    pages[2].rows[2].info+=" / Locked";
    vector<unique_ptr<lang10::Fonts>> kept;
    auto english=lang10::words;
    auto width=[](const string& text,int size){
        lv_point_t at;lv_text_get_size(&at,text.c_str(),lang10::font(size),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);return int(at.x);
    };
    string bad;
    auto inspect=[&](const string& where){
        render04();lv_obj_update_layout(host04);
        struct Spot{lv_area_t at;string text;};
        vector<Spot> spots;
        // 清單的列在自己的容器內，一併檢查。
        vector<lv_obj_t*> all;
        for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
            auto o=lv_obj_get_child(host04,int(i));
            if(o!=listBox06){all.push_back(o);continue;}
            for(uint32_t j=0;j<lv_obj_get_child_count(o);j++)all.push_back(lv_obj_get_child(o,int(j)));
        }
        for(auto o:all){
            bool isLabel=lv_obj_check_type(o,&lv_label_class);
            if(!isLabel&&!lv_obj_get_child_count(o))continue;
            auto l=isLabel?o:lv_obj_get_child(o,0);
            if(!lv_obj_check_type(l,&lv_label_class))continue;
            string text=lv_label_get_text(l);
            if(text.empty())continue;
            auto known=lang10::words.find(text);
            if(lang10::code!="en-US"&&known!=lang10::words.end()&&known->second!=text&&!(area06==0&&(text=="Enabled"||text=="Disabled")))bad+=where+" untranslated: "+text+"\n";
            Spot spot;spot.text=text;lv_obj_get_coords(o,&spot.at);
            if(!isLabel&&lv_obj_get_width(l)>lv_obj_get_width(o)-10)bad+=where+" button: "+text+"\n";
            // 沒有對應裝置資料的固定文字不能被截斷。
            if(isLabel&&text.find(" / ")==string::npos&&text.find("/redfish")==string::npos&&lv_label_get_long_mode(l)==LV_LABEL_LONG_MODE_DOTS&&
               width(text,14)>lv_obj_get_width(l)*max(1,int(lv_obj_get_height(l))/18))bad+=where+" truncated: "+text+"\n";
            lv_area_t frame;lv_obj_get_coords(host04,&frame);
            if(spot.at.x2>frame.x2+1)bad+=where+" outside: "+text+"\n";
            for(auto& other:spots)if(spot.at.x1<=other.at.x2&&other.at.x1<=spot.at.x2&&spot.at.y1+4<=other.at.y2&&other.at.y1+4<=spot.at.y2)
                bad+=where+" overlap: "+text+" | "+other.text+"\n";
            spots.push_back(spot);
        }
    };
    for(auto& id:lang10::codes){
        kept.push_back(move(lang10::fonts));
        if(!lang10::load(id))return 266;
        auto home=target06;target06={};reset06();
        powerMessage="Choose a signed-in device. Changes require review and confirmation.";
        inspect(id+" devices");capture06(("config-"+id+"-devices.bmp").c_str());
        {
            auto& d=devices.at(home.uuid);auto call=d.power;d.power={};
            inspect(id+" devices sign in");capture06(("config-"+id+"-signin.bmp").c_str());d.power=call;
        }
        target06=home;
        for(int area=0;area<4;area++){
            reset06();area06=area;snapshot06=pages[area];powerMessage="Loaded. Select a row to edit.";
            string where=id+" "+areas06[area];
            inspect(where);
            if(area!=1)capture06(("config-"+id+"-"+to_string(area)+".bmp").c_str());
            choose06(area==2?1:area==3?2:1);
            if(area==1)proposed06="127.0.0.2";
            if(area==3)proposed06="Enabled";
            inspect(where+" edit");
            if(area==1)capture06(("config-"+id+"-1.bmp").c_str());
            review06();inspect(where+" review");
            if(area==3){
                if(info06(snapshot06.rows[0])==snapshot06.rows[0].info)return 279;
                reviewMode06=false;choose06(0);proposed06=hostClock06;review06();inspect(where+" clock");
                capture06(("config-"+id+"-clock.bmp").c_str());
            }
            if(area==1)capture06(("config-"+id+"-review.bmp").c_str());
        }
        // 遠端主控台與排程頁的固定文字也要翻譯且不超出版面。
        area06=1;
        {
            remotePanel=RemotePanel{};navigate04(7);powerMessage="Choose a signed-in device.";
            scope.lab=false;powerMessage="Opened in the browser. Sign in there, then start its remote console.";
            inspect(id+" remote live");capture06(("remote-"+id+"-live.bmp").c_str());
            {
                auto& d=devices.at(home.uuid);auto call=d.power;d.power={};
                inspect(id+" remote sign in");capture06(("remote-"+id+"-signin.bmp").c_str());d.power=call;
            }
            support08.target=home;support08.ready=false;powerMessage.clear();inspect(id+" remote checking");
            support08.ready=true;support08.at=1798549200;
            for(auto state:{"Supported","Disabled on the BMC","Options not listed","No standard insert action","No permission or license","Read failed","Not reported"}){
                support08.found={{state,"KVMIP"},{state,"CD, DVD, USBStick / HTTPS, NFS"},{state,""},{},{state,"SSH 2200, IPMI, Telnet"},"SSH 22, IPMI 623, Telnet 23"};inspect(id+" remote support "+state);
            }
            powerMessage="The BMC denied access: HTTP 401";inspect(id+" remote denied");
            if(id!="en-US"&&say06(powerMessage)==powerMessage)return 306;
            powerMessage.clear();
            // 單次開機：目前設定、選項、確認與各種結果。
            for(auto result:{"Verified: x","Accepted: not verified","Unknown: timeout","Rejected: HTTP 400 PropertyValueNotInList","Skipped: state changed","Skipped: permanent override","Skipped: already set","Skipped: unsupported"}){
                powerMessage=bootNote08(result,"Pxe");inspect(id+" boot "+result);
                if(id!="en-US"&&say06(powerMessage)==powerMessage)return 307;
            }
            powerMessage.clear();
            support08.found.once={"/redfish/v1/Systems/Host","Continuous","Pxe","UEFI",rc::choices};inspect(id+" boot permanent");
            support08.found.once.enabled="Once";
            for(auto& choice:rc::choices){support08.found.once.target=support08.review=choice;inspect(id+" boot "+choice);}
            support08.found={{"Supported","KVMIP"},{"No permission or license",""},{"Supported","Pxe, Cd, Usb, Hdd, BiosSetup"},{"/redfish/v1/Systems/Host","Once","Cd","UEFI",rc::choices},{"Supported","SSH, IPMI"},"SSH 22, IPMI 623"};
            support08.review="Pxe";powerMessage="Review the target and change before confirming.";
            inspect(id+" remote support");capture06(("remote-"+id+"-support.bmp").c_str());leaveSupport08();
            scope.lab=true;powerMessage="Choose a signed-in device.";
            inspect(id+" remote devices");
            remotePanel.configurationTarget=home;inspect(id+" remote unread");
            remotePanel.state={"x","","Cd","1"};remotePanel.review="ISO";powerMessage="Review the target and change before confirming.";
            inspect(id+" remote");capture06(("remote-"+id+".bmp").c_str());
            remotePanel.state.image="https://media.invalid/rescue.iso";remotePanel.review="Eject";inspect(id+" remote media");
            remotePanel=RemotePanel{};
            auto kept=plans;plans.clear();navigate04(2);powerMessage.clear();inspect(id+" schedules empty");
            for(int n=0;n<3;n++){plans[n+1]={n+1,actions[n+1],{home},time_t(1798549200)+n*3600,n,5};plans[n+1].enabled=n!=1;}
            inspect(id+" schedules");capture06(("schedules-"+id+".bmp").c_str());
            plans=kept;
            auto old=draft;draft=Schedule{};draft.targets=targets;draft.action="PowerCycle";
            navigate04(0);mode04=2;when04="2026-12-31 08:00:00";powerMessage="Choose devices and an action first.";
            inspect(id+" power");capture06(("power-"+id+".bmp").c_str());
            draft.id=1;inspect(id+" power edit");draft.id=0;
            draft.due=1798549200;confirm04.clear();reviewing=true;powerMessage="Check every target. Unsupported devices will be skipped.";
            inspect(id+" power review");capture06(("power-"+id+"-review.bmp").c_str());
            draft=old;mode04=0;when04.clear();reviewing=false;
            {
                auto& d=devices.at(home.uuid);auto call=d.power;auto kept=hardware15.target;d.power={};hardware15.target={};navigate04(8);powerMessage.clear();
                inspect(id+" inventory sign in");capture06(("inventory-"+id+"-signin.bmp").c_str());
                // 指示定位燈頁同時列出尚未登入與已登入的裝置。
                map<string,string> lit;
                for(auto& [key,one]:devices){lit[key]=one.led;one.led="Blinking";}
                navigate04(9);powerMessage.clear();inspect(id+" locator");capture06(("locator-"+id+".bmp").c_str());
                for(auto& [key,one]:devices)one.led=lit[key];
                d.power=call;hardware15.target=kept;
            }
            HardwareView shown;shown.target=home;shown.at=1798549200;swap(shown,hardware15);
            navigate04(8);powerMessage.clear();inspect(id+" inventory reading");
            hardware15.ready=hardware15.found.partial=true;inspect(id+" inventory unread");
            hardware15.found.partial=false;inspect(id+" inventory empty");
            for(auto& kind:hw::kinds)for(int n=0;n<2;n++)
                hardware15.found.items.push_back({kind,kind+" "+to_string(n+1),"Lab Systems","LM-64G","LAB-101","32 cores, 64 threads, 3800 MHz",n?"Warning":"OK","Enabled"});
            hardware15.found.partial=true;inspect(id+" inventory");
            if(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(box15,0),6)))!="OK")return 297;capture06(("inventory-"+id+".bmp").c_str());
            swap(shown,hardware15);
            // 事件、群組、稽核與韌體頁。
            auto scan=[&](const string& where){inspect(where);rawText(powerPanel,where,bad);wideText(powerPanel,where,bad);};
            auto closed=devices.at(home.uuid).power;auto feedState=eventStatus;
            for(auto level:{"Critical","Warning","OK"})saveNotice(home.uuid,{string("lang")+level,string("lang")+level,level,string("Fan 1   ")+level,"Sensor",""},nowMs());
            navigate04(4);eventStatus="12 events cleared from this list. BMC logs unchanged.";scan(id+" events");capture06(("events-"+id+".bmp").c_str());
            if(id!="en-US"&&lang10::say(eventStatus)==eventStatus)return 329;
            eventStatus="Records saved: 12   /   D:\\Reports\\events-1.csv";scan(id+" events saved");
            openedEvent=shownEvents.at(0);render04();rawText(powerPanel,id+" event",bad);capture06(("event-"+id+".bmp").c_str());openedEvent.clear();
            openClear05();render04();lv_obj_update_layout(powerPanel);rawText(powerPanel,id+" clear",bad);wideText(powerPanel,id+" clear",bad);closeClear05();
            eventTerm="no such event";scan(id+" events empty");eventTerm.clear();eventStatus=feedState;
            for(bool ask:{true,false}){
                Option06 lock;lock.name="SetupPassword";lock.title="Setup Password";lock.secret=true;lock.low=3;lock.high=20;
                if(ask)lock.action="x";
                accountDialog::openBios("Lab BMC 01   /   127.0.0.1:18441",lock);
                accountDialog::fail("Use English letters, digits and symbols only, with no space at either end.");
                lv_obj_update_layout(accountDialog::shade);
                rawText(accountDialog::shade,id+" bios password",bad);wideText(accountDialog::shade,id+" bios password",bad);
                capture06(("config-"+id+(ask?"-password.bmp":"-password-short.bmp")).c_str());accountDialog::close();
            }
            navigate04(1);powerMessage.clear();scan(id+" groups");capture06(("groups-"+id+".bmp").c_str());
            {
                auto& d=devices.at(managed04().front().uuid);auto call=d.power;d.power={};
                scan(id+" groups sign in");capture06(("groups-"+id+"-signin.bmp").c_str());
                navigate04(0);scan(id+" power sign in");capture06(("power-"+id+"-signin.bmp").c_str());d.power=call;
            }
            for(auto& [action,result]:map<string,string>{{"Indicator LED Blinking","Verified: Lit > Blinking"},{"Sensor sampling","Stopped: HTTP 403 at /redfish/v1/Chassis; session check HTTP 403 after 31 s; after 12 rounds, 60 s"},
                {"Boot once Pxe","Accepted: not verified"},{"Accounts / Add operator2","Verified by readback."},{"PowerCycle","Skipped: already off"},{"Clear events","3 events / All / All time"},{"BIOS / Read","editable 5 of 9, read only: Locked 2, Text 2"},
                {"Firmware BMC 1.2","Failed: version is still 1.1"},{"Remove certificate trust","Removed: AA:BB"},{"BMC Reset","Unknown: worker error"}})logPower(1,home,action,result);
            navigate04(3);scan(id+" audit");capture06(("audit-"+id+".bmp").c_str());
            // 以畫面上的譯文搜尋，也找得到紀錄。
            auditTerm=action04("Remove certificate trust");render04();
            if(!totalAudit||shownAudit.empty()||shownAudit[0][4]!="Remove certificate trust")return 381;
            auditTerm="no such record";scan(id+" audit empty");auditTerm.clear();render04();
            if(id!="en-US"&&(outcome04("Verified: Lit > Blinking / me").rfind("Verified",0)==0||action04("Accounts / Add operator2").find("Add")!=string::npos||
               outcome04("Stopped: timeout at /x; after 12 rounds, 60 s / me").find("rounds")!=string::npos))return 329;
            navigate04(6);support07.open=true;leave07();scan(id+" firmware");capture06(("firmware-"+id+".bmp").c_str());
            {
                auto& d=devices.at(managed04().front().uuid);auto call=d.power;d.power={};
                scan(id+" firmware sign in");capture06(("firmware-"+id+"-signin.bmp").c_str());d.power=call;
            }
            support07.open=false;scan(id+" firmware lab");
            navigate04(5);
        }
        area06=0;
        if(say06("Rejected: HTTP 400 X").find("HTTP 400 X")==string::npos||(id!="en-US"&&say06("Verified by readback.   more")=="Verified by readback.   more"))return 267;
        // 底部訊息只有一行。
        for(auto& [text,shown]:lang10::words)if(text.size()>30&&english.count(text)&&
            width(shown+(text.rfind("Mix letter case")!=string::npos?"   /   HTTP 400 PropertyValueFormatError":""),14)>1000&&
            (text.rfind("Accepted",0)==0||text.rfind("Unknown result",0)==0||text.rfind("Unverified",0)==0||text.rfind("Verified",0)==0||
             text.rfind("Only differing",0)==0||text.rfind("Check the device,",0)==0||text.rfind("The account",0)==0||text.rfind("The change is",0)==0||text.find("Mix letter case")!=string::npos))bad+=id+" message: "+text+"\n";
    }
    clearEvents("Fan 1   ","","All",0,newestEvent(),"");
    kept.push_back(move(lang10::fonts));
    if(!lang10::load("en-US"))return 268;
    reset06();powerMessage.clear();render04();
    // 其他頁面仍使用原本的字型。
    kept.back().reset();lang10::fonts.swap(kept.front());render04();
    cout<<"Configuration languages\n"<<bad;
    if(!bad.empty())return 269;
}
{
    long long a=0,b=0;
    if(!parseTime06("2026-12-29T21:00:00+08:00",a)||!parseTime06("2026-12-29T13:00:00Z",b)||a!=b||a!=1798549200)return 140;
    if(!parseTime06("2024-02-29T00:00:00.500-00:00",a)||a!=1709164800||parseTime06("2026-12-29T21:00:00",a)||parseTime06("",a))return 141;
    if(offsetValue06("8")!="+08:00"||offsetValue06("-0330")!="-03:30"||offsetValue06("-00:00")!="+00:00")return 142;
    for(auto& [property,text]:vector<pair<string,string>>{{"DateTimeLocalOffset","+15:00"},{"DateTimeLocalOffset","Taipei"},{"NTPServers",""},
        {"NTPServers","bad_host"},{"NTPServers","a..b"},{"NTPServers","1,2,3,4,5,6,7,8,9"},{"TimeZoneName","Asia Taipei"},{"DateTime","2026-12-29T21:00:00Z"}})
        try{timeValue06(property,text);return 143;}catch(const runtime_error&){}
}
{
    const string zone="2026-12-29T21:00:00+08:00";
    if(clockValue06("2026-12-30 09:05",zone)!="2026-12-30T09:05:00+08:00"||clockValue06("2026-12-30T01:05:07Z",zone)!="2026-12-30T09:05:07+08:00")return 271;
    if(clockValue06("2024-02-29 00:00:00+08:00","2026-12-29T13:00:00Z")!="2024-02-28T16:00:00Z"||clockValue06("2026-01-01 00:00","2026-12-29T13:00:00-03:30")!="2026-01-01T00:00:00-03:30")return 272;
    for(auto text:{"","2026-02-30 10:00","2026-12-30 25:00","2026-12-30 10:60","1999-01-01 00:00","2026-12-30","now"})
        try{clockValue06(text,zone);return 273;}catch(const runtime_error&){}
}
auto time06=[&](const char* property,const string& value){
    load06(3);wait06();
    for(size_t i=0;i<snapshot06.rows.size();i++)if(snapshot06.rows[i].property==property)choose06(int(i));
    if(!value.empty())proposed06=value;
    review06();confirm06="APPLY";apply06();wait06();
};
load06(3);wait06();
if(snapshot06.rows.size()!=4||clockGap06(snapshot06.rows[0].info)!=480||snapshot06.rows[3].current!="ntp.example.com")return 144;
choose06(0);proposed06="2026-02-30 21:00:00";
try{review06();return 145;}catch(const runtime_error&){}
choose06(1);proposed06="Z";
try{review06();return 146;}catch(const runtime_error&){}
proposed06="8";render04();capture06("time.bmp");
review06();render04();capture06("time-review.bmp");
if(proposed06!="+08:00")return 147;
confirm06="APPLY";
// 第一次送出時 ETag 已過期，重新讀取後只再送一次。時鐘仍快 8 小時，訊息要提醒。
apply06();wait06();
if(powerMessage.rfind("Verified",0)||powerMessage.find("8 h 0 min")==string::npos||snapshot06.rows.at(1).current!="+08:00")return 148;
time06("DateTimeLocalOffset","+05:45");
if(powerMessage!="Rejected: HTTP 400 PropertyValueNotInList")return 149;
time06("NTPServers","time1.example.com time2.example.com");
if(powerMessage.rfind("Verified",0)||snapshot06.rows.at(3).current!="time1.example.com, time2.example.com")return 150;
time06("NTPServers","ignored.example");
if(powerMessage.rfind("Accepted, not verified",0))return 151;
time06("ProtocolEnabled","");
if(powerMessage!="Verified by readback."||snapshot06.rows.at(2).current!="Enabled"||clockGap06(snapshot06.rows[0].info))return 152;
render04();capture06("time-done.bmp");
// NTP 啟用時不能手動設定，畫面與送出前都要擋下。
choose06(0);
try{review06();return 274;}catch(const runtime_error&){}
try{conf(3,snapshot06.rows.at(0),hostClock06);return 275;}catch(const runtime_error& e){if(string(e.what())!="Disable NTP before setting the BMC time.")return 275;}
time06("ProtocolEnabled","");
if(powerMessage!="Verified by readback."||snapshot06.rows.at(2).current!="Disabled")return 276;
time06("DateTime","2026-01-02 03:04:05");
if(powerMessage.rfind("Verified by readback.",0)||powerMessage.size()<30||snapshot06.rows.at(0).current.rfind("2026-01-02T03:04:",0))return 277;
time06("DateTime",hostClock06);
if(powerMessage!="Verified by readback."||clockGap06(snapshot06.rows.at(0).info))return 278;
{
    // 唯讀偵測的畫面流程。
    navigate04(6);render04();
    auto wait07=[]{support07.task.wait();pollSupport07();render04();};
    support07.open=true;render04();capture06("firmware-devices.bmp");
    check07(targets.front());render04();
    try{check07(targets.back());return 153;}catch(const runtime_error&){}
    wait07();
    if(!support07.ready||support07.found.parts.size()!=4||!fw::blocked(support07.found).empty())return 154;
    capture06("firmware-support.bmp");
    {
        // 單台安裝：選檔、核對雜湊、確認、更新、重新登入、讀回。
        auto parts=support07.found.parts;
        if(!canInstall07(parts[0])||canInstall07(parts[1]))return 165;
        auto& v=install07;
        auto pump=[&](auto until,int seconds){
            for(int i=0;i<seconds*50&&!until();i++){SDL_Delay(20);tickInstall07();}
            render04();return until();
        };
        auto refused=[&](const char* why){
            try{startInstall07();}catch(const exception& e){return string(e.what()).find(why)!=string::npos;}
            return false;
        };
        openInstall07(parts[0]);render04();
        if(!refused("Choose the firmware file"))return 166;
        ofstream("image-2.2.0.bin",ios::binary)<<"LAB-BMC-2.2.0"<<string(3000000,'x');
        readImage07("image-2.2.0.bin");
        if(!pump([&]{return !v.order.file.sha.empty();},10))return 167;
        v.version="2.2.0";v.hash=string(64,'0');v.confirmation="UPDATE";
        if(!refused("does not match"))return 168;
        // 只有雜湊欄位接受貼上。
        SDL_SetClipboardText((" "+v.order.file.sha+"\r\n").c_str());
        SDL_Event paste{};paste.type=SDL_KEYDOWN;paste.key.keysym.sym=SDLK_v;paste.key.keysym.mod=KMOD_LCTRL;
        editing=&v.confirmation;powerKey(paste);
        editing=&v.hash;powerKey(paste);editing=nullptr;
        if(v.hash!=v.order.file.sha||v.confirmation!="UPDATE")return 169;
        v.version="2.0.0";if(!refused("Downgrade"))return 170;
        v.version="2.2.0";v.confirmation="update";if(!refused("Type UPDATE"))return 171;
        v.confirmation="UPDATE";render04();capture06("install-review.bmp");
        startInstall07();render04();
        if(checkTarget(targets.front()).find("firmware update")==string::npos||!checkTarget(targets.back()).empty())return 172;
        if(!holdExit07(false)||!holdExit07(true)||!v.open||!support07.open)return 173;
        if(!paged04()||raised04)return 197;
        {
            // 詳情開啟時關閉程式，提示頁要蓋在詳情上層。
            auto cover=box(lv_screen_active(),0,0,1280,800,0x091626,0);
            detail=cover;holdExit07(true);render04();
            bool above=raised04&&!paged04()&&lv_obj_get_index(powerPanel)>lv_obj_get_index(cover);
            detail=nullptr;lv_obj_delete(cover);raised04=false;navigate04(6);
            if(!above)return 198;
        }
        powerMessage.clear();
        if(!pump([&]{return v.progress->percent>=40&&v.progress->phase==fw::Applying;},10))return 174;
        capture06("install-progress.bmp");
        if(holdExit07(true)||!holdExit07(false))return 175;
        if(!pump([&]{return !v.task.valid();},20)||!v.confirming||devices.at(targets.front().uuid).power)return 176;
        capture06("install-signin.bmp");
        auto old=devices.at(targets.front().uuid);
        auto again=authenticate(old.node,true,"Lab","operator",labCode(),false);
        devices[old.node.uuid]=again;
        if(!pump([&]{return !v.confirming;},10)||!v.good||v.result!="Verified 2.2.0")return 177;
        if(devices.at(old.node.uuid).firmware!="2.2.0"||powerLogs(0)[0][5].find("Verified 2.2.0")!=0)return 178;
        render04();capture06("install-done.bmp");
        v=InstallView{};support07.open=true;
        check07(targets.front());wait07();
        if(support07.found.parts.size()!=4||support07.found.parts[0].version!="2.2.0")return 179;
    }
    // 離開後才完成的結果不顯示。
    check07(targets.front());leave07();wait07();
    if(support07.ready||support07.task.valid()||!support07.target.uuid.empty())return 155;
    // 偵測不影響模擬套件的流程。
    support07.open=false;choose07("BMC");
    if(update07.image.component!="BMC")return 156;
    render04();capture06("firmware-library.bmp");
    {
        // 依序更新期間不能從側欄離開，完成後離開會清除選取的套件。
        auto press=[](int i){lv_obj_send_event(dash11::nav[i],LV_EVENT_CLICKED,nullptr);if(powerPanel)render04();else arrange11();};
        if(page11()!=6||dash11::painted!=6||lv_obj_is_hidden(dash11::rail))return 199;
        update07.id=1;press(4);press(8);press(9);
        if(page11()!=6||update07.image.component!="BMC")return 199;
        update07.id=0;press(8);
        if(page11()!=8||!update07.image.component.empty())return 200;
        press(6);
        if(page11()!=6)return 200;
        // 裝置設定也是側欄頁面，讀寫期間不能離開。
        auto device=target06;
        press(13);
        if(page11()!=13||section!=5||!target06.uuid.empty()||dash11::painted!=13||lv_obj_is_hidden(dash11::rail))return 201;
        capture06("config-devices.bmp");
        promise<Config06> hold;work06=hold.get_future();audit06=1;
        press(4);press(8);press(9);
        if(page11()!=13||powerMessage.find("settings request")==string::npos)return 202;
        hold.set_value({});work06={};audit06=0;press(4);
        if(powerPanel||dash11::painted!=4)return 202;
        // 指示定位燈頁直接切換燈號，結果寫入稽核並反映在清單。
        press(16);
        if(page11()!=16||section!=9||dash11::painted!=16||lv_obj_is_hidden(dash11::rail))return 409;
        {
            auto t=targets.front();
            auto labels=[](const string& text){
                int n=0;
                for(uint32_t i=0;i<lv_obj_get_child_count(listBox06);i++){
                    auto o=lv_obj_get_child(listBox06,int(i));
                    if(lv_obj_check_type(o,&lv_label_class)&&lv_label_get_text(o)==text)n++;
                }
                return n;
            };
            auto push=[&](const string& state){
                int row=0;
                for(auto& item:managed04()){if(item.uuid==t.uuid)break;if(checkTarget(item).empty())row++;}
                for(uint32_t i=0;i<lv_obj_get_child_count(listBox06);i++){
                    auto o=lv_obj_get_child(listBox06,int(i));
                    if(lv_obj_check_type(o,&lv_label_class)||!lv_obj_get_child_count(o))continue;
                    if(string(lv_label_get_text(lv_obj_get_child(o,0)))==tr(state)&&!row--){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;}
                }
                return false;
            };
            for(string state:{"Off","Blinking","Lit"}){
                if(!push(state)||!ledWork.valid()||ledTarget.uuid!=t.uuid)return 410;
                render04();
                if(labels(tr("Sending..."))!=1)return 410;
                ledWork.wait();pollLed();render04();
                if(devices.at(t.uuid).led!=state||labels(tr(state))<1||powerMessage.find(tr("Indicator LED updated."))==string::npos)return 410;
                auto log=powerLogs(0).at(0);
                if(find(log.begin(),log.end(),"Indicator LED "+state)==log.end())return 411;
            }
            // 沒有登入時不提供按鈕，也不顯示先前的燈號。
            map<string,PowerCall> calls;
            for(auto& [id,d]:devices){calls[id]=d.power;d.power={};}
            render04();
            bool offered=push("Off")||labels(tr("Lit"))||labels(tr("Unknown"));
            for(auto& [id,d]:devices)d.power=calls[id];
            render04();
            if(offered||ledWork.valid())return 411;
        }
        // 遠端主控台在頁內選裝置，讀取期間不能離開。
        press(7);
        if(page11()!=7||section!=7||dash11::painted!=7||lv_obj_is_hidden(dash11::rail)||!remotePanel.configurationTarget.uuid.empty())return 280;
        remotePanel.configurationTarget=targets.front();execute08("Reload");press(4);press(8);
        if(page11()!=7||powerMessage.find("remote request")==string::npos)return 281;
        while(remotePanel.work.valid()){poll08();SDL_Delay(5);}
        render04();
        if(remotePanel.state.revision.empty()||powerMessage!="Lab capabilities loaded.")return 282;
        // 實機改用瀏覽器開啟 BMC 網頁，未登入也能開啟。網址只含位址，結果寫入稽核。
        {
            static string opened;static bool works;
            auto kept=browser08;opened.clear();works=true;
            browser08=[](const string& url){opened=url;return works;};
            auto tap=[]{
                for(uint32_t i=0;i<lv_obj_get_child_count(listBox06);i++){
                    auto o=lv_obj_get_child(listBox06,int(i));
                    if(lv_obj_check_type(o,&lv_label_class)||!lv_obj_get_child_count(o))continue;
                    auto l=lv_obj_get_child(o,0);
                    if(lv_obj_check_type(l,&lv_label_class)&&string(lv_label_get_text(l))==tr("Open web page")){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;}
                }
                return false;
            };
            auto& d=devices.at(targets.front().uuid);auto power=d.power;d.power={};
            scope.lab=false;remotePanel=RemotePanel{};render04();
            bool shown=tap();
            d.power=power;scope.lab=true;
            if(!shown||opened!="https://"+targets.front().endpoint||powerLogs(0)[0][4]!="Open web page"||powerLogs(0)[0][5].rfind("Sent to browser",0)!=0)return 298;
            works=false;
            try{openWeb08(targets.front());return 299;}catch(const runtime_error&){}
            auto wrong=targets.front();wrong.endpoint="192.0.2.9";opened.clear();
            try{openWeb08(wrong);return 299;}catch(const runtime_error&){}
            if(!opened.empty()||webUrl08("192.0.2.9")!="https://192.0.2.9"||!webUrl08("192.0.2.9/x").empty()||!webUrl08("a@192.0.2.9").empty()||!webUrl08("host & calc").empty())return 299;
            browser08=kept;
            // 點選未登入的裝置會進入登入畫面，返回或登入成功後回到同一頁。
            auto row=[]{
                for(uint32_t i=0;i<lv_obj_get_child_count(listBox06);i++){
                    auto o=lv_obj_get_child(listBox06,int(i));
                    if(lv_obj_is_clickable(o)&&!lv_obj_get_child_count(o)&&lv_obj_get_y(o)==0){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;}
                }
                return false;
            };
            auto guest=managed04().front();
            auto& owner=devices.at(guest.uuid);
            for(bool live:{true,false}){
                scope.lab=!live;remotePanel=RemotePanel{};offset04=0;render04();lv_obj_update_layout(host04);
                // 已登入時點選整列開啟程式內的功能，不會開啟瀏覽器。
                if(!row()||(live?support08.target:remotePanel.configurationTarget).uuid!=guest.uuid)return 342;
                while(support08.task.valid()||remotePanel.work.valid()){pollSupport08();poll08();SDL_Delay(5);}
                leaveSupport08();remotePanel=RemotePanel{};
                auto call=owner.power;owner.power={};render04();lv_obj_update_layout(host04);
                bool entered=row()&&detail&&!powerPanel&&selected.uuid==guest.uuid;
                arrange11();entered=entered&&lv_obj_is_hidden(dash11::rail);
                owner.power=call;scope.lab=true;
                if(!entered)return 342;
                closeDetail();lv_timer_handler();arrange11();
                if(detail||returnPage||page11()!=7||section!=7||lv_obj_is_hidden(dash11::rail))return 343;
            }
            owner.power={};remotePanel=RemotePanel{};render04();
            if(!owner.remote)return 344;
            signIn04(guest);
            lv_textarea_set_text(userInput,"operator");lv_textarea_set_text(passwordInput,"wrong");submit();
            while(pending.valid()){pollLogin();SDL_Delay(5);}
            if(!detail||returnPage!=7||powerPanel)return 344; // 登入失敗時留在登入畫面
            lv_textarea_set_text(passwordInput,labCode().c_str());submit();
            while(pending.valid()){pollLogin();SDL_Delay(5);}
            if(detail||page11()!=7||powerMessage!="Signed in"||!checkTarget(guest).empty())return 345;
            {
                // 不在探索結果中的已納管裝置也能登入，成功後補回探索結果。
                auto kept=report;
                auto at=[&]{return find_if(report.nodes.begin(),report.nodes.end(),[&](auto& n){return n.uuid==guest.uuid;});};
                if(at()==report.nodes.end())return 403;
                auto node=*at();report.nodes.erase(at());
                if(!checkTarget(guest).empty())return 403; // 只漏掉一次掃描時不略過
                owner.power={};signIn04(guest);
                lv_textarea_set_text(userInput,"operator");lv_textarea_set_text(passwordInput,labCode().c_str());submit();
                if(!pending.valid())return 403;
                while(pending.valid()){pollLogin();SDL_Delay(5);}
                if(detail||powerMessage!="Signed in"||at()==report.nodes.end()||at()->endpoint!=guest.endpoint||!checkTarget(guest).empty())return 403;
                // 掃描發現不同身分、不同位址或憑證未確認時，仍然略過且不能登入。
                for(int i=0;i<3;i++){
                    report=kept;report.nodes.erase(at());
                    auto other=node;
                    if(i==0)other.uuid="00000000-0000-0000-0000-000000000001";
                    if(i==1)other.endpoint="127.0.0.1:18450";
                    if(i<2)report.nodes.push_back(other);else report.issues.push_back({guest.endpoint,{},""});
                    if(checkTarget(guest)!="Skipped: not discovered"||(i<2&&canCheck(node)))return 404;
                }
                report=kept;
                if(canCheck(node)||inScope({guest.uuid,"","192.0.2.9",false}))return 404; // 已在清單中時照原本的流程
            }
            render04();lv_timer_handler(); // 關閉的登入畫面在計時器中刪除
            // 唯讀偵測：各台回報方式不同，沒有權限或沒有提供時分開顯示。
            size_t logs=powerLogs(0).size();auto last=powerLogs(0)[0];
            auto probe=[](const Target& t){
                check08(t);while(support08.task.valid()){pollSupport08();SDL_Delay(5);}
                if(!support08.ready)throw runtime_error(powerMessage);
                return support08.found;
            };
            scope.lab=false;
            auto a=probe(targets.front()),b=probe(targets.back());
            render04();
            bool drawn=!support08.target.uuid.empty();
            check08(targets.front());leaveSupport08();while(support08.task.valid()){pollSupport08();SDL_Delay(5);}
            scope.lab=true;
            if(!drawn||support08.ready||!support08.target.uuid.empty())return 300;
            if(a.console.state!="Supported"||a.console.detail!="KVMIP"||a.media.state!="Supported"||a.media.detail!="CD, DVD / HTTPS, NFS"||a.boot.state!="Supported"||a.boot.detail!="Cd, Usb, Pxe")return 301;
            if(b.console.state!="Supported"||b.media.state!="No standard insert action"||b.media.detail!="CD, DVD"||b.boot.state!="Supported")return 302;
            // 序列主控台：第 1 台由 Manager 列出，第 2 台由 System 逐項列出，只顯示啟用的方式。
            if(a.serial.state!="Supported"||a.serial.detail!="SSH, IPMI"||a.services!="SSH 22, IPMI 623")return 334;
            if(b.serial.state!="Supported"||b.serial.detail!="SSH 2200"||b.services!="SSH 22")return 335;
            if(powerLogs(0).size()!=logs||powerLogs(0)[0]!=last)return 303; // 只讀取，不留下操作紀錄
            for(auto n:report.nodes){
                auto port=n.endpoint.substr(n.endpoint.size()-5);
                if(port!="18443"&&port!="18444")continue;
                atomic_bool halt{false};
                auto r=authenticate(n,true,"Lab","operator",labCode(),false).remoteSupport(halt);
                if(port=="18443"&&(r.console.state!="Disabled on the BMC"||r.media.state!="No permission or license"||r.boot.state!="Supported"||r.boot.detail!="Pxe, Cd, Usb, Hdd, BiosSetup, UefiBootNext"))return 304;
                if(port=="18443"&&(r.serial.state!="Disabled on the BMC"||r.serial.detail!="SSH, IPMI"))return 336;
                if(port=="18444"&&(r.serial.state!="Not reported"||!r.serial.detail.empty()||r.services!="SSH 22"))return 337; // 只開放 SSH 不算支援
                if(port=="18444"&&(r.console.state!="Not reported"||r.media.state!="Not reported"||r.boot.state!="Options not listed"||!r.once.options.empty()))return 305;
            }
            // 單次開機：未確認不送出，成功後讀回，再清除。
            auto wait=[]{while(support08.write.valid()){pollBoot08();SDL_Delay(5);}};
            auto& home=targets.front();
            scope.lab=false;probe(home);
            bool blocked=false;try{setBoot08();}catch(const runtime_error&){blocked=true;}
            if(!blocked||support08.write.valid())return 308;
            support08.review="Pxe";setBoot08();
            if(leavePage11(3)||!support08.write.valid())return 308;
            wait();
            if(powerMessage!="Boot once set. It applies to the next host boot."||support08.found.once.enabled!="Once"||support08.found.once.target!="Pxe"||!support08.review.empty())return 309;
            if(powerLogs(0)[0][4]!="Boot once Pxe"||powerLogs(0)[0][5].rfind("Verified: Disabled > Once Pxe",0)!=0||powerLogs(0)[1][5].rfind("Dispatching",0)!=0)return 310;
            // 畫面內容過期時不送出。
            auto stale=support08.found.once;stale.target="Cd";
            if(devices.at(home.uuid).setBoot(stale,"Usb").result!="Skipped: state changed")return 311;
            if(devices.at(home.uuid).setBoot(support08.found.once,"Hdd").result!="Skipped: unsupported")return 311;
            if(devices.at(home.uuid).setBoot(support08.found.once,"Pxe").result!="Skipped: already set")return 311;
            support08.review="Disabled";setBoot08();wait();
            if(powerMessage!="Boot once cleared."||support08.found.once.enabled!="Disabled")return 312;
            leaveSupport08();scope.lab=true;
            rc::Boot fixed{"/x","Continuous","Pxe","",{"Pxe"}};
            if(rc::refuse(fixed,fixed,"Pxe")!="Skipped: permanent override"||rc::refuse(fixed,fixed,"Disabled")!="Skipped: permanent override")return 313;
            // 寫入待生效設定：ETag 過期時重讀再送一次，拒絕與未生效分開回報。
            for(auto n:report.nodes)if(n.endpoint.substr(n.endpoint.size()-5)=="18443"){
                atomic_bool halt{false};
                auto device=authenticate(n,true,"Lab","operator",labCode(),false);
                auto seen=device.remoteSupport(halt).once;
                auto done=device.setBoot(seen,"BiosSetup");
                if(seen.path!="/redfish/v1/Systems/Host/SD"||done.result!="Verified: Disabled > Once BiosSetup"||done.now.target!="BiosSetup")return 314;
                auto failed=device.setBoot(done.now,"Hdd"),ignored=device.setBoot(done.now,"Cd");
                if(failed.result!="Rejected: HTTP 400 PropertyValueNotInList"||ignored.result!="Accepted: not verified")return 315;
                if(device.setBoot(done.now,"Disabled").result!="Verified: Once BiosSetup > Disabled")return 316;
                endSession(device);if(device.setBoot)return 316;
            }
        }
        press(14);
        if(page11()!=14||section!=2||dash11::painted!=14||lv_obj_is_hidden(dash11::rail))return 283;
        // 編輯暫停的排程會切換到電源控制，側欄仍在。
        Schedule paused{jobId(),"On",{targets.front()},time(nullptr)+3600,1,5};paused.enabled=false;
        editJob(paused);render04();
        if(section!=0||page11()!=5||lv_obj_is_hidden(dash11::rail)||draft.id!=paused.id)return 284;
        draft={};mode04=0;press(14);
        if(page11()!=14)return 285;
        // 硬體清單只讀取，空插槽不列出。讀取中可以離開，回來後仍顯示結果。
        auto wait15=[]{while(hardware15.task.valid()){poll15();SDL_Delay(5);}render04();};
        press(15);
        if(page11()!=15||section!=8||dash11::painted!=15||lv_obj_is_hidden(dash11::rail)||!hardware15.target.uuid.empty())return 286;
        // 儀表板、已納管裝置與監控的清單相同。已登入時仍開啟裝置詳情或感測器歷史。
        for(auto view:{dash11::Home,dash11::InventoryView,dash11::Monitoring}){
            press(4);dash11::go(view);arrange11();
            auto guest=devices.at(managed04().front().uuid).node;
            auto& owner=devices.at(guest.uuid);
            auto find=[&]{
                dash11::render();
                for(size_t i=0;i<rows.size()&&int(i)<dash11::shownRows();i++)if(rows[i].uuid==guest.uuid)return lv_obj_get_child(tableBox,int(i));
                return static_cast<lv_obj_t*>(nullptr);
            };
            auto o=find();if(!o)return 348;
            lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);
            if(bool(monitor)!=(view==dash11::Monitoring)||!detail||returnPage)return 348;
            if(!monitor){
                // 已登入時不顯示登入表單，需要時才開啟。登入結束後自動顯示。
                if(!formCovered()||*lv_label_get_text(note))return 364;
                lv_obj_send_event(lv_obj_get_child(signedCard,-1),LV_EVENT_CLICKED,nullptr);
                if(formCovered()||lv_group_get_focused(inputs)!=passwordInput)return 364;
                closeDetail();lv_timer_handler();
                o=find();lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);
                if(!formCovered())return 364;
                auto call=owner.power;owner.power={};pollStreams();
                if(formCovered())return 365;
                owner.power=call;pollStreams();
                if(!formCovered())return 365;
            }
            if(monitor)leaveSensors();else closeDetail();
            const bool sensors=view==dash11::Monitoring;
            for(int step=0;step<(sensors?4:3);step++){
                owner.power={};o=find();
                if(!o)return 349;
                // 最後一個是登入按鈕。監控沒有按鈕，顯示韌體版本。
                auto last=lv_obj_get_child(o,-1);
                const bool plain=lv_obj_check_type(last,&lv_label_class);
                if(plain!=(view==dash11::Monitoring)||(plain&&string(lv_label_get_text(last))!=owner.firmware))return 349;
                if(step==1&&!plain){
                    // 以滑鼠按住登入按鈕，此時讀值更新要求重畫，放開後仍要開啟登入畫面。
                    static lv_point_t mouse;static bool down;
                    static lv_indev_t* pointer=nullptr;
                    if(!pointer){
                        pointer=lv_indev_create();
                        lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);lv_indev_set_display(pointer,disp);lv_indev_set_mode(pointer,LV_INDEV_MODE_EVENT);
                        lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* d){d->point=mouse;d->state=down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;});
                    }
                    arrange11();lv_obj_update_layout(lv_screen_active());
                    lv_area_t a;lv_obj_get_coords(last,&a);
                    mouse={(a.x1+a.x2)/2,(a.y1+a.y2)/2};
                    down=true;lv_indev_read(pointer);draw();lv_indev_read(pointer);
                    down=false;lv_indev_read(pointer);
                }else lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);
                if(monitor||!detail||formCovered()||selected.uuid!=guest.uuid||returnPage!=4)return 349;
                if(step>=2){
                    auto login=[](const string& password){
                        lv_textarea_set_text(userInput,"operator");lv_textarea_set_text(passwordInput,password.c_str());submit();
                        while(pending.valid()){pollLogin();SDL_Delay(5);}
                    };
                    // 先離線查看歷史再登入，結果相同。
                    if(step==3){openSensors();if(!monitor||fromList)return 394;leaveSensors();if(!detail)return 394;}
                    if(sensors){login("wrong");if(monitor||!detail||returnPage!=4)return 394;}
                    login(labCode());
                    if(bool(monitor)!=sensors)return 394;
                    if(sensors){
                        // 監控登入後直接進入該裝置的感測器，返回時回到監控清單。
                        renderSensors();
                        if(selected.uuid!=guest.uuid||!fromList||string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(monitor,0),0))).find(tr("Back"))==string::npos)return 394;
                        leaveSensors();
                    }else{
                        // 儀表板與已納管裝置登入後留在裝置畫面。
                        if(!detail||powerPanel||!formCovered()||returnPage!=4)return 394;
                        closeDetail();
                    }
                }else closeDetail();
                lv_timer_handler();arrange11();
                if(detail||powerPanel||returnPage||dash11::view!=view||lv_obj_is_hidden(dash11::rail))return 350;
            }
            if(!owner.power||checkTarget({guest.uuid,guest.endpoint,owner.user})!="")return 350;
        }
        {
            // 單機管理：裝置畫面開啟的功能只處理這一台，返回時回到裝置畫面，側欄頁面的選取與篩選條件不變。
            const auto guest=managed04().front(),other=managed04().back();
            auto& owner=devices.at(guest.uuid);
            auto kept=draft;draft={};draft.targets={other};
            auto event=eventDevice;eventDevice=other.uuid;
            auto tap=[](int page){for(int i=0;i<8;i++)if(features[i].page==page)lv_obj_send_event(featureBtn[i],LV_EVENT_CLICKED,nullptr);};
            auto press04=[](const string& text){
                // 返回鍵在內容之外，直接放在面板上。
                for(auto page:{host04,powerPanel})for(uint32_t i=0;i<lv_obj_get_child_count(page);i++){
                    auto o=lv_obj_get_child(page,int(i));
                    if(lv_obj_get_child_count(o)!=1||!lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)||lv_label_get_text(lv_obj_get_child(o,0))!=text)continue;
                    // 超出上層的部分會被切掉。
                    lv_area_t at,frame;lv_obj_update_layout(powerPanel);lv_obj_get_coords(o,&at);lv_obj_get_coords(page,&frame);
                    if(at.x1<frame.x1||at.x2>frame.x2||at.y1<frame.y1||at.y2>frame.y2)return false;
                    lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;
                }
                return false;
            };
            const auto back=[]{return LV_SYMBOL_LEFT "   "+tr("Back");};
            auto login=[](const string& password){
                lv_textarea_set_text(userInput,"operator");lv_textarea_set_text(passwordInput,password.c_str());
            };
            auto wait=[]{while(pending.valid()){pollLogin();SDL_Delay(5);}lv_timer_handler();arrange11();};
            auto settle=[]{
                while(work06.valid()||support07.task.valid()||support08.task.valid()||hardware15.task.valid()||remotePanel.work.valid()){
                    poll06();pollSupport07();pollSupport08();poll15();poll08();SDL_Delay(5);
                }
                lv_timer_handler();arrange11();render04();
            };
            auto opened=[&](int page){
                arrange11();
                return detail&&powerPanel&&raised04&&single04==guest.uuid&&section==page&&page11()==-1&&nextPage==-1&&
                    lv_obj_is_hidden(dash11::rail)&&lv_obj_get_index(powerPanel)>lv_obj_get_index(detail);
            };
            auto returned=[&]{
                lv_timer_handler();arrange11();
                return detail&&!powerPanel&&!raised04&&single04.empty()&&draft.targets.size()==1&&draft.targets[0].uuid==other.uuid&&
                    eventDevice==other.uuid&&target06.uuid.empty()&&hardware15.target.uuid.empty()&&support07.target.uuid.empty();
            };
            press(4);openDetail(owner.node);returnPage=4;
            if(lv_obj_is_hidden(powerBtn)||!formCovered())return 423;
            for(int page:{8,0,5,7,6,4}){
                tap(page);
                if(!opened(page))return 423;
                if(page==5){ // 讀取設定時可以離開，寫入時不行。離開後再次開啟會重新讀取
                    render04();audit06=1;press04(back());if(!opened(page)||!work06.valid())return 424;
                    audit06=0;render04();press04(back());if(!returned()||work06.valid()||dropped06.empty())return 424;
                    tap(page);if(!opened(page))return 424;
                }
                settle();
                if(lostSolo04()||shows(powerPanel,tr("Devices"))||shows(powerPanel,tr("All devices")))return 424;
                if(page==0&&(draft.targets.size()!=1||draft.targets[0].uuid!=guest.uuid||!shows(powerPanel,tr("Recent operations"))))return 424;
                if(page==4&&eventDevice!=guest.uuid)return 424;
                if(!press04(back())||!returned()||returnPage!=4||!formCovered())return 425;
            }
            // 審核步驟按返回時只退一步。
            tap(5);settle();choose06(1);proposed06=snapshot06.rows.at(1).current=="Enabled"?"Disabled":"Enabled";review06();render04();
            if(!reviewMode06||!press04(back())||reviewMode06||!opened(5))return 432;
            render04();press04(back());if(!returned())return 432;
            tap(7);settle();remotePanel.review="Cd";render04();
            if(!press04(back())||!remotePanel.review.empty()||!opened(7))return 432;
            render04();press04(back());if(!returned())return 432;
            tap(0);settle();draft.action="On";mode04=0;review04();render04();
            if(!reviewing||!press04(back())||reviewing||!opened(0))return 432;
            render04();press04(back());if(!returned())return 432;
            // Esc 與返回鍵相同，輸入中先結束輸入。
            auto escape=[]{SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;powerKey(e);};
            tap(0);settle();draft.action="On";mode04=1;when04=dateText(time(nullptr)+3600);editing=&when04;escape();
            if(editing||!opened(0))return 435;
            review04();escape();if(reviewing||!opened(0))return 435;
            {
                // 裝置畫面列出這台裝置的排程，可直接暫停。
                auto before=plans;
                Schedule j;j.id=920001;j.action="On";j.due=time(nullptr)+7200;j.targets={guest};plans={{j.id,j}};render04();
                if(!shows(powerPanel,tr("Schedules")+"   1"))return 436;
                shot06("power-zh-TW-solo-plans.bmp");
                if(!press04(tr("Pause"))||plans.at(j.id).enabled)return 436;
                render04();if(!press04(tr("Edit / enable"))||draft.id!=j.id||planBack04||!opened(0))return 436;
                removePlan(j.id);plans=before;draft={};draft.targets={guest};mode04=0;
            }
            escape();if(!returned())return 435;
            tap(10);renderSensors();lv_timer_handler();backDetail();if(monitor||!detail)return 435;
            tap(10);if(!monitor||fromList)return 425;
            // 取樣間隔與圖表範圍改用選單，展開時不重畫。
            renderSensors();lv_timer_handler();
            {
                const int was=period,span=windowIndex;
                auto choose=[](int i,int n){lv_dropdown_set_selected(sensorMenus[i],n);lv_obj_send_event(sensorMenus[i],LV_EVENT_VALUE_CHANGED,nullptr);};
                choose(0,3);choose(1,2);
                if(period!=30||minutes[windowIndex]!=1440||!dirty)return 437;
                renderSensors();lv_timer_handler();
                if(lv_dropdown_get_selected(sensorMenus[0])!=3||lv_dropdown_get_selected(sensorMenus[1])!=2)return 437;
                lv_dropdown_open(sensorMenus[0]);if(!sensorMenuOpen())return 437;
                shot06("power-zh-TW-solo-sensors.bmp");
                backDetail();if(sensorMenuOpen()||!monitor)return 437;
                period=was;windowIndex=span;renderSensors();lv_timer_handler();
            }
            leaveSensors();lv_timer_handler();if(!detail||!returned())return 425;
            // 電源控制確認後留在原頁。稍後才執行，這裡只建立排程再刪除。
            tap(0);settle();
            draft.action="On";mode04=1;when04=dateText(time(nullptr)+3600);gap04="5";review04();confirm04="YES";
            {
                auto before=plans;approve04();
                if(!opened(0)||reviewing||draft.targets.size()!=1||draft.targets[0].uuid!=guest.uuid||plans.size()!=before.size()+1)return 426;
                for(auto& [id,j]:plans)if(!before.count(id))removePlan(id);
                plans=before;
            }
            // 登入中斷時提供登入按鈕，登入後回到同一個功能。
            auto call=owner.power;owner.power={};render04();
            if(!press04(tr("Sign in"))||powerPanel||nextPage!=0||!returned()||formCovered())return 426;
            login(labCode());submit();wait();
            if(!opened(0)||!checkTarget(draft.targets[0]).empty())return 426;
            settle();press04(back());returned();
            // 沒有密碼時提示登入，登入失敗後仍可重試。從清單登入後留在裝置畫面。
            owner.power={};showSummary();
            tap(8);
            if(pending.valid()||powerPanel||nextPage!=8||string(lv_label_get_text(note)).find(tr("Sign in to open:")+" "+tr("Inventory"))!=0||lv_group_get_focused(inputs)!=passwordInput)return 427;
            capture06("power-login.bmp");
            login("wrong");submit();wait();
            if(!detail||nextPage!=8||powerPanel)return 427;
            login(labCode());tap(8);
            if(!pending.valid())return 427; // 已輸入密碼時直接登入
            wait();if(!opened(8))return 427;
            settle();press04(back());returned();
            owner.power={};showSummary();login(labCode());submit();wait();
            if(!detail||powerPanel||returnPage!=4||!formCovered())return 429;
            // 事件不必登入。
            owner.power={};showSummary();tap(4);
            if(!opened(4))return 429;
            settle();press04(back());returned();
            closeDetail();lv_timer_handler();arrange11();
            if(detail||powerPanel||returnPage||lv_obj_is_hidden(dash11::rail))return 429;
            {
                // 一次登入選取的裝置：只用已儲存的密碼，每台一次，失敗不重試。
                const auto was=owner.profile;
                const string profile="BMC Manager batch check";
                struct Clean{string p;~Clean(){try{forgetPassword(p,"operator");}catch(...){}}} clean{profile};
                auto run=[&](const vector<string>& ids){
                    signIn11(ids);
                    for(int n=0;n<1500&&dash11::signing;n++){poll17();SDL_Delay(5);}
                    return !dash11::signing;
                };
                owner.power={};owner.profile=profile;
                if(needSignIn11({guest.uuid,other.uuid,"gone-device"})!=1)return 438;
                press(2);dash11::picked={guest.uuid,other.uuid};dash11::render();
                if(lv_obj_is_hidden(lv_obj_get_parent(dash11::signBtn)))return 438;
                shot06("power-zh-TW-solo-batch.bmp");
                if(!run({guest.uuid})||signing17.missing!=1||signing17.good||signing17.failed||owner.power)return 438;
                authenticate(owner.node,true,profile,"operator",labCode(),true);
                if(!run({guest.uuid,other.uuid})||signing17.good!=1||signing17.total!=1||signing17.missing||!checkTarget(guest).empty()||needSignIn11({guest.uuid}))return 438;
                if(powerLogs(0,{guest.uuid},1)[0][4]!="Sign in")return 438;
                dash11::render();if(dash11::signNote!=lv_label_get_text(statusLabel)||!lv_obj_is_hidden(lv_obj_get_parent(dash11::signBtn)))return 438;
                shot06("power-zh-TW-solo-signed.bmp");
                // 端點沒有回應時列為失敗，其他裝置不受影響。
                owner.power={};auto place=owner.node.endpoint;owner.node.endpoint="127.0.0.1:18450";
                if(!run({guest.uuid})||signing17.failed!=1||signing17.last.empty()||owner.power)return 438;
                owner.node.endpoint=place;
                if(!run({guest.uuid})||signing17.good!=1)return 438;
                owner.profile=was;storeDevice(owner);dash11::signNote.clear();dash11::picked.clear();dash11::render();
                call=owner.power;
            }
            {
                // 從排程頁新增後，返回鍵回到排程頁。
                press(14);render04();
                if(section!=2||!press04(tr("New schedule"))||section!=0||mode04!=1||!planBack04||draft.id)return 439;
                render04();shot06("power-zh-TW-solo-newplan.bmp");
                draft.targets={guest};
                if(!press04(back())||section!=2||!draft.targets.empty()||mode04)return 439;
                // 全部標為已讀只處理符合篩選條件的警告與嚴重事件。
                const auto now=nowMs();
                for(int i=0;i<4;i++)saveNotice(guest.uuid,{"bulk-"+to_string(i),"Bulk "+to_string(i),i==3?"OK":i?"Warning":"Critical",i==2?"Other bulk":"Unread bulk","Log",""},now);
                if(eventCount("Unread bulk","","All",0,guest.uuid)!=3)return 440;
                navigate04(4);eventTerm="Unread bulk";eventDevice=guest.uuid;eventGroup.clear();level05=age05=0;render04();
                shot06("power-zh-TW-solo-read.bmp");
                if(!press04(tr("Mark all read")))return 440;
                int read=0;for(auto& r:eventRows("bulk","","All",0,9,0,guest.uuid))read+=r[6]=="1";
                if(read!=2||eventStatus.rfind("2 events marked as read",0)||readEvents("Unread bulk","","All",0,newestEvent(),guest.uuid))return 440;
                clearEvents("bulk","","All",0,newestEvent(),guest.uuid);eventTerm.clear();eventStatus.clear();
                // 同一次操作只列一筆，排程的每次執行分開列出。
                auto log=[](const char* job,const char* action,const char* result){return vector<string>{"1",job,"","",action,result,"","1"};};
                LogRows merged{log("0","Sign in","Signed in"),log("0","Sign in","Failed: x"),log("7","On","Verified: On"),log("7","On","Accepted"),log("7","On","Dispatching"),log("7","On","Queued"),
                    log("7","On","Skipped: x"),log("7","On","Queued"),log("7","On","Scheduled"),log("0","Indicator LED Lit","Verified: x"),log("0","Indicator LED Lit","Dispatching"),log("8","On","Dispatching"),log("8","On","Queued")};
                mergeRuns04(merged);
                string left;for(auto& r:merged)left+=r[5]+"|";
                if(left!="Signed in|Failed: x|Verified: On|Skipped: x|Scheduled|Verified: x|Dispatching|"){cout<<left<<endl;return 441;}
            }
            // 側欄頁面選取裝置後，左上角的返回鍵回到裝置清單，清單本身沒有返回鍵。
            for(auto [page,part]:{pair<int,int>{13,5},{6,6},{7,7},{15,8}}){
                const Target t{guest.uuid,owner.node.endpoint,owner.user};
                owner.power=call;press(page);
                if(part==6){leave07();support07.open=true;}
                render04();if(press04(back()))return 433;
                if(part==5){target06=t;load06(0);}
                if(part==6)check07(t);
                if(part==7){remotePanel=RemotePanel{};remotePanel.configurationTarget=t;execute08("Reload");}
                if(part==8)read15(t);
                settle();
                if(shows(host04,tr("Devices")))return 433;
                shot06(("power-zh-TW-solo-side-"+to_string(part)+".bmp").c_str());
                if(!press04(back())||!paged04()||page11()!=page)return 433;
                render04();if(press04(back()))return 433;
            }
            support07.open=kept04.support;
            // 從側欄的功能頁登入後回到該頁。
            owner.power={};
            press(3);signIn04(guest);login(labCode());submit();wait();
            if(detail||page11()!=3||powerMessage!="Signed in")return 430;
            // 尚未納管的裝置與沒有權限的帳號不顯示按鈕。
            auto fresh=owner.node;fresh.uuid="00000000-0000-0000-0000-000000000002";
            press(4);openDetail(fresh);
            int seen=0;for(auto o:featureBtn)seen+=!lv_obj_is_hidden(o);
            if(seen!=1||!lv_obj_is_hidden(removeBtn)||lv_label_get_text(submitBtn)!=tr("Sign in & manage"))return 430;
            closeDetail();lv_timer_handler();
            auto user=access09::user;
            auto without=[&](char right){auto& r=access09::user.rights;r=user.rights;r.erase(remove(r.begin(),r.end(),right),r.end());};
            without('p');openDetail(owner.node);
            bool ok=lv_obj_is_hidden(powerBtn)&&lv_obj_is_hidden(ledBtn)&&!lv_obj_is_hidden(configBtn);
            closeDetail();lv_timer_handler();
            // 不能登入裝置的帳號只顯示提示。
            without('m');call=owner.power;owner.power={};openDetail(owner.node);
            ok=ok&&!lv_obj_is_hidden(powerBtn);tap(0);
            ok=ok&&detail&&nextPage==-1&&!pending.valid()&&lv_label_get_text(note)==tr("Sign in to this device first.");
            closeDetail();owner.power=call;access09::user=user;lv_timer_handler();
            if(!ok)return 430;
            // 各語言與深淺色的文字、重疊與對比。
            // 其他頁面仍使用原本的字型，結束後換回。
            auto language=lang10::code;string bad;
            vector<decltype(lang10::fonts)> fonts;
            for(auto& code:lang10::codes)for(int theme=0;theme<(code=="zh-TW"?2:1);theme++){
                fonts.push_back(move(lang10::fonts));
                if(!lang10::load(code))return 431;
                prefs::saved[prefs::Theme]=theme;
                const string tag="power-"+code+(theme?"-solo-light-":"-solo-");
                openDetail(owner.node);lv_obj_update_layout(detail);
                wideText(detail,tag,bad);
                for(auto o:featureBtn)if(lv_obj_get_width(lv_obj_get_child(o,1))>136)bad+=tag+" tile "+to_string(lv_obj_get_width(lv_obj_get_child(o,1)))+"\n";
                shot06((tag+"home.bmp").c_str());
                for(int page:{8,0,5,7,6,4}){
                    tap(page);settle();lv_obj_update_layout(powerPanel);
                    // BMC 回報的型號與 BIOS 選項維持原文。
                    string raw;istringstream lines;
                    rawText(powerPanel,tag+to_string(page),raw);lines.str(raw);
                    for(string line;getline(lines,line);){
                        auto text=line.substr(line.rfind(": ")+2);
                        if(!(page==8&&text=="Server")&&!(page==5&&(text=="Enabled"||text=="Disabled")))bad+=line+"\n";
                    }
                    wideText(powerPanel,tag+to_string(page),bad);
                    shot06((tag+to_string(page)+".bmp").c_str());
                    press04(back());returned();
                }
                closeDetail();lv_timer_handler();
            }
            prefs::saved[prefs::Theme]=0;
            fonts.push_back(move(lang10::fonts));lang10::load(language);
            lang10::fonts.swap(fonts.front());
            if(!bad.empty()){cout<<bad;return 431;}
            arrange11();
            draft=kept;eventDevice=event;powerMessage.clear();
        }
        press(15);
        // 點選未登入的裝置會進入登入畫面，返回或登入成功後回到原頁。
        const bool support=support07.open;
        for(auto [page,part]:{pair<int,int>{3,1},{5,0},{6,6},{13,5},{15,8}}){
            press(page);
            if(page==6){leave07();support07.open=true;}
            auto guest=managed04().front();
            auto& owner=devices.at(guest.uuid);
            auto row=[]{
                render04();lv_obj_update_layout(host04);
                auto list=listBox06;
                for(uint32_t i=0;i<lv_obj_get_child_count(list);i++){
                    auto o=lv_obj_get_child(list,int(i));
                    if(lv_obj_is_clickable(o)&&!lv_obj_get_child_count(o)&&lv_obj_get_height(o)==48&&lv_obj_get_width(o)>500){lv_obj_send_event(o,LV_EVENT_CLICKED,nullptr);return true;}
                }
                return false;
            };
            // 已登入的裝置點選整列直接開啟該功能，電源控制與群組則用來選取。
            if(row()!=(part>=5)||detail)return 434;
            if(part>=5){
                while(work06.valid()||support07.task.valid()||hardware15.task.valid()){poll06();pollSupport07();poll15();SDL_Delay(5);}
                if((part==5?target06:part==6?support07.target:hardware15.target).uuid.empty())return 434;
                press(page);
                if(page==6){leave07();support07.open=true;}
                if(part==5)open06();
                if(part==8)leave15();
            }
            for(bool enter:{false,true}){
                owner.power={};
                // 這些頁面沒有登入按鈕，點選該列登入。
                render04();
                auto list=listBox06;
                for(uint32_t i=0;i<lv_obj_get_child_count(list);i++){
                    auto o=lv_obj_get_child(list,int(i));
                    if(!lv_obj_get_child_count(o)||!lv_obj_check_type(lv_obj_get_child(o,0),&lv_label_class)||lv_label_get_text(lv_obj_get_child(o,0))!=tr("Sign in"))continue;
                    return 351;
                }
                if(!row()||!detail||powerPanel||selected.uuid!=guest.uuid||returnPage!=page)return 346;
                if(enter){
                    lv_textarea_set_text(userInput,"operator");lv_textarea_set_text(passwordInput,labCode().c_str());submit();
                    while(pending.valid()){pollLogin();SDL_Delay(5);}
                }else closeDetail();
                lv_timer_handler();arrange11();
                if(detail||returnPage||page11()!=page||section!=part||lv_obj_is_hidden(dash11::rail))return 347;
            }
            if(powerMessage!="Signed in"||!checkTarget(guest).empty())return 347;
            render04();
        }
        support07.open=support;
        read15(targets.front());press(3);press(15);wait15();
        auto count15=[](const hw::Report& r,const string& kind){return count_if(r.items.begin(),r.items.end(),[&](auto& i){return i.kind==kind;});};
        auto& seen=hardware15.found;
        if(!hardware15.ready||seen.partial||seen.items.size()!=14||count15(seen,"Processor")!=2||count15(seen,"Memory")!=4||count15(seen,"Drive")!=2||
           count15(seen,"Network")!=2||count15(seen,"Power supply")!=2||count15(seen,"PCIe")!=1)return 287;
        capture06("inventory.bmp");
        read15(targets.back());wait15();
        if(!hardware15.ready||seen.partial||count15(seen,"Power supply")!=2||count15(seen,"Memory")!=4)return 288;
        for(auto& i:seen.items)if(i.kind=="Memory"&&(i.name.rfind("DIMM_A",0)||i.model!="LM-64G"||i.detail!="64 GB, DDR5, 4800 MT/s"||i.serial.empty()||i.health!="OK"))return 289;
        if(!listBar::events||shown15.size()!=seen.items.size())return 290;
        listBar::move(99);
        if(hardware15.top!=int(shown15.size())-lines15)return 290;
        // 沒有讀取記憶體的權限時保留其他項目並標示不完整，完全沒有提供時不算錯誤。
        for(auto n:report.nodes){
            auto port=n.endpoint.substr(n.endpoint.size()-5);
            if(port!="18443"&&port!="18444")continue;
            auto d=authenticate(n,true,"Lab","operator",labCode(),false);
            atomic_bool halt{false};auto r=d.hardware(halt);
            if(port=="18443"&&(!r.partial||count15(r,"Memory")||count15(r,"Processor")!=2||count15(r,"Power supply")!=2))return 291;
            if(port=="18444"&&(r.partial||r.items.size()!=1))return 292;
            halt=true;if(!d.hardware(halt).items.empty())return 293;
        }
        press(13);target06=device;
    }
}
load06(1);wait06();
if(snapshot06.rows.size()!=2)return 78;
choose06(0);proposed06="rack-bmc";review06();confirm06="APPLY";apply06();wait06();
if(snapshot06.rows.empty()||snapshot06.rows[0].current!="rack-bmc")return 79;
choose06(1);proposed06="192.0.2.1";
try{review06();return 80;}catch(const runtime_error&){}
proposed06="127.0.0.2";render04();capture06("network.bmp");
review06();confirm06="APPLY";apply06();wait06();
auto moved=devices.at(targets.front().uuid).node;
if(moved.endpoint!="127.0.0.2:18441"||devices.at(moved.uuid).configure||!verifyRoot(moved,true))return 81;
moved.uuid=targets.back().uuid;
if(verifyRoot(moved,true))return 82;
target06=targets.back();load06(1);wait06();
choose06(1);proposed06="127.0.0.2";review06();confirm06="APPLY";apply06();wait06();
if(devices.at(target06.uuid).node.endpoint!=targets.back().endpoint||powerMessage.find("Unverified")!=0)return 86;
cout<<"Configuration checks passed"<<endl;
