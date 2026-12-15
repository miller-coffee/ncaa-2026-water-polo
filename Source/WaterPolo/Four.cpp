#include "Four.h"
#include "Misc/FileHelper.h"

namespace arena {
namespace {
enum Take { Tread,Crawl,Possession,Load,Shot,Pass,Block,Celebrate,Appeal,AimHold,TakeCount };
struct Attr {float u,v,r,g,b,reach,team,faceU,faceV,faceMask;};
struct SampleXYZ {int16 x,y,z;};
struct SurfaceData {TArray<Attr> attributes;TArray<int32> triangles;};
// Match the evaluated skin in each source pose, then move both samples to
// the same articulated frame before blending. Preserve the Blender sculpt
// and finger motion without approximating them from a neutral bind pose.
constexpr int BoneCount=18;
struct JointSample {FVector3f pivot; float x,y,z,w;};
struct Binding {uint8 bone[4],weight[4];};
static_assert(sizeof(JointSample)==28 && sizeof(Binding)==8);
struct Joint {F3 p;FQuat q;};
struct Pose {Joint bone[BoneCount];};
struct MotionFrame {
    FVector3f links[8];
    JointSample joints[BoneCount];
    FVector2f expression;
    TArray<SampleXYZ> xyz;
};
static_assert(sizeof(Attr)==40 && sizeof(SampleXYZ)==6 && sizeof(FVector3f)==12);
struct Basis {FVector3f rest,blink,grip;};
struct Slice {TArray<int32> ids,tri;};
struct Digit {TArray<FVector3f> p;TArray<int32> tri;};
struct Face {
    float jaw,cheek,nose,lip,eyes,brow,chin,depth,asym,stubble,temple;
    Tint shade,iris,hair;
    explicit Face(int id){
        // Scramble adjacent slots before drawing traits to avoid repeating the same
        // complexion and jaw at the same position across different schools.
        uint32 seed=uint32(id+1)*0x9e3779b9u;
        seed=(seed^(seed>>16))*0x7feb352du;
        seed=(seed^(seed>>15))*0x846ca68bu;
        seed^=seed>>16;
        FRandomStream gen(int32(seed & 0x7fffffffu));
        auto pick=[&](){return id==3?0.f:gen.FRandRange(-1.f,1.f);};
        jaw=pick();cheek=pick();nose=pick();lip=pick();eyes=pick();
        brow=pick();chin=pick();depth=pick();asym=pick();
        stubble=id==3?0.f:FMath::Clamp(pick()*.49f+.11f,0.f,.59f);
        temple=pick();
        const Tint tones[]={{1.f,1.f,1.f},{.79f,.65f,.57f},{.36f,.243f,.192f},{.58f,.462f,.366f},
            {.96f,.83f,.73f},{.88f,.86f,.83f},{.51f,.36f,.28f},{.72f,.63f,.56f},{.29f,.181f,.14f},
            {1.f,1.07f,1.12f},{.84f,.76f,.62f},{.66f,.52f,.42f}};
        shade=tones[id==3?0:seed%12];
        shade.R*=1.f+.048f*pick();shade.G*=1.f+.047f*pick();shade.B*=1.f+.065f*pick();
        iris=id==3?Tint::White:Tint(1.f+.32f*pick(),1.14f+.48f*pick(),1.21f+.67f*pick());
        hair=id==3?Tint::White:Tint(.89f+.58f*pick(),.85f+.45f*pick(),.86f+.41f*pick());
    }
    // Rest-space sculpt fields affect the skin, inner mouth, iris, lids and eyebrows
    // together. Deltas follow the animated head basis even through a shoulder roll.
    F3 shape(F3 p,Tint& col,bool skin,bool official=false)const{
        auto sat=[](double a){return polo::clamp(a,0.,1.);};
        if(skin){col.R*=shade.R;col.G*=shade.G;col.B*=shade.B;}
        if(p.Z<.64 || p.Z>.869 || p.X<.012)return F3(0);
        const double y=p.Y,w=std::abs(y),z=p.Z;
        auto fall=[&](double x,double l){return sat(1.-x*x/(l*l));};
        const double mask=sat((p.X-.012)/.065)*sat((.868-z)/.023)*sat((.087-w)/.021);
        const double bridge=fall(w,.021)*fall(z-.786,.041);
        const double mouth=fall(z-.744,.027)*fall(w,.048);
        const double bone=fall(z-.782,.04)*fall(w-.049,.035);
        const double lower=fall(z-.712,.049);
        const double orbit=fall(z-.821,.036)*fall(w-.033,.032);
        const double ridge=fall(z-.836,.021)*fall(w-.032,.034);
        if(skin){
            double beard=fall(z-.701,.044)+.7*fall(z-.762,.006)*fall(w,.026)+.65*fall(w-.058,.016)*fall(z-.742,.042);
            const double sideburn=fall(w-.059,.017)*fall(z-.761,.044);
            const double lowerCheek=fall(z-(.702+.032*sat((w-.022)/.046)),.027)*sat((w-.021)/.03);
            double dark=sat((beard+.55*sideburn+.84*lowerCheek)*mask*(official?.33+.18*jaw:stubble));
            col.R*=1.-dark;col.G*=1.-dark*.92;col.B*=1.-dark*.82;
            if(official){
                double crease=fall(z-.808,.004)*fall(w-.041,.022)+fall(z-.844,.0015)*fall(w,.04);
                col*=float(1.-.125*crease*mask);col.A=1;
            }
        }
        return F3(.008*nose*bridge+.005*cheek*bone+.003*brow*ridge+.006*chin*lower+.003*depth*mouth,
            y*(.164*jaw*lower+.09*cheek*bone+.079*temple*fall(z-.788,.084)+.24*nose*bridge+.16*lip*mouth+.078*eyes*orbit)+.0019*asym*bridge,
            -.009*chin*lower+.0038*brow*ridge+.0025*eyes*orbit+.002*lip*mouth+.0024*depth*bridge+.022*asym*y)*mask;
    }
};
void finishMesh(Mesh& out,const TArray<int32>& triangles,bool skin,F3 right){
    int n=out.points.Num();
    out.normals.SetNumZeroed(n);out.tangents.SetNumUninitialized(n);
    for(int j=0;j<n;j++)out.tangents[j]=FProcMeshTangent(F3(0),false);
    out.indices.SetNumUninitialized(triangles.Num());
    for(int j=0;j<triangles.Num();j+=3){
        int h=triangles[j],b=triangles[j+1],c=triangles[j+2];
        out.indices[j]=h;out.indices[j+1]=c;out.indices[j+2]=b;
        auto e=out.points[b]-out.points[h],o=out.points[c]-out.points[h];
        auto normal=F3::CrossProduct(e,o);
        out.normals[h]+=normal;out.normals[b]+=normal;out.normals[c]+=normal;
        if(skin){
            auto d1=out.uv[b]-out.uv[h],d2=out.uv[c]-out.uv[h];
            bool flip=d1.X*d2.Y<d1.Y*d2.X;
            auto tx=(e*d2.Y-o*d1.Y)*(flip?-1.:1.);
            for(int k:{h,b,c}){
                out.tangents[k].TangentX+=tx;out.tangents[k].bFlipTangentY=flip;
            }
        }
    }
    for(int j=0;j<n;j++){
        auto& normal=out.normals[j];if(!normal.Normalize())normal=F3::UpVector;
        auto& tangent=out.tangents[j].TangentX;
        tangent-=normal*F3::DotProduct(tangent,normal);
        if(!tangent.Normalize(1.e-14))tangent=F3::CrossProduct(normal,right).GetSafeNormal();
    }
}
struct Cast {
    Basis const& basis(int section,int idx)const{return rest[section][idx];}
    TArray<Basis> rest[2];
    Slice parts[2][4];
    Digit digits[10];
    float axes[3][3];
    F3 local(F3 p)const{
        return F3(axes[0][0],axes[0][1],axes[0][2])*p.X+
               F3(axes[1][0],axes[1][1],axes[1][2])*p.Y+
               F3(axes[2][0],axes[2][1],axes[2][2])*p.Z;
    }
    bool read(const SurfaceData* surfaces){
        TArray<uint8> bytes;
        if(!FFileHelper::LoadFileToArray(bytes,*(FPaths::ProjectContentDir()/TEXT("League/Cast.bin"))))return false;
        int at=0;
        auto copy=[&](void* dst,int size){
            if(size<0 || size>bytes.Num()-at)return false;
            FMemory::Memcpy(dst,bytes.GetData()+at,size);at+=size;return true;
        };
        auto part=[&](auto& rows,TArray<int32>& tri){
            int n,l;
            if(!copy(&n,4)||!copy(&l,4)||n<=0||n>90000||l<=0||l>540000||l%3)return false;
            rows.SetNumUninitialized(n);tri.SetNumUninitialized(l);
            if(!copy(rows.GetData(),n*sizeof(rows[0]))||!copy(tri.GetData(),l*4))return false;
            for(auto idx:tri)if(idx<0||idx>=n)return false;
            return true;
        };
        char sig[4];
        if(!copy(sig,4)||FMemory::Memcmp(sig,"WPC3",4)||!copy(axes,sizeof(axes)))return false;
        for(int s=0;s<2;s++){
            int n;
            if(!copy(&n,4)||n!=surfaces[s].attributes.Num())return false;
            rest[s].SetNumUninitialized(n);
            if(!copy(rest[s].GetData(),n*sizeof(Basis)))return false;
            for(auto& p:parts[s]){
                if(!part(p.ids,p.tri))return false;
                for(int i:p.ids)if(i<0||i>=n)return false;
            }
        }
        for(int k=1;k<=9;k++)if(!part(digits[k].p,digits[k].tri))return false;
        return at==bytes.Num();
    }
};
struct Pair {
    const MotionFrame &a,&b;
    double alpha;
    F3 point(int i) const {
        auto p=a.xyz[i],q=b.xyz[i];
        return F3(p.x+(q.x-p.x)*alpha,p.y+(q.y-p.y)*alpha,p.z+(q.z-p.z)*alpha)*.00005;
    }
    F3 link(int i) const{return FMath::Lerp(F3(a.links[i]),F3(b.links[i]),alpha);}
    FVector2D expression()const{
        return FMath::Lerp(FVector2D(a.expression),FVector2D(b.expression),alpha);
    }
    Pose pose()const{
        Pose dst;
        auto rotation=[](const JointSample& j){return FQuat(j.x,j.y,j.z,j.w);};
        for(int i=0;i<BoneCount;i++){
            auto& x=a.joints[i];auto& y=b.joints[i];
            dst.bone[i]={FMath::Lerp(F3(x.pivot),F3(y.pivot),alpha),FQuat::Slerp(rotation(x),rotation(y),alpha)};
        }
        return dst;
    }
};
struct Arc {
    struct Map {
        FQuat qa,qb;
        F3 shift;
    } maps[BoneCount];
    Pose pose;
    double weight=0;
    void setup(const Pose& a,const Pose& b,double w,const Pose* guide=nullptr){
        weight=w;
        if(w<=0 || w>=1){pose=w<=0?a:b;return;}
        // Pelvis, thorax, neck, head, then scapula through foot on either side.
        constexpr int parent[]={-1,0,1,2, 1,4,5,6,0,8,9, 1,11,12,13,0,15,16};
        for(int i=0;i<BoneCount;i++){
            const auto& left=a.bone[i];const auto& right=b.bone[i];
            auto& frame=pose.bone[i];
            // During the push into crawl the throwing wrist can be almost
            // opposite its loaded orientation. Route through the relaxed
            // sculling pose so the rotation cannot switch arcs mid-stroke.
            if(guide && (i==13 || i==14)){
                auto q=guide->bone[i].q;
                frame.q=FQuat::Slerp(FQuat::Slerp(left.q,q,w),FQuat::Slerp(q,right.q,w),w);
            }else frame.q=FQuat::Slerp(left.q,right.q,w);
            auto& map=maps[i];
            map.qa=frame.q*left.q.Inverse();map.qb=frame.q*right.q.Inverse();
            const int par=parent[i];
            if(par<0)frame.p=FMath::Lerp(left.p,right.p,w);
            else{
                const auto& pm=maps[par];
                frame.p=pose.bone[par].p+FMath::Lerp(pm.qa.RotateVector(left.p-a.bone[par].p),
                    pm.qb.RotateVector(right.p-b.bone[par].p),w);
            }
            map.shift=frame.p-FMath::Lerp(map.qa.RotateVector(left.p),map.qb.RotateVector(right.p),w);
        }
    }
    F3 point(F3 a,F3 b,int bone)const{
        if(weight<=0)return a;
        if(weight>=1)return b;
        const auto& m=maps[bone];
        return m.shift+FMath::Lerp(m.qa.RotateVector(a),m.qb.RotateVector(b),weight);
    }
    F3 skin(F3 a,F3 b,const Binding& bind)const{
        if(weight<=0)return a;
        if(weight>=1)return b;
        F3 sum(0);
        for(int k=0;k<4 && bind.weight[k];k++)
            sum+=point(a,b,bind.bone[k])*(bind.weight[k]/255.);
        return sum;
    }
};
}
struct Four::Playback {
    Pose current,from;
    FVector2D facial{0,0},startFacial{0,0};
    TArray<F3> last,source;
    F3 links[8],start[8];
    int take=-1,identity=-1;
    float block=0;
    bool shot=false,detailed=false;
    TArray<FVector3f> delta[2];
    TArray<Tint> tints[2];
    double age=0,duration=0,swim=0;
};
struct Four::Library {
    Cast cast;
    TArray<Binding> weights;
    TArray<MotionFrame> clips[TakeCount];
    SurfaceData surface[2];
    bool read(){
        TArray<uint8> bytes;
        if(!FFileHelper::LoadFileToArray(bytes,*(FPaths::ProjectContentDir()/TEXT("League/Four.bin"))))return false;
        int64 at=0;
        auto copy=[&](void* dst,int64 count){
            if(count<0 || at+count>bytes.Num())return false;
            FMemory::Memcpy(dst,bytes.GetData()+at,count);at+=count;return true;
        };
        int32 lengths[TakeCount];
        char magic[4];
        if(!copy(magic,4) || FMemory::Memcmp(magic,"WPF4",4) || !copy(lengths,sizeof(lengths)))return false;
        int vertices=0;
        for(auto& part:surface){
            int32 n,l;
            if(!copy(&n,4) || !copy(&l,4) || n<1 || n>90000 || l<3 || l>540000 || l%3)return false;
            vertices+=n;
            part.attributes.SetNumUninitialized(n);part.triangles.SetNumUninitialized(l);
            if(!copy(part.attributes.GetData(),n*sizeof(Attr)) || !copy(part.triangles.GetData(),l*4))return false;
            for(auto index:part.triangles)if(index<0 || index>=n)return false;
        }
        weights.SetNumUninitialized(vertices);
        if(!copy(weights.GetData(),vertices*sizeof(Binding)))return false;
        for(auto& w:weights){
            int sum=0;
            for(int j=0;j<4;j++){if(w.bone[j]>=BoneCount)return false;sum+=w.weight[j];}
            if(sum!=255)return false;
        }
        int64 samples=0;
        for(int length:lengths){if(length<2 || length>600)return false;samples+=length;}
        if(bytes.Num()-at!=samples*(sizeof(MotionFrame::links)+sizeof(MotionFrame::joints)+sizeof(FVector2f)+vertices*sizeof(SampleXYZ)))return false;
        for(int i=0;i<TakeCount;i++){
            clips[i].SetNum(lengths[i]);
            for(auto& frame:clips[i]){
                // WPF4 sample order matches ExportFour.py. Reject damaged or
                // misaligned frames before they reach the pose interpolator.
                if(!copy(frame.links,sizeof(frame.links)) || !copy(frame.joints,sizeof(frame.joints)))return false;
                if(!copy(&frame.expression,sizeof(frame.expression)) || frame.expression.ContainsNaN())return false;
                for(auto& j:frame.joints){
                    float norm=j.x*j.x+j.y*j.y+j.z*j.z+j.w*j.w;
                    if(!(norm>.999f && norm<1.001f) || j.pivot.ContainsNaN() || j.pivot.SizeSquared()>4.f)return false;
                }
                for(auto& contact:frame.links)
                    if(contact.ContainsNaN() || contact.SizeSquared()>4.f)return false;
                frame.xyz.SetNumUninitialized(vertices);
                if(!copy(frame.xyz.GetData(),vertices*sizeof(SampleXYZ)))return false;
            }
        }
        if(!cast.read(surface))return false;
        UE_LOG(LogTemp,Display,TEXT("Cast: 14 independent slots, %d full, %d distant vertices"),cast.parts[0][0].ids.Num()+cast.parts[1][0].ids.Num(),cast.parts[0][1].ids.Num()+cast.parts[1][1].ids.Num());
        UE_LOG(LogTemp,Display,TEXT("Four: Blender performance ready, %d vertices, %d samples, %d clips"),vertices,int(samples),int(TakeCount));
        return true;
    }
    Pair sample(Take take,double u)const{
        const auto& frames=clips[take];
        double t=polo::clamp(u,0.,1.)*(frames.Num()-1);
        int j=FMath::Min(int(t),frames.Num()-2);
        return {frames[j],frames[j+1],t-j};
    }
};
Four::Four(){
    for(auto& state:playback)state=MakeShared<Playback>();
    data=MakeShared<Library>();
    if(!data->read()){
        data.Reset();
        UE_LOG(LogTemp,Warning,TEXT("Four: performance unavailable, using standard home swimmer."));
    }
}
F3 Four::celebrationEyes(double u)const{
    if(!data)return F3(.144,0,.4);
    auto frame=data->sample(Celebrate,u);
    const auto& head=frame.pose().bone[3];
    // Head joint to corneal midpoint in the head's rest frame.
    return head.p+head.q.RotateVector(F3(.098,.09386,-.00356));
}
void Four::animate(Mesh& trim,Mesh& skin,const polo::Match& m,int player,int identity,int number,Tint cap,double height,double frame,bool detail,
                   pool::Contact& contact,bool draw,double dt,F3& displayBall){
    using namespace polo;
    auto& state=*playback[player];
    if(state.detailed!=detail || state.identity!=identity){
        state.take=-1;state.detailed=detail;
    }
    auto& shot=state.shot;
    auto& block=state.block;
    const auto& a=m.s[player];
    const bool holding=m.owner==player,wind=holding && m.winding();
    bool glory=m.celebration>0 && m.scorer==player;
    bool guilty=m.freeThrow>0 && m.offender==player;
    if(a.throwTime<=0 || holding)shot=false;
    if(m.inFlight() && m.ball.from==player)shot=true;
    auto smooth=[](double u){u=polo::clamp(u,0.,1.);return u*u*(3.-2.*u);};
    const double offsetTime=identity==3?0.:std::fmod(.381966*identity+.3484,1.);
    double phase=std::fmod(a.stroke/(2.*PI)+offsetTime,1.);
    double tread=std::fmod(m.time+offsetTime+(m.celebration>0?GoalSeconds-m.celebration:0.)+(m.freeThrow>0?3.-m.freeThrow:0.)+(m.lineup>0?LineupSeconds-m.lineup:0.),1.);

    const double desired=(m.celebration>0 || guilty)?0.:holding?a.dribble:a.crawl;
    const bool gathering=holding && desired<state.swim;
    if(state.take<0)state.swim=desired;
    else state.swim+=clamp(desired-state.swim,-dt*3.45,dt*3.4);
    double swim=smooth(state.swim);
    block=FMath::Clamp(block+float(dt*(a.block>0 && !holding?8.:-6.)),0.f,1.f);
    auto base=holding?Possession:Tread;
    Take other=Crawl;
    double u=tread,v=phase,blend=swim;
    if(glory){base=Celebrate;u=1.-m.celebration/GoalSeconds;blend=0;}
    else if(m.celebration>0 && m.scorer>=0 && side(player)==side(m.scorer) && player%7!=0){
        const double age=GoalSeconds-m.celebration-offsetTime*1.15;
        other=Block;v=1.;blend=.92*smooth((age-.16)*2.)*smooth((4.7-age)*1.4);
    }
    else if(guilty){base=Appeal;u=1.-m.freeThrow/3.;blend=0;}
    else if(wind){
        const double elapsed=m.shooter>=0?m.wind:m.cpuWind/.26;
        base=elapsed<.39?Load:AimHold;
        u=base==Load?elapsed/.39:std::fmod((elapsed-.39)*.65,1.);
        blend=0;
    }
    else if(a.throwTime>0){
        base=shot?Shot:Pass;u=1.-a.throwTime/(shot?.35:.30);
        other=Tread;v=tread;blend=smooth((u-.68)/.32);
    }else if(block>0){base=Block;u=block;blend=0;}
    const auto primary=data->sample(base,u),secondary=data->sample(other,v);
    Arc stroke,change;
    if(base==Possession && blend>0 && blend<1){
        auto guide=data->sample(Tread,tread).pose();
        stroke.setup(primary.pose(),secondary.pose(),blend,&guide);
    }else stroke.setup(primary.pose(),secondary.pose(),blend);
    // Snapshot the outgoing pose once. A switch partway through another
    // transition starts from the visible pose instead of a clip boundary.
    if(state.take!=base){
        bool continuous=state.take==Load && base==AimHold;
        state.duration=state.take<0 || continuous?0.:
            base==Shot || base==Pass?.066:base==Load?.17:base==Celebrate?.21:.135;
        state.age=0;
        if(state.duration>0){
            state.from=state.current;
            state.startFacial=state.facial;
            state.source=state.last;
            for(int j=0;j<8;j++)state.start[j]=state.links[j];
        }
        state.take=base;
    }
    state.age+=dt;
    double progress=state.age<state.duration?smooth(state.age/state.duration):1.;
    change.setup(progress<1.?state.from:stroke.pose,stroke.pose,progress);
    state.current=change.pose;
    state.facial=FMath::Lerp(state.startFacial,FMath::Lerp(primary.expression(),secondary.expression(),blend),progress);
    constexpr int linkBone[]={7,6,10,14,13,17,14,3};
    for(int j=0;j<8;j++){
        F3 point=stroke.point(primary.link(j),secondary.link(j),linkBone[j]);
        state.links[j]=progress<1.?change.point(state.start[j],point,linkBone[j]):point;
    }
    auto link=[&](int n){return state.links[n];};
    V f=a.face;
    if(glory){
        double turn=.34*std::sin(2.*PI*u-.8)*smooth(u*7.)-.42*smooth((u-.66)*8.);
        f=f*std::cos(turn)+V{-f.y,f.x}*std::sin(turn);
    }
    V r={-f.y,f.x};
    F3 forward=pos(f,0)*.01,right=pos(r,0)*.01,up=F3::UpVector;
    double scale=height/1.747455;
    const F3 origin=pos(a.p,0);
    const double build=identity==3?1.:clamp(frame,.91,1.11);
    const double dive=player%7==0?block*clamp(a.v.dot(r)*.115,-.33,.33):0.;
    auto world=[&](F3 p){
        double wide=(build-1.)*clamp((.72-p.Z)*7.,0.,1.);
        double y=p.Y*(1.+.68*wide)+dive*p.Z;
        return origin+100.*scale*(p.X*(1.+wide)*forward+y*right+(p.Z-dive*p.Y)*up);
    };
    // The on-screen ball rides the animated palm until the simulation's
    // release point. Apply a small reach correction for height and bobbing.
    F3 correction(0);
    if(holding && (wind || swim<.999)){
        V rel=m.ball.p-a.p;
        F3 target(rel.dot(f),rel.dot(r),m.ball.z);
        F3 socket=link(6);
        const double lock=wind?(base==AimHold?1.:smooth(u)):1.-smooth(swim*3.);
        correction=(target/scale-socket).GetClampedToMaxSize(.126)*lock;
        // During the gather leave the ball on the surface until the hand arrives.
        if(wind)displayBall=FMath::Lerp(world(socket+correction),displayBall,lock);
        else if(gathering){
            // Match::hand already owns the ball at shoulder height while the
            // athlete is still rising. Keep the rendered ball on the wake,
            // slide it under the fingers, then transfer to the palm socket.
            const double wave=std::sin(2.*a.stroke);
            const F3 surface(.57+.05*wave,.035*std::cos(a.stroke),.095+.022*wave);
            F3 cradle=FMath::Lerp((socket+correction)*scale,
                link(3)*scale+F3(.037,-.046,-.072),smooth(swim/.39));
            double close=smooth((.89-swim)/.35);
            F3 pickup=FMath::Lerp(surface,cradle,close);
            pickup.Z=FMath::Max(surface.Z,surface.Z+(cradle.Z-surface.Z)*close*close);
            displayBall=world(pickup/scale);
        }else displayBall=FMath::Lerp(world(socket+correction),displayBall,smooth(swim*2.5));
    }
    auto waterPoint=[&](F3 p){
        F3 q=world(p)*.01;return pool::Sample{{q.Y,-q.X},q.Z};
    };
    for(int j=0;j<2;j++){
        contact.hand[j]=waterPoint(link(3*j)+(j?correction:F3(0)));
        contact.elbow[j]=waterPoint(link(3*j+1));contact.foot[j]=waterPoint(link(3*j+2));
    }
    contact.swim=swim;
    if(!draw){state.take=-1;return;}
    // Build the individual rest-space offsets only on a roster change.
    const Cast& cast=data->cast;
    if(state.identity!=identity){
        state.identity=identity;
        const Face face(identity);
        for(int s=0;s<2;s++){
            const auto& attrs=data->surface[s].attributes;
            state.delta[s].SetNumUninitialized(attrs.Num());
            state.tints[s].SetNumUninitialized(attrs.Num());
            for(int j=0;j<attrs.Num();j++){
                const auto& at=attrs[j];
                auto color=Tint(at.r,at.g,at.b,s?(at.team<0?-at.team:1.f):at.faceMask);
                F3 p(cast.basis(s,j).rest);
                if(s && at.team<0 && at.team>-.18f && at.u*at.u+at.v*at.v<1.f)color*=face.iris;
                if(s && at.team<-.55f && at.team>-.60f)color*=face.hair;
                auto d=(!s || at.team<0)?face.shape(p,color,!s):F3(0);
                state.delta[s][j]=FVector3f(cast.local(d));
                state.tints[s][j]=color;
            }
        }
    }
    state.last.SetNumZeroed(data->weights.Num());
    const auto& head=state.current.bone[3];
    int offset=0;
    for(int section=0;section<2;section++){
        auto& out=section?trim:skin;
        const auto& part=data->surface[section];
        const auto& slice=cast.parts[section][detail?0:1];
        int n=slice.ids.Num();
        out.points.Reserve(n+256);out.colors.Reserve(n+256);out.uv.Reserve(n+256);
        for(int j:slice.ids){
            const auto& attr=part.attributes[j];
            const int index=offset+j;
            const auto& weights=data->weights[index];
            F3 p=blend>=1?secondary.point(index):primary.point(index);
            if(blend>0 && blend<1)p=stroke.skin(p,secondary.point(index),weights);
            if(progress<1)p=change.skin(state.source[index],p,weights);
            state.last[index]=p;
            const auto& delta=state.delta[section][j];
            if(!delta.IsZero())p+=head.q.RotateVector(F3(delta));
            out.points.Add(world(p+correction*attr.reach));
            out.uv.Add({attr.u,attr.v});
            if(!section){
                out.faceUV.Add({attr.faceU,attr.faceV});
                out.expression.Add(state.facial);
            }
            out.colors.Add(section && attr.team>.5f?cap:state.tints[section][j]);
        }
        finishMesh(out,slice.tri,!section,right);
        offset+=part.attributes.Num();
    }
    const auto& mark=cast.digits[FMath::Clamp(number,1,9)];
    const Tint ink=cap.GetLuminance()>.57f?rgb(0x0d203c):rgb(0xfffdf3);
    const int first=trim.points.Num();
    for(const auto& pt:mark.p){
        F3 point=head.p+head.q.RotateVector(cast.local(F3(pt)-F3(.043,0,.727)));
        F3 normal=head.q.RotateVector(cast.local((F3(pt)-F3(.045,0,.801)).GetSafeNormal()));
        trim.emit(world(point),(normal.X*forward+normal.Y*right+up*normal.Z).GetSafeNormal(),ink);
        trim.uv.Last()={0,0};
    }
    for(int idx:mark.tri)trim.indices.Add(first+idx);
}
#include "Officials.inl"
}
