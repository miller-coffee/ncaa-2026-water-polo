#include "Match.h"
namespace polo {
V Match::formation(int i) const{
    int d=dir(side(i)),k=s[i].slot;
    double front=clamp(d*ball.p.x+4.1,-6.5,10.1);
    constexpr double width[]={0,-5.85,-4.45,0,4.45,5.85,0};
    return {d*(front-(k>=2 && k<=4?4.25:0)),width[k]+.11*ball.p.y};
}
void Match::readAim(double real){
    // The goalkeeper reads a sustained shoulder cue. Changing sides costs
    // reaction time, and the existing push must decelerate in the water.
    double cue=std::abs(aim.x)>.33?dir(attack)*(aim.x>0?1.:-1.):0.;
    if(cue!=keeperRead.cue){keeperRead.cue=cue;keeperRead.dwell=0;}
    keeperRead.dwell+=real;
    if(keeperRead.dwell>=(keeperRead.commit==0?.18:.285)-.035*difficulty)
        keeperRead.commit=cue*clamp(std::abs(aim.x)*1.16,.55,1.);
}
V Match::tactic(int i){
    const int t=side(i),k=i%7,d=dir(t);
    Swimmer& a=s[i];
    Play& p=plays[t];
    if(!k){
        double y=clamp(ball.p.y*.26,-1.06,1.06);
        if(t!=attack && attack>=0 && !ball.shot && std::abs(ball.p.x)>3.5){
            // Shade toward a repeated corner before release, leaving the far post exposed.
            y=clamp(y+shotBias[attack]*(.23+.24*difficulty),-1.08,1.08);
        }
        if(ball.shot && ball.v.x*d<0)y=a.p.y;
        if(t!=attack && attack>=0 && keeperRead.commit!=0 &&
           (shooter>=0 || (inFlight() && ball.air<.16-.02*difficulty))){
            y=clamp(.13*ball.p.y+.94*keeperRead.commit,-1.08,1.08);
            a.block=.16;
        }
        if(ball.shot && ball.air>.255-.045*difficulty && ball.v.x*d<0){
            y=clamp(ball.p.y+ball.v.y*(-11.9*d-ball.p.x)/ball.v.x,-1.42,1.42);
            a.block=.24;
        }
        return {-11.9*d,y};
    }
    if(owner<0 && (sprint || !ball.shot)){
        if(sprint)return k==3?ball.p:V{-3.*d,(k==6?-7.65:(k-3)*2.55)};
        if(ball.to==i)return ball.p+ball.v*clamp((ball.p-a.p).len()/14.,.08,.65);
        if(ball.to<0){
            int closest=i;
            for(int n=t*7+1;n<t*7+7;n++)if(s[n].out<=0 && (s[n].p-ball.p).len()<(s[closest].p-ball.p).len())closest=n;
            if(closest==i)return ball.p+ball.v*.09;
        }
    }
    if(penalty>=0 && i==penalty)return a.p;
    if(t==attack || attack<0){
        if(i==owner)return {std::max(7.3,d*a.p.x)*d,clamp(a.p.y,-5.8,5.8)};
        if(p.left>0){
            if(i==p.runner)return p.goal;
            if(p.code==Right && i==p.picker)return p.left>2.7?p.screen:V{9.8*d,-p.goal.y*2};
        }
        return formation(i);
    }
    V mark=s[a.mark].p;
    double gap=p.left>0 && p.code==Right?.52:1.12;
    V guard=mark+(V{-Half*d,0}-mark).unit()*gap;
    if(a.mark==owner){
        guard=mark+(V{-Half*d,0}-mark).unit()*.78;
        if((a.p-mark).len()<1.5 && (shooter>=0 || hold>1.2))a.block=.22;
    }else if(p.left>0 && p.code==Left) guard=guard*.52+V{-9.*d,0}*.48;
    else if(std::abs(mark.y)>4 && std::abs(ball.p.y-mark.y)>5)guard=guard*.76+V{-9.*d,0}*.24;
    return guard;
}
void Match::decide(){
    if(owner<0 || human(owner)>=0 || practice)return;
    int i=owner,d=dir(attack);
    double distance=Half-d*s[i].p.x;
    double reaction=1.38-.2*difficulty;
    bool pressed=false;
    for(int opponent=7*(1-attack)+1;opponent<7*(1-attack)+7;opponent++){
        if(s[opponent].out<=0 && (s[opponent].p-s[i].p).len()<1.3 && s[opponent].v.len()>1.7)pressed=true;
    }
    if(pressed)reaction*=.53;
    if(cpuWind<=0 && hold<reaction && shotClock>1)return;
    if(cpuWind>0 || penalty>=0 || distance<6.3 || shotClock<1.2 || (distance<9 && hold>1.5)){
        if(cpuWind<=0 && shotClock>.42){cpuWind=.001;return;}
        if(cpuWind>0 && cpuWind<.34-.045*difficulty && shotClock>.06)return;
        shoot({(s[(1-attack)*7].p.y>0?-.79:.79),random()*1.16-.49},.28-.095*difficulty);
        return;
    }
    if(hold<2.15 && i%7!=0 && !pressed)return;
    int best=-1;double high=-100;
    for(int n=7*attack+1;n<7*attack+7;n++){
        if(n==i || s[n].out>0)continue;
        double open=5;
        V lane=s[n].p-s[i].p;
        for(int j=7*(1-attack)+1;j<7*(1-attack)+7;j++){
            if(s[j].out>0)continue;
            V relative=s[j].p-s[i].p;
            open=std::min(open,(relative-lane*clamp(relative.dot(lane)/std::max(.01,lane.dot(lane)),.2,1.)).len());
        }
        double quality=d*s[n].p.x-std::abs(s[n].p.y)*.45+open*1.3+random()*(3-difficulty)+(human(n)>=0?3:0);
        if(quality>high){high=quality;best=n;}
    }
    if(best>=0 && (high>d*s[i].p.x || hold>3.3 || i%7==0))pass(best,false);
}
void Match::flight(double dt){
    auto& b=ball;
    b.air+=dt;
    b.p=b.p+b.v*dt;b.vz-=Gravity*dt;b.z+=b.vz*dt;
    if(b.z<Radius){
        b.z=Radius;
        if(b.shot && b.v.len()>8 && b.vz> -6 && b.vz<-.7){
            b.vz*=-.48;b.v=b.v*.8;
        }else{b.shot=false;b.vz=0;b.v=b.v*std::exp(-dt*6);}
    }
    double x=std::abs(b.p.x),y=std::abs(b.p.y);
    if(x>=Half-Radius && b.v.x*b.p.x>0){
        if((std::abs(y-1.5)<.15 && b.z<1.04) || (y<1.62 && std::abs(b.z-.9)<.14)){
            if(b.shot)report(Report::Frame,b.from);
            b.v.x*=-.53;b.v.y*=.55;b.shot=false;b.to=-1;signal("OFF THE FRAME");return;
        }
        if(x>=Half+Radius){
            int t=b.p.x>0?0:1;
            if(y+Radius<1.5 && b.z+Radius<.9){
                ++score[t];stop(practice?0:1-t,"GOAL");
                scorer=b.from;
                if(scorer<0 || side(scorer)!=t)scorer=t*7+3;
                celebration=freeze=GoalSeconds;refTime=0;
                report(Report::Goal,scorer);
                for(auto& a:s){a.v={};a.throwTime=a.block=a.dribble=a.crawl=0;}
                s[scorer].face=(V{double(dir(t))*Half,0}-s[scorer].p).unit();
            }else{
                if(b.shot)report(Report::Miss,b.from);
                stop(practice?0:1-t,"GOAL THROW");
            }
            return;
        }
    }
    if(y>10.1){if(b.shot)report(Report::Miss,b.from);stop(practice?0:1-attack,"OUT OF PLAY");return;}
    for(int i=0;i<14;i++){
        auto& a=s[i];
        if(a.out>0 || (i==b.from && b.air<.26))continue;
        bool keeper=i%7==0,high=a.block>0;
        double reach=keeper?(high?.62:.38):high?.38:i==b.to?.73:.39;
        if(!b.shot && b.to>=0 && side(i)!=attack && !keeper){
            // A defender must see the pass and have time to react to its flight.
            if(b.air<.092 || (b.p-a.p).dot(a.face)<-.08)continue;
            reach=high?.295:.22;
        }
        if(b.shot && !keeper && high && b.z>.63){
            V raised=a.p+V{-a.face.y,a.face.x}*.19;
            if((raised-b.p).len()>.19)continue;
        }
        if((a.p-b.p).len()>reach || b.z>(high?1.2:.68))continue;
        if(b.shot && side(i)==attack)continue;
        if(b.shot && (keeper || high) && random()<.36){
            report(keeper?Report::Save:Report::Block,i);
            b.v.x*=-.33;b.v.y+=random()*4-2;b.vz=1.1;b.shot=false;b.air=0;b.from=i;b.to=-1;
            signal("DEFLECTION");return;
        }
        if(practice && i!=3){report(Report::Save,i);stop(0,"SAVE");return;}
        if(b.shot)signal(keeper?"SAVE":"BLOCK");
        take(i);return;
    }
    if(practice && b.air>1.8){stop(0,"TRY AGAIN");return;}
    if(!b.shot && b.air>.6 && b.z<=.12)b.to=-1;
}
void Match::step(double real,const Input* input){
    if(over)return;
    notice-=real;refTime-=real;
    walkOfficials(real*timeScale());
    if(lineup>0){
        lineup=std::max(0.,lineup-real);
        if(lineup<1.e-7)lineup=0;
        for(auto& a:s)a.stroke+=real*1.74;
        return;
    }
    if(freeThrow>0){restartStep(real,input);return;}
    if(freeze>0){
        freeze-=real;
        if(celebration>0){
            if(celebration<GoalSeconds-.3 && ((input[0].pressed | (users>1?input[1].pressed:0))&A))freeze=0;
            celebration=std::max(0.,freeze);
            if(freeze<=0){
                if(period>=7){over=true;return;}
                if(clock<=0 && !practice){whistle();return;}
                afterGoal(restart);
                return;
            }
        }
        if(freeze<=0)setup(restart);
        return;
    }
    for(int j=0;j<users;j++){
        auto& c=u[j];const Input& pad=input[j];
        int i=c.id;
        if(i<0)continue;
        if(!(pad.held&LB) || pad.aim.len()<.25)c.selected=false;
        if(pad.pressed&LB && shooter!=j && penalty<0 && !practice){
            int n=choose(i,pad.aim,true);
            if(n>=0){c.id=n;c.manual=true;c.lock=.35;}
            c.selected=pad.aim.len()>.25;
        }else if((pad.held&LB) && !c.selected && pad.aim.len()>.65 && shooter!=j && penalty<0 && !practice){
            int n=choose(i,pad.aim,true);
            if(n>=0){c.id=n;c.manual=true;c.lock=.35;}
            c.selected=true;
        }
        i=c.id;
        auto& a=s[i];
        for(int key:{Up,Right,Left,Down})if(pad.pressed&key)call(j,key);
        c.target=owner==i && !practice?choose(i,pad.aim.len()>.25?pad.aim:pad.move):-1;
        if(owner==i){
            if(shooter<0 && (pad.pressed&RT)){wind=0;shooter=j;aim={};keeperRead={};}
            if(shooter==j){
                wind+=real;
                if(pad.aim.len()>.12)aim={pad.aim.x,-pad.aim.y};
                readAim(real);
                if(pad.pressed&B){keeperRead={};shooter=-1;signal("CANCELLED",.45);}
                else if((pad.released&RT) || wind>=1.35){
                    double off=timing()-.68;
                    double error=std::max(0.,std::abs(off)-window());
                    signal(error==0?"GOOD RELEASE":off<0?"EARLY":"LATE",.65);
                    shoot({dir(attack)*aim.x,aim.y},error*2.45);
                }
            }else if(penalty<0 && pad.pressed&(A|Y))pass(c.target,(pad.pressed&Y)!=0);
        }else if(c.team!=attack && penalty<0){
            if(pad.held&Y)a.block=.16;
            if(owner>=0){
                if(pad.pressed&A)challenge(i,false);
                else if((pad.held&Y) || (pad.pressed&Right) ||
                    (pad.move.dot((s[owner].p-a.p).unit())>.64 && (a.p-s[owner].p).len()<.69))challenge(i,true);
                if(freeThrow>0)return;
            }
        }
    }
    double elapsed=real*timeScale();
    while(elapsed>1e-7 && !over && freeze<=0 && freeThrow<=0){
        double dt=std::min(elapsed,1./120);
        const double scale=timeScale();
        tick(dt,input);elapsed=(elapsed-dt)*timeScale()/scale;
    }
}
void Match::tick(double dt,const Input* input){
    if(cpuWind>0)cpuWind+=dt;
    time+=dt;hold+=dt;protectedTime-=dt;
    if(!practice && !sprint && penalty<0){clock=std::max(0.,clock-dt);shotClock=std::max(0.,shotClock-dt);}
    if(clock<=0 && !ball.shot){whistle();return;}
    if(shotClock<=0 && !ball.shot){stop(1-attack,"SHOT CLOCK");return;}
    for(auto& p:plays)p.left-=dt;
    // Rotate the vacated slot behind a driving carrier. The margin avoids repeated swaps.
    if(owner>=0 && owner%7 && plays[attack].left<=0 && !practice){
        double best=(s[owner].p-formation(owner)).len()-1.18;
        int pick=-1;
        for(int n=attack*7+1;n<attack*7+7;n++){
            if(n==owner || human(n)>=0 || s[n].out>0)continue;
            double gap=(s[owner].p-formation(n)).len();
            if(gap<best){best=gap;pick=n;}
        }
        if(pick>=0)std::swap(s[owner].slot,s[pick].slot);
    }
    for(auto& c:u)c.lock-=dt;
    if(owner<0 && !ball.shot && !sprint && ball.to<0)control(false);
    for(int i=0;i<14;i++){
        auto& a=s[i];
        a.block-=dt;a.cool-=dt;a.throwTime-=dt;
        if(a.out>0){if(a.out<=dt)reinstate(i);else a.out-=dt;a.p={-11.7*dir(side(i)),9.6};a.v={};continue;}
        if(practice && i!=3 && i!=7)continue;
        int j=human(i);
        V move=j>=0?input[j].move:tactic(i)-a.p;
        if(j>=0 && j!=shooter && (winding() || inFlight())){
            V forward=inFlight()?ball.v.unit():(V{dir(attack)*Half,0}-s[owner].p).unit();
            move=V{-forward.y,forward.x}*move.x-forward*move.y;
        }
        if(sprint && hold>7 && i%7==3 && move.len()<.1)move=(ball.p-a.p).unit();
        if(j<0){
            move=move*2.2;
            if(move.len()>1)move=move.unit();
            if(i%7 && !sprint)for(int n=0;n<14;n++){
                if(n==i || s[n].out>0)continue;
                bool same=side(n)==side(i);
                double gap=same?2.18:.83;
                if(n==a.mark || (plays[side(i)].left>0 && plays[side(i)].picker==i))gap=.68;
                V sep=a.p-s[n].p+(a.v-s[n].v)*.17;
                double r=sep.len();
                if(r<gap)move=move+sep.unit()*((gap-r)*(same?1.55:1.2));
            }
        }
        if(move.len()>1)move=move.unit();
        bool fast=j>=0?(input[j].held&RB)!=0:sprint || (owner<0 && !ball.shot);
        fast=fast && a.stamina>.025 && move.len()>.15;
        a.stamina=clamp(a.stamina+dt*(fast?-.115:.054),0,1);
        if(penalty>=0 && i%7)move={};
        double speed=(fast?2.36:1.65)*(.82+.18*a.stamina)*(.82+.002*rating[side(i)]);
        bool diving=i%7==0 && a.block>0;
        if(diving)speed=4.1;
        if(owner==i)speed*=shooter>=0 || cpuWind>0?.14:fast?.74:.83;
        if(j<0 && owner>=0 && a.mark==owner && a.stamina>.1)speed*=1.12;
        a.v=a.v+(move*speed-a.v)*std::min(1.,dt*(diving?18:7));
        bool pushing=i==owner && shooter<0 && cpuWind<=0 && penalty<0 && a.v.len()>.56 && hold>.11;
        a.dribble=clamp(a.dribble+dt*(pushing?5.:shooter>=0?-19.:-7.),0,1);
        double target=a.block>0?0.:clamp((a.v.len()-.23)*.85,0,1);
        a.crawl+=clamp(target-a.crawl,-dt*3.6,dt*3.2);
        a.p=a.p+a.v*dt;
        a.stroke+=dt*(2.12+std::min(5.92,a.v.len()*(owner==i?3.17:2.29)));
        V previous=a.face;
        if(i%7==0 && i!=owner && (ball.p-a.p).len()>.5)a.face=(ball.p-a.p).unit();
        else if(a.v.len()>.3)a.face=a.v.unit();
        else if(i!=owner && (ball.p-a.p).len()>.1)a.face=(ball.p-a.p).unit();
        if(i==owner && (shooter>=0 || cpuWind>0 || a.v.len()<.3))a.face=(V{dir(attack)*Half,0}-a.p).unit();
        if(shooter<0 && cpuWind<=0 && previous.len()>.9){
            double turn=std::atan2(previous.x*a.face.y-previous.y*a.face.x,previous.dot(a.face));
            double angle=clamp(turn,-dt*10.,dt*10.);
            a.face=previous*std::cos(angle)+V{-previous.y,previous.x}*std::sin(angle);
        }
        for(int k=0;k<i;k++){
            if(s[k].out>0)continue;
            V delta=a.p-s[k].p;
            double dist=delta.len();
            if(dist<.57){
                V sep=(dist>.001?delta.unit():V{0,1})*((.57-dist)*.5);
                a.p=a.p+sep;s[k].p=s[k].p-sep;
            }
        }
        a.p.x=clamp(a.p.x,-12.18,12.18);a.p.y=clamp(a.p.y,-Width,Width);
    }
    if(owner>=0){
        ball.p=hand(owner);ball.z=height(owner);
        for(int k=0;k<14 && penalty<0 && protectedTime<=0;k++){
            if(side(k)==attack || k%7==0 || s[k].out>0 || human(k)>=0 || s[k].cool>0)continue;
            double range=(s[k].p-s[owner].p).len();
            bool pressing=plays[side(k)].code==Right && plays[side(k)].left>0;
            if(pressing && behind(k) && range<.91){challenge(k,true);break;}
            if(range<1.05 && hold>.78 && random()<dt*(pressing?.64:.32+.065*difficulty)){
                challenge(k,false);break;
            }
        }
        if(freeThrow<=0)decide();
    }else flight(dt);
}
}
