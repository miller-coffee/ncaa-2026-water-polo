#include "Geometry.h"
#include "Misc/FileHelper.h"
namespace arena {
namespace {
struct Vertex { float x,y,z,u,v,weight[6],fabric;
    float jaw,lowerLip,upperLip,corner,cheek,brow,upperLid,lowerLid,clavicle,curl[3];
};
static_assert(sizeof(Vertex)==96);
struct Rig { TArray<Vertex> vertices; TArray<int32> faces; };
struct Model {
    Rig lod[12];
    Model(){
        TArray<uint8> data;
        if(!FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("League/Freestyle.bin"))))return;
        if(data.Num()<4 || FMemory::Memcmp(data.GetData(),"WPR2",4))return;
        int offset=4;
        for(auto& r:lod){
            if(data.Num()-offset<8)return;
            int32 n,l;
            FMemory::Memcpy(&n,data.GetData()+offset,4);FMemory::Memcpy(&l,data.GetData()+offset+4,4);offset+=8;
            if(n<=0 || n>20000 || l<=0 || l>120000 || l%3 || data.Num()-offset<n*96+l*4)return;
            r.vertices.SetNumUninitialized(n);r.faces.SetNumUninitialized(l);
            FMemory::Memcpy(r.vertices.GetData(),data.GetData()+offset,n*96);offset+=n*96;
            FMemory::Memcpy(r.faces.GetData(),data.GetData()+offset,l*4);offset+=l*4;
            for(int k:r.faces)if(k<0 || k>=n){r.faces.Reset();return;}
        }
    }
};
const Model& person(){static const Model human;return human;}
struct Bone {
    F3 origin,base;
    FQuat rotation;
    void set(F3 a,F3 b,F3 x,F3 y){
        origin=a;base=x;
        rotation=FQuat::FindBetweenNormals((b-a).GetSafeNormal(),(y-x).GetSafeNormal());
    }
    F3 apply(F3 p)const{return base+rotation.RotateVector(p-origin);}
};
}
// Paired arm directions in the swimmer's rolling frame. Prescribing the elbow
// as well as the wrist avoids a pole flip when the hand passes the shoulder.
struct CrawlKey { F3 upper,fore; };
CrawlKey crawlPose(double phase){
    static const CrawlKey keys[]={
        {{ .94,.28, .24},{ .94,-.22,-.29}}, // entry
        {{ .99,.15, .02},{ .96,-.15,-.23}},
        {{ .98,.18,-.06},{ .90,-.11,-.42}}, // extend below the surface
        {{ .94,.31,-.14},{ .63,-.20,-.79}},
        {{ .77,.49,-.40},{ .27,-.38,-.94}}, // high elbow catch
        {{ .48,.60,-.64},{ .21,-.61,-.89}},
        {{ .03,.63,-.80},{ .26,-.71,-.79}},
        {{-.42,.51,-.77},{ .29,-.54,-.83}}, // pull past the chest
        {{-.77,.36,-.55},{ .15,-.42,-.95}},
        {{-.92,.28,-.25},{-.28,-.31,-.92}},
        {{-.96,.22, .07},{-.68,-.12,-.71}}, // drive the palm toward the hip
        {{-.87,.26, .48},{-.83, .28,-.52}},
        {{-.63,.35, .69},{-.61, .61,-.51}}, // elbow exits first
        {{-.34,.46, .82},{-.16, .86,-.47}},
        {{ .08,.46, .89},{ .56, .66,-.48}},
        {{ .44,.45, .79},{ .88, .18,-.40}}, // relaxed recovery
        {{ .71,.43, .57},{ .95,-.15,-.26}},
        {{ .88,.32, .39},{ .95,-.25,-.19}}
    };
    double frame=std::fmod(phase*9./PI,18.);
    int j=int(frame);double t=frame-j;
    auto smooth=[&](F3 CrawlKey::*field){
        F3 a=keys[(j+17)%18].*field,b=keys[j].*field,c=keys[(j+1)%18].*field,d=keys[(j+2)%18].*field;
        return (b+.5*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*b-3*c+d-a)))).GetSafeNormal();
    };
    return {smooth(&CrawlKey::upper),smooth(&CrawlKey::fore)};
}
void swimmer(Mesh& mesh,Mesh& dermis,const polo::Match& m,int i,Tint skin,Tint cap,bool close,double height,double build,int variant,pool::Contact* contact,bool draw){
    using namespace polo;
    const Model& model=person();
    const auto& a=m.s[i];
    bool hero=m.celebration>0 && i==m.scorer, goal=m.celebration>0 && side(i)==side(m.scorer);
    bool holding=m.owner==i,high=holding && (m.shooter>=0 || m.cpuWind>0);
    bool guilty=m.freeThrow>0 && m.offender==i;
    bool follow=m.inFlight() && m.ball.from==i;
    double age=3.-m.freeThrow;
    double regret=guilty?clamp((age-1.46)*2.8,0.,1.):0.;
    double release=a.throwTime>0?clamp(1.-a.throwTime/.35,0.,1.):0.;
    double coil=high?clamp((m.cpuWind>0?m.cpuWind:m.wind)*4.,0.,1.):0.;
    double goalAge=m.celebration>0?GoalSeconds-m.celebration:0.;
    auto ramp=[&](double start,double stop){
        double t=clamp((goalAge-start)/(stop-start),0.,1.);
        return t*t*(3.-2.*t);
    };
    double surge=ramp(.05,.72)-ramp(1.16,1.86);
    double salute=ramp(1.5,2.4)-ramp(4.23,5.78);
    double gesture=ramp(4.11,4.91)-ramp(5.4,6.36);
    double time=m.time+(m.freeThrow>0?age:0)+goalAge+(m.lineup>0?LineupSeconds-m.lineup:0.);
    double cycle=a.stroke+i*1.78+goalAge*3.6;
    double swim=holding?a.dribble:a.crawl;
    swim=swim*swim*(3.-2.*swim);
    if(goal || high || a.block>0 || a.throwTime>0)swim=0;
    double pump=std::sin((goalAge-2.4)*4.6);
    // Stagger breath, gaze, effort and speech so the face never freezes at
    // the apex of a gesture. Each signal drives separate muscle groups.
    double breath=.5+.5*std::sin(time*(2.68+1.2*swim)+variant*1.63);
    double grin=hero?(ramp(.12,.72)-ramp(5.29,6.39))*(.84+.12*pump):goal?.45*salute:0.;
    double shout=hero?(.94*surge+salute*(.47+.28*std::sin(goalAge*7.4))+.31*gesture):goal?.34*salute:0.;
    double effort=clamp(.22*swim+.76*coil+.62*(a.block>0)+.42*std::sin(release*PI)+.27*(1.-a.stamina),0.,1.);
    double gape=clamp(shout+.025+.12*swim+.13*breath+.12*effort-.23*regret,0.,1.);
    double blink=1.-clamp((std::abs(std::remainder(time+i*.64,3.14+.118*(variant%7)))-.016)/.079,0.,1.);
    double squint=clamp(.38*effort+.26*regret+.27*shout+.24*grin,0.,.66);
    double lids=blink+(1.-blink)*(.08+.92*squint);
    double gaze=.0014*std::sin(time*2.4+i)+.0028*regret+.002*gesture;
    double lookUp=.0016*surge-.0027*regret+.0007*std::sin(time*3.1+variant);
    auto browLift=[&](double y){
        double inside=clamp((.05-std::abs(y))/.032,0.,1.);
        return .0023*grin+inside*(.007*regret-.005*effort-.004*shout)+
               (y>0?.0024:-.001)*regret+.0009*std::sin(3.*time+y*41.);
    };
    double size=height/1.747455;
    double lift=hero?.203*surge+(.152+.036*pump)*salute+.085*gesture:
        high?.16:follow?.16*(1.-release*release):a.block>0?.155:goal?.093*salute:0.;
    double rise=.138+.009*breath+lift-.171*swim+.016*std::sin(5.8*time+i)+.009*swim*std::sin(2*cycle-.32);
    V f=a.face;
    if(m.celebration>0 && !hero && (m.s[m.scorer].p-a.p).len()>.1){
        V watch=(m.s[m.scorer].p-a.p).unit();
        double delta=std::atan2(f.x*watch.y-f.y*watch.x,f.dot(watch));
        double turn=delta*ramp(.11+(i%3)*.09,1.42);
        f=f*std::cos(turn)+V{-f.y,f.x}*std::sin(turn);
    }
    if(hero){
        double turn=-.18*surge+.39*salute-.61*gesture;
        f=f*std::cos(turn)+V{-f.y,f.x}*std::sin(turn);
    }
    V r={-f.y,f.x};
    F3 F=pos(f,0)*.01,R=pos(r,0)*.01,Z=F3::UpVector;
    F3 center=pos(a.p,rise);
    double dive=i%7==0 && a.block>0?clamp(a.v.dot(r)*.28,-1.,1.):0.;
    auto world=[&](F3 p){return center+(p.X*F+p.Y*R+p.Z*Z)*(100*size);};
    FQuat rot=FRotationMatrix::MakeFromXZ(F,Z).ToQuat();
    double lean=.092+swim*(1.263+.024*std::sin(2*cycle-.65));
    double roll=-(holding?.355:.45)*swim*std::sin(cycle+.06);
    roll+=.48*coil+(a.throwTime>0?(.48-1.1*clamp(release*2.6,0.,1.))*(1.-release):0.);
    lean+=.19*std::sin(release*PI)+.13*regret;
    if(hero)lean+=.13*gesture-.14*surge-.078*salute;
    // The upper spine bends through an arc into a rigid head. Rotating
    // successive neck sections preserves their thickness under extension.
    double pitch=.105+.024*std::cos(2.*cycle-.45);
    double curve=(lean-pitch)/.154;
    double ca=std::cos(lean),sa=std::sin(lean);
    FQuat torso=FQuat(F3::RightVector,lean)*FQuat(Z,roll);
    auto trunk=[&](F3 p){
        // Rotate the spine from vertical sculling to prone crawl. Keep the gaze level.
        double h=p.Z-.577;
        double twist=roll*clamp(1.+h*1.15,.33,1.);
        // Expand the rib cage on inspiration, leaving the pelvis and neck stable.
        double chest=clamp(1.-std::abs(h+.088)*4.7,0.,1.);
        double w=build*(1.+chest*(.014+.025*breath)+.028*clamp(-h*3.,0.,1.));
        p.X+=chest*clamp(p.X*9.,-1.,1.)*(.009*breath-.006);
        if(p.Z>.68 && p.X>.045){
            double sidePull=p.Y>0?1.:-1.;
            double nose=clamp((p.X-.09)*24.,0.,1.)*clamp(1.-std::abs(p.Z-.781)*48.,0.,1.);
            p.Y+=nose*.0018*sidePull*effort*clamp(std::abs(p.Y)*112,0.,1.);
        }
        double x=p.X*std::cos(twist)-p.Y*std::sin(twist);
        double y=(p.Y*std::cos(twist)+p.X*std::sin(twist))*w;
        F3 q(x*ca+h*sa,y,h*ca-x*sa);
        // Slide the shoulder girdle forward on extension, hips lag the chest.
        q.X+=swim*.035*clamp(p.Y/.185,-1.,1.)*clamp(1.+h*4.,0.,1.)*std::cos(cycle-.58);
        q.Y+=swim*.027*std::sin(cycle-.68)*clamp(-h*2.,0.,1.);
        if(swim>.0001 && h>-.026 && std::abs(p.Y)<.197){
            const double arc=clamp(h+.026,0.,.154);
            const double u=arc/.154;
            double theta=lean-curve*arc;
            double mid=(lean+theta)*.5,halfAngle=curve*arc*.5;
            double length=arc*(std::abs(halfAngle)<.0001?1.:std::sin(halfAngle)/halfAngle);
            double head=std::max(0.,h-.128);
            double bend=twist*(1.-u*u*(3.-2.*u));
            double depth=p.X*std::cos(bend)-p.Y*std::sin(bend);
            double breadth=(p.Y*std::cos(bend)+p.X*std::sin(bend))*(1.+.19*(build-1.));
            double muscle=.15*std::sin(u*PI);
            F3 neck(-.026*sa+length*std::sin(mid)+head*std::sin(theta)+depth*std::cos(theta),
                    breadth*(1.+muscle)+u*.006*std::sin(cycle+.41),
                    -.026*ca+length*std::cos(mid)+head*std::cos(theta)-depth*std::sin(theta));
            neck.Z+=.021*u*u*(3.-2.*u);
            double mask=clamp((.197-std::abs(p.Y))/.104,0.,1.)*clamp((h+.026)/.064,0.,1.);
            q=FMath::Lerp(q,neck,swim*mask*mask*(3.-2.*mask));
        }
        if(h>.038){
            double u=clamp((h-.038)/.094,0,1);
            F3 face(p.X+sa*.136,p.Y*(1.+.19*(build-1.)),h-.127*(1.-ca));
            // Extend the neck on the recovery, with a small amount of counter-rotation.
            face.Z+=.039*swim;
            face.Y+=swim*.009*std::sin(cycle+.41);
            face.X+=swim*.008*std::cos(2*cycle);
            if(guilty){
                double tilt=regret*(.32+.085*std::sin(age*8)),look=.27*std::sin(age*9)*regret;
                double dx=face.X-.04,dz=face.Z-.115;
                face.X=.04+dx*std::cos(tilt)+dz*std::sin(tilt)-look*p.Y;
                face.Z=.115+dz*std::cos(tilt)-dx*std::sin(tilt);
                face.Y+=look*dx;
            }
            if(hero || high){
                double nod=-.164*surge+.076*salute*pump+.088*gesture+.038*coil;
                double yaw=.12*salute+.205*gesture+.14*coil*(m.shooter>=0?m.aim.x*dir(side(i)):0.);
                double dx=face.X-.037,dz=face.Z-.134;
                face.X=.037+dx*std::cos(nod)+dz*std::sin(nod);
                face.Z=.134+dz*std::cos(nod)-dx*std::sin(nod);
                double lx=face.X-.037;
                face.X=.037+lx*std::cos(yaw)-face.Y*std::sin(yaw);
                face.Y=face.Y*std::cos(yaw)+lx*std::sin(yaw);
            }
            q=FMath::Lerp(q,face,u*u*(3-2*u)*(1.-swim));
        }
        q.Y+=dive*.115*clamp(h+.41,0.,.84);
        return q;
    };
    Bone bones[2][6];
    for(int sign:{-1,1}){
        double s=sign,phase=cycle+(sign>0?0:PI);
        auto& chain=bones[sign>0];
        F3 shoulder(.019,.200*s,.577),elbow(.017,.367*s,.385),wrist(.211,.503*s,.255);
        F3 root=trunk(shoulder);
        auto pose=crawlPose(phase);
        pose.upper.Y*=s;pose.fore.Y*=s;
        if(holding){
            // Leave a central channel for the ball on a heads-up dribble.
            pose.upper.Y+=s*.137*std::max(0.,std::cos(phase-.48));
            pose.upper.Normalize();
        }
        double tread=cycle*1.91+(sign>0?0:PI);
        F3 scull(.187+.132*std::cos(tread),(.209+.098*std::sin(tread))*s,-.206+.065*std::sin(tread*2));
        F3 aim=root+scull;
        F3 pole(-.26,.39*s,-.16);
        F3 fingers(.11,.037*s,-.061);
        if(guilty && sign>0){
            double raise=clamp((age-1.19)*4.,0.,1.)*clamp((2.63-age)*2.65,0.,1.);
            aim=FMath::Lerp(aim,F3(.177,.305,.32),raise);
            pole={-.077,.31,-.1};fingers={.028,.019,.15};
        }else if(holding && sign<0 && high){
            aim=FMath::Lerp(aim,F3(.37,-.35,.015),coil);
            fingers={.12,-.026,-.08};
        }else if(holding && sign==1){
            V off=m.ball.p-a.p;
            F3 target(off.dot(f)-.045,off.dot(r)+.022,m.ball.z-rise-.15);
            aim=target/size;
            pole=FMath::Lerp(F3(-.22,.29,.11),pole,a.dribble);
            fingers=FMath::Lerp(F3(.084,.003,.1),fingers,a.dribble);
        }else if(goal && (hero || sign==1)){
            // First punch above the surface, turn to the bench with both
            // arms raised, then single out the passer and settle into a tread.
            double punch=hero && sign>0?surge:0.;
            double cheer=hero?salute:ramp(1.+(i%4)*.22,2.4+(i%4)*.22)-ramp(4.,5.7);
            double reachOut=hero && sign<0?gesture:0.;
            aim=FMath::Lerp(aim,F3(.13,.268,.497),punch);
            aim=FMath::Lerp(aim,F3(.098+.053*pump,s*(.42+.10*pump),.41+.055*pump),cheer);
            aim=FMath::Lerp(aim,F3(.43,-.45,.131),reachOut);
            double wave=std::max({punch,cheer,reachOut});
            pole=FMath::Lerp(pole,F3(-.15,s*.32,-.09),wave);
            fingers=FMath::Lerp(fingers,F3(.018,s*.039,.154),wave);
            fingers=FMath::Lerp(fingers,F3(.134,-.072,.044),reachOut);
        }else if((a.block>0 && (sign==1 || i%7==0)) || (a.throwTime>0 && sign==1)){
            double swing=clamp(release*1.45,0.,1.);
            aim=a.throwTime>0?F3(.48*std::sin(swing*2.17-.21),.31-.28*swing,.478*std::cos(swing*2.23)):F3(.18,.31*s,.46);
            if(follow){
                V off=m.launch-a.p;
                F3 loaded(off.dot(f)-.045,off.dot(r)+.022,.8-rise);
                aim=FMath::Lerp(loaded/size,aim,clamp(release*7.,0.,1.));
            }
            pole=F3(-.21,.28*s,.12);fingers=F3(.08+.055*swing,-.04*swing,.14-.27*swing);
        }
        if(dive!=0){
            aim.Y+=.21*dive;
            aim.Z-=.12*std::max(0.,dive*s);
            fingers.Y+=.085*dive;
        }
        // Upward rotation of the scapula follows the humerus on elevation.
        double shrug=clamp((aim.Z+.02)*2.,0.,1.)*(1.-swim);
        root+=F3(.019*shrug,-.016*s*shrug,.056*shrug);
        F3 axis=(aim-root).GetSafeNormal();
        double length=clamp((aim-root).Size(),.115,.523);
        F3 hinge=root+axis*(length*.5)+(pole-axis*F3::DotProduct(pole,axis)).GetSafeNormal()*std::sqrt(.264*.264-length*length*.25);
        F3 end=root+axis*length;
        if(swim>0){
            F3 up=FMath::Lerp((hinge-root).GetSafeNormal(),pose.upper,swim).GetSafeNormal();
            F3 lower=FMath::Lerp((end-hinge).GetSafeNormal(),pose.fore,swim).GetSafeNormal();
            hinge=root+up*.256;
            end=hinge+lower*.272;
            // Carry the forearm line through the wrist. Relax the fingertips
            // only as the arm clears the water, then enter fingertips first.
            double loose=std::max(0.,-std::sin(phase+.18));
            F3 palm=pose.fore+F3(.09,-s*.047,-.20*loose-.035);
            fingers=FMath::Lerp(fingers.GetSafeNormal(),palm.GetSafeNormal(),swim);
        }
        chain[0].set(shoulder,elbow,root,hinge);
        chain[1].set(elbow,wrist,hinge,end);
        chain[2].set(wrist,{.36,.55*s,.13},end,end+fingers);
        if(swim>0){
            FQuat rest=FRotationMatrix::MakeFromXZ(F3(.15,.048*s,-.098),F3(-.20,-.69*s,-.70)).ToQuat();
            FQuat palm=FRotationMatrix::MakeFromXZ(fingers,F3(fingers.Z,-.24*s,-fingers.X)).ToQuat();
            chain[2].rotation=FQuat::Slerp(chain[2].rotation,palm*rest.Inverse(),swim);
        }
        auto point=[&](F3 local){
            F3 w=world(local)*.01;
            return pool::Sample{{w.Y,-w.X},w.Z};
        };
        int sideIndex=sign>0;
        contact->hand[sideIndex]=point(end+fingers.GetSafeNormal()*.133);
        contact->elbow[sideIndex]=point(hinge);
        contact->swim=swim;
        // Opposed circles for the eggbeater, switching to hip-led flutter kicks.
        F3 hip(-.006,.11*s,.112),knee(.029,.153*s,-.306),ankle(.017,.2*s,-.746);
        F3 pelvis=trunk(hip);
        double beat=time*6.75+i*1.15+(sign>0?0:PI),kick=phase*3-.91;
        // Six beat flutter. Knee flexion trails hip rotation, then snaps
        // straight before the foot reverses. The ankle stays plantar flexed.
        double thighPitch=-.124+.198*std::sin(kick);
        double kneeBend=.031+.427*std::pow(.5+.5*std::cos(kick+.68),2.);
        double shinPitch=thighPitch+kneeBend;
        double toePitch=shinPitch-.132-.16*std::max(0.,std::cos(kick));
        F3 thigh(.23+.045*std::sin(beat),s*(.234+.038*std::cos(beat)),-.209+.046*std::cos(beat));
        F3 calf(-.14+.19*std::cos(beat),s*(-.07+.235*std::sin(beat)),-.317-.075*std::sin(beat));
        F3 toes(.121*std::sin(beat),s*.12,-.038);
        F3 k=pelvis+FMath::Lerp(thigh,F3(-.42*std::cos(thighPitch),.013*s,.42*std::sin(thighPitch)),swim).GetSafeNormal()*.42;
        F3 foot=k+FMath::Lerp(calf,F3(-.44*std::cos(shinPitch),-.011*s,.44*std::sin(shinPitch)),swim).GetSafeNormal()*.443;
        toes=FMath::Lerp(toes,F3(-.18*std::cos(toePitch),-.017*s,.18*std::sin(toePitch)),swim);
        contact->foot[sideIndex]=point(foot+toes*.89);
        chain[3].set(hip,knee,pelvis,k);
        chain[4].set(knee,ankle,k,foot);
        chain[5].set(ankle,{.185,.20*s,-.797},foot,foot+toes);
    }
    if(!draw)return;
    // The split surfaces keep identical joint transforms at the swimwear seams.
    for(int fabric:{0,1}){
        auto& dest=fabric?mesh:dermis;
        const auto& rig=model.lod[(close?variant%5:5)*2+fabric];
        int base=dest.points.Num();
        int endCount=base+rig.vertices.Num();
        dest.points.Reserve(endCount);dest.normals.Reserve(endCount);dest.tangents.Reserve(endCount);
        dest.uv.Reserve(endCount);dest.colors.Reserve(endCount);dest.indices.Reserve(rig.faces.Num());
        for(const Vertex& v:rig.vertices){
            F3 p(v.x,v.y,v.z);
            if(v.z>.65 && v.x>.012){
                // The lower teeth and chin rotate about the ear, the lips
                // separate along their original seam and stretch at the corners.
                double jaw=clamp(v.jaw+v.lowerLip,0.,1.)*gape;
                double corner=clamp(v.corner*1.51+v.cheek*.56,0.,1.);
                double liftLip=v.upperLip*(.0042*grin+.003*shout-.0018*regret);
                double smile=grin*(v.y>0?1.:.86)-regret*(v.y>0?.71:.40);
                p.X-=jaw*.009+corner*.006*grin;
                p.Z-=jaw*.027;
                p.Z+=liftLip+.012*corner*smile+.006*v.cheek*grin;
                p.Y+=clamp(v.y*100.,-1.,1.)*.009*corner*grin;
                p.Z+=browLift(v.y)*v.brow;
                p.Z+=lids*(.0035*v.lowerLid-.0083*v.upperLid);
                p.X+=lids*.0014*(v.lowerLid+v.upperLid);
            }
            if(v.weight[2]>.001){
                double grip=hero && v.y>0?surge:holding && v.y>0?.22*(1.-swim):.065;
                p+=grip*F3(v.curl[0],v.curl[1],v.curl[2]);
            }
            auto& chain=bones[v.y>0];
            double sum=0.;
            F3 q(0);
            for(int b=0;b<6;b++)if(v.weight[b]>.0001){
                q+=chain[b].apply(p)*v.weight[b];sum+=v.weight[b];
            }
            if(sum<.99999)q+=trunk(p)*(1.-sum);
            // Blend rotations around the shared joint instead of flattening the
            // outside of a deeply bent elbow, wrist, knee or ankle.
            for(int j:{1,2,4,5}){
                double left=v.weight[j-1],right=v.weight[j];
                if(left<.005 || right<.005)continue;
                auto& lo=chain[j-1];auto& hi=chain[j];
                FQuat mix=FQuat::FastLerp(lo.rotation,hi.rotation,right/(left+right)).GetNormalized();
                F3 delta=p-hi.origin;
                q+=(mix.RotateVector(delta)*(left+right)-lo.rotation.RotateVector(delta)*left-hi.rotation.RotateVector(delta)*right)*.84;
            }
            if(v.weight[0]>.001 || v.clavicle>.001){
                auto& arm=chain[0];
                F3 axis=chain[1].base-arm.base;
                double parameter=clamp(F3::DotProduct(q-arm.base,axis)/axis.SizeSquared(),0.,1.);
                // Preserve the deltoid across the armpit even when the arm
                // rotates past vertical. Linear point blends collapse here.
                double amount=v.weight[0],core=clamp(1.-sum,0.,1.);
                if(core>.001 && amount>.001){
                    FQuat joint=FQuat::FastLerp(torso,arm.rotation,amount/(core+amount)).GetNormalized();
                    F3 d=p-arm.origin;
                    F3 correction=joint.RotateVector(d)*(core+amount)-torso.RotateVector(d)*core-arm.rotation.RotateVector(d)*amount;
                    q+=correction*clamp(1.22-d.Size()*5.1,0.,.86);
                }
                if(v.clavicle>.001)q+=(arm.base-trunk(arm.origin))*clamp(v.clavicle*1.6,0.,core);
                F3 radial=q-arm.base-parameter*axis;
                double bulge=.09+.12*std::sin(parameter*PI);
                q+=radial*(bulge*amount*(1.-parameter*parameter));
            }
            if(v.weight[2]>.7 && swim>.01){
                F3 along=chain[2].rotation.RotateVector(F3(.15,v.y>0?.048:-.048,-.098)).GetSafeNormal();
                F3 offset=q-chain[2].base;
                double u=F3::DotProduct(offset,along);
                q-=(offset-u*along)*(.42*swim*clamp((u-.062)/.092,0.,1.));
            }
            Tint color=skin;
            // Warm the shadowed cheeks while retaining the texture's fine detail.
            if(v.z>.694 && v.x>.082)color*=Tint(1.04f,1.075f,1.07f);
            if(fabric){
                if(v.fabric<1.5){
                    color=cap;
                    if(std::abs(std::abs(v.y)-.045)<.003)color*=.46f;
                    if(v.z>.875)q.Z+=.0016;
                }else color=std::abs(v.y)>.161?cap:rgb(side(i)?0x12263a:0x0e1b32);
            }else if(v.brow>.14 && v.z>.826){
                color*=float(1.-.16*v.brow);
            }else if(v.z>.704 && v.z<.766 && v.x>.045 && variant%3==1){
                color*=float(.62+.23*std::abs(std::sin(3943*v.x+1492*v.z)));
            }
            dest.emit(world(q),Z,color);
            dest.uv.Last()={v.u,v.v};
            dest.normals.Last()=F3(0);
            dest.tangents.Last()=FProcMeshTangent(F3(0),false);
        }
        for(int n=0;n<rig.faces.Num();n+=3){
            int h=base+rig.faces[n],b=base+rig.faces[n+1],c=base+rig.faces[n+2];
            dest.indices.Append({h,c,b});
            F3 edge=dest.points[b]-dest.points[h],other=dest.points[c]-dest.points[h];
            F3 normal=F3::CrossProduct(edge,other);
            dest.normals[h]+=normal;dest.normals[b]+=normal;dest.normals[c]+=normal;
            if(!fabric){
                auto u=dest.uv[b]-dest.uv[h],v=dest.uv[c]-dest.uv[h];
                double det=u.X*v.Y-v.X*u.Y;
                F3 tangent=(edge*v.Y-other*u.Y)*(det<0?-1.:1.);
                for(int index:{h,b,c}){
                    dest.tangents[index].TangentX+=tangent;
                    dest.tangents[index].bFlipTangentY=det<0;
                }
            }
        }
        for(int n=base;n<dest.points.Num();n++){
            auto& normal=dest.normals[n];if(!normal.Normalize())normal=Z;
            auto& tangent=dest.tangents[n].TangentX;
            tangent-=normal*F3::DotProduct(tangent,normal);
            if(!tangent.Normalize(1.e-14))tangent=F3::CrossProduct(normal,R).GetSafeNormal();
        }
    }
    auto h=[&](double x,double y,double z){return world(trunk({x,y,z}));};
    Tint accent=rgb(i%7 && side(i)?0x143250:0xf2f8ff);
    if(close){
        // Recess the mouth cavity and dental arch behind the moving lip seam.
        double lip=.747+.004*grin+.002*shout;
        mesh.oval(h(.141,0,lip-.011*gape),{.009,.026,.004+.017*gape},rgb(0x310f14),rot,10);
        for(int tooth=-3;tooth<=3;tooth++){
            double y=.0057*tooth;
            mesh.oval(h(.1515-y*y*19.,y,lip+.0002-.0018*gape+.0006*std::abs(tooth)),{.003,.0039,.0046},rgb(0xe4d7c4),rot,5);
        }
        mesh.oval(h(.148-.002*gape,0,.745-.013*gape),{.004,.016,.0045},rgb(0x983e43),rot,6);
    }
    for(int sign:{-1,1}){
        double s=sign;
        mesh.oval(h(.042,.089*s,.802),{.046,.018,.05},cap,rot,close?10:5);
        mesh.oval(h(.042,.105*s,.802),{.034,.007,.039},accent,rot,close?9:4);
        mesh.limb(h(.056,.091*s,.78),h(.104,.043*s,.706),.007,cap,4);
        if(close){
            for(int k=0;k<6;k++)mesh.oval(h(.042+.018*std::cos(k*PI/3),.112*s,.802+.022*std::sin(k*PI/3)),{.005,.002,.005},cap,rot,3);
            // Draw the exposed cornea between the lids. Its surface follows
            // the head, but the iris tracks the gaze independently. Clipping
            // the surface to the aperture keeps the whites inside the blink.
            constexpr int cols=40,rows=14;
            const F3 front=(h(.15,0,.817)-h(.12,0,.817)).GetSafeNormal();
            const F3 across=(h(.14,.04,.817)-h(.14,-.04,.817)).GetSafeNormal();
            const F3 up=(h(.14,0,.83)-h(.14,0,.8)).GetSafeNormal();
            const Tint iris=rgb(i%2?0x805438:0x507075);
            const Tint white=rgb(0xd4cfc5),pupil=rgb(0x181714);
            const double aperture=1.-lids;
            int first=mesh.points.Num();
            F3 last=F3::ZeroVector;
            for(int col=0;col<=cols;col++){
                const double u=2.*col/cols-1.;
                const double arc=1.-u*u;
                const double y=(.033+.0135*u)*s;
                const double line=.817+.0006*u-.0016*arc;
                const double top=line+.00635*arc*aperture;
                const double bottom=line-.00295*arc*aperture;
                const double x=.1463-.0042*u-.0047*u*u;
                for(int row=0;row<=rows;row++){
                    double v=double(row)/rows,z=bottom+(top-bottom)*v;
                    double dy=y-(.033*s+gaze),dz=z-(.8183+lookUp);
                    double radius=std::sqrt(dy*dy+dz*dz);
                    float inner=float(clamp((.0064-radius)*1250.,0.,1.));
                    float centerMask=float(clamp((.00285-radius)*1600.,0.,1.));
                    float rim=float(clamp((radius-.0048)*1080.,0.,1.));
                    Tint tint=FMath::Lerp(white,iris*(1.f-.58f*rim),inner);
                    tint=FMath::Lerp(tint,pupil,centerMask);
                    // Warm the corners and feather the upper lid's shadow.
                    tint=FMath::Lerp(tint,rgb(0xb28072),float(.52*u*u*u*u));
                    tint*=float((.57+.43*arc)*(1.-.57*v*v-.14*(1.-v)*(1.-v)));
                    double glint=clamp(1.-((dy-.0015)*(dy-.0015)+(dz-.0012)*(dz-.0012))*1.12e6,0.,1.);
                    tint=FMath::Lerp(tint,Tint::White,float(glint));
                    double depth=x+.00065*arc*aperture*std::sin(v*PI);
                    auto normal=(front+across*(.29+.46*u)*s+up*((v-.45)*.52)).GetSafeNormal();
                    mesh.emit(h(depth,y,z),normal,tint);
                    if(col && row){
                        int id=first+col*(rows+1)+row;
                        if(sign>0)mesh.quad(id-rows-2,id-1,id,id-rows-1);
                        else mesh.quad(id-rows-2,id-rows-1,id,id-1);
                    }
                }
            }
            // A fine upper lid with tapered corners, without a floating lash.
            for(int k=0;k<=12;k++){
                double u=k/6.-1.,arc=1.-u*u;
                F3 edge=h(.14665-.0042*u-.0047*u*u,(.033+.0135*u)*s,
                          .817+.0006*u+(.00635*aperture-.0016)*arc);
                if(k)mesh.limb(last,edge,.00025+.00036*arc,rgb(0x533527),3);
                last=edge;
            }
            // A low, tapered brow follows the brow ridge as it lifts.
            for(int k=0;k<=12;k++){
                double t=k/12.,y=s*(.014+.045*t);
                double z=.831+.005*std::sin(PI*t)+browLift(y);
                double x=.1555+.002*t-.025*t*t;
                double width=.00045+.00245*std::sin(PI*std::pow(t,.7));
                int id=mesh.points.Num();
                mesh.emit(h(x,y,z-width),front,rgb(0x493328));
                mesh.emit(h(x+.00045,y,z),front,rgb(0x38261c));
                mesh.emit(h(x,y,z+width),front,rgb(0x654835));
                if(k)for(int j=id;j<id+2;j++){
                    if(sign>0)mesh.quad(j-3,j,j+1,j-2);
                    else mesh.quad(j-3,j-2,j+1,j);
                }
            }
        }
        if(lift>.085)for(int k=0;k<18;k++){
            double q=std::fmod(cycle*.31+k*.273,1.),drop=.0018+.0055*(1-q);
            mesh.oval(pos(a.p+r*(s*(.22+.055*std::cos(k*4.)+q*(.18+.02*k)))-f*(q*.63-.2*std::cos(k*8)),.012+(.093+.009*k)*std::sin(q*PI)),{drop,drop,drop*1.55},rgb(0xdafaff),FQuat::Identity,3);
        }
    }
}
void officials(Mesh& mesh,Mesh& flesh,const polo::Match& m){
    using namespace polo;
    auto white=rgb(0xf4f5ee),dark=rgb(0x172638),gold=rgb(0xffc037),silver=rgb(0xc6d3d4);
    double age=3.-m.freeThrow;
    for(int j=0;j<2;j++){
        int s=j?1:-1;
        bool call=m.freeThrow>0 && m.refSide==j;
        bool eject=call && m.rulingType==Call::Exclusion;
        Tint skin=rgb(j?0xaf6947:0xd69a70);
        double x=m.refX[j],phase=m.stride[j],walk=clamp(std::abs(m.pace[j])*.62,0.,1.);
        double step=walk*std::sin(phase),bob=.027*walk*std::sin(phase*2.);
        auto p=[&](double dx,double dy,double z){return pos(x+dx,s*(11.02-dy),z+.16+bob);};
        auto tube=[&](F3 a,F3 b,double r1,double r2,Tint c){
            F3 axis=(b-a).GetSafeNormal();
            F3 right=F3::CrossProduct(axis,F3::ForwardVector).GetSafeNormal();
            if(right.IsNearlyZero())right=F3::UpVector;
            F3 up=F3::CrossProduct(axis,right);
            int start=mesh.points.Num();
            for(int n=0;n<16;n++){
                double angle=n*PI/8;
                auto normal=std::cos(angle)*right+std::sin(angle)*up;
                mesh.emit(a+100*r1*normal,normal,c);mesh.emit(b+100*r2*normal,normal,c);
                int q=start+n*2,r=start+((n+1)%16)*2;mesh.quad(q,r,r+1,q+1);
            }
        };
        mesh.oval(p(0,0,.925),{.138,.181,.144},dark);
        tube(p(0,0,.945),p(0,0,1.31),.153,.216,white);
        mesh.oval(p(0,0,1.302),{.201,.246,.125},white);
        tube(p(0,0,.942),p(0,0,.986),.16,.16,dark);
        mesh.box(p(0,.159,.965),.071,.015,.04,silver);
        tube(p(0,0,1.389),p(0,0,1.535),.082,.076,skin);
        mesh.oval(p(0,0,1.407),{.127,.131,.044},dark);
        if(call){
            const auto& head=person().lod[j?2:6];
            TArray<int> ids;ids.Init(-1,head.vertices.Num());
            int start=flesh.points.Num();
            for(int n=0;n<head.vertices.Num();n++){
                auto& v=head.vertices[n];if(v.z<.682)continue;
                ids[n]=flesh.points.Num();
                auto tone=rgb(j?0xb59380:0xe3cbb6);
                if(v.z<.761 && v.z>.705 && v.x>.04)tone*=.7f;
                flesh.emit(p(s*v.y*1.15,(v.x-.035)*1.14,1.593+(v.z-.811)*1.17),F3::UpVector,tone);
                flesh.normals.Last()=F3(0);flesh.uv.Last()={v.u,v.v};
            }
            for(int n=0;n<head.faces.Num();n+=3){
                int a=ids[head.faces[n]],b=ids[head.faces[n+1]],c=ids[head.faces[n+2]];
                if(a<0 || b<0 || c<0)continue;
                auto normal=F3::CrossProduct(flesh.points[b]-flesh.points[a],flesh.points[c]-flesh.points[a]);
                flesh.indices.Append({a,c,b});
                for(int v:{a,b,c})flesh.normals[v]+=normal;
            }
            for(int n=start;n<flesh.points.Num();n++){
                auto& normal=flesh.normals[n];normal.Normalize();
                flesh.tangents[n]=FProcMeshTangent(F3::CrossProduct(F3::UpVector,normal).GetSafeNormal(),false);
            }
        }else mesh.oval(p(0,.019,1.591),{.12,.105,.148},skin,FQuat::Identity,7);
        mesh.oval(p(0,-.036,1.655),{.105,.099,.08},rgb(0x443c34));
        mesh.oval(p(0,0,1.715),{.133,.117,.069},white);
        mesh.oval(p(0,.119,1.682),{.111,.119,.014},white);
        mesh.box(p(0,.131,1.682),.216,.11,.011,dark);
        mesh.box(p(0,.121,1.742),.044,.025,.033,dark);
        mesh.limb(p(-.04,.144,1.607),p(.04,.144,1.607),.008,dark);
        mesh.oval(p(-.112,.185,1.287),{.015,.042,.05},dark);
        mesh.box(p(-.112,.20,1.299),.054,.015,.012,gold);
        double whistle=call?clamp(age*7.,0.,1.)*clamp((1.48-age)*4.,0.,1.):0.;
        F3 pipe=p(0,.236-.070*whistle,1.17+.354*whistle);
        mesh.oval(pipe,{.042,.026,.022},dark);
        mesh.oval(pipe+pos(0,-s*.025,0),{.018,.023,.02},silver);
        for(int k:{-1,1}){
            mesh.limb(p(.103*k,.085,1.411),pipe,.0045,dark);
            mesh.oval(p(k*.046,.139,1.609),{.021,.049,.032},rgb(0x142237));
            mesh.oval(p(k*.046,.157,1.615),{.004,.026,.005},rgb(0x627e98));
            if(!call)mesh.oval(p(k*.102,.025,1.587),{.022,.018,.036},skin);
            mesh.limb(p(.044*k,.113,1.417),p(.093*k,.194,1.337),.027,white);
            mesh.limb(p(.051*k,.15,1.608),p(.098*k,-.01,1.603),.006,dark);
            double swing=k*step;
            auto hip=p(k*.087,0,.906),knee=p(k*.103+.105*swing,.058*walk,.506),shoe=p(k*.116+.275*swing,0,.088+walk*.069*std::max(0.,k*std::cos(phase)));
            tube(hip,knee,.1,.078,dark);tube(knee,shoe,.078,.065,dark);
            mesh.oval(knee,{.078,.08,.087},dark);mesh.oval(shoe,{.147,.079,.072},white);
            bool signalArm=k==dir(m.attack);
            bool flag=(eject && !signalArm && age>.95) || (!call && m.reentry[j]>0 && k==s);
            F3 shoulder=p(k*.195,0,1.335);
            F3 end=p(k*.27-.13*swing,.121,.802);
            if(call){
                if(signalArm){
                    // Point to the offender, then sweep toward the reentry boundary.
                    double sweep=eject?clamp((age-.56)*3.9,0.,1.):clamp(age*2.7,0.,1.);
                    end=p(k*(.22+.56*sweep),.60-.50*sweep,1.18+sweep*(eject?.39:.185));
                }else end=FMath::Lerp(p(k*.23,.55,1.18),pipe+pos(.046*k,-.022*s,-.021),whistle);
            }
            if(flag)end=FMath::Lerp(end,p(k*.41,.12,1.873),eject?clamp((age-.95)*3.6,0.,1.):1.);
            F3 mid=(shoulder+end)*.5+pos(k*.082,.082*s,-.098);
            tube(shoulder,mid,.084,.059,white);
            mesh.oval(shoulder,{.083,.083,.085},white);
            tube(mid,mid+(shoulder-mid)*.14,.065,.066,dark);
            mesh.oval(mid,{.06,.061,.066},skin);tube(mid,end,.054,.034,skin);
            mesh.oval(end,{.042,.044,.057},skin);
            if(call){
                for(int digit=0;digit<4;digit++){
                    auto knuckle=end+pos(k*.014*(digit-1),-s*.03,.027-.014*digit);
                    mesh.limb(knuckle,knuckle+pos(.022*k,-s*.026,.004),.009,skin,4);
                }
                mesh.limb(end,end+pos(-.039*k,-s*.032,.019),.016,skin);
            }
            if(call && signalArm)mesh.limb(end,end+(end-mid).GetSafeNormal()*10,.015,skin);
            if(flag){
                mesh.limb(end,end+pos(0,0,.455),.012,dark);
                Tint cloth=call?rgb(0xf33840):j?white:rgb(0x0960d9);
                for(int t=0;t<9;t++){
                    double h=.074*std::sin(age*10+t*.73);
                    F3 at=end+pos(k*(.019+t*.045),h*t/9,.337-t*.005);
                    mesh.box(at,.048,.018,.231,cloth);
                    mesh.box(at+pos(0,0,.094),.048,.021,.016,gold);
                }
            }
        }
    }
}
}
