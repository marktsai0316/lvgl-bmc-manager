// 指示定位燈頁：列出裝置目前的燈號，並直接切換。送出與結果由 detail.inc 處理。
void renderLed16(){
    auto p=host04;
    auto items=managed04();
    filterList05(items);
    label(p,22,165,"DEVICE",muted);label(p,214,165,"GROUP / TAGS",muted);label(p,346,165,"SESSION",muted);
    powerHead04(484);
    label(p,596,165,"LED STATE",muted);
    items.erase(remove_if(items.begin(),items.end(),[](auto& t){return !permitted09('v',t.uuid);}),items.end());
    scrollList06(188,51,int(items.size()),[items](int i,int y){
        const Target t=items[i];y+=4;
        const bool ready=checkTarget(t).empty();
        const string led=ready?devices.at(t.uuid).led:"";
        signInRow04(t,y);
        deviceCell04(host04,22,y+2,184,t.uuid,t.endpoint,t.account);
        groupCell04(214,y,124,t.uuid);
        sessionCell04(346,y,130,session04(t),ready);
        powerCell04(484,y,104,t,ready);
        const bool sending=ledWork.valid()&&ledTarget.uuid==t.uuid;
        line04(596,y+11,90,sending?tr("Sending..."):!ready?"-":tr(led.empty()?"Unknown":led),
            sending||led.empty()?muted:led=="Lit"||led=="Blinking"?0x5aa9ff:ink,20);
        if(!ready||!permitted09('p',t.uuid))return;
        // 目前的燈號以強調色標示。
        int x=692;
        for(const string state:{"Lit","Blinking","Off"}){
            act(x,y,92,state,[t,state]{
                if(ledWork.valid()){powerMessage=tr("Setting the indicator LED...");return;}
                sendLed(t,state);
            },led==state);
            x+=97;
        }
    });
    if(items.empty())emptyList05();
}
// 在這一頁送出時，結果顯示於頁面下方。
void showLed16(const string& text){
    if(!powerPanel||section!=9)return;
    powerMessage=deviceName04(ledTarget.uuid)+"   /   "+text;powerDirty=true;
}
