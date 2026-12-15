#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace polo {
constexpr double Half=12.5, Width=9.8, Radius=.11, Gravity=9.81;
inline double clamp(double v,double a,double b){return std::max(a,std::min(v,b));}
struct V {
    double x=0,y=0;
    V operator+(V b) const{return {x+b.x,y+b.y};}
    V operator-(V b) const{return {x-b.x,y-b.y};}
    V operator*(double k) const{return {x*k,y*k};}
    double dot(V b) const{return x*b.x+y*b.y;}
    double len() const{return std::sqrt(dot(*this));}
    V unit() const{return *this*(1/std::max(.00001,len()));}
};
inline int side(int i){return i/7;}
inline int dir(int t){return t==0?1:-1;}
enum Button { Up=1,Down=2,Left=4,Right=8,Menu=16,Back=32,LB=256,RB=512,A=4096,B=8192,X=16384,Y=32768,RT=65536 };
struct Input {
    V move,aim;
    int held=0,pressed=0,released=0;
};
constexpr double GoalSeconds=6.4,LineupSeconds=2.4;
enum class Report { None, Take, Pass, Steal, Save, Block, Miss, Frame, Foul, Goal, Restart };
struct Broadcast {
    Report kind=Report::None;
    int first=-1,second=-1,serial=0;
};
enum class Call { None, Ordinary, Exclusion, Penalty };
struct Swimmer {
    V p,v,face;
    double crawl=0,stamina=1,block=0,out=0,cool=0,stroke=0,throwTime=0,dribble=0;
    int fouls=0;
    int mark=0,slot=0;
};
struct Ball {
    V p,v;
    double z=Radius,vz=0,air=0;
    int from=-1,to=-1;
    bool shot=false,wet=false;
};
struct User {
    int team=0,id=-1,target=-1;
    bool manual=false,selected=false;
    double lock=0;
};
struct Play {
    int code=0,runner=-1,picker=-1;
    double left=0;
    V goal,screen;
    std::string name;
};
struct Match {
    Swimmer s[14];
    Ball ball;
    User u[2];
    Play plays[2];
    int users=1,owner=-1,attack=-1,score[2]={},period=1,seconds=120,difficulty=1;
    int shooter=-1,penalty=-1,restart=-1;
    bool practice=false,assist=false,over=false,sprint=false;
    double clock=120,shotClock=30,time=0,hold=0,wind=0,freeze=0,notice=0;
    double rating[2]={90,90};
    double shotBias[2]={};
    int scorer=-1,refTeam=-1,refNumber=0,refSerial=0;
    double cpuWind=0;
    V launch;
    struct Read { double cue=0,dwell=0,commit=0; } keeperRead;
    bool inFlight() const{return ball.shot && owner<0 && ball.from>=0 && freeze<=0 && !over;}
    bool winding() const{return owner>=0 && (shooter>=0 || cpuWind>0);}
    double timeScale() const{return (winding() || inFlight())?.26:1.;}
    void readAim(double real);
    Call rulingType=Call::None;
    int offender=-1,refSide=1;
    double refX[2]={-3.,3.},stride[2]={},pace[2]={},reentry[2]={};
    V foulSpot;
    bool behind(int i) const;
    bool clearChance(int i) const;
    void challenge(int i,bool press);
    void restartStep(double real,const Input* input);
    void walkOfficials(double real);
    void reinstate(int i);
    Broadcast broadcast;
    void report(Report kind,int first,int second=-1){broadcast={kind,first,second,broadcast.serial+1};}
    double lineup=0;
    void afterGoal(int team);
    double celebration=0,refTime=0,freeThrow=0,protectedTime=0;
    std::string ruling;
    V aim;
    std::string message;
    std::mt19937 rng{719};
    double random(){return std::generate_canonical<double,32>(rng);}
    int human(int i) const;
    void start(int count,bool versus,bool training,int length);
    void setup(int team);
    void control(bool change);
    void take(int i);
    void call(int player,int key);
    int choose(int i,V direction,bool switching=false) const;
    void pass(int to,bool wet);
    void shoot(V target,double error);
    void step(double real,const Input* input);
    void tick(double dt,const Input* input);
    void flight(double dt);
    V tactic(int i);
    void decide();
    void foul(int i,bool ordinary=false);
    V formation(int i) const;
    void signal(std::string msg,double duration=1.5){message=msg; notice=duration;}
    void stop(int team,std::string msg);
    void whistle();
    V hand(int i) const;
    double height(int i) const;
    double timing() const{return clamp(wind/1.35,0,1);}
    double window() const{return assist?.175:.085;}
};
}
