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
