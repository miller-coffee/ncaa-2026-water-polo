#pragma once
#include "Match.h"
#include <sstream>
namespace polo {
struct Team {
    std::string name,code;
    int rating=0;
    unsigned color=0;
};
struct Result { int home=-1,away=-1,a=-1,b=-1; };
struct Cup {
    int pick=0,round=0,players=1,length=120,level=1;
    Result games[15];
    int begin() const{return 16-(16>>round);}
    int end() const{return 16-(8>>round);}
    int current() const{
        if(round<4)for(int i=begin();i<end();i++)if(games[i].home==pick || games[i].away==pick)return i;
        return -1;
    }
    void seed(){
        int order[]={0,15,7,8,4,11,3,12,5,10,2,13,6,9,1,14};
        round=0;
        for(auto& g:games)g={};
        for(int i=0;i<8;i++)games[i]={order[i*2],order[i*2+1]};
    }
    int winner(int i)const{return games[i].a>games[i].b?games[i].home:games[i].away;}
    void advance(int i){
        if(i==14)return;
        Result& next=games[8+i/2];
        (i%2?next.away:next.home)=winner(i);
    }
    void finish(int a,int b,const Team* teams,std::mt19937& rng){
        int id=current();
        if(id<0 || a==b)return;
        bool home=games[id].home==pick;
        games[id].a=home?a:b;games[id].b=home?b:a;
        do{
            for(int i=begin();i<end();i++){
                auto& g=games[i];
                if(g.a<0){
                    auto sim=[&](int team){return std::max(0,(int)std::normal_distribution<double>(11+(teams[team].rating-86)*.24,3)(rng));};
                    g.a=sim(g.home);g.b=sim(g.away);
                    if(g.a==g.b){if(rng()%2)g.a++;else g.b++;}
                }
                advance(i);
            }
            ++round;
        }while(round<4 && current()<0);
    }
    std::string save()const{
        std::ostringstream o;
        o<<"WP1 "<<pick<<" "<<round<<" "<<players<<" "<<length<<" "<<level;
        for(auto& g:games)o<<" "<<g.home<<" "<<g.away<<" "<<g.a<<" "<<g.b;
        return o.str();
    }
    bool load(const std::string& data){
        Cup temp;temp.seed();
        std::istringstream in(data);std::string tag;
        if(!(in>>tag>>temp.pick>>temp.round>>temp.players>>temp.length>>temp.level) || tag!="WP1" ||
           temp.pick<0 || temp.pick>15 || temp.round<0 || temp.round>4 || temp.players<1 || temp.players>2 ||
           temp.length<1 || temp.length>480 || temp.level<0 || temp.level>2)return false;
        for(int i=0;i<15;i++){
            auto& g=temp.games[i];
            int h,v;
            if(!(in>>h>>v>>g.a>>g.b) || h!=g.home || v!=g.away)return false;
            if(i<temp.begin()){
                if(g.a<0 || g.b<0 || g.a==g.b)return false;
                temp.advance(i);
            }else if(g.a!=-1 || g.b!=-1)return false;
        }
        if(temp.round<4 && temp.current()<0)return false;
        *this=temp;return true;
    }
};
}
