#include <zlib.h>
#include <iomanip>
#include <cmath>
#include <fstream>
#include <vector>
#include <algorithm>
#include <cstdint>
using namespace std;
using Bytes=vector<unsigned char>;
void put(Bytes& b,unsigned v,int n=4,bool be=false){
    for(int i=0;i<n;i++)b.push_back(v>>((be?n-1-i:i)*8));
}
void chunk(Bytes& b,const char* tag,const Bytes& data){
    put(b,data.size(),4,true);
    auto start=b.size();
    b.insert(b.end(),tag,tag+4);
    b.insert(b.end(),data.begin(),data.end());
    put(b,crc32(0,b.data()+start,b.size()-start),4,true);
}
void save(const char* file,const Bytes& b){
    ofstream out(file,ios::binary);out.write((const char*)b.data(),b.size());
    if(!out)throw runtime_error(file);
}
struct Rect { double x,y,w,h,r;unsigned top,base; };
vector<Rect> shapes;
void design(bool small){
    shapes={{1,1,62,62,14,0x567798,0x050e1b},{1.65,1.65,60.7,60.7,13.4,0x1b334e,0x071322}};
    for(int p:{22,32,42}){
        double t=small?4:3.8;
        shapes.push_back({p-t/2,7,t,50,t/2,0x83ffe5,0x22d9b5});
        shapes.push_back({7,p-t/2,50,t,t/2,0x68f9df,0x29dfbb});
    }
    shapes.push_back({13,13,38,38,8,0x78ffe4,0x27dcb9});
    shapes.push_back({17,17,30,30,4.5,0x081526,0x10223a});
    for(int i=0;i<3;i++)shapes.push_back({20.+9*i,33.-6*i,6,10.+6*i,1.6,0x80ffe3,0x29e1b9});
}
void svg(){
    ofstream o("app.svg");
    o<<"<svg xmlns='http://www.w3.org/2000/svg' width='1024' height='1024' viewBox='0 0 64 64'>\n<title>BMC Manager</title>\n";
    int i=0;
    for(auto a:shapes){
        o<<"<linearGradient id='g"<<i<<"' x2='0%' y2='100%'><stop stop-color='#"<<hex<<setfill('0')<<setw(6)<<a.top
         <<"'/><stop offset='1' stop-color='#"<<setw(6)<<a.base<<dec<<"'/></linearGradient>\n"
         <<"<rect x='"<<a.x<<"' y='"<<a.y<<"' width='"<<a.w<<"' height='"<<a.h<<"' rx='"<<a.r<<"' fill='url(#g"<<i<<")'/>\n";
        i++;
    }
    o<<"</svg>\n";
}
Bytes render(int n){
    Bytes raw,bgra;
    int q=n<=64?12:n<=256?6:3;
    for(int j=0;j<n;j++){
        raw.push_back(0);
        for(int i=0;i<n;i++){
            int hits=0;
            double rgb[3]={};
            for(int sy=0;sy<q;sy++)for(int sx=0;sx<q;sx++){
                double x=(i+(sx+.5)/q)*64/n,y=(j+(sy+.5)/q)*64/n;
                for(auto it=shapes.rbegin();it!=shapes.rend();it++){
                    auto& a=*it;
                    double dx=max(0.,abs(x-a.x-a.w/2)-a.w/2+a.r);
                    double dy=max(0.,abs(y-a.y-a.h/2)-a.h/2+a.r);
                    if(dx*dx+dy*dy>a.r*a.r)continue;
                    double f=(y-a.y)/a.h;
                    for(int c=0;c<3;c++)rgb[c]+=((a.top>>(8*c))&255)*(1-f)+((a.base>>(8*c))&255)*f;
                    hits++;break;
                }
            }
            for(int k=2;k>=0;k--)raw.push_back(lround(rgb[k]/max(1,hits)));
            raw.push_back(lround(255.*hits/(q*q)));
            auto p=raw.end()-4;
            if(n==64)bgra.insert(bgra.end(),{p[2],p[1],p[0],p[3]});
        }
    }
    if(n==64)save("app64.bgra",bgra);
    Bytes png={137,80,78,71,13,10,26,10},hdr;
    put(hdr,n,4,true);put(hdr,n,4,true);hdr.insert(hdr.end(),{8,6,0,0,0});
    chunk(png,"IHDR",hdr);
    uLongf len=compressBound(raw.size());Bytes z(len);
    if(compress2(z.data(),&len,raw.data(),raw.size(),9)!=Z_OK)throw runtime_error("PNG");
    z.resize(len);chunk(png,"IDAT",z);chunk(png,"IEND",{});
    return png;
}
int main(){
    design(false);svg();save("app.png",render(1024));
    Bytes dir={0,0,1,0,7,0},images;
    for(int n:{16,24,32,48,64,128,256}){
        design(n<=24);auto png=render(n);
        put(dir,n,1);put(dir,n,1);put(dir,0,2);put(dir,1,2);put(dir,32,2);
        put(dir,png.size());put(dir,6+16*7+images.size());
        images.insert(images.end(),png.begin(),png.end());
    }
    dir.insert(dir.end(),images.begin(),images.end());save("app.ico",dir);
}
