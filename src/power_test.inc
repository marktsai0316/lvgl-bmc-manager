// Only reachable in isolated loopback test mode.
for(auto n:report.nodes){
    if(n.endpoint.find("18441")==string::npos&&n.endpoint.find("18442")==string::npos)continue;
    auto d=authenticate(n,true,"Lab","operator",labCode(),false);
    storeDevice(d);devices[n.uuid]=d;
    assignGroup(n.uuid,{"Lab/Rack1","west,test"});
    draft.targets.push_back({n.uuid,n.endpoint,d.user});
}
if(draft.targets.size()!=2)return 41;
sort(draft.targets.begin(),draft.targets.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
moveGroup("Lab","QA");groups=getGroups();
if(groups.at(draft.targets.front().uuid).group!="QA/Rack1")return 42;
openPower();draft.action="ForceOff";gap04="0";
render04();lv_refr_now(disp);
if(SDL_getenv("BMC_CAPTURE")){
    auto r=SDL_GetRenderer(window);
    auto surface=SDL_CreateRGBSurfaceWithFormat(0,1280,800,32,SDL_PIXELFORMAT_ARGB8888);
    if(!r || !surface || SDL_RenderReadPixels(r,nullptr,SDL_PIXELFORMAT_ARGB8888,
        surface->pixels,surface->pitch) || SDL_SaveBMP(surface,"power.bmp"))return 43;
    SDL_FreeSurface(surface);
}
auto targets=draft.targets;
auto drain=[](){while(!runs.empty()){pumpPower();SDL_Delay(4);}};
review04();render04();
try{approve04();return 44;}catch(const runtime_error&){}
if(!runs.empty())return 45;
confirm04="YES";approve04();drain();render04();
for(auto& t:targets)cout<<t.endpoint<<" "<<lastOutcome[t.uuid]<<endl;
if(lastPower[targets[0].uuid]!="Off"||lastOutcome[targets[1].uuid]!="Skipped: unsupported")return 46;
auto now=time(nullptr);
draft.targets=targets;draft.action="On";mode04=1;when04=dateText(now+60);
review04();confirm04="YES";approve04();render04();
plans=loadPlans();scheduleTick(now+60);drain();scheduleTick(now+61);
if(lastPower[targets[0].uuid]!="On"||plans.begin()->second.enabled||!runs.empty())return 47;
Schedule j{jobId(),"PowerCycle",{targets.front()},now-90,2,0};
plans[j.id]=j;scheduleTick(now);
if(!runs.empty()||plans.at(j.id).due<=now)return 48;
for(string action:{"GracefulRestart","ForceRestart","PowerCycle","Nmi","BMC Reset","GracefulShutdown"}){
    j.id=jobId();j.action=action;enqueue(j);drain();
    cout<<action<<" "<<lastOutcome[targets.front().uuid]<<endl;
}
j.id=jobId();j.action="On";j.targets=targets;j.gap=10;
enqueue(j);
while(runs.front().index==0){pumpPower();SDL_Delay(5);}
if(lastPower[targets[0].uuid]!="On")return 51;
pumpPower();
if(powerWork.valid()||runs.front().index!=1)return 52;
stopQueue();
if(lastOutcome[targets[1].uuid]!="Cancelled")return 53;
j.id=jobId();enqueue(j);stopQueue();
if(advanceDue(now,1,now)<=now)return 54;
initPower();
for(auto& item:plans)if(item.second.enabled)return 49;
#include "event_test.inc"
#include "config_test.inc"
navigate04(1);render04();moveGroup("QA","");if(!getGroups().begin()->second.group.empty())return 50;
cout<<"power checks passed"<<endl;
break;
