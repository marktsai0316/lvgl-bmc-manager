#include "access.h"
#include <iostream>
#ifdef _WIN32
#include <conio.h>
#else
#include <unistd.h>
#endif
using namespace access09;
string secret(){
#ifdef _WIN32
    string value;
    for(;;){
        int c=_getch();
        if(c==13)break;
        if(c==3||c==27)throw runtime_error("Cancelled");
        if(c==0||c==224){_getch();continue;}
        if(c==8){if(!value.empty())value.pop_back();}
        else if(c>=32&&c<=126&&value.size()<128)value+=char(c);
    }
    cout<<endl;return value;
#else
    auto p=getpass("");
    if(!p)throw runtime_error("No terminal");
    return p;
#endif
}
int main(int argc,char** argv){
    try{
        if(argc==1){cout<<osIdentity()<<endl;return 0;}
        if(argc!=5)throw runtime_error("Usage: access_admin DATA_DIR local:NAME|os:SID ROLE GROUP");
        policy=filesystem::u8path(argv[1])/"access09"/"users.txt";
        user=lookup(policy,osIdentity());
        require('a');
        if(user.role!="Administrator"||!user.global())throw runtime_error("Global Administrator required");
        string id=argv[2],hash="-";
        if(id.rfind("local:",0)==0){
            cout<<"New local password (12-128 ASCII): "<<flush;
            auto value=secret();
            cout<<"Confirm: "<<flush;
            if(value!=secret())throw runtime_error("Mismatch");
            hash=enroll(value);
        }
        string line=id+" "+argv[3]+" "+argv[4]+" "+hash;
        if(line.find_first_of("\r\n\t")!=string::npos)throw runtime_error("Invalid input");
        auto g=parse(line);
        if(g.principal!=id||g.role!=argv[3]||g.scope!=argv[4])throw runtime_error("Invalid fields");
        require('a');
        ifstream in(policy);
        string old;
        while(getline(in,old))if(!old.empty()&&old[0]!='#'&&parse(old).principal==id)throw runtime_error("Already enrolled");
        if(!in.eof())throw runtime_error("Cannot read policy");
        ofstream out(policy,ios::app);
        out<<'\n'<<line<<'\n';out.close();
        if(!out)throw runtime_error("Cannot write policy");
        cout<<"Added "<<g.principal<<" "<<g.role<<" "<<g.scope<<endl;
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
}
