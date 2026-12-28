// 組字中的文字顯示在游標處，選字清單由輸入法顯示在欄位旁。
string imeText;
namespace imeView {
lv_obj_t* bar=nullptr;
string drawn;
int drawnX=0,drawnY=0;
void clear(){if(bar)lv_obj_delete(bar);bar=nullptr;}
void place(int x,int y,int h){
    static SDL_Rect last{};
    SDL_Rect r{x,y,1,h};
    if(!SDL_WasInit(SDL_INIT_VIDEO)||!memcmp(&r,&last,sizeof r))return;
    last=r;SDL_SetTextInputRect(&r);
}
void update(lv_obj_t* field,const string& text){
    if(!field){clear();return;}
    lv_obj_update_layout(field);
    auto content=lv_textarea_get_label(field);
    lv_point_t caret,size;
    lv_area_t line,frame;
    lv_label_get_letter_pos(content,lv_textarea_get_cursor_pos(field),&caret);
    lv_obj_get_coords(content,&line);lv_obj_get_coords(field,&frame);
    auto font=lang10::font(14);
    int h=lv_font_get_line_height(font),left=frame.x1+8,right=frame.x2-8;
    int x=clamp(int(line.x1+caret.x),left,right),y=line.y1+caret.y;
    // 主迴圈每次都會呼叫，內容與位置沒變時不重建。
    if(bar&&text==drawn&&x==drawnX&&y==drawnY)return;
    drawn=text;drawnX=x;drawnY=y;
    clear();
    if(!text.empty()){
        lv_text_get_size(&size,text.c_str(),font,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        // 太長時往左延伸，仍放不下則顯示最後輸入的部分。空白欄位時蓋住提示文字。
        int w=min(int(size.x)+6,right-left);
        x=min(x,right-w);
        if(!*lv_textarea_get_text(field))w=right-x;
        bar=box(lv_layer_sys(),x,y,w,h,0x204659,3);
        lv_obj_set_clickable(bar,false);
        auto t=label(bar,min(3,w-3-int(size.x)),0,text);
        lv_obj_set_style_text_decor(t,LV_TEXT_DECOR_UNDERLINE,0);
        x=min(x+int(size.x),right);
    }
    place(x,y,h);
}
}
