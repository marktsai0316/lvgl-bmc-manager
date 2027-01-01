struct Distribution {
    array<int,4> health{};
    array<int,3> power{};
    void add(const Summary& r){
        health[r.health=="Normal"?0:r.health=="Warning"?1:r.health=="Critical"?2:3]++;
        power[r.power=="On"?0:r.power=="Off"?1:2]++;
    }
};
lv_obj_t* overview;
const int healthy=0x65e3ac,warning=0xffc467,critical=0xff818a,unknown=0x8298b2;
void legend(lv_obj_t* p,int x,int y,const char* text,int value,int tint){
    box(p,x,y+5,9,9,tint,4);
    label(p,x+17,y,text,muted);
    auto t=label(p,0,0,to_string(value));
    lv_obj_align(t,LV_ALIGN_TOP_RIGHT,-16,y);
}
void healthChart(lv_obj_t* p,const Distribution& counts,int total){
    label(p,16,14,"Device health",ink,20);
    const int palette[]={healthy,warning,critical,unknown};
    const char* states[]={"Normal","Warning","Critical","Unknown"};
    int start=0,sum=0;
    for(int i=0;i<4;i++){
        legend(p,148,55+i*32,states[i],counts.health[i],palette[i]);
        sum+=counts.health[i];
        int end=total?int(360LL*sum/total):(i==3?360:0);
        if(end<=start)continue;
        auto arc=lv_arc_create(p);
        lv_obj_remove_style_all(arc);
        lv_obj_set_clickable(arc,false);
        lv_obj_set_size(arc,112,112);lv_obj_set_pos(arc,16,55);
        lv_obj_set_style_arc_width(arc,13,LV_PART_MAIN);
        lv_obj_set_style_arc_rounded(arc,false,LV_PART_MAIN);
        lv_obj_set_style_arc_color(arc,lv_color_hex(prefs::color(total?palette[i]:0x314760)),LV_PART_MAIN);
        lv_obj_set_style_arc_opa(arc,LV_OPA_COVER,LV_PART_MAIN);
        lv_obj_set_style_arc_opa(arc,LV_OPA_TRANSP,LV_PART_INDICATOR);
        lv_arc_set_rotation(arc,270);
        lv_arc_set_bg_angles(arc,start,end-(end-start>5&&end-start<360?2:0));
        start=end;
    }
    auto number=label(p,0,0,to_string(total),ink,total>999?20:28);
    lv_obj_align(number,LV_ALIGN_CENTER,-78,18);
}
void powerChart(lv_obj_t* p,const Distribution& counts,int total){
    label(p,16,14,"Host power",ink,20);
    const char* states[]={"On","Off","Unknown"};
    const int palette[]={healthy,warning,unknown};
    box(p,16,54,196,10,0x314760,2);
    int start=0,sum=0;
    for(int i=0;i<3;i++){
        sum+=counts.power[i];
        int end=total?int(196LL*sum/total):0;
        if(end>start)box(p,16+start,54,end-start,10,palette[i],2);
        start=end;
        legend(p,16,78+28*i,states[i],counts.power[i],palette[i]);
    }
    label(p,16,160,"Updates while signed in",muted);
}
int shownAlerts=0;
void alertsPanel(lv_obj_t* p){
    label(p,16,14,"Recent alerts",ink,20);
    auto link=label(p,409,18,LV_SYMBOL_RIGHT,teal);
    lv_obj_set_clickable(link,false);
    lv_obj_set_clickable(p,true);
    lv_obj_add_event_cb(p,[](lv_event_t*){navigate11(8);},LV_EVENT_CLICKED,nullptr);
    shownAlerts=0;
    try{
        for(auto& e:alerts111()){
            if(e.size()!=4)continue;
            auto it=find_if(visible.begin(),visible.end(),[&](auto& r){return r.node.uuid==e[0];});
            if(it==visible.end())continue;
            auto when=time11(stoll(e[1]));
            int y=47+shownAlerts*45;
            auto tint=e[2]=="OK"?healthy:e[2]=="Critical"?critical:warning;
            box(p,16,y+3,4,34,tint,2);
            label(p,30,y,when.size()>10?when.substr(11):when,muted);
            auto name=label(p,142,y,it->node.name.empty()?it->node.endpoint:it->node.name);
            lv_obj_set_width(name,164);lv_label_set_long_mode(name,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(name,20);
            auto level=label(p,0,0,tr(e[2]=="OK"?"Recovered":e[2]),tint);
            lv_obj_align(level,LV_ALIGN_TOP_RIGHT,-16,y);
            string text=e[3];
            for(char& c:text)if((unsigned char)c<32)c=' ';
            auto message=label(p,30,y+20,text,muted);
            lv_obj_set_width(message,388);lv_label_set_long_mode(message,LV_LABEL_LONG_MODE_DOTS);lv_obj_set_height(message,20);
            if(++shownAlerts==3)break;
        }
        if(!shownAlerts)label(p,16,91,"No recent alerts",muted);
    }catch(const exception&){if(!shownAlerts)label(p,16,91,"Alerts unavailable",muted);}
}
void trendPanel112(lv_obj_t* p){
    label(p,16,11,"Online trend",ink,20);
    label(p,16,46,"24 hours",teal);
    label(p,16,73,"15 min intervals",muted);
    label(p,16,101,"Gap = no sample",muted);
    Trend112 trend;
    try{trend=online112();}catch(const exception&){label(p,384,55,"History unavailable",muted);return;}
    int peak=*max_element(trend.begin(),trend.end());
    if(peak<0){label(p,423,58,"Not sampled",muted,20);return;}
    int upper=max(1,peak);
    auto chart=lv_chart_create(p);
    lv_obj_set_pos(chart,247,16);lv_obj_set_size(chart,716,83);
    lv_obj_set_style_bg_color(chart,lv_color_hex(prefs::color(panel)),0);
    lv_obj_set_style_border_width(chart,0,0);
    lv_obj_set_style_pad_all(chart,0,0);
    lv_obj_set_style_line_color(chart,lv_color_hex(prefs::color(0x254058)),LV_PART_MAIN);
    lv_obj_set_style_line_width(chart,2,LV_PART_ITEMS);
    lv_obj_set_style_size(chart,4,4,LV_PART_INDICATOR);
    lv_chart_set_type(chart,LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(chart,3,5);
    lv_chart_set_point_count(chart,trend.size());
    lv_chart_set_axis_range(chart,LV_CHART_AXIS_PRIMARY_Y,0,upper);
    auto series=lv_chart_add_series(chart,lv_color_hex(prefs::color(teal)),LV_CHART_AXIS_PRIMARY_Y);
    for(int n:trend)lv_chart_set_next_value(chart,series,n<0?LV_CHART_POINT_NONE:n);
    label(p,193,8,to_string(upper),muted);label(p,193,90,"0",muted);
    for(int i=0;i<4;i++)label(p,226+179*i,109,"-"+to_string(24-i*6)+" h",muted);
    auto now=label(p,880,109,"Now",muted); // 靠右對齊，較長的譯文也不超出圖表
    lv_obj_set_width(now,110);lv_obj_set_style_text_align(now,LV_TEXT_ALIGN_RIGHT,0);
}
void overview111(){
    lv_obj_clean(overview);lv_obj_set_hidden(overview,view!=Home);
    int offset=view==Home?287:0;
    lv_obj_set_hidden(mode,view==Home||view==InventoryView||view==Monitoring);
    lv_obj_set_pos(lv_obj_get_parent(filterLabel),view==Home?610:814,view==Home?36:232);
    lv_obj_set_y(head,288+offset);lv_obj_set_y(tableBox,330+offset);
    lv_obj_set_height(tableBox,410-offset);
    if(view!=Home)return;
    Distribution counts;
    for(auto& r:visible)counts.add(r);
    healthChart(box(overview,0,0,300,187,panel),counts,int(visible.size()));
    alertsPanel(box(overview,316,0,440,187,panel));
    powerChart(box(overview,772,0,228,187,panel),counts,int(visible.size()));
    trendPanel112(box(overview,0,201,1000,138,panel));
}
