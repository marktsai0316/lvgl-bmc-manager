// 可拖曳的清單捲軸。以整列捲動，由 changed 重畫看得到的列。同一頁有兩份清單時各用一個編號，狀態互不影響。
template<int> struct ScrollBar {
static inline lv_obj_t *track=nullptr,*thumb=nullptr;
static inline int top=0,total=0,shown=0,length=0,size=0,grab=0;
static inline bool held=false;
static inline bool events=false; // 事件頁或稽核頁正在使用捲軸，主畫面的清單要延後重畫
static inline function<void()> changed;
static int last(){return max(0,total-shown);}
static void place(){if(thumb)lv_obj_set_y(thumb,last()?(length-size)*top/last():0);}
static void move(int to){
    to=clamp(to,0,last());
    if(to==top)return;
    top=to;place();
    if(changed)changed();
}
// 讓指定的列進入可見範圍，不重畫。
static void reveal(int row){
    if(row<top)top=row;
    if(row>=top+shown)top=row-shown+1;
    top=clamp(top,0,last());
}
static void create(lv_obj_t* parent,int x,int y,int height,int count,int visibleRows,function<void()> redraw){
    track=thumb=nullptr;held=false;
    total=count;shown=visibleRows;length=height;changed=redraw;
    top=clamp(top,0,last());
    if(!last())return;
    size=max(36,length*shown/total);
    track=box(parent,x,y,8,length,0x203851,4);
    thumb=box(track,0,0,8,size,teal,4);
    lv_obj_set_clickable(thumb,false);
    lv_obj_set_clickable(track,true);
    lv_obj_set_ext_click_area(track,5);
    lv_obj_add_event_cb(track,[](lv_event_t* e){
        auto code=lv_event_get_code(e);
        if(code==LV_EVENT_RELEASED||code==LV_EVENT_PRESS_LOST||code==LV_EVENT_DELETE){held=false;return;}
        if(code!=LV_EVENT_PRESSED&&code!=LV_EVENT_PRESSING)return;
        lv_point_t p;lv_indev_get_point(lv_indev_active(),&p);
        lv_area_t bar,knob;
        lv_obj_get_coords(track,&bar);lv_obj_get_coords(thumb,&knob);
        if(code==LV_EVENT_PRESSED){
            held=true;
            // 按在滑塊外時，滑塊中心移到游標位置。
            grab=p.y>=knob.y1&&p.y<=knob.y2?p.y-knob.y1:size/2;
        }
        int room=length-size;
        move((clamp(int(p.y-bar.y1)-grab,0,room)*last()+room/2)/room);
    },LV_EVENT_ALL,nullptr);
    place();
}
};
using listBar=ScrollBar<0>;
using groupBar=ScrollBar<1>; // 群組頁的既有群組
