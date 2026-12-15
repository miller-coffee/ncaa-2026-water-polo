#include "Match.h"
namespace polo {
int Match::human(int i) const {
    for(int j=0;j<users;++j) if(u[j].id==i) return j;
    return -1;
}
void Match::start(int count,bool versus,bool training,int length){
    *this=Match{};
    users=count; u[1].team=versus?1:0; practice=training;
    clock=seconds=length;
    setup(training?0:-1);
}
void Match::setup(int team){
    keeperRead={};
    lineup=cpuWind=celebration=freeThrow=protectedTime=refTime=0;scorer=refTeam=-1;
    offender=-1;rulingType=Call::None;
    owner=attack=shooter=penalty=-1; ball={}; sprint=team<0; hold=wind=0; shotClock=30;
    for(int t=0;t<2;t++){
        plays[t]={};
        for(int k=0;k<7;k++){
            int i=t*7+k;
            Swimmer& a=s[i];
            a.v={}; a.crawl=0;a.slot=k; a.mark=(1-t)*7+k; a.face={double(dir(t)),0};a.dribble=0;
            const V line[]={{-11.9,0},{-1.2,-6},{-4.9,-4.2},{-4.9,0},{-4.9,4.2},{-1.2,6},{-1.2,0}};
            a.p={dir(t)*line[k].x,line[k].y};
            if(sprint && k)a.p={-12.*dir(t),k==6?-7.65:(k-3)*2.55};
            if(sprint && k==0)a.p.y=1.1;
            if(practice && k) a.p={-10.+t*2,(k-3.5)*2.};
            if(sprint)a.stamina=1;
        }
    }
    if(practice)s[3].p={6,0};
    if(team>=0){notice=0;take(team*7+3);}
    else {control(true);signal("SPRINT  /  Swim to the ball",2);}
}
void Match::afterGoal(int team){
    // Both field units face one another from their own half. Keep the keeper
    // in the cage and the restarting cap closest to the centre spot.
    for(int i=0;i<14;i++){
        auto& a=s[i];
        a.out=a.cool=a.throwTime=a.block=0;
    }
    setup(team);
    if(practice)return;
    constexpr double lanes[]={0,-7.5,-4.6,0,2.5,5.,7.5};
    for(int i=0;i<14;i++){
        const int t=side(i),k=i%7;
        if(k)s[i].p={-dir(t)*(i==owner?.74:1.48),i==owner?-.32:lanes[k]};
    }
    ball.p=hand(owner);ball.z=height(owner);
    lineup=LineupSeconds;
    control(true);
    report(Report::Restart,owner);
}
void Match::control(bool change){
    for(int j=0;j<users;++j){
        auto& c=u[j];
        if(change || (c.id>=0 && s[c.id].out>0)){c.manual=false;c.lock=0;c.id=-1;}
    }
    for(int j=0;j<users;++j){
        auto& c=u[j];
        if(c.manual || (c.lock>0 && owner<0))continue;
        if(owner>=0 && side(owner)==c.team && human(owner)>=0 && c.id>=0)continue;
        int best=-1; double cost=1e4;
        for(int k=0;k<7;k++){
            int i=c.team*7+k;
            if(s[i].out>0 || (human(i)>=0 && human(i)!=j))continue;
            double d=(s[i].p-ball.p).len()+(k==0?10:0);
            if(i==owner)d=-100;
            else if(owner>=0 && s[i].mark==owner)d-=1.5;
            if(d<cost){best=i;cost=d;}
        }
        if(best>=0 && best!=c.id){c.id=best;c.lock=.35;}
    }
}
void Match::take(int i){
    bool change=attack!=side(i);
    if(ball.shot)report(i%7?Report::Block:Report::Save,i);
    else if(ball.from>=0 && !change && i!=ball.from && ball.to==i)report(Report::Pass,ball.from,i);
    else report(change && attack>=0?Report::Steal:Report::Take,i);
    if(change){
        protectedTime=0;
        for(int k=0;k<14;k++)s[k].slot=k%7;
        shotClock=30;
        for(auto& a:plays)a={};
        for(int k=0;k<7;k++)reinstate(side(i)*7+k);
    }else if(ball.shot)shotClock=20;
    if(sprint)notice=0;
    keeperRead={};cpuWind=0;attack=side(i);owner=i;hold=0;shooter=-1;sprint=false;
    ball={};ball.p=hand(i);ball.z=height(i);
    control(change);
}
V Match::hand(int i) const{
    const auto& a=s[i];V f=a.face;
    double swim=a.dribble;
    double forward=(shooter>=0 || cpuWind>0?-.16:.16)*(1-swim)+(.57+.05*std::sin(a.stroke*2))*swim;
    V p=a.p+f*forward+V{-f.y,f.x}*(.32*(1-swim)+.035*swim*std::cos(a.stroke));
    return {clamp(p.x,-12.35,12.35),clamp(p.y,-9.86,9.86)};
}
double Match::height(int i) const{
    const auto& a=s[i];
    double lift=.56+.035*std::sin(time*5+i)+(shooter>=0 || cpuWind>0?.39:0);
    return lift*(1-a.dribble)+a.dribble*(.095+.022*std::sin(a.stroke*2));
}
int Match::choose(int i,V direction,bool switching) const{
    int best=-1;double high=-1e6;
    for(int k=0;k<7;k++){
        int n=side(i)*7+k;
        if(i==n || s[n].out>0 || (switching && human(n)>=0))continue;
        V d=s[n].p-s[i].p;
        double weight=direction.len()>.25?direction.unit().dot(d.unit())*20-d.len()*.16:
           switching?(n==owner?100:-(ball.p-s[n].p).len()):dir(side(i))*s[n].p.x*.45-d.len()*.20;
        if(!switching && direction.len()<=.25 && human(n)>=0) weight+=7;
        if(weight>high){high=weight;best=n;}
    }
    return best;
}
void Match::call(int player,int key){
    int t=u[player].team,i=u[player].id;
    Play& p=plays[t];p={};
    if(key==Down){signal("RESET");return;}
    int n=choose(i,{},true);
    if(n<0)return;
    if(n%7==0)n=t*7+(i%7==2?4:2);
    p.runner=n;p.picker=i;p.code=key;p.left=5;
    if(t==attack){
        if(n==owner)n=p.runner=t*7+(owner%7==1?5:1);
        p.goal={dir(t)*10.,s[n].p.y>0?-.85:.85};
        p.picker=t*7+(n%7==2?4:2);
        if(p.picker==owner)p.picker=t*7+(n%7==3?1:3);
        p.screen=s[s[n].mark].p+V{dir(t)*.48,0};
        if(key==Left)p.goal={dir(t)*6.,s[n].p.y>0?7.:-7.};
        p.name=key==Up?"DRIVE":key==Right?"PICK AND ROLL":"CLEAR OUT";
    }else{
        if(key==Up){std::swap(s[i].mark,s[n].mark);u[player].manual=true;}
        p.goal=s[s[n].mark].p;
        p.name=key==Up?"SWITCH":key==Right?"PRESS":"DROP";
    }
    signal(p.name);
}
void Match::pass(int to,bool wet){
    if(to<0 || owner<0)return;
    int from=owner;
    s[from].dribble=0;
    V start=hand(from);
    double flightTime=clamp((s[to].p-start).len()/13.,.24,1.6);
    V lead=s[to].p+s[to].v*flightTime;
    if(wet)lead=lead+(s[to].v.len()>.3?s[to].v.unit():V{double(dir(attack)),0})*.65;
    ball={};ball.p=start;ball.z=height(from);ball.from=from;ball.to=to;ball.wet=wet;
    ball.v=(lead-start)*(1/flightTime);
    ball.vz=((wet?.08:.48)-ball.z)/flightTime+Gravity*flightTime*.5;
    s[from].throwTime=.3;owner=shooter=-1;
}
void Match::shoot(V target,double error){
    int i=owner;
    if(i<0)return;
    double pressure=0;
    for(int k=0;k<14;k++)if(side(k)!=attack && s[k].out<=0 && (s[k].p-s[i].p).len()<1.55)
        pressure+=s[k].block>0?.42:.15;
    s[i].dribble=0;
    V start=hand(i);
    double distance=Half-dir(attack)*start.x;
    double spread=(error+.13*(1-s[i].stamina)+pressure+.08*(1-s[i].face.x*dir(attack))+.035*std::abs(start.y))*(.42+distance*.085);
    double speed=16.5+rating[attack]*.035-2*error;
    V end={dir(attack)*(Half+.12),target.x*1.34+spread*(2*random()-1)};
    shotBias[attack]=.53*shotBias[attack]+.47*clamp(end.y,-1.,1.);
    double z=.46+target.y*.31+spread*(random()-.5);
    double duration=std::max(.07,(end-start).len()/speed);
    launch=start;
    ball={};ball.from=i;ball.p=start;ball.z=height(i);ball.shot=true;
    ball.v=(end-start)*(1/duration);
    ball.vz=(z-ball.z)/duration+Gravity*.5*duration;
    cpuWind=0;owner=shooter=penalty=-1;s[i].throwTime=.35;
}
void Match::stop(int team,std::string msg){
    keeperRead={};cpuWind=0;freeze=1.35;restart=team;shooter=penalty=owner=-1;ball.v={};signal(msg,1.35);
}
void Match::reinstate(int i){
    if(s[i].out>0){s[i].out=0;reentry[side(i)]=1.55;}
}
bool Match::behind(int i) const{
    if(owner<0)return false;
    auto& carrier=s[owner];
    V line=carrier.v.len()>.55?carrier.v.unit():carrier.face;
    return (s[i].p-carrier.p).unit().dot(line)<-.38;
}
bool Match::clearChance(int i) const{
    V p=s[owner].p,goal={dir(attack)*Half,0},path=goal-p;
    if(path.x*dir(attack)>6. || std::abs(p.y)>5.5 || s[owner].face.dot(path.unit())<.25)return false;
    for(int k=side(i)*7+1;k<side(i)*7+7;k++){
        if(k==i || s[k].out>0)continue;
        V off=s[k].p-p;double along=off.dot(path.unit());
        if(along>.05 && along<path.len() && (off-path.unit()*along).len()<.96)return false;
    }
    return true;
}
void Match::challenge(int i,bool press){
    if(owner<0 || side(i)==attack || freeThrow>0 || penalty>=0 || s[i].out>0 || practice)return;
    auto& a=s[i];double dist=(a.p-s[owner].p).len();
    if(dist>(press?.91:1.13))return;
    // Deliberate pressure or a reach through the swimmer is contact, not a ball-only play.
    if(behind(i)){foul(i);return;}
    if(press || a.cool>0)return;
    a.cool=1.55;
    V reach=ball.p-a.p;
    double range=reach.len();
    double exposed=clamp((.81-range)/.41,0,1);
    double angle=clamp(.55+.45*a.face.dot(reach.unit()),.1,1.);
    double odds=(.04+.08*s[owner].dribble)*exposed*angle*(.62+.38*a.stamina);
    if(human(i)<0)odds*=.82+.15*difficulty;
    if(shooter<0 && cpuWind<=0 && dist<.94 && range<.76 && random()<odds){
        take(i);signal("STEAL");return;
    }
    if(random()<(dist<.76?.43:.22))foul(i,true);
    else if(human(i)>=0)signal("REACH MISSED",.55);
}
void Match::foul(int i,bool ordinary){
    if(owner<0 || side(i)==attack || freeThrow>0 || penalty>=0 || s[i].out>0)return;
    bool pen=!ordinary && clearChance(i);
    report(Report::Foul,owner,i);
    offender=i;foulSpot=s[i].p;refSide=s[owner].p.y>0?1:0;
    keeperRead={};shooter=-1;cpuWind=0;refTeam=side(i);refNumber=1+i%7;refTime=4.6;
    ++refSerial;freeThrow=3.;protectedTime=3.;
    rulingType=ordinary?Call::Ordinary:pen?Call::Penalty:Call::Exclusion;
    if(ordinary){
        ruling="ORDINARY FOUL";
    }else if(pen){
        penalty=owner;++s[i].fouls;
        s[owner].p={7.5*dir(attack),0};s[owner].face={double(dir(attack)),0};
        ruling="PENALTY FOUL";
    }else{
        ++s[i].fouls;s[i].out=20;
        ruling="EXCLUSION";
    }
    if(!ordinary)shotClock=std::max(shotClock,20.);
    notice=hold=0;
    for(auto& a:s){a.v={};a.block=a.crawl=a.throwTime=a.dribble=0;}
    ball.p=hand(owner);ball.z=height(owner);
    control(false);
}
void Match::restartStep(double real,const Input* input){
    bool cancel=false;
    for(int j=0;j<users;j++)if(u[j].team==attack && (input[j].pressed&X))cancel=true;
    double dt=std::min(real,freeThrow);
    for(int k=7*refTeam;k<7*refTeam+7;k++){
        auto& a=s[k];
        if(a.out>0 && k!=offender)continue;
        V away=a.p-s[owner].p;
        double len=away.len();
        if(len<1.95-1.e-6){
            V direction=len<.001?V{double(dir(attack)),0}:away.unit();
            // At the boundary, back off along the wall toward the nearest legal point.
            V center=s[owner].p;
            V target=center+direction*1.95;
            if(std::abs(target.x)>12.18 || std::abs(target.y)>Width){
                double bestDistance=1.e6;
                auto consider=[&](V candidate){
                    if(std::abs(candidate.x)>12.18 || std::abs(candidate.y)>Width)return;
                    double distance=(candidate-a.p).len();
                    if(distance<bestDistance){target=candidate;bestDistance=distance;}
                };
                for(double sign:{-1.,1.}){
                    double x=sign*12.18,y=sign*Width;
                    double dx=x-center.x,dy=y-center.y;
                    for(double along:{-1.,1.}){
                        if(std::abs(dx)<1.95)consider({x,center.y+along*std::sqrt(1.95*1.95-dx*dx)});
                        if(std::abs(dy)<1.95)consider({center.x+along*std::sqrt(1.95*1.95-dy*dy),y});
                    }
                }
            }
            V retreat=target-a.p;
            a.p=a.p+retreat.unit()*std::min(retreat.len(),1.65*dt);
            a.face=(s[owner].p-a.p).unit();
        }
        a.stroke+=dt*2.;
    }
    freeThrow=cancel?0:std::max(0.,freeThrow-real);
    if(freeThrow<1.e-6){
        freeThrow=0;
        if(penalty>=0){
            for(int n=0;n<14;n++)if(n!=owner && n%7 && dir(attack)*s[n].p.x>6)s[n].p.x=6.*dir(attack);
        }
        s[offender].cool=0;
        if(s[offender].out>0)s[offender].p={-11.7*dir(refTeam),9.6};
    }
    protectedTime=freeThrow;
}
void Match::walkOfficials(double real){
    for(int r=0;r<2;r++){
        reentry[r]=std::max(0.,reentry[r]-real);
        double target=clamp(ball.p.x*.86+(r?3.4:-3.4),-11.7,11.7);
        double desired=freeThrow>0 || freeze>0?0.:clamp((target-refX[r])*1.8,-2.25,2.25);
        pace[r]+=(desired-pace[r])*(1.-std::exp(-real*9.));
        refX[r]+=pace[r]*real;stride[r]+=std::abs(pace[r])*real*4.16;
    }
}
void Match::whistle(){
    if((period==4 || period>=6) && score[0]!=score[1]){over=true;signal("FINAL");return;}
    ++period;clock=period<=4?seconds:std::min(180,seconds);
    stop(-1,period<=4?"END OF QUARTER":period<=6?"OVERTIME":"SUDDEN VICTORY");
}
}
