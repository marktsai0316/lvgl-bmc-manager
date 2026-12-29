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
