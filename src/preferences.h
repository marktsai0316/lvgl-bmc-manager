#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <vector>
namespace prefs {
using namespace std;
enum Key {Language,Theme,Temp,Clock,Start,Tray,Remember,Confirm,Size,Font,Fold,
          AutoScan,Timeout,Poll,Retention,Desktop,Sound,Mail,Hook,Idle,Backup,Debug,Maker,Count};
using Values=array<int,Count>;
struct Field {int tab;const char* name;int max;char right=0;};
inline constexpr Field fields[]={
    {0,"Language",6},{0,"Theme",1},{0,"Temperature",1},{0,"Time format",1},
    {0,"Start with Windows",1,'a'},{0,"Minimize to tray",1},{0,"Remember window size",1},{0,"Confirm exit",1},
    {1,"Window size",2},{1,"Table font",1},{1,"Collapse sidebar",1},
    {2,"Automatic discovery",1,'d'},{2,"Discovery timeout",2,'d'},
    {3,"Sampling interval",3},{3,"Retention (days)",2,'a'},
    {4,"Desktop notifications",1},{4,"Sound",1},{4,"Email",1,'a'},{4,"Webhook",1,'a'},
    {5,"Idle exit (min)",4},{7,"Daily backup",1,'a'},{8,"Debug log",1,'a'},
    {2,"Show manufacturer / model",1}
};
static_assert(sizeof(fields)/sizeof(Field)==Count);
inline constexpr Values defaults={0,0,0,0,0,0,1,1,1,0,0,1,0,1,0,1,0,1,1,0,1,0,0};
inline Values saved=defaults,changes=defaults;
inline constexpr int widths[]={1280,1440,1600},heights[]={800,900,1000};
inline constexpr int periods[]={1,5,10,30},days[]={30,60,90},minutes[]={0,5,15,30,60},timeouts[]={2500,5000,10000};
inline atomic<int> timeoutMs{2500};
inline atomic<bool> mail{true},hook{true};
inline filesystem::path file;
// 預設掃描範圍與其他偏好分開存放，舊版偏好檔仍可讀取。
inline const string builtinRange="10.1.9.0/24";
inline string savedRange=builtinRange,rangeDraft=builtinRange;
inline bool rangeAllowed=false;
// 匯出檔案的資料夾，空白表示資料目錄。與掃描範圍一樣分開存放。
inline string savedFolder,folderDraft;
inline bool edited(){return changes!=saved||rangeDraft!=savedRange||folderDraft!=savedFolder;}
inline void revert(){changes=saved;rangeDraft=savedRange;folderDraft=savedFolder;}
inline filesystem::path rangeFile(){auto path=file;path+=".range";return path;}
inline filesystem::path folderFile(){auto path=file;path+=".folder";return path;}
// 匯出檔案的完整路徑。指定的資料夾不存在時不改存到別處，以免找不到檔案。
inline string exportFile(const string& base,const string& name){
    if(savedFolder.empty())return base+name;
    error_code ec;
    auto path=filesystem::u8path(savedFolder);
    if(!filesystem::is_directory(path,ec))throw runtime_error("Save folder not found. Choose another in Settings.");
    return (path/filesystem::u8path(name)).u8string();
}
inline ofstream openExport(const string& path){
    ofstream out(filesystem::u8path(path),ios::binary);
    if(!out)throw runtime_error("Cannot write to the save folder.");
    out.exceptions(ios::failbit|ios::badbit);
    return out;
}
inline bool admin=false,discover=false,windows=false,startAllowed=false;
inline bool allowed(int i){
    if(i==Start&&!startAllowed)return false;
    if((i==Start||i==Tray)&&!windows)return false;
    return fields[i].right=='a'?admin:fields[i].right=='d'?discover:true;
}
inline bool valid(const Values& v){
    for(int i=0;i<Count;++i)if(v[i]<0||v[i]>fields[i].max)return false;
    return true;
}
inline bool permitted(const Values& v){
    if(!valid(v))return false;
    for(int i=0;i<Count;i++)if(v[i]!=saved[i]&&!allowed(i))return false;
    return true;
}
inline void reset(){
    for(int i=0;i<Count;i++)if(allowed(i))changes[i]=defaults[i];
    if(rangeAllowed)rangeDraft=builtinRange;
    folderDraft.clear();
}
inline filesystem::path location(const string& dir,const string& principal){
    string key="prefs-";
    const char* hex="0123456789abcdef";
    for(unsigned char c:principal){key+=hex[c>>4];key+=hex[c&15];}
    return filesystem::u8path(dir)/(key+".txt");
}
inline bool read(Values& out){
    ifstream in(file);string tag;Values tmp=defaults;
    if(!(in>>tag)||tag!="BMC-PREFS-1")return false;
    // Maker 之後加入，舊版偏好檔沒有這個值時使用預設值。
    int n=0;
    for(int value;n<Count&&in>>value;)tmp[n++]=value;
    if(n<Maker||(n<Count&&!in.eof()))return false;
    if(!valid(tmp)||(in>>tag))return false;
    for(int i=0;i<Count;i++)if(allowed(i)&&i!=Start)out[i]=tmp[i];
    return true;
}
inline bool save(const Values& v){
    if(!permitted(v)||file.empty())return false;
    auto tmp=file;tmp+=".tmp";
    ofstream out(tmp,ios::trunc);
    out<<"BMC-PREFS-1\n";
    // 維持預設時不寫入，讓舊版程式也能讀取。
    for(int i=0;i<(v[Maker]?Count:Maker);i++)out<<v[i]<<' ';
    out<<'\n';out.close();
    error_code ec;
    if(out){filesystem::rename(tmp,file,ec);if(!ec)return true;}
    filesystem::remove(tmp,ec);return false;
}
inline bool saveRange(const string& text){
    if(!rangeAllowed||file.empty())return false;
    auto tmp=rangeFile();tmp+=".tmp";
    ofstream out(tmp,ios::trunc);
    out<<text<<'\n';out.close();
    error_code ec;
    if(out){filesystem::rename(tmp,rangeFile(),ec);if(!ec)return true;}
    filesystem::remove(tmp,ec);return false;
}
inline void loadFolder(){
    string text;
    ifstream in(folderFile());
    getline(in,text);
    if(!text.empty()&&text.back()=='\r')text.pop_back();
    savedFolder=filesystem::u8path(text).is_absolute()?text:"";
    folderDraft=savedFolder;
}
// 套用前先試寫一個暫存檔。
inline bool folderReady(const string& text){
    error_code ec;
    auto path=filesystem::u8path(text);
    if(!path.is_absolute()||!filesystem::is_directory(path,ec))return false;
    path/=".bmc-manager-"+to_string(chrono::steady_clock::now().time_since_epoch().count())+".tmp";
    {ofstream out(path);if(!(out<<"ok"&&out.flush())){out.close();filesystem::remove(path,ec);return false;}}
    return filesystem::remove(path,ec);
}
inline bool saveFolder(const string& text){
    if(file.empty())return false;
    error_code ec;
    if(text.empty()){filesystem::remove(folderFile(),ec);return !ec;}
    auto tmp=folderFile();tmp+=".tmp";
    ofstream out(tmp,ios::trunc|ios::binary);
    out<<text<<'\n';out.close();
    if(out){filesystem::rename(tmp,folderFile(),ec);if(!ec)return true;}
    filesystem::remove(tmp,ec);return false;
}
inline double temperature(double c){return saved[Temp]?c*1.8+32:c;}
inline string unit(){return saved[Temp]?"\u00b0F":"\u00b0C";}
// 深色主題的顏色在淺色主題的對應值。
inline int lightColor(int c){
    switch(c){
    case 0x0a1525:case 0x091626:case 0x091525:return 0xeff4fa;
    case 0x132338:case 0x101f32:case 0x0e1d30:return 0xffffff;
    case 0x162a40:case 0x203851:case 0x1c324a:case 0x254058:return 0xe1eaf3;
    case 0x192e45:return 0xf0f5fa; // 比按鈕淡，列上的按鈕才看得出來
    case 0x214453:case 0x193d49:case 0x204659:case 0x1e4250:return 0xc3ede8;
    case 0x0d1b2c:return 0xf6f9fc;
    case 0x314460:case 0x314760:case 0x304760:case 0x274056:return 0xd3dde8;
    case 0x254760:return 0xc9d8e6;
    case 0x456581:return 0x93a7ba;
    case 0x8298b2:return 0x5b7188;
    case 0xe8f1fb:return 0x11283d;
    case 0x99adc5:case 0xb7c5dc:return 0x425970;
    case 0x46e0bf:case 0x65e3ac:return 0x00685b;
    case 0x00d15a:return 0x006b2e;
    case 0x5aa9ff:case 0x91acff:case 0x80affb:return 0x1455b5;
    case 0xff747b:case 0xff818a:case 0xff8c88:return 0xb02a35;
    case 0xffc467:case 0xf7bf65:case 0xffbb76:case 0xffbe68:return 0x915000;
    case 0x071922:return 0xffffff;
    default:return c;
    }
}
inline int color(int c){return saved[Theme]?lightColor(c):c;}
}
