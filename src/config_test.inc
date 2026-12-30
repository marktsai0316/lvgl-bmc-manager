open06();target06=targets.front();
auto wait06=[]{
    work06.wait();poll06();render04();
    cout<<"Settings: "<<powerMessage<<endl;
};
auto capture06=[&](const char* file){
    if(!SDL_getenv("BMC_CAPTURE"))return;
    lv_refr_now(disp);
    auto renderer=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!renderer||!surface||SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,
       surface->pixels,surface->pitch)||SDL_SaveBMP(surface,file))throw runtime_error("Capture failed");
    SDL_FreeSurface(surface);
};
load06(0);wait06();
if(snapshot06.rows.size()!=3)return 70;
auto stale06=snapshot06.rows.front();
auto conf=devices.at(target06.uuid).configure;
try{conf(0,stale06,"Invalid");return 71;}catch(const runtime_error&){}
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
choose06(0);if(proposed06!="UEFI"||original06.rows.size()!=3)return 84;
ofstream("bios-import.json")<<"{}";
try{compareBios06();return 85;}catch(const runtime_error&){}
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
        for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
            auto o=lv_obj_get_child(host04,int(i));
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
               width(text,14)>lv_obj_get_width(l))bad+=where+" truncated: "+text+"\n";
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
            support08.target=home;support08.ready=false;powerMessage.clear();inspect(id+" remote checking");
            support08.ready=true;support08.at=1798549200;
            for(auto state:{"Supported","Disabled on the BMC","Options not listed","No standard insert action","No permission or license","Read failed","Not reported"}){
                support08.found={{state,"KVMIP"},{state,"CD, DVD, USBStick / HTTPS, NFS"},{state,""}};inspect(id+" remote support "+state);
            }
            powerMessage="The BMC denied access: HTTP 401";inspect(id+" remote denied");
            if(id!="en-US"&&say06(powerMessage)==powerMessage)return 306;
            powerMessage.clear();
            support08.found={{"Supported","KVMIP"},{"No permission or license",""},{"Supported","Pxe, Cd, Usb, Hdd, BiosSetup"}};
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
            HardwareView shown;shown.target=home;shown.at=1798549200;swap(shown,hardware15);
            navigate04(8);powerMessage.clear();inspect(id+" inventory reading");
            hardware15.ready=hardware15.found.partial=true;inspect(id+" inventory unread");
            hardware15.found.partial=false;inspect(id+" inventory empty");
            for(auto& kind:hw::kinds)for(int n=0;n<2;n++)
                hardware15.found.items.push_back({kind,kind+" "+to_string(n+1),"Lab Systems","LM-64G","LAB-101","32 cores, 64 threads, 3800 MHz",n?"Warning":"OK","Enabled"});
            hardware15.found.partial=true;inspect(id+" inventory");
            if(string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(box15,0),6)))!="OK")return 297;capture06(("inventory-"+id+".bmp").c_str());
            swap(shown,hardware15);navigate04(5);
        }
        area06=0;
        if(say06("Rejected: HTTP 400 X").find("HTTP 400 X")==string::npos||(id!="en-US"&&say06("Verified by readback.   more")=="Verified by readback.   more"))return 267;
        // 底部訊息只有一行。
        for(auto& [text,shown]:lang10::words)if(text.size()>30&&english.count(text)&&
            width(shown+(text.rfind("Mix letter case")!=string::npos?"   /   HTTP 400 PropertyValueFormatError":""),14)>1000&&
            (text.rfind("Accepted",0)==0||text.rfind("Unknown result",0)==0||text.rfind("Unverified",0)==0||text.rfind("Verified",0)==0||
             text.rfind("Only differing",0)==0||text.rfind("Check the device,",0)==0||text.rfind("The account",0)==0||text.rfind("The change is",0)==0||text.find("Mix letter case")!=string::npos))bad+=id+" message: "+text+"\n";
    }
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
        promise<Config06> hold;work06=hold.get_future();
        press(4);press(8);press(9);
        if(page11()!=13||powerMessage.find("settings request")==string::npos)return 202;
        hold.set_value({});work06={};press(4);
        if(powerPanel||dash11::painted!=4)return 202;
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
                for(uint32_t i=0;i<lv_obj_get_child_count(host04);i++){
                    auto o=lv_obj_get_child(host04,int(i));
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
            if(powerLogs(0).size()!=logs||powerLogs(0)[0]!=last)return 303; // 只讀取，不留下操作紀錄
            for(auto n:report.nodes){
                auto port=n.endpoint.substr(n.endpoint.size()-5);
                if(port!="18443"&&port!="18444")continue;
                atomic_bool halt{false};
                auto r=authenticate(n,true,"Lab","operator",labCode(),false).remoteSupport(halt);
                if(port=="18443"&&(r.console.state!="Disabled on the BMC"||r.media.state!="No permission or license"||r.boot.state!="Not reported"))return 304;
                if(port=="18444"&&(r.console.state!="Not reported"||r.media.state!="Not reported"||r.boot.state!="Not reported"))return 305;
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
