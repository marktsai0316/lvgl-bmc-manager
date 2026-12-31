// 測試用：檢查畫面上的文字與底色在深色與淺色主題是否都有足夠的對比。
inline double luminance(int c){
    auto part=[](int v){double s=v/255.0;return s<=0.04045?s/12.92:pow((s+0.055)/1.055,2.4);};
    return 0.2126*part(c>>16&255)+0.7152*part(c>>8&255)+0.0722*part(c&255);
}
inline double contrastOf(int a,int b){
    double x=luminance(a),y=luminance(b);
    return (max(x,y)+0.05)/(min(x,y)+0.05);
}
inline int hexOf(lv_color_t c){return c.red<<16|c.green<<8|c.blue;}
// 一般文字至少 4.5，20 級以上的大字至少 3。停用、半透明與只有圖示的文字不檢查。
inline void lowContrast(lv_obj_t* o,int ground,string& out){
    if(lv_obj_is_hidden(o)||lv_obj_has_state(o,LV_STATE_DISABLED))return;
    if(lv_obj_get_style_bg_opa(o,LV_PART_MAIN)==LV_OPA_COVER)ground=hexOf(lv_obj_get_style_bg_color(o,LV_PART_MAIN));
    string text;
    if(lv_obj_check_type(o,&lv_label_class))text=lv_label_get_text(o);
    else if(lv_obj_check_type(o,&lv_dropdown_class))text="dropdown";
    bool words=any_of(text.begin(),text.end(),[](unsigned char c){return isalnum(c);})||(text.size()&&(unsigned char)(text[0])>=0xe3&&(unsigned char)(text[0])<0xee);
    if(words&&lv_obj_get_style_text_opa(o,LV_PART_MAIN)==LV_OPA_COVER){
        int ink=hexOf(lv_obj_get_style_text_color(o,LV_PART_MAIN));
        double need=lv_font_get_line_height(lv_obj_get_style_text_font(o,LV_PART_MAIN))>=28?3:4.5;
        for(bool light:{false,true}){
            if(!light&&prefs::saved[prefs::Theme])continue;
            bool map=light&&!prefs::saved[prefs::Theme];
            int a=map?prefs::lightColor(ink):ink,b=map?prefs::lightColor(ground):ground;
            double value=contrastOf(a,b);
            if(value>=need)continue;
            char line[96];snprintf(line,sizeof line," %.2f %06x on %06x ",value,a,b);
            out+=(light?"light":"dark")+string(line)+text.substr(0,40)+"\n";
        }
    }
    for(uint32_t n=0;n<lv_obj_get_child_count(o);n++){
        auto child=lv_obj_get_child(o,n);
        int under=ground;
        // 同層較早畫出的色塊，例如選取列，也可能是文字的底色。
        lv_area_t at;lv_obj_get_coords(child,&at);
        int x=(at.x1+at.x2)/2,y=(at.y1+at.y2)/2;
        for(uint32_t k=0;k<n;k++){
            auto other=lv_obj_get_child(o,k);
            lv_area_t a;lv_obj_get_coords(other,&a);
            if(!lv_obj_is_hidden(other)&&lv_obj_get_style_bg_opa(other,LV_PART_MAIN)==LV_OPA_COVER&&x>=a.x1&&x<=a.x2&&y>=a.y1&&y<=a.y2)
                under=hexOf(lv_obj_get_style_bg_color(other,LV_PART_MAIN));
        }
        lowContrast(child,under,out);
    }
}
inline string lowContrast(lv_obj_t* root){
    lv_obj_update_layout(root);
    auto back=root;
    while(lv_obj_get_style_bg_opa(back,LV_PART_MAIN)!=LV_OPA_COVER&&lv_obj_get_parent(back))back=lv_obj_get_parent(back);
    string out;lowContrast(root,hexOf(lv_obj_get_style_bg_color(back,LV_PART_MAIN)),out);return out;
}
