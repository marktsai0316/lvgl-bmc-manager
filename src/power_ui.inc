extern string eventStatus,eventTerm,imeText;
extern vector<string> openedEvent;
extern string proposed06;
lv_obj_t *powerPanel=nullptr;
bool powerTestMode=false,reviewing=false;
Schedule draft;
int section=0,offset04=0,mode04=0;
string groupPath,tags04,newName,when04,gap04="5",confirm04;
string* editing=nullptr;
deque<function<void()>> handlers;
const string modes[]={"Now","Once","Daily","Weekly"};
void navigate04(int n){
    section=n;offset04=0;editing=nullptr;openedEvent.clear();reviewing=false;powerDirty=true;
}
void openPower(){
    powerPanel=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x091626,0);
    navigate04(0);
}
void powerKey(SDL_Event& e){
    if(!openedEvent.empty()){
        if(e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE){openedEvent.clear();powerDirty=true;}
        return;
    }
    if(!editing)return;
    if(section==4)offset04=0;
    if(e.type==SDL_KEYDOWN){
        if(e.key.keysym.sym==SDLK_BACKSPACE&&!editing->empty())lang10::eraseLast(*editing);
        if(e.key.keysym.sym==SDLK_RETURN)editing=nullptr;
        if(editing&&e.key.keysym.sym==SDLK_a&&(e.key.keysym.mod&KMOD_CTRL))editing->clear();
    }
    if(e.type==SDL_TEXTINPUT&&editing==&eventTerm){
        if(editing->size()+strlen(e.text.text)<=120)*editing+=e.text.text;
    }else if(e.type==SDL_TEXTINPUT)for(unsigned char c:string(e.text.text))
        if(c>=32&&c<127&&editing->size()<(editing==&proposed06?120:40))*editing+=char(c);
    powerDirty=true;
}
void act(int x,int y,int w,string text,function<void()> fn,bool highlight=false,bool translate=true){
    handlers.push_back(move(fn));
    auto t=button(powerPanel,x,y,w,text,[](lv_event_t*){},highlight,translate);
    lv_obj_add_event_cb(lv_obj_get_parent(t),[](lv_event_t* e){
        editing=nullptr;powerDirty=true;
        try{(*static_cast<function<void()>*>(lv_event_get_user_data(e)))();}
        catch(const exception& ex){(section==4?eventStatus:powerMessage)=ex.what();}
    },LV_EVENT_CLICKED,&handlers.back());
}
void edit04(int x,int y,int w,string& v,string hint){
    auto shown=v+(editing==&v?imeText:"");
    string s=shown.empty()?tr(hint):lang10::tail(shown,max(1,w/(&v==&eventTerm?16:10)-3));
    act(x,y,w,s+(editing==&v?" |":""),[&v]{editing=&v;},editing==&v,false);
}
void line04(int x,int y,int width,string s,int color=ink,int height=0){
    auto l=label(powerPanel,x,y,s,color);
    lv_obj_set_width(l,width);lv_label_set_long_mode(l,LV_LABEL_LONG_MODE_DOTS);
    if(height)lv_obj_set_height(l,height);
}
void pages04(int count){
    if(offset04>=count)offset04=count?((count-1)/9)*9:0;
    act(997,690,58,LV_SYMBOL_LEFT,[]{offset04=max(0,offset04-9);});
    label(powerPanel,1078,702,to_string(offset04/9+1)+" / "+to_string(max(1,(count+8)/9)),muted);
    act(1180,690,64,LV_SYMBOL_RIGHT,[count]{if(offset04+9<count)offset04+=9;});
}
void review04(){
    if(draft.targets.empty()||draft.action.empty())throw runtime_error("Choose devices and an action first.");
    if(gap04.empty()||gap04.size()>4||gap04.find_first_not_of("0123456789")!=string::npos||stoi(gap04)>3600)
        throw runtime_error("Gap must be 0 to 3600 seconds.");
    draft.gap=stoi(gap04);
    draft.due=mode04?parseLocal(when04):0;
    if(mode04&&draft.due<=time(nullptr))throw runtime_error("Choose a future local time.");
    draft.repeat=max(0,mode04-1);
    confirm04.clear();reviewing=true;offset04=0;editing=&confirm04;
    powerMessage="Check every target. Unsupported devices will be skipped.";
}
void approve04(){
    access09::require('p');
    for(auto& t:draft.targets)if(!permitted09('p',t.uuid))throw runtime_error("Outside authorized group");
    if(mode04&&!access09::user.global())throw runtime_error("Schedules require global power access");
    if(!reviewing||confirm04!="YES")throw runtime_error("Type YES to confirm.");
    if(draft.due&&draft.due<=time(nullptr))throw runtime_error("Time elapsed. Edit the start time.");
    if(!draft.id)draft.id=jobId();
    else if(plans.count(draft.id)&&plans.at(draft.id).enabled)throw runtime_error("Pause the schedule before editing.");
    draft.enabled=true;
    if(draft.due){
        savePlan(draft);plans[draft.id]=draft;stamp(draft,"Scheduled");
        powerMessage="Scheduled while this application stays open.";
    }else enqueue(draft);
    navigate04(draft.due?2:3);draft={};mode04=0;
}
void editJob(Schedule j){
    draft=j;mode04=j.repeat+1;gap04=to_string(j.gap);when04=dateText(j.due);
    navigate04(0);
}
#include "event_ui.inc"
#include "config_ui.inc"
#include "firmware_ui.inc"
#include "remote_ui.inc"
void render04(){
    powerDirty=false;listBar::events=false;lv_obj_clean(powerPanel);handlers.clear();
    auto p=powerPanel;
    if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())act(32,24,112,"Back",[]{update07=FirmwareJob{};lv_obj_delete_async(powerPanel);powerPanel=nullptr;});
    label(p,170,31,section==5?(scope.lab?"Config / Lab":"Config / Live"):section==4?(scope.lab?"Events   /   Lab":"Events   /   Live"):(scope.lab?"Power   /   Lab":"Power   /   Live"),ink,20);
    string tabs[]={"Power","Groups","Schedules","Audit","Events","Config","Firmware","Remote"};
    if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())for(int i=0;i<8;i++)act(366+i*110,24,104,tabs[i],[i]{remotePanel=RemotePanel{};update07=FirmwareJob{};if(i==5)open06();else navigate04(i);},section==i);
    box(p,30,88,1216,578,panel);
    const char rights[]={'v','g','p','a','v','c','f','v'};
    if(section<0||section>7||!access09::user.can(rights[section])||(section==2&&!access09::user.global()))
        label(p,52,125,"Access denied for this role or group.",muted,20);
    else if(section==7)render08();
    else if(section==6)render07();
    else if(section==5)renderConfig();
    else if(section==4)renderEvents();
    else if(reviewing){
        label(p,50,108,"Review   /   "+draft.action+"   /   "+modes[mode04]+"   /   "+dateText(draft.due),ink,20);
        label(p,50,151,"May interrupt service or cause data loss.   Gap "+gap04+" s   /   "+to_string(draft.targets.size())+" targets   /   Type YES to confirm.",0xffbb76);
        pages04(int(draft.targets.size()));
        for(int i=offset04;i<min(offset04+9,int(draft.targets.size()));i++){
            auto& t=draft.targets[i];int y=196+50*(i-offset04);
            line04(52,y,660,to_string(i+1)+"    "+t.account+" @ "+t.endpoint);
            line04(726,y,480,checkTarget(t).empty()?"Check capabilities at dispatch":checkTarget(t),muted);
        }
        act(32,690,132,"Edit",[]{navigate04(0);});
        edit04(184,690,150,confirm04,"YES");
        act(354,690,244,draft.due?"Confirm schedule":"Confirm and run",[]{sensitive09('p',approve04);},true);
    }else if(section<2){
        vector<Target> items;
        for(auto& [id,d]:devices)items.push_back({id,d.node.endpoint,d.user});
        sort(items.begin(),items.end(),[](auto& a,auto& b){return a.endpoint<b.endpoint;});
        pages04(int(items.size()));
        label(p,52,114,"Managed devices   /   "+to_string(draft.targets.size())+" selected",ink,20);
        act(560,102,114,"Clear",[]{draft.targets.clear();});
        label(p,52,161,"ORDER          ENDPOINT                                  GROUP / TAGS                     SESSION",muted);
        if(items.empty())label(p,52,220,"Sign in from Discovery to add a managed device.",teal);
        for(int i=offset04;i<min(offset04+9,int(items.size()));i++){
            auto t=items[i];int y=190+51*(i-offset04);
            auto& v=draft.targets;
            auto it=find_if(v.begin(),v.end(),[&](auto& x){return x.uuid==t.uuid;});
            int n=it==v.end()?0:int(it-v.begin()+1);
            act(52,y,68,n?to_string(n):"+",[t,n]{
                auto& a=draft.targets;
                if(n&&n<=int(a.size()))a.erase(a.begin()+n-1);else if(!n)a.push_back(t);
            },n);
            auto a=groups[t.uuid];
            line04(138,y+12,222,t.endpoint);
            line04(367,y+12,184,a.group+"  "+a.tags);
            bool ok=checkTarget(t).empty();
            line04(556,y+12,140,ok?"Ready "+lastPower[t.uuid]:"Unavailable",ok?teal:muted);
        }
        int x=716;
        if(section==1){
            label(p,x,114,"Group membership",ink,20);
            label(p,x,167,"Group path and comma-separated tags",muted);
            edit04(x,196,490,groupPath,"Lab/Rack1");
            edit04(x,248,490,tags04,"test,west");
            act(x,306,236,"Assign selected",[]{
                if(draft.targets.empty())throw runtime_error("Select devices first.");
                for(auto& t:draft.targets)if(devices.count(t.uuid))assignGroup(t.uuid,{groupPath,tags04});
                groups=getGroups();powerMessage="Membership updated.";
            });
            act(x+250,306,240,"Select matching",[items]{
                draft.targets.clear();
                for(auto& t:items){
                    auto a=groups[t.uuid];
                    if((groupPath.empty()||a.group==groupPath||a.group.find(groupPath+"/")==0)&&
                        (tags04.empty()||(","+a.tags+",").find(","+tags04+",")!=string::npos))draft.targets.push_back(t);
                }
                navigate04(0);
            },true);
            label(p,x,390,"Rename the path above or detach its entire subtree.",muted);
            edit04(x,426,490,newName,"New group path");
            act(x,488,236,"Rename",[]{
                if(newName.empty())throw runtime_error("Enter a new group path.");
                moveGroup(groupPath,newName);groups=getGroups();groupPath=newName;
            });
            act(x+250,488,240,"Detach group",[]{moveGroup(groupPath,"");groups=getGroups();});
            label(p,x,570,"Detaching keeps devices and tags. Ctrl+A clears a field.",muted);
        }else{
            if(!access09::user.can('p')){
                label(p,x,114,"Power controls restricted",muted);return;
            }
            label(p,x,114,draft.id?"Edit schedule":"Choose action",ink,20);
            for(int i=0;i<8;i++)act(x+250*(i%2),158+49*(i/2),238,actions[i],[i]{draft.action=actions[i];},draft.action==actions[i]);
            label(p,x,370,"Timing   /   local time",muted);
            for(int i=0;i<4;i++)if(i||!draft.id)act(x+i*124,400,116,modes[i],[i]{
                mode04=i;if(when04.empty())when04=dateText(time(nullptr)+300);
            },mode04==i);
            if(mode04)edit04(x,456,488,when04,"YYYY-MM-DD HH:MM:SS");
            label(p,x,526,"Gap between devices (seconds)",muted);
            edit04(x+344,514,144,gap04,"0");
            act(x,590,144,"New",[]{draft={};mode04=0;gap04="5";when04.clear();});
            act(x+160,590,328,"Review targets",review04,true);
        }
        label(p,36,700,"Select in execution order. Schedules pause on exit. Ctrl+A clears the active field.",muted);
    }else if(section==2){
        pages04(int(plans.size()));
        label(p,52,114,"Schedules   /   local time",ink,20);
        label(p,52,156,"Pause before editing. To resume, review and confirm again. A running batch must be stopped separately.",muted);
        int i=0;
        for(auto& [id,j]:plans){
            if(i++<offset04||i>offset04+9)continue;
            int y=190+(i-offset04-1)*51;
            line04(52,y+12,790,dateText(j.due)+"     "+modes[j.repeat+1]+"     "+j.action+"     x "+to_string(j.targets.size())+(j.enabled?"     Active":"     Paused"));
            act(875,y,173,j.enabled?"Pause":"Edit / enable",[j]()mutable{
                if(!j.enabled){editJob(j);return;}
                j.enabled=false;savePlan(j);plans[j.id]=j;stamp(j,"Paused");
            });
            if(!j.enabled)act(1060,y,140,"Delete",[j]{
                removePlan(j.id);plans.erase(j.id);if(draft.id==j.id){draft={};mode04=0;}
                stamp(j,"Deleted");
            });
        }
    }else{
        auto logs=powerLogs(offset04);
        label(p,52,114,"Audit   /   newest first",ink,20);
        act(996,100,216,"Backup inventory",[]{
            sensitive09('a',[]{powerMessage="Backup created: "+save09(false);});
        });
        int cols[]={52,240,400,635,765,962,1230};
        string names[]={"TIME","JOB","ENDPOINT","ACCOUNT","ACTION","OUTCOME"};
        for(int i=0;i<6;i++)label(p,cols[i],163,names[i],muted);
        int y=209;
        for(auto& row:logs){
            row[0]=dateText(stoll(row[0]));
            for(int i=0;i<6;i++)line04(cols[i],y,cols[i+1]-cols[i]-6,row.at(i),i==5?teal:ink,36);
            // 結果常比欄位長，點選後在下方顯示全文。
            auto text=row[5].substr(0,row[5].rfind(" / "));
            handlers.push_back([text]{powerMessage=text;});
            auto hit=box(powerPanel,cols[5]-8,y-10,cols[6]-cols[5]+8,40,0,0);
            lv_obj_set_style_bg_opa(hit,LV_OPA_TRANSP,0);
            lv_obj_set_clickable(hit,true);
            lv_obj_add_event_cb(hit,[](lv_event_t* e){
                powerDirty=true;(*static_cast<function<void()>*>(lv_event_get_user_data(e)))();
            },LV_EVENT_CLICKED,&handlers.back());
            y+=50;
        }
        if(!logs.empty())label(p,52,702,"Click an outcome to show the full text below.",muted);
        act(998,690,110,"Newer",[]{offset04=max(0,offset04-9);});
        if(logs.size()==9)act(1120,690,120,"Older",[]{offset04+=9;});
    }
    line04(36,757,968,section==4?eventStatus:powerMessage,teal);
    if(!runs.empty())act(1012,747,230,"Stop pending",[]{for(auto& r:runs)r.cancel=true;});
}
void tickPower(){
    static time_t last=0;
    try{
        auto now=time(nullptr);
        if(last!=now){
            last=now;scheduleTick(now);
            if(powerPanel&&section<2&&!reviewing){
                static string prior;
                string next;
                for(auto& [id,d]:devices)next+=id+checkTarget({id,d.node.endpoint,d.user});
                if(next!=prior){prior=next;powerDirty=true;}
            }
        }
        poll06();tick07();poll08();if(!update07.id&&!work06.valid()&&!remotePanel.work.valid())pumpPower();
        if(powerPanel&&powerDirty&&!(listBar::events&&listBar::held))render04();
    }catch(const exception& e){
        for(auto& r:runs)r.cancel=true;
        powerMessage=e.what();powerDirty=true;
    }
}
