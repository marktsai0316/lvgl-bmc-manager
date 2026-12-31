lv_obj_t *about10=nullptr,*feedback10=nullptr;
string info10(){
    SDL_version v{};
    SDL_GetVersion(&v);
    ostringstream out;
    out<<"BMC Manager   " APP_VERSION "\n"<<tr("Build date")<<"   " APP_DATE
       <<"\n"<<tr("Git commit")<<"   " APP_REV "\n"<<tr("Platform")<<"   "<<SDL_GetPlatform()
       <<" / "<<sizeof(void*)*8<<" bit\n"<<tr("Developer")<<"   Mark Tsai\n"
       <<tr("License")<<"   "<<tr("Not specified")<<"\n\nLVGL "<<LVGL_VERSION_MAJOR<<"."
       <<LVGL_VERSION_MINOR<<"."<<LVGL_VERSION_PATCH<<"    SDL "<<int(v.major)<<"."<<int(v.minor)
       <<"."<<int(v.patch)<<"    cJSON "<<cJSON_Version()<<"\n"<<OpenSSL_version(0);
    return out.str();
}
void browse10(string url){
    if(SDL_OpenURL(url.c_str()))lv_label_set_text(feedback10,tr("Cannot open link").c_str());
}
void local10(const char* file){
    auto path=lang10::base()/file;
    error_code ec;
    if(!filesystem::exists(path,ec)){
        lv_label_set_text(feedback10,tr("Available in the Windows package").c_str());
        return;
    }
    string url="file://";
    for(unsigned char c:path.generic_u8string()){
        if(isalnum(c)||strchr("/:-_.",c))url+=char(c);
        else{char hex[4];snprintf(hex,sizeof hex,"%%%02X",unsigned(c));url+=hex;}
    }
    browse10(url);
}

namespace about {
const char* sections[]={"Overview","System information","Components","License","SBOM","Updates"};
lv_obj_t *body,*closeButton,*nav[6];
int current;
#include "app_pixels.h"
static_assert(sizeof(appPixels)==64*64*4);
void chip(lv_obj_t* p,int x,int y){
    static const lv_image_dsc_t icon=[]{
        lv_image_dsc_t image{};
        image.header.magic=LV_IMAGE_HEADER_MAGIC;
        image.header.cf=LV_COLOR_FORMAT_ARGB8888;
        image.header.w=image.header.h=64;
        image.header.stride=64*4;
        image.data_size=sizeof(appPixels);
        image.data=appPixels;
        return image;
    }();
    auto obj=lv_image_create(p);
    lv_image_set_src(obj,&icon);
    lv_obj_set_pos(obj,x,y);
}
void setWindowIcon(SDL_Window* window){
    auto surface=SDL_CreateRGBSurfaceWithFormatFrom(appPixels,64,64,32,64*4,SDL_PIXELFORMAT_BGRA32);
    if(surface){
        SDL_SetWindowIcon(window,surface);
        SDL_FreeSurface(surface);
    }
}
void row(int y,const char* name,string value){
    box(body,0,y+39,662,1,0x254058,0);
    label(body,2,y+10,name,muted);
    label(body,225,y+10,value);
}
void badge(int x,int y,int w,string text){
    auto b=box(body,x,y,w,30,0x193d49,15);
    lv_obj_center(label(b,0,0,text,teal));
}
string arch(){
#if defined(__aarch64__) || defined(_M_ARM64)
    return "ARM64";
#elif defined(__x86_64__) || defined(_M_X64)
    return "x64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#else
    return to_string(sizeof(void*)*8)+" bit";
#endif
}
void inventory(){
    label(body,0,74,tr("Package hashes")+"   /   SHA-256",muted);
    button(body,490,62,170,"Open file",[](lv_event_t*){local10("sbom.cdx.json");});
    auto list=box(body,0,114,664,320,0x0e1d30);
    lv_obj_set_scrollable(list,true);
    lv_obj_set_scroll_dir(list,LV_DIR_VER);
    lv_obj_set_style_bg_color(list,lv_color_hex(prefs::color(teal)),LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list,LV_OPA_COVER,LV_PART_SCROLLBAR);
    lv_obj_set_style_width(list,4,LV_PART_SCROLLBAR);
    ifstream in(lang10::base()/"sbom.cdx.json",ios::binary|ios::ate);
    int y=12;
    if(in&&in.tellg()>0&&in.tellg()<1024*1024){
        string raw(size_t(in.tellg()),0);
        in.seekg(0);in.read(raw.data(),raw.size());
        unique_ptr<cJSON,decltype(&cJSON_Delete)> doc(cJSON_Parse(raw.c_str()),cJSON_Delete);
        auto items=cJSON_GetObjectItemCaseSensitive(doc.get(),"components");
        cJSON *item,*hash;
        cJSON_ArrayForEach(item,items){
            if(y>12000)break;
            auto name=cJSON_GetObjectItemCaseSensitive(item,"name");
            if(!cJSON_IsString(name))continue;
            label(list,14,y,string(name->valuestring),teal);y+=24;
            cJSON_ArrayForEach(hash,cJSON_GetObjectItemCaseSensitive(item,"hashes")){
                auto alg=cJSON_GetObjectItemCaseSensitive(hash,"alg");
                auto value=cJSON_GetObjectItemCaseSensitive(hash,"content");
                if(!cJSON_IsString(alg)||string(alg->valuestring)!="SHA-256"||!cJSON_IsString(value))continue;
                string h=value->valuestring;
                if(h.size()!=64||h.find_first_not_of("abcdefABCDEF0123456789")!=string::npos)continue;
                label(list,14,y,h.substr(0,32)+"\n"+h.substr(32));y+=42;
                break;
            }
            y+=8;
        }
    }
    if(y==12)label(list,14,y,"Inventory unavailable",muted);
}
void displayPage(int index){
    current=index;
    lv_obj_clean(body);
    lv_label_set_text(feedback10,"");
    for(int i=0;i<6;i++){
        lv_obj_set_style_bg_color(nav[i],lv_color_hex(prefs::color(i==index?0x193d49:0x101f32)),0);
        lv_obj_set_style_text_color(lv_obj_get_child(nav[i],0),lv_color_hex(prefs::color(i==index?teal:muted)),0);
    }
    label(body,0,4,sections[index],ink,28);
    switch(index){
    case 0:
        chip(body,0,67);
        label(body,84,69,"BMC Manager",ink,28);
        label(body,84,108,"Server management",muted);
        badge(438,82,222,tr("Development build"));
        row(165,"Version",APP_VERSION);
        row(211,"Build date",APP_DATE);
        row(257,"Git commit",APP_REV);
        row(303,"Developer","Mark Tsai");
        row(349,"License",tr("Not specified"));
        label(body,0,418,"Copyright (c) 2026 Mark Tsai",muted);
        break;
    case 1:
        row(76,"Platform",SDL_GetPlatform());
        row(126,"Architecture",arch());
        row(176,"Logical CPUs",to_string(SDL_GetCPUCount()));
        row(226,"System memory",to_string(SDL_GetSystemRAM())+" MB");
        row(276,"Language",lang10::code);
        break;
    case 2:{
        SDL_version v{};SDL_GetVersion(&v);
        row(72,"LVGL",to_string(LVGL_VERSION_MAJOR)+"."+to_string(LVGL_VERSION_MINOR)+"."+to_string(LVGL_VERSION_PATCH));
        row(120,"SDL",to_string(v.major)+"."+to_string(v.minor)+"."+to_string(v.patch));
        row(168,"cJSON",cJSON_Version());
        row(216,"OpenSSL",OpenSSL_version(0));
        row(320,"CVE Check",tr("Not enabled"));
        break;
    }
    case 3:
        row(72,"Application","BMC Manager");
        row(120,"License",tr("Not specified"));
        label(body,0,225,"Included licenses",teal,20);
        button(body,0,280,265,"Third-party licenses",[](lv_event_t*){local10("licenses");});
        break;
    case 4:inventory();break;
    case 5:
        row(70,"Version",APP_VERSION);
        label(body,0,173,"Release history",teal,20);
        label(body,0,218,"Opens GitHub Releases in your browser.",ink);
        label(body,0,249,"No automatic downloads",muted);
        button(body,0,304,160,"GitHub",[](lv_event_t*){browse10("https://github.com/marktsai0316/lvgl-bmc-manager");});
        break;
    }
}
void close(lv_event_t*){
    lv_obj_delete_async(about10);about10=feedback10=nullptr;
}
}
void openAbout10(bool language){
    if(about10)return;
    using namespace about;
    about10=box(lv_screen_active(),0,0,lv_pct(100),lv_pct(100),0x040b15,0);
    lv_obj_set_style_bg_opa(about10,LV_OPA_80,0);
    lv_obj_set_clickable(about10,true);
    auto p=box(about10,0,0,language?640:960,language?460:640,panel,16);
    lv_obj_center(p);
    if(language){
        label(p,36,32,tr("Language")+"   /   "+lang10::code,teal,28);
        for(int i=0;i<=int(lang10::codes.size());i++){
            const char* id=i?lang10::codes[i-1].c_str():"auto";
            auto t=button(p,36+i%2*290,106+i/2*60,274,i?lang10::names[i-1]:"System",[](lv_event_t*){},lang10::choice==id);
            lv_obj_add_event_cb(lv_obj_get_parent(t),[](lv_event_t* e){
                lang10::pending=static_cast<const char*>(lv_event_get_user_data(e));
            },LV_EVENT_CLICKED,const_cast<char*>(id));
        }
        feedback10=label(p,36,386,"",teal);
        closeButton=lv_obj_get_parent(button(p,440,374,160,"Close",about::close));
        return;
    }
    auto rail=box(p,0,0,224,640,0x101f32,0);
    label(rail,26,40,"About",teal,20);
    label(rail,26,82,"BMC Manager",muted);
    for(int n=0;n<6;n++){
        auto text=button(rail,12,143+n*56,200,sections[n],[](lv_event_t* e){
            for(int i=0;i<6;i++)if(lv_event_get_current_target(e)==about::nav[i])about::displayPage(i);
        });
        lv_obj_align(text,LV_ALIGN_LEFT_MID,14,0);
        nav[n]=lv_obj_get_parent(text);
    }
    label(rail,26,578,"v" APP_VERSION,muted);
    body=box(p,260,38,668,450,panel,0);
    feedback10=label(p,260,502,"",teal);
    box(p,260,537,662,1,0x274056,0);
    button(p,260,566,232,"Copy information",[](lv_event_t*){
        lv_label_set_text(feedback10,tr(SDL_SetClipboardText(info10().c_str())?"Copy failed":"Copied").c_str());
    });
    button(p,510,566,224,"Check for updates",[](lv_event_t*){browse10("https://github.com/marktsai0316/lvgl-bmc-manager/releases");});
    closeButton=lv_obj_get_parent(button(p,754,566,168,"Close",about::close,true));
    displayPage(0);
}
