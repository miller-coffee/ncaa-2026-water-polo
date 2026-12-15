#pragma once
#include "Season.h"
namespace polo {
enum class Page { Home, Join, Teams, Bracket, Pool, Pause, Final, Controls, Gallery };
struct Game {
    Team teams[16];
    Page page=Page::Home;
    Cup cup;
    Match m;
    int roster=0,sheet=0,sizes[16]={};
    int cursor=0,mode=0,home=0,away=1,length=1,level=1,paused=0;
    bool commentary=true;
    bool tournament=false,assist=false,joined=false,versus=false,hasSave=false,dirty=false,quit=false,missing=false;
    bool two()const{return mode==1 || mode==2;}
    int duration()const{return length==0?60:length==1?120:480;}
    void launch(){
        if(tournament){
            int n=cup.current();if(n<0)return;
            home=cup.pick;away=cup.games[n].home==home?cup.games[n].away:cup.games[n].home;
        }
        m.start(two()?2:1,mode==2,mode==3,tournament?cup.length:duration());
        m.difficulty=tournament?cup.level:level;m.assist=assist;
        m.rating[0]=teams[home].rating;m.rating[1]=teams[away].rating;
        m.rng.seed(std::random_device{}());
        page=Page::Pool;
    }
    void update(double dt,const Input* pads,bool connected,bool firstLost=false){
        int key=pads[0].pressed,other=pads[1].pressed;
        int change=(key&Down?1:0)-(key&Up?1:0);
        int lr=(key&Right?1:0)-(key&Left?1:0);
        missing=firstLost || (two() && !connected);
        if(page==Page::Pool){
            if(missing || ((key|other)&Menu)){page=Page::Pause;paused=0;return;}
            m.step(dt,pads);
            if(m.over){
                if(tournament){cup.finish(m.score[0],m.score[1],teams,m.rng);dirty=hasSave=true;}
                page=Page::Final;
            }
            return;
        }
        if(page==Page::Pause){
            if(key&X)commentary=!commentary;
            paused=(paused+change+3)%3;
            if((key|other)&(Menu|B)){if(!missing)page=Page::Pool;}
            else if(key&A){
                if(paused==2)page=Page::Home;
                else if(paused==1)m.assist=assist=!assist;
                else if(!missing)page=Page::Pool;
            }
            return;
        }
        if(page==Page::Home){
            cursor=(cursor+change+7)%7;
            if(key&A){
                if(cursor==6)quit=true;
                else if(cursor==5)page=Page::Controls;
                else if(cursor==4){
                    if(!hasSave)return;
                    mode=cup.players-1;tournament=true;joined=false;versus=false;
                    page=two() && cup.round<4?Page::Join:Page::Bracket;
                }else{
                    mode=cursor;tournament=false;joined=false;versus=mode==2;
                    page=two()?Page::Join:Page::Teams;paused=0;
                }
            }
            return;
        }
        if(page==Page::Join){
            if(!connected)joined=false;
            if(other&Menu)joined=true;
            if(joined && !tournament && (other&(Left|Right))){versus=!versus;mode=versus?2:1;}
            if(joined && (key&A)){page=tournament?Page::Bracket:Page::Teams;paused=0;}
            if(key&B)page=Page::Home;
            return;
        }
        if(page==Page::Gallery){
            if(lr){roster=(roster+16+lr)%16;sheet=0;}
            int count=std::max(1,(sizes[roster]+7)/8);
            sheet=(sheet+change+count)%count;
            if(key&B)page=Page::Teams;
            return;
        }
        if(page==Page::Teams){
            if(key&X){roster=paused==1?away:home;sheet=0;page=Page::Gallery;return;}
            if(two() && !connected){joined=false;tournament=false;page=Page::Join;return;}
            paused=(paused+change+6)%6;
            if(paused==0)home=(home+lr+16)%16;
            if(paused==1 && !versus)away=(away+lr+16)%16;
            if(versus)away=(away+16+((other&Right)?1:0)-((other&Left)?1:0))%16;
            if(paused==2 && lr && mode<2)tournament=!tournament;
            if(paused==3)length=(length+lr+3)%3;
            if(paused==4)level=(level+lr+3)%3;
            if(paused==5 && lr)assist=!assist;
            if(key&B)page=Page::Home;
            else if(key&A){
                if(tournament){
                    cup.seed();cup.pick=home;cup.length=duration();cup.level=level;cup.players=two()?2:1;
                    hasSave=dirty=true;page=Page::Bracket;
                }else launch();
            }
            return;
        }
        if(page==Page::Bracket){
            if(key&B)page=Page::Home;
            else if(key&A){
                if(cup.round==4)page=Page::Home;
                else if(two() && !connected){joined=false;page=Page::Join;}
                else launch();
            }
            return;
        }
        if((key|other)&(A|B|Menu))page=page==Page::Final && tournament?Page::Bracket:Page::Home;
    }
};
}
