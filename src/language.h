#pragma once
#include <SDL.h>
#include <lvgl.h>
#include "cJSON.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <algorithm>
#include <array>
namespace lang10 {
using namespace std;
inline const vector<string> codes={"en-US","zh-TW","zh-CN","ja-JP","ko-KR","fr-FR"};
inline const vector<string> names={"English","Chinese (TW)","Chinese (CN)","Japanese","Korean","French"};
inline string code="en-US",choice="auto",pending;
inline filesystem::path pref;
inline map<string,string> words;
inline filesystem::path base(){
    auto p=SDL_GetBasePath();
    auto path=filesystem::u8path(p?p:"./");
    SDL_free(p);return path;
}
inline string detect(string s){
    replace(s.begin(),s.end(),'_','-');
    for(auto& c:s)c=char(tolower((unsigned char)c));
    if(s.rfind("zh",0)==0)return s.find("-tw")!=string::npos||s.find("-hk")!=string::npos||
        s.find("-mo")!=string::npos||s.find("hant")!=string::npos?"zh-TW":"zh-CN";
    if(s.rfind("ja",0)==0)return "ja-JP";
    if(s.rfind("ko",0)==0)return "ko-KR";
    if(s=="fr"||s.rfind("fr-",0)==0)return "fr-FR";
    return "en-US";
}
inline string systemCode(){
    auto p=SDL_GetPreferredLocales();
    string s=p&&p->language?p->language:"en";
    if(p&&p->country)s+="-"+string(p->country);
    SDL_free(p);return detect(s);
}
inline string tr(const string& s){
    auto i=words.find(s);return i==words.end()?s:i->second;
}
// 嚴重度與狀態。OK 在語言檔是按鈕文字，這裡保留原文。
inline string level(const string& s){return s=="OK"?s:tr(s);}
// 帶有數值或原因的訊息。原文保持英文供稽核與比對，顯示時才翻譯認得的部分，其餘照原樣。
inline string say(const string& s){
    auto exact=words.find(s);
    if(exact!=words.end())return exact->second;
    auto cut=s.find("   ");
    if(cut!=string::npos){
        auto next=s.find_first_not_of(' ',cut);
        return next==string::npos?s:say(s.substr(0,cut))+s.substr(cut,next-cut)+say(s.substr(next));
    }
    cut=s.find("; ");
    if(cut!=string::npos)return say(s.substr(0,cut))+"; "+say(s.substr(cut+2));
    cut=s.find(": ");
    if(cut!=string::npos){
        auto start=words.find(s.substr(0,cut+2));
        if(start!=words.end())return start->second+say(s.substr(cut+2));
    }
    for(const string start:{"Verified ","version is still ","version is ","timeout at ","unreachable at ","pending "}){
        auto known=words.find(start);
        if(s.rfind(start,0)==0&&known!=words.end())return known->second+s.substr(start.size());
    }
    // 數字以 # 查詢，再依序填回。
    string pattern;vector<string> numbers;
    for(size_t i=0;i<s.size();){
        size_t end=i;
        while(end<s.size()&&s[end]>='0'&&s[end]<='9')end++;
        if(end==i){pattern+=s[i++];continue;}
        pattern+='#';numbers.push_back(s.substr(i,end-i));i=end;
    }
    auto known=numbers.empty()?words.end():words.find(pattern);
    if(known==words.end())return s;
    string out;size_t n=0;
    for(char c:known->second)if(c=='#'&&n<numbers.size())out+=numbers[n++];else out+=c;
    return out;
}
inline string tail(string s,size_t n){
    size_t i=s.size();
    while(i&&n--){--i;while(i&&((unsigned char)s[i]&192)==128)--i;}
    return i?"..."+s.substr(i):s;
}
inline size_t length(const string& s){
    return size_t(count_if(s.begin(),s.end(),[](char c){return ((unsigned char)c&192)!=128;}));
}
// 依字元數截短，不切斷 UTF-8 字元。
inline string clip(const string& s,size_t n){
    size_t i=0;
    while(i<s.size()&&n--){++i;while(i<s.size()&&((unsigned char)s[i]&192)==128)++i;}
    return s.substr(0,i);
}
inline void eraseLast(string& s){
    if(s.empty())return;
    size_t i=s.size()-1;
    while(i&&((unsigned char)s[i]&192)==128)--i;
    s.resize(i);
}
// LVGL places fallback glyphs on the Latin baseline. CJK glyphs are taller, so
// they are moved down by user_data pixels to stay inside the line. LVGL skips
// lines outside the redrawn area, so anything above the line can be cut off.
inline decltype(lv_font_t::get_glyph_dsc) ttfGlyph=nullptr;
inline bool shiftedGlyph(const lv_font_t* f,lv_font_glyph_dsc_t* d,uint32_t c,uint32_t next){
    if(!ttfGlyph(f,d,c,next))return false;
    if(d->box_h)d->ofs_y-=int(reinterpret_cast<intptr_t>(f->user_data));
    return true;
}
// Height above and below the baseline, measured on tall sample glyphs.
inline pair<int,int> inkHeight(const lv_font_t* f){
    int up=0,down=0;
    for(uint32_t c:{0x570B,0x8B66,0x96FB,0x30B0,0xAC00}){
        lv_font_glyph_dsc_t d{};
        if(!f->get_glyph_dsc(f,&d,c,0)||!d.box_h)continue;
        up=max(up,d.box_h+d.ofs_y);
        down=max(down,-d.ofs_y-1); // Tiny TTF adds one empty row below each glyph.
    }
    return {up,down};
}
// Extends the line downwards only, so Latin text keeps its position.
inline void growLine(lv_font_t& latin,int rows){
    if(rows>0){latin.line_height+=rows;latin.base_line+=rows;}
}
inline void centerFallback(lv_font_t& latin,lv_font_t* cjk){
    auto [up,down]=inkHeight(cjk);
    if(!up)return;
    growLine(latin,up+down-latin.line_height);
    int top=(latin.line_height-up-down+1)/2;
    int shift=top+up-(latin.line_height-latin.base_line);
    if(shift<=0)return;
    ttfGlyph=cjk->get_glyph_dsc;
    cjk->user_data=reinterpret_cast<void*>(intptr_t(shift));
    cjk->get_glyph_dsc=shiftedGlyph;
}
struct Fonts {
    string data;
    array<lv_font_t,4> primary;
    array<lv_font_t*,3> fallback{};
    string accentData;
    array<lv_font_t*,4> accent{};
    ~Fonts(){
        for(auto f:fallback)if(f)lv_tiny_ttf_destroy(f);
        for(auto f:accent)if(f)lv_tiny_ttf_destroy(f);
    }
    // 內建字型沒有重音字母。以同一字型的完整版補上，再接中日韓字型。
    bool loadAccents(){
        ifstream in(base()/"resources"/"fonts"/"Montserrat-Medium.ttf",ios::binary);
        accentData.assign((istreambuf_iterator<char>(in)),{});
        if(accentData.size()<1024)return false;
        const int sizes[]={14,20,28,16};
        for(int i=0;i<4;i++){
            accent[i]=lv_tiny_ttf_create_data(accentData.data(),accentData.size(),sizes[i]);
            if(!accent[i])return false;
            accent[i]->fallback=primary[i].fallback;
            primary[i].fallback=accent[i];
        }
        return true;
    }
    bool load(const string& locale){
        bool cjk=loadCjk(locale);
        return locale=="fr-FR"?loadAccents():cjk;
    }
    bool loadCjk(const string& locale){
        primary={lv_font_montserrat_14,lv_font_montserrat_20,lv_font_montserrat_28,lv_font_montserrat_16};
        string region=locale=="ko-KR"?"KR":locale=="ja-JP"?"JP":locale=="zh-CN"?"SC":"TC";
        vector<filesystem::path> paths;
#ifdef _WIN32
        filesystem::path dir="C:/Windows/Fonts";
        // Noto 的可變字型只能載入最細的字重，因此只在缺少系統字型時使用。
        paths={dir/(region=="JP"?"YuGothM.ttc":region=="KR"?"malgun.ttf":region=="SC"?"msyh.ttc":"msjh.ttc"),dir/("NotoSans"+region+"-VF.ttf")};
#else
        paths={"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc","/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc"};
#endif
        for(auto& path:paths){
            ifstream in(path,ios::binary|ios::ate);
            if(!in||in.tellg()<1024||in.tellg()>64000000)continue;
            data.resize(size_t(in.tellg()));in.seekg(0);
            if(!in.read(data.data(),data.size()))continue;
            for(int i=0;i<3;i++){
                fallback[i]=lv_tiny_ttf_create_data(data.data(),data.size(),i==0?17:i==1?23:32);
                if(!fallback[i])return false;
                centerFallback(primary[i],fallback[i]);
                primary[i].fallback=fallback[i];
                if(i==0){
                    primary[3].fallback=fallback[i];
                    growLine(primary[3],inkHeight(fallback[i]).second-primary[3].base_line);
                }
            }
            return true;
        }
        return false;
    }
};
inline unique_ptr<Fonts> fonts;
inline const lv_font_t* font(int size){
    return fonts?&fonts->primary[size==28?2:size==20?1:size==16?3:0]:&lv_font_montserrat_14;
}
inline bool load(string selected){
    string locale=selected=="auto"?systemCode():selected;
    if(find(codes.begin(),codes.end(),locale)==codes.end())return false;
    auto path=base()/"resources"/"languages"/(locale+".json");
    ifstream in(path,ios::binary);
    string raw((istreambuf_iterator<char>(in)),{});
    unique_ptr<cJSON,decltype(&cJSON_Delete)> doc(cJSON_ParseWithOpts(raw.c_str(),nullptr,1),cJSON_Delete);
    if(!cJSON_IsObject(doc.get())&&locale!="en-US")return false;
    map<string,string> next;
    cJSON* item=nullptr;
    cJSON_ArrayForEach(item,doc.get()){
        if(!cJSON_IsString(item)||!item->string||!item->valuestring||!item->valuestring[0]||
           !next.emplace(item->string,item->valuestring).second)return false;
    }
    auto fresh=make_unique<Fonts>();
    if(!fresh->load(locale)&&locale!="en-US")return false;
    fonts=move(fresh);words=move(next);code=locale;choice=selected;
    return true;
}
inline void init(const string& dir,bool test){
    pref=filesystem::u8path(dir)/"language.txt";
    string value;
    if(!test)ifstream(pref)>>value;
    if(!load(test?"en-US":value.empty()?"auto":value))load("en-US");
}
inline bool save(){
    ofstream out(pref);out<<choice<<"\n";out.close();return bool(out);
}
}
