void configure113(){
    if(pending.valid()||!devices.count(selected.uuid)||!permitted09('c',selected.uuid))return;
    auto& d=devices.at(selected.uuid);
    if(d.node.endpoint!=selected.endpoint||!d.configure){
        lv_label_set_text(note,tr("Sign in to this device first.").c_str());return;
    }
    Target t{selected.uuid,selected.endpoint,d.user};
    if(!checkTarget(t).empty()){lv_label_set_text(note,tr("Sign in again.").c_str());return;}
    closeDetail();open06();target06=t;
    try{load06(0);}catch(const exception& e){powerMessage=e.what();}
}
void boot113(){
    check06();
    if(!scope.lab){check08(target06);remotePanel=RemotePanel{};navigate04(7);return;}
    if(!devices.at(target06.uuid).remote)throw runtime_error("Boot once requires a supported lab device");
    remotePanel=RemotePanel{};remotePanel.configurationTarget=target06;navigate04(7);
}
