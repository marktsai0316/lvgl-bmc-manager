// Included inside dash11. Keep controls alive while sensor updates redraw the rack.
namespace rack12 {
lv_obj_t *root,*grid,*device,*rack,*base,*height,*save,*remove,*feedback,*location,*countLabel;
vector<string> ids;
string options;
RackLayout layout;
int number(lv_obj_t* o){return int(lv_dropdown_get_selected(o))+1;}
string selected(){
    auto i=lv_dropdown_get_selected(device);
    return i<ids.size()?ids[i]:"";
}
void message(const char* key,bool error=false){
    lv_label_set_text(feedback,tr(key).c_str());
    lv_obj_set_style_text_color(feedback,lv_color_hex(prefs::color(error?0xff818a:teal)),0);
}
void choose(){
    auto it=layout.find(selected());
    RackSlot s=it==layout.end()?RackSlot{number(rack),1,1}:it->second;
    lv_dropdown_set_selected(rack,s.rack-1);
    lv_dropdown_set_selected(base,s.base-1);
    lv_dropdown_set_selected(height,s.height-1);
    message("");update112=true;
}
void commit(bool erase){
    string id=selected();
    if(!canEditRack()||id.empty()||none_of(visible.begin(),visible.end(),[&](auto& r){return r.node.uuid==id;}))return;
    RackSlot s{number(rack),number(base),number(height)};
    if(!erase&&s.top()>42){message("Outside rack",true);return;}
    try{
        if(erase)unplaceRack(id);
        else{
            for(auto& [other,pos]:rackLayout())
                if(other!=id&&pos.rack==s.rack&&s.base<=pos.top()&&pos.base<=s.top()){
                    message("Position occupied",true);return;
                }
            placeRack(id,s);
        }
        message(erase?"Unassigned":"Position saved");
    }catch(const exception&){message("Rack update failed",true);}
    update112=true;
}
void refresh(){
    lv_obj_clean(grid);
    auto old=selected();
    string text;
    ids.clear();
    for(auto& r:visible){
        string item=r.node.name+"  /  "+r.node.endpoint;
        for(char& c:item)if(c=='\n'||c=='\r')c=' ';
        if(!ids.empty())text+='\n';
        text+=item;ids.push_back(r.node.uuid);
    }
    if(ids.empty())text=tr("No managed devices");
    if(text!=options){
        lv_dropdown_set_options(device,text.c_str());options=text;
    }
    auto it=find(ids.begin(),ids.end(),old);
    if(it==ids.end()){
        lv_dropdown_set_selected(device,0);
        message("");
    }else if(selected()!=old)lv_dropdown_set_selected(device,it-ids.begin());
    bool ok=true;
    try{layout=rackLayout();}catch(const exception&){layout.clear();ok=false;message("History unavailable",true);}
    if(it==ids.end()&&!ids.empty())choose();
    bool write=ok&&canEditRack()&&!ids.empty();
    for(auto o:{base,height,save})lv_obj_set_state(o,LV_STATE_DISABLED,!write);
    lv_obj_set_state(device,LV_STATE_DISABLED,ids.empty());
    lv_obj_set_state(remove,LV_STATE_DISABLED,!write||!layout.count(selected()));
    string pos=tr("Unassigned");
    if(layout.count(selected())){
        auto s=layout.at(selected());
        pos=tr("Rack")+" "+to_string(s.rack)+"   /   U"+to_string(s.base)+" - U"+to_string(s.top());
    }
    lv_label_set_text(location,!ok||ids.empty()?"-":pos.c_str());
    array<int,43> owner;owner.fill(-1);
    int used=0;
    for(size_t i=0;i<ids.size();i++){
        auto p=layout.find(ids[i]);
        if(p==layout.end()||p->second.rack!=number(rack))continue;
        for(int u=p->second.base;u<=p->second.top()&&u<=42;u++)if(u>=1){owner[u]=int(i);used++;}
    }
    string title=tr("Rack")+" "+to_string(number(rack))+"     /     "+tr("Visible units")+"   "+to_string(used)+" / 42 U";
    lv_label_set_text(countLabel,ok?title.c_str():"-");
    for(int u=42;u>=1;u--){
        int index=owner[u],x=u>21?0:335,y=((42-u)%21)*29;
        auto row=box(grid,x,y,325,27,index<0?panel:0x203851,4);
        lv_obj_set_clickable(row,true);
        label(row,7,5,"U"+to_string(u),muted);
        if(index<0){
            box(row,54,13,256,1,0x304760,0);
            if(write)lv_obj_add_event_cb(row,[](lv_event_t* e){
                lv_dropdown_set_selected(base,uintptr_t(lv_event_get_user_data(e))-1);
                message("");
            },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(u)));
            continue;
        }
        auto& r=visible[index];
        string state=r.link=="Offline"?"Offline":r.health;
        int color=hue(state=="Normal"?"OK":state);
        box(row,44,4,4,19,color,2);
        auto name=label(row,57,5,r.node.name);
        lv_obj_set_width(name,155);lv_label_set_long_mode(name,LV_LABEL_LONG_MODE_DOTS);
        label(row,220,5,tr(state),color);
        lv_obj_add_event_cb(row,[](lv_event_t* e){
            auto i=uintptr_t(lv_event_get_user_data(e));
            if(i<visible.size())detail11(visible[i].node,false);
        },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(index)));
    }
}
lv_obj_t* field(lv_obj_t* parent,int y,const char* title,int limit){
    label(parent,18,y,title,muted);
    auto o=lv_dropdown_create(parent);
    lv_obj_set_pos(o,18,y+23);lv_obj_set_size(o,284,40);style112(o);
    auto list=lv_dropdown_get_list(o);
    if(list){
        lv_obj_set_style_text_font(list,lang10::font(14),0);
        lv_obj_set_style_max_height(list,260,0);
    }
    string values;
    for(int i=1;i<=limit;i++){if(i>1)values+='\n';values+=to_string(i);}
    lv_dropdown_set_options(o,values.c_str());
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        if(lv_event_get_target(e)==device)choose();
        else{message("");update112=true;}
    },LV_EVENT_VALUE_CHANGED,nullptr);
    return o;
}
void create(){
    options.clear();ids.clear();layout.clear();
    root=box(area,0,102,1000,698,0x0a1525,0);
    countLabel=label(root,0,10,"",ink,20);
    grid=box(root,0,54,660,610,0x0a1525,0);
    auto side=box(root,680,0,320,662,panel);
    rack=field(side,20,"Rack",99);
    device=field(side,102,"Managed devices",0);
    location=label(side,18,177,"",teal);
    base=field(side,226,"Lowest unit",42);
    height=field(side,308,"Height (U)",42);
    save=lv_obj_get_parent(button(side,18,401,284,"Save position",[](lv_event_t*){commit(false);},true));
    remove=lv_obj_get_parent(button(side,18,453,284,"Remove position",[](lv_event_t*){commit(true);}));
    feedback=label(side,18,512,"",teal);
    lv_obj_set_width(feedback,284);
    auto hint=label(side,18,563,canEditRack()?"Rack hint":"Read only",muted);
    lv_obj_set_width(hint,284);
    for(auto o:{save,remove,base,height,device})lv_obj_set_style_opa(o,LV_OPA_50,LV_STATE_DISABLED);
}
}
