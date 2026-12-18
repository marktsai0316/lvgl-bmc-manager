auto id05=targets.front().uuid;
auto reader=devices.at(id05).events;
auto first05=reader(true,true);
if(!first05.stream||!first05.polled||accept05(id05,first05)!=1)return 55;
if(!deliverNotice(eventPayload("127.0.0.1:18441",first05.entries.front()),true))return 66;
auto second05=reader(true,false);
if(second05.stream||!second05.polled||accept05(id05,second05)!=1)return 56;
if(accept05(id05,reader(false,true))!=0)return 57;
if(eventRows("Fan","QA","Critical",0,10,0).size()!=2)return 58;
if(!eventRows("Fan","Rack9","All",0,10,0).empty())return 59;
auto all05=filtered05(10,0);
if(all05.size()!=3||all05[0][3]!="OK"||all05[1][7]!="0"||all05[2][4]!="SSE")return 60;
acknowledge(all05[2][0]);export05(false);export05(true);
feeds[id05].state="Polling";
navigate04(4);render04();lv_refr_now(disp);
if(SDL_getenv("BMC_CAPTURE")){
    auto r=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!r||!surface||SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
        surface->pixels,surface->pitch)||SDL_SaveBMP(surface,"events.bmp"))return 61;
    SDL_FreeSurface(surface);
}
Notice boundary{"a","test","Warning","=example","Sensor",""};
auto t05=nowMs();
Notice stale{"archive","archive","Critical","Historical entry","Log","2020-01-01T00:00:00Z"};
if(saveNotice(id05,stale,t05))return 67;
if(eventRows("Historical","","All",0,10,0).size()!=1)return 68;
if(!saveNotice(id05,boundary,t05))return 62;
boundary.key="b";if(saveNotice(id05,boundary,t05+299999))return 63;
boundary.key="c";if(!saveNotice(id05,boundary,t05+300000))return 64;
boundary.key="old";saveNotice(id05,boundary,t05-91LL*86400000);cleanEvents(t05);
if(quote05("=example",false)!="\"'=example\"")return 65;
