// 同一裝置只允許一個取樣工作。GUI 執行緒負責資料庫提交及畫面更新。
struct Stream {
    Samples latest;
    future<Samples> job;
    Uint32 due=0;
    int count=0;
    bool offline=false;
    long long sampled=0,started=0;
    int skipped=0; // 連續略過的輪數
    string error,reason; // reason 是停止原因的細節
};
map<string,Stream> streams;
lv_obj_t *monitor=nullptr;
bool dirty=false,comparing=false,resumeSensors=false;
size_t focusIndex=0;
bool showInactive=false;
int windowIndex=0,period=5;
lv_obj_t* sensorMenus[2]={}; // 取樣間隔與圖表時間範圍
bool sensorMenuOpen(){return monitor&&any_of(begin(sensorMenus),end(sensorMenus),[](auto o){return o&&lv_dropdown_is_open(o);});}
long long frozenEnd=0;
const int minutes[]={5,60,1440};
string feedback;
bool testing=false;
#include "scroll_ui.inc"
long long nowMs(){
    return chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
}
// 停止或略過取樣時寫入稽核，供事後判斷原因。寫入失敗時顯示在畫面上。
void logSampling(const string& id,const string& text){
    auto& d=devices.at(id);
    auto& st=streams[id];
    auto seconds=st.started?(nowMs()-st.started)/1000:0;
    try{logPower(0,{id,d.node.endpoint,d.user},"Sensor sampling",text+"; after "+to_string(st.count)+" rounds, "+to_string(seconds)+" s");}
    catch(const exception& e){feedback=e.what();}
}
string fmt(double v){
    if(!isfinite(v)) return "--";
    char b[48];snprintf(b,sizeof b,"%.2f",v);
    string t=b;
    while(t.back()=='0') t.pop_back();
    if(t.back()=='.') t.pop_back();
    return t;
}
int hue(const string& s){
    return s=="Critical"?0xff747b:s=="Warning"?0xf7bf65:s=="OK"?teal:muted;
}
// 狀態代碼不是量測值，以十六進位顯示並且不畫趨勢。
string readingText(const Sensor& s){
    if(s.fixed=="Code"&&s.value>=0&&s.value<=0xffffffffLL){
        char b[24];snprintf(b,sizeof b,"0x%llX",(unsigned long long)s.value);
        return b;
    }
    return s.unit=="C"?fmt(prefs::temperature(s.value))+" "+prefs::unit():fmt(s.value)+" "+s.unit;
}
struct Stats {
    double lo=INFINITY,hi=-INFINITY,sum=0;
    int n=0;
    void add(double v){if(isfinite(v)){lo=min(lo,v);hi=max(hi,v);sum+=v;n++;}}
    double mean() const{return n?sum/n:NAN;}
};
Series rangeFor(const Sensor& s){
    long long end=frozenEnd?frozenEnd:nowMs()+1;
    return history(selected.uuid,s.id,end-60000LL*minutes[windowIndex],end);
}
string csvText(string s){
    if(!s.empty() && string("=+-@\t\r\n").find(s[0])!=string::npos) s="'"+s;
    string out="\"";
    for(char c:s){if(c=='"') out+='"';out+=c;}
    return out+"\"";
}
void exportSensor(){
    if(!permitted09('m',selected.uuid)){feedback="Access restricted";dirty=true;return;}
    try{
        auto& s=streams.at(selected.uuid).latest.at(focusIndex);
        auto series=rangeFor(s);
        if(series.empty()) throw runtime_error("No samples in this time range");
        auto file=prefs::exportFile(exportDir,"sensors-"+to_string(nowMs())+".csv");
        auto out=prefs::openExport(file);
        out<<"unix_ms,uuid,sensor_id,name,value,unit,state\n";
        for(auto& p:series) out<<p.ms<<','<<csvText(selected.uuid)<<','<<csvText(s.id)<<','
            <<csvText(s.name)<<','<<(isfinite(p.value)?fmt(p.value):"")<<','<<csvText(s.unit)<<','<<p.state<<"\n";
        out.close();feedback="Saved: "+file;
    }catch(const exception& e){feedback=e.what();}
    dirty=true;
}
// 門檻面板的數值，依序為 warn、critical、lowWarn、lowCritical。按住按鈕時直接更新，不重建畫面。
lv_obj_t* limitTexts[4]={};
string limitText(const Sensor& s,int i){
    double v=i==0?s.warn:i==1?s.critical:i==2?s.lowWarn:s.lowCritical;
    return tr(i%2?"Critical":"Warning")+"   "+fmt(s.unit=="C"?prefs::temperature(v):v);
}
// 絕對值 1 到 4 依序為 warn、critical、lowWarn、lowCritical，正負為方向。0 恢復 BMC 門檻。
void adjust(int action){
    if(!permitted09('c',selected.uuid)){feedback="Access restricted";dirty=true;return;}
    try{
        auto& s=streams.at(selected.uuid).latest.at(focusIndex);
        Sensor updated=s;
        double step=s.unit=="V"?0.01:s.unit=="RPM"?50:1;
        if(action){
            if(!updated.measured()) throw runtime_error("No reading");
            const int which=abs(action);
            double& target=which==1?updated.warn:which==2?updated.critical:which==3?updated.lowWarn:updated.lowCritical;
            if(!isfinite(target)) target=updated.value;
            if(!isfinite(target)) throw runtime_error("No reading");
            target=round((target+(action>0?step:-step))*1e6)/1e6;
            // 由低到高排列，調整後不能碰到移動方向上的門檻。
            vector<double*> order=updated.low?vector<double*>{&updated.critical,&updated.warn}:
                vector<double*>{&updated.lowCritical,&updated.lowWarn,&updated.warn,&updated.critical};
            bool above=false;
            for(auto v:order){
                if(v==&target){above=true;continue;}
                if(above==(action>0)&&(above?*v<=target:*v>=target))throw runtime_error("Limits would overlap");
            }
        }
        limitsFor(selected.uuid,updated,!action,abs(action)>2);
        if(action) s=updated;
        if(monitor)for(int i=0;i<4;i++)if(limitTexts[i])lv_label_set_text(limitTexts[i],limitText(s,i).c_str());
        feedback=action?"Local threshold saved. Applies to the next reading.":"Device limits apply on next reading.";
    }catch(const exception& e){feedback=e.what();}
    dirty=true;
}
// 按一下調一次，按住時連續調整。
void limitButton(lv_obj_t* p,int x,int y,const char* sign,int action){
    auto o=lv_obj_get_parent(button(p,x,y,42,sign,[](lv_event_t*){}));
    for(auto code:{LV_EVENT_SHORT_CLICKED,LV_EVENT_LONG_PRESSED,LV_EVENT_LONG_PRESSED_REPEAT})
        lv_obj_add_event_cb(o,[](lv_event_t* e){adjust(int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e))));},
            code,reinterpret_cast<void*>(intptr_t(action)));
}
// first 為這一列第一個門檻的編號，與 adjust 相同。
void limitRow(lv_obj_t* p,int y,const Sensor& s,const char* title,int first){
    label(p,20,y+11,title,muted);
    for(int i=0;i<2;i++){
        int x=92+243*i,which=first+i;
        limitTexts[which-1]=label(p,x,y+11,limitText(s,which-1),i?0xff747b:0xf7bf65);
        limitButton(p,x+133,y,"-",-which);
        limitButton(p,x+181,y,"+",which);
    }
}
bool pointerDown04();
// 只建立看得到的列，捲動時單獨重畫清單。
const int sensorRows=8;
lv_obj_t *rowBox=nullptr,*rangeLabel;
bool showFocus=false;
void drawRows(){
    auto& values=streams[selected.uuid].latest;
    auto list=listedSensors(values,showInactive);
    int first=listBar::top,end=min(first+sensorRows,int(list.size()));
    lv_obj_clean(rowBox);
    for(int at=first;at<end;at++){
        size_t i=list[at];
        auto& v=values[i];
        auto row=box(rowBox,0,(at-first)*65,440,58,i==focusIndex?0x204659:panel);
        if(i==focusIndex)box(row,0,8,4,42,teal);
        label(row,16,19,v.name.substr(0,19));
        label(row,219,19,readingText(v));
        label(row,340,19,lang10::level(v.state()),hue(v.state()));
        lv_obj_set_clickable(row,true);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            focusIndex=reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));dirty=true;feedback.clear();
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(i));
    }
    lv_label_set_text(rangeLabel,(to_string(first+1)+" - "+to_string(end)+"   /   "+to_string(list.size())).c_str());
}
// 從監控清單直接進入時返回清單，從裝置詳情進入時返回詳情。
bool fromList=false;
void closeDetail();
namespace dash11 {void style112(lv_obj_t*);}
void sensorMenu(int i,int x,int w,const string& options,int chosen,lv_event_cb_t changed){
    auto o=sensorMenus[i]=lv_dropdown_create(monitor);
    lv_obj_set_pos(o,x,26);lv_obj_set_size(o,w,40);
    dash11::style112(o);
    if(auto list=lv_dropdown_get_list(o))lv_obj_set_style_text_font(list,lang10::font(14),0);
    lv_dropdown_set_options(o,options.c_str());lv_dropdown_set_selected(o,uint32_t(chosen));
    lv_obj_add_event_cb(o,changed,LV_EVENT_VALUE_CHANGED,nullptr);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        for(auto& slot:sensorMenus)if(slot==lv_event_get_current_target(e))slot=nullptr;
    },LV_EVENT_DELETE,nullptr);
}
void leaveSensors(){
    lv_obj_delete_async(monitor);monitor=nullptr;
    if(fromList)closeDetail();
}
void renderSensors(){
    dirty=false;
    auto& stream=streams[selected.uuid];
    auto& values=stream.latest;
    rowBox=nullptr;fill(begin(limitTexts),end(limitTexts),nullptr);
    lv_obj_clean(monitor);
    button(monitor,32,26,142,LV_SYMBOL_LEFT "   "+tr("Back"),[](lv_event_t*){leaveSensors();},false,false);
    label(monitor,202,30,"Sensors",ink,28);
    label(monitor,350,39,lang10::clip(selected.name,18),muted);
    bool live=devices.count(selected.uuid)&&devices.at(selected.uuid).sample && stream.error.empty();
    string every,last;
    int chosen=0;
    for(int i=0;i<4;i++){
        every+=(i?"\n":"")+lang10::say("Every "+to_string(prefs::periods[i])+" s");
        if(prefs::periods[i]==period)chosen=i;
    }
    last=lang10::say("Last "+to_string(minutes[0])+" min")+"\n"+tr("1 hour")+"\n"+tr("24 hours"); // 順序與 minutes 相同
    sensorMenu(0,808,134,every,chosen,[](lv_event_t* e){
        period=prefs::periods[min(3u,lv_dropdown_get_selected(static_cast<lv_obj_t*>(lv_event_get_current_target(e))))];
        for(auto& s:streams)s.second.due=0;
        dirty=true;
    });
    sensorMenu(1,950,140,last,windowIndex,[](lv_event_t* e){
        windowIndex=int(min(2u,lv_dropdown_get_selected(static_cast<lv_obj_t*>(lv_event_get_current_target(e)))));frozenEnd=0;dirty=true;
    });
    button(monitor,1098,26,150,"Export CSV",[](lv_event_t*){exportSensor();},true);
    liveSwitch(monitor,access09::user.can('m'),live,[](lv_event_t* e){
        auto sw=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
        if(!monitor||!access09::user.can('m')){dirty=true;return;}
        if(lv_obj_has_state(sw,LV_STATE_CHECKED)){
            resumeSensors=true;
            lv_obj_delete_async(monitor);monitor=nullptr;
            lv_label_set_text(note,tr("Sign in to resume monitoring").c_str());
            showLogin();
            return;
        }
        if(!devices.count(selected.uuid)){dirty=true;return;}
        auto& d=devices.at(selected.uuid);
        feedback="Monitoring stopped. Sign in again to resume.";
        if(d.sample)logSampling(selected.uuid,"Stopped: Live turned off");
        endSession(d);
        dirty=true;
    });
    button(monitor,850,76,120,"Older",[](lv_event_t*){
        long long width=60000LL*minutes[windowIndex];
        if(!frozenEnd)frozenEnd=nowMs()+1;
        frozenEnd=max(nowMs()-30LL*86400000+width,frozenEnd-width);
        dirty=true;
    });
    button(monitor,982,76,120,"Newer",[](lv_event_t*){
        if(frozenEnd)frozenEnd+=60000LL*minutes[windowIndex];
        if(frozenEnd>=nowMs()-1000)frozenEnd=0;
        dirty=true;
    });
    button(monitor,1114,76,134,"Latest",[](lv_event_t*){frozenEnd=0;dirty=true;});
    if(stream.error.empty()&&values.partial)label(monitor,34,86,"Sensor list incomplete",0xf7bf65);
    else if(!stream.error.empty()){
        auto text=label(monitor,34,86,lang10::say(stream.error)+(stream.reason.empty()?"":"   /   "+lang10::say(stream.reason)),0xff747b);
        lv_obj_set_size(text,800,36);lv_label_set_long_mode(text,LV_LABEL_LONG_MODE_DOTS);
    }else label(monitor,34,86,live?"Redfish   /   "+selected.endpoint:tr("Saved readings  /  Sign in to resume polling"),muted);
    if(values.empty()){label(monitor,36,160,live?"Waiting for the first sample...":"No saved readings",ink,20);return;}
    focusIndex=min(focusIndex,values.size()-1);
    auto list=listedSensors(values,showInactive);
    auto found=lower_bound(list.begin(),list.end(),focusIndex);
    if(found==list.end())--found;
    focusIndex=*found;
    label(monitor,36,132,"SENSOR",muted);label(monitor,257,132,"READING",muted);label(monitor,372,132,"STATUS",muted);
    rowBox=box(monitor,32,164,440,sensorRows*65,0x0a1525,0);
    rangeLabel=label(monitor,34,701,"",muted);
    listBar::create(monitor,477,164,sensorRows*65-7,int(list.size()),sensorRows,drawRows);
    if(showFocus){listBar::reveal(int(found-list.begin()));listBar::place();showFocus=false;}
    drawRows();
    auto inactive=count_if(values.begin(),values.end(),[](auto& v){return v.inactive();});
    if(inactive)button(monitor,262,690,210,tr(showInactive?"Hide inactive":"Show inactive")+"  ("+to_string(inactive)+")",[](lv_event_t*){
        showInactive=!showInactive;showFocus=dirty=true;
    },false,false);
    auto& s=values[focusIndex];
    auto show=[&](double v){return fmt(s.unit=="C"?prefs::temperature(v):v);};
    auto area=box(monitor,490,124,758,462,panel);
    label(area,26,24,s.name.substr(0,30)+"  /  "+(s.unit=="C"?prefs::unit():s.unit),ink,20);
    auto data=s.measured()?rangeFor(s):Series{};
    if(frozenEnd){
        time_t ts=frozenEnd/1000;
        char stamp[64];strftime(stamp,sizeof stamp,prefs::saved[prefs::Clock]?"%m-%d  %I:%M %p":"%m-%d  %H:%M",localtime(&ts));
        label(monitor,584,88,tr("Chart ends")+"  "+stamp,0xf7bf65);
    }
    Stats stats;
    for(auto& p:data)stats.add(p.value);
    label(area,26,70,tr("MIN")+"   "+show(stats.lo)+"       "+tr("AVG")+"   "+show(stats.mean())+"       "+tr("MAX")+"   "+show(stats.hi)+"       "+tr("SAMPLES")+"   "+to_string(stats.n),muted);
    const Sensor* other=nullptr;
    for(auto& v:values) if(s.measured() && v.measured() && v.unit==s.unit && v.id!=s.id){other=&v;break;}
    if(other) button(area,530,15,202,comparing?tr("Hide comparison"):tr("Compare")+" "+other->name.substr(0,12),[](lv_event_t*){comparing=!comparing;dirty=true;},false,false);
    Series extra;
    if(other&&comparing) extra=rangeFor(*other);
    Stats scale=stats;
    for(auto& p:extra)scale.add(p.value);
    for(double v:{s.warn,s.critical,s.lowWarn,s.lowCritical})scale.add(v);
    if(!data.empty()&&scale.n){
        auto chart=lv_chart_create(area);
        lv_obj_set_pos(chart,82,113);lv_obj_set_size(chart,640,252);
        lv_obj_set_style_bg_color(chart,lv_color_hex(prefs::color(0x0d1b2c)),0);
        lv_obj_set_style_border_width(chart,0,0);
        lv_obj_set_style_pad_all(chart,0,0);
        lv_obj_set_style_line_color(chart,lv_color_hex(prefs::color(0x314460)),LV_PART_MAIN);
        lv_obj_set_style_size(chart,0,0,LV_PART_INDICATOR);
        lv_chart_set_type(chart,LV_CHART_TYPE_LINE);
        int count=clamp(int(data.size()),2,320);
        lv_chart_set_point_count(chart,count);
        double pad=max(0.1,(scale.hi-scale.lo)*0.12);
        double lower=scale.lo-pad,upper=scale.hi+pad;
        lv_chart_set_axis_range(chart,LV_CHART_AXIS_PRIMARY_Y,0,10000);
        auto scaled=[&](double v){return int(10000*(v-lower)/(upper-lower));};
        auto line=[&](int color,const Series& points,double constant){
            auto series=lv_chart_add_series(chart,lv_color_hex(prefs::color(color)),LV_CHART_AXIS_PRIMARY_Y);
            vector<double> bins(count,NAN);
            auto span=max(1LL,data.back().ms-data.front().ms);
            for(auto& p:points) if(p.ms>=data.front().ms&&p.ms<=data.back().ms)
                bins[lround(double(p.ms-data.front().ms)*(count-1)/span)]=p.value;
            if(data.size()==1) bins[1]=bins[0];
            int prev=-1;
            for(int i=0;i<count;i++){
                if(isfinite(constant))bins[i]=constant;
                if(isfinite(bins[i])){
                    if(prev>=0 && i-prev<=3)for(int j=prev+1;j<i;j++)bins[j]=bins[prev]+(bins[i]-bins[prev])*(j-prev)/(i-prev);
                    prev=i;
                }
            }
            for(double v:bins)lv_chart_set_next_value(chart,series,isfinite(v)?scaled(v):LV_CHART_POINT_NONE);
        };
        if(isfinite(s.warn))line(0xf7bf65,{},s.warn);
        if(isfinite(s.critical))line(0xff747b,{},s.critical);
        if(isfinite(s.lowWarn))line(0xf7bf65,{},s.lowWarn);
        if(isfinite(s.lowCritical))line(0xff747b,{},s.lowCritical);
        if(!extra.empty())line(0x91acff,extra,NAN);
        line(teal,data,NAN);
        for(int i=0;i<5;i++)label(area,15,114+i*59,show(upper-(upper-lower)*i/4),muted);
        auto clockText=[](long long ms){time_t t=ms/1000;char b[32];strftime(b,sizeof b,"%m-%d  %H:%M:%S",localtime(&t));return string(b);};
        label(area,82,380,clockText(data.front().ms),muted);
        label(area,590,380,clockText(data.back().ms),muted);
        label(area,82,418,s.name.substr(0,22),teal);
        if(!extra.empty())label(area,365,418,other->name.substr(0,22),0x91acff);
    }else label(area,32,190,s.fixed=="Code"?"State code, not a measurement":"No data in this window",muted,20);
    auto controls=box(monitor,490,602,758,114,panel);
    const bool both=!s.low&&(isfinite(s.lowWarn)||isfinite(s.lowCritical));
    limitRow(controls,both?10:37,s,s.low?"Lower":"Upper",1);
    if(both)limitRow(controls,62,s,"Lower",3);
    label(controls,592,21,"LOCAL LIMITS",muted);
    button(controls,592,62,142,"Reset limits",[](lv_event_t*){adjust(0);});
    // 讀值不變時，仍可由時間確認取樣持續進行。
    if(values.taken)label(monitor,490,726,tr("Last sample")+"   /   "+time11(values.taken),live?teal:muted);
    label(monitor,34,749,lang10::say(feedback.empty()?to_string(prefs::days[prefs::saved[prefs::Retention]])+" days   /   Local limits only":feedback),muted);
}
void openSensors(){
    if(monitor||pending.valid())return;
    resumeSensors=false;
    lv_textarea_set_text(passwordInput,"");
    auto& st=streams[selected.uuid];
    try{if(st.latest.empty())st.latest=lastSamples(selected.uuid);}
    catch(const exception& e){st.error=e.what();}
    rowBox=nullptr;listBar::top=0;listBar::held=false;fill(begin(limitTexts),end(limitTexts),nullptr);
    focusIndex=0;frozenEnd=0;feedback.clear();comparing=false;
    monitor=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x0a1525,0);
    dirty=true;
}

// 停止輪詢後，電源只是最後一次讀到的狀態。
string powerShown;
bool powerLive(const string& id){
    auto d=devices.find(id);
    return d!=devices.end()&&d->second.sample&&streams[id].error.empty();
}
string powerText(const string& id){
    auto it=lastPower.find(id);
    if(it==lastPower.end()||it->second.empty())return "";
    return tr(it->second)+(powerLive(id)?"":"   /   "+tr("Last known"));
}
// 電源、指示燈或連線狀況改變時才重畫總覽。
string summaryShown;
string summaryState(const string& id){
    auto d=devices.find(id);
    return powerText(id)+"\n"+(d==devices.end()?"":d->second.led)+(powerLive(id)?"\n1":"\n0")+(d!=devices.end()&&d->second.power?"1":"0");
}
void showSummary();
// 剛登入時改與上次保存的風扇狀態比較，找出程式未連線期間消失或恢復的風扇。
// 有讀值的一律視為 OK，仍超出門檻的風扇在登入後照常記錄。
Samples savedFans(const string& id){
    Samples out;
    for(auto& s:lastSamples(id))if(s.unit=="RPM"&&s.state()!="Unknown"){
        if(s.measured())s.fixed="OK";
        out.push_back(s);
    }
    return out;
}
bool changing04(const string&);
void notePower(const string&,const string&);
bool installing07(const string&);
void pollStreams(){
    bool refresh=false;
    int busy=0;
    for(auto& entry:streams)if(entry.second.job.valid())busy++;
    for(auto& entry:devices){
        auto& d=entry.second;
        auto& st=streams[entry.first];
        if(st.job.valid()&&st.job.wait_for(chrono::milliseconds(0))==future_status::ready){
            try{
                auto batch=st.job.get();
                auto sampleTime=nowMs();
                auto before=st.latest;
                if(before.empty())before=savedFans(entry.first);
                record(entry.first,batch,sampleTime);
                sensorEvents05(entry.first,before,batch,sampleTime);
                notePower(entry.first,batch.power);d.led=batch.led;
                st.latest=move(batch);st.count++;st.skipped=0;st.error.clear();st.offline=false;st.sampled=sampleTime;
            }catch(const Unreachable11& e){
                // 開關機時 BMC 可能短暫沒有回應。連續三輪都沒有回應才視為離線並結束登入。
                if(changing04(entry.first)){st.skipped=0;logSampling(entry.first,"Skipped: "+e.detail+"; host power changing");}
                else if(++st.skipped<3)logSampling(entry.first,"Skipped: "+e.detail);
                else{
                    st.offline=true;st.error=e.what();st.reason=e.detail;
                    try{observe112(entry.first,nowMs(),false);}
                    catch(const exception& err){st.error+=" / "+string(err.what());}
                }
            }catch(const SampleHalted&){ // 登入已由使用者或其他操作結束
            }catch(const SampleError& e){
                // 登入失效但已自動重新登入時，略過這一輪，從下一輪繼續。
                if(e.renewed){st.skipped=0;logSampling(entry.first,"Skipped: "+e.detail);}
                // 平常登入仍有效時略過這一輪。連續三輪被拒則停止，避免持續送出不被允許的請求。
                else if(e.retry&&++st.skipped<3)logSampling(entry.first,"Skipped: "+e.detail);
                else{st.error=e.what();st.reason=e.detail;}
            }catch(const exception& e){st.error=e.what();st.reason.clear();}
            if(!st.error.empty()&&d.sample)logSampling(entry.first,"Stopped: "+(st.reason.empty()?st.error:st.reason));
            refresh=true;
            st.due=SDL_GetTicks()+(testing?35:period*1000);
            if(monitor&&selected.uuid==entry.first)dirty=true;
            busy--;
        }
        if(!st.error.empty()){endSession(d);continue;}
        if(!d.sample)continue;
        if(busy<4&&!st.job.valid()&&(!st.due||SDL_TICKS_PASSED(SDL_GetTicks(),st.due))&&(!testing||st.count<16)){
            if(!st.started)st.started=nowMs();
            // 與手動登入相同的條件：需要管理權限，且不在韌體更新途中。
            if(d.renew)*d.renew=permitted09('m',entry.first)&&!installing07(entry.first);
            st.job=async(launch::async,d.sample);busy++;
        }
    }
    if(refresh && !detail)draw();
    if(detail&&summaryShown!=summaryState(selected.uuid))showSummary();
    // 拖曳捲軸、按住滑鼠或展開選單時先不重建畫面，放開後再更新。
    if(monitor&&dirty&&!listBar::held&&!pointerDown04()&&!sensorMenuOpen()){
        try{renderSensors();}
        catch(const exception& e){label(monitor,36,752,lang10::say(e.what()),0xff747b);}
    }
}
