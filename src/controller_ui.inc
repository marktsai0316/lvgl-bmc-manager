// 控制器總覽。內容取自上次登入時讀到的 Manager 資源，未提供的欄位顯示「-」。
void controllerRows(lv_obj_t* parent,const Device* d){
    lv_obj_clean(parent);
    if(!d){
        label(parent,0,0,"Unassigned",ink,20);
        auto hint=label(parent,0,44,"Sign in to read the controller details.",muted);
        lv_obj_set_width(hint,lv_pct(100));
        return;
    }
    bool older=d->manager.type.empty()&&d->manager.name.empty()&&d->manager.uuid.empty();
    label(parent,0,0,older?"Managed   /   Sign in again to read all fields":"Managed   /   Last successful read",muted);
    const pair<const char*,string> fields[]={{"Manager type",d->manager.type},{"Manager name",d->manager.name},
        {"Manager UUID",d->manager.uuid},{"Model",d->model},{"Firmware",d->firmware},{"Health",d->health}};
    int y=42;
    for(auto& f:fields){
        label(parent,0,y,f.first,muted);
        auto value=label(parent,132,y,f.second.empty()?string("-"):f.second,ink,14);
        lv_label_set_long_mode(value,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(value,358,22);
        y+=38;
    }
}
