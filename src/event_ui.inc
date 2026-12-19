struct Feed {
    future<EventBatch> worker;
    long long next=0,poll=0;
    string state="Connecting",endpoint,user;
};
map<string,Feed> feeds;
lv_obj_t* eventBadge=nullptr;
string eventTerm,eventGroup,eventStatus="Sign in to start receiving events.";
bool sound05=false,desktop05=true;
int level05=0,age05=0;
const string levels05[]={"All","Critical","Warning","OK","Info"};
const string ages05[]={"90 days","24 hours","1 hour"};
const long long ageMs05[]={90LL*86400000,86400000,3600000};
string quote05(string,bool);
deque<string> outbound;
future<bool> sending;
void tickDelivery(){
    if(sending.valid()){
        if(sending.wait_for(chrono::seconds(0))!=future_status::ready)return;
        if(!sending.get()){eventStatus="External delivery failed. Check settings and TLS.";powerDirty=true;}
    }
    if(outbound.empty())return;
    sending=async(launch::async,deliverNotice,outbound.front(),false);
    outbound.pop_front();
}
string eventPayload(const string& endpoint,const Notice& e){
    return "{\"device\":"+quote05(endpoint,true)+",\"severity\":"+quote05(e.level,true)+",\"message\":"+quote05(e.message,true)+"}";
}
int accept05(const string& id,const EventBatch& batch){
    int count=0;
    for(auto& e:batch.entries){
        if(!saveNotice(id,e,nowMs()))continue;
        count++;
        string summary=(e.level=="OK"?"Recovered":e.level)+"   "+devices.at(id).node.endpoint;
        if(eventBadge)lv_label_set_text(eventBadge,((e.level=="OK"?string("Recovered"):e.level)+"\n"+devices.at(id).node.endpoint).c_str());
        if(access09::user.can('a')&&!testing&&!scope.lab&&externalEnabled()){
            if(outbound.size()<100)outbound.push_back(eventPayload(devices.at(id).node.endpoint,e));
            else eventStatus="Delivery queue full. Event saved locally.";
        }
        if(!testing&&desktop05)desktopNotice(summary+"   "+e.message,sound05);
    }
    if(powerPanel&&section==4&&!editing)powerDirty=true;
    return count;
}
void sensorEvents05(const string& id,const Samples& old,const Samples& batch,long long ms){
    EventBatch changes;
    for(auto& s:batch){
        auto prev=find_if(old.begin(),old.end(),[&](auto& p){return p.id==s.id;});
        string level=s.state();
        if(level=="Unknown"||(prev==old.end()?level=="OK":prev->state()==level))continue;
        changes.entries.push_back({"sensor:"+s.id+":"+to_string(ms),"sensor:"+s.id,level,s.name+"   "+level,"Sensor",""});
    }
    if(!changes.entries.empty())accept05(id,changes);
}
void tickFeeds(){
    if(testing)return;
    auto now=queueMs();
    static long long cleanup=0;
    try{
        tickDelivery();
        if(access09::user.can('a')&&now>=cleanup){cleanup=now+3600000;cleanEvents(nowMs());}
        int busy=0;
        for(auto& [id,f]:feeds){
            if(!f.worker.valid())continue;
            if(f.worker.wait_for(chrono::seconds(0))!=future_status::ready){busy++;continue;}
            auto batch=f.worker.get();
            auto it=devices.find(id);
            if(it==devices.end()||!it->second.events||it->second.node.endpoint!=f.endpoint||it->second.user!=f.user)continue;
            f.state=batch.stream?"SSE":batch.polled?"Polling":"Unavailable";
            if(!batch.stream)f.poll=now+30000;
            f.next=batch.stream?now+1500:f.poll;
            accept05(id,batch);
        }
        for(auto& [id,d]:devices){
            if(!d.events)continue;
            auto& f=feeds[id];
            if(busy>=4||f.worker.valid()||now<f.next)continue;
            bool due=now>=f.poll;
            if(due)f.poll=now+30000;
            f.endpoint=d.node.endpoint;f.user=d.user;
            f.worker=async(launch::async,d.events,true,due);
            busy++;
        }
    }catch(const exception& e){eventStatus=e.what();}
}
LogRows filtered05(int count,int skip){
    return eventRows(eventTerm,eventGroup,levels05[level05],nowMs()-ageMs05[age05],count,skip);
}
string quote05(string s,bool json){
    string out="\"";
    auto start=s.find_first_not_of(" \r\n\t");
    if(!json&&start!=string::npos&&string("=+-@").find(s[start])!=string::npos)out+="'";
    for(unsigned char c:s){
        if(c=='"')out+=json?"\\\"":"\"\"";
        else if(json&&c=='\\')out+="\\\\";
        else if(c<32){if(json){char b[8];snprintf(b,sizeof b,"\\u%04x",int(c));out+=b;}else out+=' ';}
        else out+=c;
    }
    return out+"\"";
}
void export05(bool json){
    access09::require('m');
    string name="events-"+to_string(nowMs())+(json?".json":".csv");
    ofstream out(filesystem::u8path(exportDir+name),ios::binary);
    out.exceptions(ios::failbit|ios::badbit);
    vector<string> names={"id","received_ms","device","severity","source","message","acknowledged","notify","created","origin","uuid"};
    if(json)out<<"[\n";
    else for(size_t i=0;i<names.size();i++)out<<names[i]<<(i+1==names.size()?"\r\n":",");
    int total=0;
    auto since=nowMs()-ageMs05[age05];
    for(;;){
        auto block=eventRows(eventTerm,eventGroup,levels05[level05],since,250,total);
        if(block.empty())break;
        for(auto& row:block){
            if(json)out<<(total?",\n{":"{");
            for(size_t i=0;i<names.size();i++){
                if(i)out<<",";
                if(json)out<<quote05(names[i],true)<<":";
                out<<quote05(row[i],json);
            }
            out<<(json?"}":"\r\n");total++;
        }
    }
    if(json)out<<"\n]\n";
    out.close();
    eventStatus=to_string(total)+" records saved to "+name;
}
void renderEvents(){
    auto p=powerPanel;
    edit04(48,104,302,eventTerm,"Search message / device");
    edit04(360,104,212,eventGroup,"Group path");
    act(584,104,128,levels05[level05],[]{level05=(level05+1)%5;offset04=0;});
    act(724,104,126,ages05[age05],[]{age05=(age05+1)%3;offset04=0;});
    act(862,104,114,"Reset",[]{eventTerm.clear();eventGroup.clear();level05=age05=offset04=0;});
    act(988,104,110,"CSV",[]{export05(false);});
    act(1110,104,116,"JSON",[]{export05(true);});
    int cols[]={50,243,455,570,670,1108};
    string names[]={"RECEIVED","DEVICE","SEVERITY","SOURCE","MESSAGE","REVIEW"};
    for(int i=0;i<6;i++)label(p,cols[i],169,names[i],muted);
    auto rows=filtered05(10,offset04);
    if(rows.empty())label(p,50,236,"No matching events. Sign in from Discovery or reset the filters.",muted);
    for(int i=0;i<min(9,int(rows.size()));i++){
        auto r=rows[i];int y=198+51*i;
        if(i%2==0)box(p,42,y-3,1192,46,0x192e45,6);
        line04(cols[0],y+12,188,dateText(stoll(r[1])/1000));
        line04(cols[1],y+12,206,r[2]);
        int color=r[3]=="Critical"?0xff8c88:r[3]=="Warning"?0xffbe68:r[3]=="OK"?teal:muted;
        line04(cols[2],y+12,110,r[3],color);
        line04(cols[3],y+12,96,r[4],muted);
        line04(cols[4],y+12,426,r[5]);
        if(r[6]=="1")label(p,1110,y+12,"Reviewed",teal);
        else if(r[3]=="Warning"||r[3]=="Critical")act(1108,y,110,"Ack",[seq=r[0]]{acknowledge(seq);eventStatus="Acknowledged locally. Device log unchanged.";});
        else label(p,1110,y+12,"-",muted);
    }
    act(32,688,160,desktop05?"Desktop on":"Desktop off",[]{desktop05=!desktop05;if(!desktop05)sound05=false;},desktop05);
    act(204,688,148,sound05?"Sound on":"Sound off",[]{sound05=!sound05;if(sound05)desktop05=true;},sound05);
    int sse=0,poll=0,other=0;
    for(auto& [id,d]:devices)if(d.events){
        auto& state=feeds[id].state;
        if(state=="SSE")sse++;else if(state=="Polling")poll++;else other++;
    }
    label(p,382,701,"SSE   "+to_string(sse)+"      Polling   "+to_string(poll)+"      Pending / offline   "+to_string(other)+(!scope.lab&&externalEnabled()?"   External on":""),muted);
    if(offset04)act(936,688,110,"Newer",[]{offset04-=9;});
    label(p,1062,701,to_string(1+offset04/9));
    if(rows.size()>9)act(1110,688,122,"Older",[]{offset04+=9;});
}
