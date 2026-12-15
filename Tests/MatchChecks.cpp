#include "../Source/WaterPolo/Game.h"
#include "../Source/WaterPolo/Surface.h"
#include <cassert>
#include <iostream>
using namespace polo;
void surfaceChecks(){
    pool::Surface water;
    pool::Contact player[14]={};
    pool::Sample ball{{5,0},.4};
    auto step=[&](){water.advance(1./60,player,ball);};
    auto peak=[&](){
        float maxHeight=0;
        for(float z:water.h){assert(std::isfinite(z));maxHeight=std::max(maxHeight,std::abs(z));}
        return maxHeight;
    };
    auto& p=player[0];p.visible=true;p.swim=1.;
    p.hand[0]={{0,0},.04};
    step();step();assert(peak()==0 && water.drops.empty());
    p.hand[0].z=-.012;step();
    assert(peak()>.012 && !water.drops.empty());
    int center=pool::Surface::count/2;
    assert(water.foam[center]>.15f && water.h[center+12]==0);
    auto frozen=water.h;
    water.advance(0,player,ball);assert(water.h==frozen);
    p.visible=false;
    float remote=0;
    for(int i=0;i<52;i++){step();remote=std::max(remote,std::abs(water.h[center+12]));}
    assert(remote>.00015);
    for(int i=0;i<310;i++)step();
    assert(peak()<.00045 && water.drops.empty() && water.foam[center]<.001);
    ball.z=.098;step();assert(peak()>.01 && !water.drops.empty());
    water.reset();p.visible=true;step();
    for(int i=0;i<120;i++){
        p.center.x+=.033;p.foot[0]={{p.center.x-1.36,.16},.10*std::cos(i*.35)};
        step();
    }
    assert(peak()>.006 && water.foam[center+23]>.01f);
    // A straight sprint should displace the same water at common render rates.
    auto sprintWake=[](int fps){
        pool::Surface w;
        pool::Contact c[14]={};c[2].visible=true;c[2].swim=1;
        w.advance(1./60,c,{{0,0},.5});
        for(int j=1;j<=fps;j++){
            c[2].center={2.*j/fps,0};
            w.advance(1./fps,c,{{0,0},.5});
        }
        return w.h;
    };
    auto h30=sprintWake(30),h60=sprintWake(60),h120=sprintWake(120);
    for(int i=0;i<pool::Surface::count;i++){
        assert(std::abs(h30[i]-h60[i])<.00001 && std::abs(h120[i]-h60[i])<.00001);
    }
    std::cout<<"Water contact, propagation, decay, pause, ball impact and trailing wake checks passed"<<std::endl;
}
int main(){
    surfaceChecks();
    Match m;
    Input pads[2]={};
    auto run=[&](int frames){while(frames-->0)m.step(1./60,pads);};
    m.start(1,false,false,60);m.setup(0);
    for(int team:{0,1}){
        auto spot=[&](int k){return m.formation(7*team+k);};
        assert(spot(1).x==spot(5).x && spot(6).x==spot(1).x);
        assert(spot(2).x==spot(4).x && spot(3).x==spot(2).x);
        assert(dir(team)*(spot(6).x-spot(3).x)>4);
        for(int k=1;k<7;k++)for(int n=k+1;n<7;n++)assert((spot(k)-spot(n)).len()>3.9);
    }
    pads[0].move={1,0};run(35);pads[0]={};
    assert(m.ball.z<.13 && m.ball.p.x-m.s[m.owner].p.x>.48);
    run(42);assert(m.ball.z>.48);
    m.foul(10,true);auto clock=m.clock;run(24);
    assert(m.refTeam==1 && m.owner==3 && m.clock==clock && m.freeThrow>0);
    pads[0].move={1,0};V held=m.s[3].p;
    run(155);assert(m.clock==clock && m.freeThrow>0 && (held-m.s[3].p).len()<1e-6);
    run(3);assert(m.clock<clock && m.owner==3);pads[0]={};
    m.start(2,true,false,60);m.setup(0);
    int challenger=m.u[1].id;
    m.s[challenger].p=m.s[3].p+V{-.61,0};
    pads[1].pressed=A;run(1);pads[1]={};
    assert(m.rulingType==Call::Exclusion && m.s[challenger].out==20 && m.owner==3 && m.u[1].id!=challenger);
    pads[1].pressed=X;run(1);pads[1]={};assert(m.freeThrow>2.9);
    run(60);assert(m.s[challenger].out==20 && (m.s[challenger].p-m.s[3].p).len()>1.85);
    pads[0].pressed=X;run(1);pads[0]={};assert(m.freeThrow==0 && m.protectedTime==0);
    m.start(2,true,false,60);m.setup(0);challenger=m.u[1].id;
    m.s[challenger].p=m.s[3].p+V{-.71,0};pads[1].held=Y;run(1);pads[1]={};
    assert(m.rulingType==Call::Exclusion);
    m.start(2,true,false,60);m.setup(0);challenger=m.u[1].id;
    m.s[3].p={7.,0};m.s[challenger].p={6.3,0};pads[1].pressed=A;run(1);pads[1]={};
    assert(m.rulingType==Call::Penalty && m.penalty==3 && m.s[challenger].out==0);
    m.start(2,true,false,60);m.setup(1);
    pads[1].held=pads[1].pressed=RT;pads[1].aim={1,0};run(1);
    pads[1].pressed=0;run(53);pads[1].released=RT;run(1);
    assert(m.ball.shot && m.ball.v.x<0 && m.ball.v.y<0);pads[1]={};
    // A close, head-on reach at a stationary opponent used to succeed 744/1000 times.
    int clean=0;
    for(int seed=1;seed<=1000;seed++){
        m.start(2,true,false,60);m.setup(0);m.rng.seed(seed);
        int def=m.u[1].id;m.s[def].p=m.s[3].p+V{.65,.23};
        pads[1].pressed=A;run(1);pads[1]={};clean+=m.owner==def;
    }
    assert(clean>0 && clean<100);
    std::cout<<clean<<" successful steals in 1000 close challenges"<<std::endl;
    m.start(2,true,false,60);m.setup(1);
    int front=m.u[0].id;int carrier=m.owner;
    m.s[front].p=m.s[carrier].p+V{-.6,0};
    m.foul(front,true);
    double timeLeft=m.shotClock;
    run(68);
    assert((m.s[front].p-m.s[carrier].p).len()>1.8 && m.shotClock==timeLeft);
    pads[1].pressed=X;run(1);pads[1]={};
    assert(m.freeThrow==0 && m.s[front].cool==0);
    m.s[front].p=m.s[carrier].p+V{.7,0};
    pads[0].pressed=Right;run(1);pads[0]={};
    assert(m.rulingType==Call::Exclusion && m.refTeam==0);
    run(181);assert(m.freeThrow<=0 && m.s[front].out<20);
    m.take(front==3?4:3);assert(m.s[front].out==0 && m.reentry[0]>0);
    // The nearest defender must retreat within the playing area even in a corner.
    m.start(2,true,false,60);m.setup(1);
    m.s[m.owner].p={12.,Width-.2};front=m.u[0].id;
    m.s[front].p={12.16,Width-.02};m.foul(front,true);
    for(int f=0;f<175;f++){
        run(1);
        assert(m.s[front].p.x<=12.18+1.e-6 && m.s[front].p.y<=Width+1.e-6);
    }
    assert((m.s[front].p-m.s[m.owner].p).len()>1.93);
    m.start(2,false,false,60);
    m.setup(0);
    int i=m.u[0].id,n=m.u[1].id;
    assert(i==m.owner && n!=i);
    m.s[i].p={0,0};m.s[n].p={3,0};
    for(int a=0;a<14;a++)if(a!=i && a!=n)m.s[a].p={-8.+a,.9+std::abs(a-7)*.8};
    pads[0].aim={1,0};pads[0].pressed=A;run(1);pads[0]={};run(22);
    assert(m.owner==n && m.u[1].id==n && m.u[0].id==i);
    pads[0].pressed=LB;run(1);pads[0]={};
    assert(m.u[0].id!=n && m.u[0].id!=i);
    m.start(2,true,false,60);m.setup(0);
    int guard=m.u[1].id;
    pads[0].held=pads[0].pressed=RT;
    pads[1].move={1,0};pads[1].held=Y;
    double before=m.s[guard].p.y;
    run(1);pads[0].pressed=0;run(25);
    assert(m.shooter==0 && m.clock>59.8 && m.s[guard].p.y>before && m.s[guard].block>0);
    pads[0].pressed=B;run(1);assert(m.shooter==-1 && m.owner>=0);
    pads[0]={};pads[1]={};
    auto p1=m.s[m.u[0].id].p,p2=m.s[guard].p;
    pads[0].move={1,0};pads[1].move={0,-1};run(10);
    assert((p1-m.s[m.u[0].id].p).len()>.01 && (p2-m.s[guard].p).len()>.01);
    pads[0]={};pads[1]={};
    for(int key:{Up,Right,Left,Down}){
        int old=m.s[guard].mark;
        m.call(0,key);m.call(1,key);
        if(key==Up)assert(m.s[guard].mark!=old);
        assert((m.plays[0].left>0)==(key!=Down));
    }
    m.s[m.owner].p={1.,0};m.foul(guard);assert(m.s[guard].out==20);
    run(181);m.s[guard].out=.02;run(3);assert(m.s[guard].out<=0);
    m.protectedTime=0;m.s[m.owner].p={9.,0};m.foul(guard);assert(m.penalty==m.owner);
    m.start(1,false,true,60);
    m.s[7].p={-10,8};m.s[7].out=5;
    m.shoot({.2,0},0);run(32);
    assert(m.inFlight() && m.ball.air<.15 && !m.score[0]);run(64);
    assert(m.score[0]==1 && m.scorer==3 && m.celebration>2.5);run(30);assert(m.score[0]==1);
    pads[0].pressed=A;run(1);pads[0]={};assert(m.celebration==0 && m.owner==3);
    for(int fps:{30,60,120})for(double sign:{-1.,1.})for(int flip:{0,1,2}){
        m.start(1,false,true,60);
        for(int f=0;f<=fps*9/10;f++){
            pads[0]={};pads[0].pressed=f==0?RT:0;
            double at=double(f)/fps;
            pads[0].aim={.76*sign*((flip==1 && at>.73) || (flip==2 && at>.20)?-1:1),0};
            if(f==fps*9/10)pads[0].released=RT;else pads[0].held=RT;
            m.step(1./fps,pads);
        }
        assert(m.inFlight() && (flip==2?sign*m.s[7].v.y< -1.:sign*m.s[7].p.y>.48));
        pads[0]={};for(int f=0;f<fps*2 && m.inFlight();f++)m.step(1./fps,pads);
        assert(!m.inFlight() && m.timeScale()==1.);
        assert(flip==1 ? m.score[0]==1 : m.broadcast.kind==Report::Save);
    }
    // The away camera reverses world Y. The second pad still gets left
    // on screen when it aims left and can wrong-foot the home keeper.
    m.start(2,true,false,60);m.setup(1);
    m.s[10].p={-6.,0.};m.take(10);
    pads[1].pressed=RT;pads[1].held=RT;pads[1].aim={-.83,0};
    run(1);pads[1].pressed=0;run(42);
    assert(m.shooter==1 && m.s[0].p.y>.3);
    pads[1].aim={.78,0};run(11);pads[1].held=0;pads[1].released=RT;run(1);
    assert(m.inFlight() && m.ball.v.y<0 && m.s[0].p.y>.5);
    pads[1]={};run(90);assert(m.score[1]==1);
    m.start(2,true,false,60);m.setup(0);m.u[1].id=7;m.u[1].manual=true;
    pads[0].pressed=RT;pads[0].held=RT;pads[0].aim={-.82,0};
    run(1);pads[0].pressed=0;run(45);
    assert(m.keeperRead.commit<0 && std::abs(m.s[7].p.y)<.001);
    pads[0].pressed=B;run(1);pads[0]={};
    assert(!m.winding() && m.timeScale()==1 && m.keeperRead.commit==0);
    m.start(0,false,false,60);m.setup(1);m.s[10].p={-6.,0.};m.s[3].p={-4.,3.};m.hold=2;
    run(1);assert(m.cpuWind>0 && m.winding() && m.timeScale()==.26);
    run(74);assert(m.inFlight() && m.timeScale()==.26);
    std::cout<<"Shot speed, keeper reads, manual control and reverse camera checks passed"<<std::endl;
    m.start(1,false,true,60);
    pads[0].pressed=RT;pads[0].held=RT;pads[0].aim={.88,-.4};run(1);
    pads[0].pressed=0;run(54);pads[0].held=0;pads[0].released=RT;run(1);
    assert(m.shooter<0 && m.owner<0 && m.ball.shot && m.ball.v.x>10 && m.ball.v.y>0);
    pads[0]={};
    m.start(1,false,false,60);m.setup(0);m.owner=-1;
    m.ball.p={Half+.09,0};m.ball.z=.45;m.ball.v={1,0};
    m.flight(.001);assert(m.score[0]==0);
    m.flight(.03);assert(m.score[0]==1);
    m.start(1,false,false,60);m.setup(0);m.owner=-1;
    m.ball.p={Half-.15,1.48};m.ball.z=.46;m.ball.v={12,0};
    m.flight(.008);assert(m.ball.v.x<0 && m.score[0]==0);
    for(int t:{0,1}){
        m.start(2,true,false,60);m.setup(t);
        int finisher=m.owner,other=1-t;
        assert(m.broadcast.kind==Report::Take && m.broadcast.first==finisher);
        m.owner=-1;m.ball.from=finisher;m.ball.shot=true;
        m.ball.p={(Half+.08)*dir(t),.2};m.ball.z=.47;m.ball.v={10.*dir(t),0};
        m.s[other*7+2].out=6.;
        m.flight(.006);
        assert(m.broadcast.kind==Report::Goal && m.broadcast.first==finisher);
        assert(m.celebration==GoalSeconds && m.score[t]==1 && m.restart==other);
        const double frozenClock=m.clock;
        run(360);assert(m.celebration>0 && m.lineup==0);
        run(26);assert(m.lineup>2.32 && m.celebration==0);
        assert(m.attack==other && m.owner==7*other+3 && m.u[other].id==m.owner);
        assert(m.broadcast.kind==Report::Restart && m.broadcast.first==m.owner);
        assert(m.ball.p.x*dir(other)<0 && std::abs(m.ball.p.x)<1.);
        for(int k=0;k<14;k++){
            auto& athlete=m.s[k];
            assert(athlete.out==0 && athlete.p.x*dir(side(k))<-.5);
            if(k%7)assert(std::abs(athlete.p.x)<1.6);
            else assert(std::abs(athlete.p.x)>11.);
        }
        pads[0].move={1,0};pads[1].move={-1,0};pads[other].pressed=A;
        V spot=m.s[m.owner].p;
        run(120);assert(m.clock==frozenClock && m.shotClock==30 && (spot-m.s[m.owner].p).len()==0);
        pads[0]={};pads[1]={};run(30);assert(m.lineup==0 && m.clock<frozenClock);
    }
    m.start(2,true,false,60);m.setup(0);
    m.pass(4,false);m.take(4);
    assert(m.broadcast.kind==Report::Pass && m.broadcast.first==3 && m.broadcast.second==4);
    m.foul(11,true);
    assert(m.broadcast.kind==Report::Foul && m.broadcast.first==4 && m.broadcast.second==11);
    m.setup(0);m.owner=-1;m.ball.from=3;m.ball.shot=true;
    m.ball.p={Half+.09,2};m.ball.z=.45;m.ball.v={10,0};
    m.flight(.006);assert(m.broadcast.kind==Report::Miss && m.broadcast.first==3);
    std::cout<<"Halfway restart and play-by-play checks passed"<<std::endl;
    m.start(0,false,false,20);
    run(60*300);
    std::cout<<"AI match ended "<<m.score[0]<<"-"<<m.score[1]<<" period "<<m.period<<" time "<<m.clock<<std::endl;
    if(!m.over)for(auto& a:m.s)std::cout<<a.p.x<<","<<a.p.y<<" ";
    std::cout<<std::endl;
    assert(m.over && m.score[0]!=m.score[1]);
    std::cout<<"Match checks passed"<<std::endl;
    for(int mode=0;mode<4;mode++){
        Game game;
        auto press=[&](int key,int other=0,bool second=true){
            Input p[2]={};p[0].pressed=key;p[1].pressed=other;
            game.update(.016,p,second);
        };
        for(int k=0;k<mode;k++)press(Down);
        press(A);
        if(mode==1 || mode==2){
            assert(game.page==Page::Join);press(0,Menu);press(A);
        }
        assert(game.page==Page::Teams);press(A);assert(game.page==Page::Pool);
        assert(game.m.practice==(mode==3));
        if(game.two()){
            press(0,0,false);assert(game.page==Page::Pause);
            press(X);assert(!game.commentary);press(X);assert(game.commentary);
            press(Menu);assert(game.page==Page::Pool);
            assert(game.m.u[1].team==mode-1);
        }
    }
    for(int pick=0;pick<16;pick++){
        Game game;game.home=pick;game.mode=1;game.page=Page::Teams;
        game.tournament=true;
        Input p[2]={};p[0].pressed=A;
        game.update(.016,p,true);
        for(int round=0;round<4;round++){
            Cup copy;assert(copy.load(game.cup.save()));game.cup=copy;
            assert(game.page==Page::Bracket && game.cup.round==round);
            game.update(.016,p,true);assert(game.page==Page::Pool && game.home==pick);
            game.m.period=4;game.m.clock=0;game.m.score[0]=8;game.m.score[1]=7;
            game.update(.016,p,true);assert(game.page==Page::Final);
            game.update(.016,p,true);
        }
        assert(game.cup.winner(14)==pick);
        for(auto& g:game.cup.games)assert(g.a>=0 && g.b>=0 && g.a!=g.b);
        Cup loaded;assert(loaded.load(game.cup.save()));assert(!loaded.load("WP1 -1"));
    }
    {
        Game guide;guide.page=Page::Teams;guide.sizes[0]=30;guide.sizes[15]=24;
        auto key=[&](int code){
            Input p[2]={};p[0].pressed=code;guide.update(1./60,p,true);
        };
        key(X);assert(guide.page==Page::Gallery);
        key(Up);assert(guide.sheet==3);key(Down);assert(guide.sheet==0);
        key(Left);assert(guide.roster==15);key(Up);assert(guide.sheet==2);
        key(B);assert(guide.page==Page::Teams && guide.home==0);
    }
    std::cout<<"Menu, reconnection, 16 tournament paths and save checks passed"<<std::endl;
    // Exercise the whole clock and the ordinary controller path for all four rounds.
    Game runCup;
    for(int team=0;team<16;team++)runCup.teams[team].rating=96-team;
    Input controllers[2]={};
    auto button=[&](int code){
        controllers[0]={};
        controllers[0].pressed=code;
        runCup.update(1./60,controllers,false);
    };
    button(A);button(Down);button(Down);button(Right);button(Down);button(Left);button(A);
    for(int round=0;round<4;round++){
        assert(runCup.page==Page::Bracket && runCup.cup.current()>=0);
        button(A);
        auto& match=runCup.m;
        match.rng.seed(121+round);
        for(int frame=0;frame<60*600 && runCup.page==Page::Pool;frame++){
            auto& pad=controllers[0];pad={};
            if(match.freeThrow>0 && match.attack==0)pad.pressed=X;
            int swimmer=match.u[0].id;
            auto& player=match.s[swimmer];
            pad.move=(match.ball.p-player.p).unit();
            pad.held=RB;
            if(match.freeThrow>0){runCup.update(1./60,controllers,false);continue;}
            if(match.owner==swimmer){
                pad.move=(V{10.,0}-player.p).unit();
                if(player.p.x>8.65 || match.shotClock<2 || match.penalty>=0){
                    pad.aim={match.s[7].p.y>0?-.78:.78,-.05};
                    if(match.shooter<0)pad.pressed=RT;
                    if(match.wind<.91)pad.held|=RT;
                    else pad.released=RT;
                }
            }else if(match.attack==1){
                if(match.owner>=0){
                    V carrierPos=match.s[match.owner].p;
                    V goalSide=(V{-Half,0}-carrierPos).unit();
                    pad.move=(carrierPos+goalSide*1.04-player.p).unit();
                    if(!match.behind(swimmer))pad.held|=Y;
                }
            }
            runCup.update(1./60,controllers,false);
        }
        std::cout<<"Round "<<round+1<<" score "<<match.score[0]<<"-"<<match.score[1]<<std::endl;
        assert(runCup.page==Page::Final && match.score[0]>match.score[1]);
        button(A);
        auto saved=runCup.cup.save();
        assert(runCup.cup.load(saved));
    }
    assert(runCup.cup.winner(14)==0);
}
