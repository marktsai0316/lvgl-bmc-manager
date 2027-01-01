void boot113(){
    check06();
    if(!scope.lab){check08(target06);remotePanel=RemotePanel{};navigate04(7);return;}
    if(!devices.at(target06.uuid).remote)throw runtime_error("Boot once requires a supported lab device");
    remotePanel=RemotePanel{};remotePanel.configurationTarget=target06;navigate04(7);
}
