struct DeviceQuery {
    string term,group,health;
    int column=-1;
    bool descending=false;
};
DeviceQuery query112;
lv_obj_t *tools112,*search112,*group112,*health112,*reset112;
vector<string> folders;
const char* states112[]={"Normal","Warning","Critical","Unknown"};
bool typing112=false,update112=false;
string fold112(string s){
    for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
bool satisfies112(const Summary& r){
    auto& q=query112;
    if(!q.group.empty()&&r.group!=q.group&&r.group.rfind(q.group+"/",0)!=0)return false;
    if(!q.health.empty()&&r.health!=q.health)return false;
    if(q.term.empty())return true;
    auto needle=fold112(q.term);
    return fold112(r.node.name).find(needle)!=string::npos||
           fold112(r.node.endpoint).find(needle)!=string::npos||
           fold112(r.node.uuid).find(needle)!=string::npos;
}
// \u6578\u5b57\u7247\u6bb5\u6309\u6578\u503c\u6392\u5e8f\uff0c\u907f\u514d\u4f4d\u5740\u5c3e\u78bc 10 \u6392\u5728 2 \u4e4b\u524d\u3002
int natural112(const string& a,const string& b){
    size_t i=0,j=0;
    auto digit=[](char c){return c>='0'&&c<='9';};
    while(i<a.size()&&j<b.size()){
        if(digit(a[i])&&digit(b[j])){
            size_t x=i,y=j;
            while(i<a.size()&&digit(a[i]))i++;
            while(j<b.size()&&digit(b[j]))j++;
            while(x<i&&a[x]=='0')x++;
            while(y<j&&b[y]=='0')y++;
            if(i-x!=j-y)return i-x<j-y?-1:1;
            int result=a.compare(x,i-x,b,y,j-y);
            if(result)return result;
        }else{
            auto l=tolower((unsigned char)a[i++]),r=tolower((unsigned char)b[j++]);
            if(l!=r)return l-r;
        }
    }
    return (i<a.size())-(j<b.size());
}
const string& keyFor112(const Summary& r){
    switch(query112.column){
        case 0:return r.node.name;
        case 1:return r.node.endpoint;
        case 2:return r.power;
        case 3:return r.health;
        case 4:return r.cpu;
        case 5:return r.fan;
        default:return r.fw;
    }
}
bool less112(const Summary& a,const Summary& b){
    const auto& x=keyFor112(a);const auto& y=keyFor112(b);
    auto missing=[](const string& s){return s.empty()||s=="-"||s=="Unknown";};
    if(missing(x)!=missing(y))return !missing(x);
    int cmp=0;
    if(query112.column==4||query112.column==5){
        double v=strtod(x.c_str(),nullptr),w=strtod(y.c_str(),nullptr);
        cmp=(v>w)-(v<w);
    }else if(query112.column==3){
        auto rank=[](const string& s){return s=="Critical"?0:s=="Warning"?1:2;};
        cmp=rank(x)-rank(y);
    }else cmp=natural112(x,y);
    if(!cmp)return a.node.uuid<b.node.uuid;
    return query112.descending?cmp>0:cmp<0;
}
void change112(){
    page=0;picked.clear();update112=true;
}
void resetQuery112(){
    query112={};filter=0;typing112=false;
    lv_textarea_set_text(search112,"");
    lv_dropdown_set_selected(group112,0);lv_dropdown_set_selected(health112,0);
    change112();
}
void clearSearch112(){
    lv_textarea_set_text(search112,"");
    // With a length limit LVGL emits changes per inserted character, none for empty text.
    query112.term.clear();change112();
}
void key112(const SDL_Event& e){
    if(view!=InventoryView||!typing112)return;
    if(e.type==SDL_TEXTINPUT)lv_textarea_add_text(search112,e.text.text);
    if(e.type!=SDL_KEYDOWN)return;
    switch(e.key.keysym.sym){
        case SDLK_BACKSPACE:lv_textarea_delete_char(search112);break;
        case SDLK_DELETE:lv_textarea_delete_char_forward(search112);break;
        case SDLK_LEFT:lv_textarea_cursor_left(search112);break;
        case SDLK_RIGHT:lv_textarea_cursor_right(search112);break;
        case SDLK_RETURN:typing112=false;break;
        case SDLK_ESCAPE:clearSearch112();typing112=false;break;
        case SDLK_a:if(e.key.keysym.mod&KMOD_CTRL)clearSearch112();break;
        case SDLK_v:if(e.key.keysym.mod&KMOD_CTRL){
            auto p=SDL_GetClipboardText();
            if(p){string v=p;SDL_free(p);v=v.substr(0,v.find_first_of("\r\n"));lv_textarea_add_text(search112,v.c_str());}
        }break;
    }
}
void style112(lv_obj_t* o){
    lv_obj_set_style_bg_color(o,lv_color_hex(prefs::color(panel)),0);
    lv_obj_set_style_text_color(o,lv_color_hex(prefs::color(ink)),0);
    lv_obj_set_style_text_font(o,lang10::font(14),0);
    lv_obj_set_style_border_color(o,lv_color_hex(0x36546c),0);
    lv_obj_set_style_border_width(o,1,0);
    lv_obj_set_style_radius(o,8,0);
}
void toolsCreate112(){
    tools112=box(area,0,225,1000,51,0x0a1525,0);
    search112=lv_textarea_create(tools112);lv_textarea_set_one_line(search112,true);
    lv_textarea_set_max_length(search112,128);lv_obj_set_size(search112,367,42);
    lv_obj_set_pos(search112,0,4);style112(search112);
    lv_obj_set_style_text_color(search112,lv_color_hex(prefs::color(muted)),LV_PART_TEXTAREA_PLACEHOLDER);
    lv_textarea_set_placeholder_text(search112,tr("IP / Hostname / UUID").c_str());
    lv_textarea_set_text(search112,query112.term.c_str());
    lv_obj_add_event_cb(search112,[](lv_event_t*){typing112=true;},LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(search112,[](lv_event_t*){
        query112.term=lv_textarea_get_text(search112);change112();
    },LV_EVENT_VALUE_CHANGED,nullptr);
    group112=lv_dropdown_create(tools112);health112=lv_dropdown_create(tools112);
    folders.clear();
    for(auto o:{group112,health112}){
        lv_obj_set_pos(o,o==group112?380:662,4);lv_obj_set_size(o,o==group112?268:194,42);
        style112(o);if(auto list=lv_dropdown_get_list(o))lv_obj_set_style_text_font(list,lang10::font(14),0);
        lv_obj_add_event_cb(o,[](lv_event_t*){typing112=false;},LV_EVENT_CLICKED,nullptr);
        lv_obj_add_event_cb(o,[](lv_event_t* e){
            auto dd=static_cast<lv_obj_t*>(lv_event_get_current_target(e));
            auto n=lv_dropdown_get_selected(dd);
            if(dd==group112)query112.group=n<folders.size()?folders[n]:"";
            else{
                query112.health=n&&n<=4?states112[n-1]:"";
                if(filter>=3)filter=0;
            }
            change112();
        },LV_EVENT_VALUE_CHANGED,nullptr);
    }
    string health=tr("All health states");
    for(auto state:states112)health+="\n"+tr(state);
    lv_dropdown_set_options(health112,health.c_str());
    reset112=button(tools112,869,4,131,"Reset",[](lv_event_t*){resetQuery112();});
}
void groupOptions112(const vector<Summary>& all){
    vector<string> options{""};
    for(auto& r:all){
        if(!access09::pathOK(r.group))continue;
        string folder=r.group;
        while(!folder.empty()){
            options.push_back(folder);
            auto pos=folder.rfind('/');
            if(pos==string::npos)break;
            folder.resize(pos);
        }
    }
    sort(options.begin(),options.end());
    options.erase(unique(options.begin(),options.end()),options.end());
    if(options!=folders){
        folders=move(options);string text=tr("All groups");
        for(size_t i=1;i<folders.size();i++)text+="\n"+folders[i];
        lv_dropdown_set_options(group112,text.c_str());
    }
    auto found=find(folders.begin(),folders.end(),query112.group);
    if(found==folders.end()){query112.group.clear();picked.clear();page=0;}
    lv_dropdown_set_selected(group112,found==folders.end()?0:int(found-folders.begin()));
    int health=filter>=3?filter-1:0;
    for(int i=0;i<4;i++)if(query112.health==states112[i])health=i+1;
    lv_dropdown_set_selected(health112,health);
}
void sortable112(int j,int x,int w,const char* title){
    auto o=box(head,x,0,w,42,0x1c324a,0);
    bool selected=query112.column==j;
    cell(o,0,w-16,tr(title),selected?teal:muted);
    label(o,w-16,12,selected&&query112.descending?LV_SYMBOL_DOWN:LV_SYMBOL_UP,selected?teal:0x52728a);
    lv_obj_set_clickable(o,true);
    lv_obj_add_event_cb(o,[](lv_event_t* e){
        int k=int(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
        query112.descending=query112.column==k&&!query112.descending;
        query112.column=k;page=0;typing112=false;update112=true;
    },LV_EVENT_CLICKED,reinterpret_cast<void*>(uintptr_t(j)));
}
