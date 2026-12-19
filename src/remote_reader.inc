// The lab adapter accepts only the simulator's fixed paths and example images.
namespace {
const string media08="/redfish/v1/Managers/BMC/VirtualMedia/1";
const string host08="/redfish/v1/Systems/Host";
Remote08 remote08(Client& c,const Node& node,string op,string revision){
    if(!c.lab || !verifyRoot(node,true))throw runtime_error("Lab identity changed");
    auto account=c.get("/redfish/v1/AccountService/Accounts/1");
    if(field(account.get(),"UserName")!="operator" || !available06(account.get()))
        throw runtime_error("An enabled lab administrator is required");
    auto manager=c.get("/redfish/v1/Managers/BMC");
    auto lab=prop06(prop06(manager.get(),"Oem"),"Lab");
    auto port=prop06(lab,"ConsolePort");
    auto index=node.endpoint.substr(node.endpoint.size()-1);
    if(!cJSON_IsNumber(port)||port->valueint<1024||port->valueint>65535||
       field(lab,"Media")!=media08||(index!="1"&&index!="2"))
        throw runtime_error("Unsupported model: no lab console or virtual media adapter. Try Lab BMC 01 or 02.");
    auto read=[&](){
        auto media=c.get(media08),system=c.get(host08);
        auto tag=field(media.get(),"@odata.etag");
        auto boot=prop06(system.get(),"Boot");
        if(!regex_match(tag,regex("\"[0-9]+\""))||field(system.get(),"@odata.etag")!=tag||!boot)
            throw runtime_error("Missing or inconsistent revision. Reload.");
        auto image=field(media.get(),"Image");
        if(!cJSON_IsBool(prop06(media.get(),"Inserted")) ||
           bool(cJSON_IsTrue(prop06(media.get(),"Inserted")))!=!image.empty() ||
           !cJSON_IsTrue(prop06(media.get(),"WriteProtected")))throw runtime_error("Invalid media state");
        for(string action:{"InsertMedia","EjectMedia"}){
            auto a=prop06(prop06(media.get(),"Actions"),("#VirtualMedia."+action).c_str());
            if(field(a,"target")!=media08+"/Actions/VirtualMedia."+action)throw runtime_error("Missing media action");
        }
        string mode=field(boot,"BootSourceOverrideEnabled");
        string target=field(boot,"BootSourceOverrideTarget");
        if(mode!="Disabled" && (mode!="Once" || target.empty()))throw runtime_error("Unsupported boot mode");
        if(op=="Cd"||op=="Usb"||op=="Pxe"){
            auto values=prop06(boot,"BootSourceOverrideTarget@Redfish.AllowableValues");
            bool found=false;
            cJSON* v=nullptr;
            cJSON_ArrayForEach(v,values)if(cJSON_IsString(v)&&op==v->valuestring)found=true;
            if(!found)throw runtime_error("Boot target unavailable");
        }
        return Remote08{"http://127.0.0.1:"+to_string(port->valueint)+"/"+index,image,mode=="Once"?target:"",tag};
    };
    auto before=read();
    if(op=="Reload"||op=="KVM")return before;
    if(before.revision!=revision)throw runtime_error("State changed. Reload and review.");
    string expected=before.image,boot=before.boot;
    if(op=="ISO"||op=="IMG"||op=="Eject"){
        bool eject=op=="Eject";
        if(eject==before.image.empty())throw runtime_error(eject?"No mounted media":"Eject current media first");
        expected=eject?"":op=="ISO"?"https://media.invalid/rescue.iso":"https://media.invalid/boot.img";
        string body=eject?"{}":"{\"Image\":\""+expected+"\",\"WriteProtected\":true}";
        c.request(media08+"/Actions/VirtualMedia."+(eject?"EjectMedia":"InsertMedia"),"POST",body.c_str(),false,revision);
    }else if(op=="Cd"||op=="Usb"||op=="Pxe"){
        boot=op;
        string body="{\"Boot\":{\"BootSourceOverrideEnabled\":\"Once\",\"BootSourceOverrideTarget\":\""+op+"\"}}";
        c.request(host08,"PATCH",body.c_str(),false,revision);
    }else throw runtime_error("Unsupported remote action");
    auto result=read();
    if(result.image!=expected||result.boot!=boot||result.revision==revision)
        throw runtime_error("Readback mismatch. Reload before retrying.");
    return result;
}
}
