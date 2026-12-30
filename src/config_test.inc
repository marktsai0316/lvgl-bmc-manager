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
    long long a=0,b=0;
    if(!parseTime06("2026-12-29T21:00:00+08:00",a)||!parseTime06("2026-12-29T13:00:00Z",b)||a!=b||a!=1798549200)return 140;
    if(!parseTime06("2024-02-29T00:00:00.500-00:00",a)||a!=1709164800||parseTime06("2026-12-29T21:00:00",a)||parseTime06("",a))return 141;
    if(offsetValue06("8")!="+08:00"||offsetValue06("-0330")!="-03:30"||offsetValue06("-00:00")!="+00:00")return 142;
    for(auto& [property,text]:vector<pair<string,string>>{{"DateTimeLocalOffset","+15:00"},{"DateTimeLocalOffset","Taipei"},{"NTPServers",""},
        {"NTPServers","bad_host"},{"NTPServers","a..b"},{"NTPServers","1,2,3,4,5,6,7,8,9"},{"TimeZoneName","Asia Taipei"},{"DateTime","2026-12-29T21:00:00Z"}})
        try{timeValue06(property,text);return 143;}catch(const runtime_error&){}
}
auto time06=[&](const char* property,const string& value){
    load06(3);wait06();
    for(size_t i=0;i<snapshot06.rows.size();i++)if(snapshot06.rows[i].property==property)choose06(int(i));
    if(!value.empty())proposed06=value;
    review06();confirm06="APPLY";apply06();wait06();
};
load06(3);wait06();
if(snapshot06.rows.size()!=4||clockGap06(snapshot06.rows[0].info)!=480||snapshot06.rows[3].current!="ntp.example.com")return 144;
choose06(0);proposed06="2026-12-29T21:00:00Z";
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
