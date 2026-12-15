#include "VenueKit.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace arena {
namespace {
struct Corner {
    float x,y,z,nx,ny,nz,u,v,dx,dy,dz;
    uint8 r,g,b,kind;
};
struct Seat {float x,y,z,heading,scale,brightness;uint32 variant,shirt;};
static_assert(sizeof(Corner)==48 && sizeof(Seat)==32);
struct Part {
    TArray<Corner> verts;TArray<int32> triangles;
    void append(Mesh& dst,F3 origin,double angle,const Seat* spectator=nullptr,float phase=0)const{
        const FQuat turn(F3::UpVector,angle);
        const int offset=dst.points.Num();
        const double scale=spectator?spectator->scale:1.;
        for(const auto& v:verts){
            auto n=turn.RotateVector(F3(-v.ny,v.nx,v.nz));
            Tint col=Tint::FromSRGBColor(FColor(v.r,v.g,v.b));
            if(spectator){
                if(v.kind==1)col*=rgb(spectator->shirt);
                col*=spectator->brightness;
            }
            col.A=float(v.kind)/255.f;
            dst.emit(origin+turn.RotateVector(pos(v.x,v.y,v.z))*scale,n,col);
            if(spectator){
                auto delta=turn.RotateVector(pos(v.dx,v.dy,v.dz))*scale;
                dst.uv.Last()={delta.X,delta.Y};
                dst.faceUV.Add({delta.Z,phase});
                if(v.kind==18)dst.expression.Add({v.u,v.v});
                else dst.expression.Add({polo::clamp((v.z-.26)*1.35,0.,1.),0.});
            }else{
                dst.uv.Last()={v.u,v.v};
                if(v.kind==2){
                    // Longitude tangent of the ball, including both UV seam edges.
                    double lon=2*PI*v.u;
                    dst.tangents.Last()=FProcMeshTangent(F3(std::cos(lon),-std::sin(lon),0.),false);
                }
            }
        }
        for(int i=0;i<triangles.Num();i+=3)
            dst.indices.Append({offset+triangles[i],offset+triangles[i+2],offset+triangles[i+1]});
    }
};
constexpr auto Finish=TEXT("/Game/VenueFinish.VenueFinish");
}
bool VenueKit::load(Component* hall,TFunctionRef<Component*(const TCHAR*)> create){
    TArray<uint8> bytes;
    if(!FFileHelper::LoadFileToArray(bytes,*(FPaths::ProjectContentDir()/TEXT("League/Arena.bin"))))return false;
    int at=0;
    auto read=[&](void* dest,int size){
        if(size<0 || size>bytes.Num()-at)return false;
        FMemory::Memcpy(dest,bytes.GetData()+at,size);at+=size;return true;
    };
    uint32 head[3];
    if(!read(head,sizeof(head)) || head[0]!=0x31415657 || head[1]<5 || head[1]>100 || head[2]>3000)return false;
    TArray<Part> parts;parts.SetNum(head[1]);
    for(auto& part:parts){
        uint32 sizes[2];
        if(!read(sizes,8) || sizes[0]>1800000 || sizes[1]>6000000 || sizes[1]%3)return false;
        part.verts.SetNumUninitialized(sizes[0]);part.triangles.SetNumUninitialized(sizes[1]);
        if(!read(part.verts.GetData(),sizeof(Corner)*sizes[0]) || !read(part.triangles.GetData(),4*sizes[1]))return false;
        for(int id:part.triangles)if(id<0 || id>=part.verts.Num())return false;
    }
    TArray<Seat> seats;seats.SetNumUninitialized(head[2]);
    if(!read(seats.GetData(),head[2]*sizeof(Seat)) || at!=bytes.Num())return false;
    for(const auto& seat:seats)if(seat.variant<4 || seat.variant>=head[1])return false;
    // Separate components allow Unreal to cull the stands behind the camera.
    Mesh fixed;
    parts[0].append(fixed,F3::ZeroVector,0);
    for(int k=0;k<2;k++){
        int sign=k?1:-1;
        F3 p=pos(sign*polo::Half,0,0);
        parts[1].append(fixed,p,k?0:PI);
        parts[2].append(nets[k],p,k?0:PI);home[k]=nets[k].points;
        net[k]=create(Finish);nets[k].submit(net[k].Get());
        net[k]->SetBoundsScale(1.3f);
    }
    fixed.submit(hall);hall->SetCastShadow(false);
    ball=create(TEXT("/Game/MatchRubber.MatchRubber"));
    Mesh shell;parts[3].append(shell,F3::ZeroVector,0);shell.submit(ball.Get());
    clock=create(Finish);clock->SetCastShadow(false);
    int total=0;
    // Partition the seating along both the rake and the aisle so close
    // cameras do not submit a whole grandstand for one visible corner.
    for(int section=0;section<40;section++){
        Mesh row;
        for(int j=0;j<seats.Num();j++){
            const auto& seat=seats[j];
            int bay=std::abs(seat.x)>15.6?(seat.x<0?0:1):(seat.y<0?2:3);
            float u=bay<2?seat.y/11.52f:seat.x/14.4f;
            int block=FMath::Clamp(FMath::FloorToInt((u+1.f)*2.5f),0,4);
            if(bay*10+block+(seat.z>2.35f?5:0)!=section)continue;
            parts[seat.variant].append(row,pos(seat.x,seat.y,seat.z),seat.heading,&seat,float((j*117)%331)*.083f);
        }
        if(row.points.IsEmpty())continue;
        auto* group=create(TEXT("/Game/EndStand.EndStand"));
        if(!fans.IsValid())fans=group->CreateDynamicMaterialInstance(0);
        else group->SetMaterial(0,fans.Get());
        group->SetCastShadow(false);group->SetBoundsScale(1.21f);row.submit(group);
        total+=row.points.Num();
    }
    UE_LOG(LogTemp,Display,TEXT("Aquatics hall: %d stadium vertices, %d spectators (%d vertices), %d net points, %d ball points"),fixed.points.Num(),seats.Num(),total,nets[0].points.Num(),shell.points.Num());
    return true;
}

void VenueKit::update(const polo::Match& m,F3 center,double step,bool live,bool showcase){
    if(!ball.IsValid())return;
    bool goal=live && m.celebration>0;
    double age=polo::GoalSeconds-m.celebration;
    bool shot=live && m.inFlight();
    elapsed+=step;
    double speed=m.owner>=0?m.s[m.owner].dribble*m.s[m.owner].v.len()*2.35
                           :shot?13.5:.35+.40*m.ball.v.len();
    if(goal)speed=11.*std::exp(-age*3.3);
    spin=std::fmod(spin+step*(showcase?1.35:speed),2.*PI);
    // The ball remains a rigid object. Its centre follows the exact same
    // palm socket and simulation used to adjudicate shots and saves.
    FQuat orientation=FQuat(F3::UpVector,spin)*FQuat(F3(1.,0.,0.),.43+.32*std::sin(spin*2));
    if(goal && !showcase){
        const double rebound=polo::clamp(age-.046,0.,1.);
        const double u=polo::clamp(age/.046,0.,1.);
        center.Y=(m.ball.p.x>0?1.:-1.)*(1261.+72.*u-27.*(1.-std::exp(-6.*rebound)));
        center.Z=100.*std::max(.071,m.ball.z-4.905*rebound*rebound);
    }
    ball->SetWorldLocationAndRotation(center,orientation);
    if(auto* mat=fans.Get()){
        double target=goal?(.97-.57*polo::clamp((age-3.)/3.,0.,1.)):shot?.31:m.winding()?.16:.01;
        reaction+=(target-reaction)*(1.-std::exp(-step*(goal?6.:3.)));
        mat->SetScalarParameterValue(TEXT("Beat"),float(elapsed));
        mat->SetScalarParameterValue(TEXT("Reaction"),float(reaction));
    }
    int hit=goal && age<1.45?(m.ball.p.x>0?1:0):-1;
    if(hit!=active && active>=0){
        nets[active].points=home[active];nets[active].submit(net[active].Get(),true);
    }
    active=hit;
    if(active>=0){
        // Pulse travels away from the crossing point. The laced perimeter
        // stays attached to the frame and only the back panel gives way.
        auto& mesh=nets[active];
        for(int j=0;j<mesh.points.Num();j++){
            auto p=home[active][j];
            if(mesh.colors[j].A>.91f){
                double d=std::hypot(p.X*.01+m.ball.p.y,p.Z*.01-m.ball.z);
                double u=std::max(0.,age-.034-.067*d);
                double fixed=polo::clamp((150.-std::abs(p.X))/34.,0.,1.)*polo::clamp((89.-p.Z)/22.,0.,1.)*polo::clamp((p.Z+7.)/22.,0.,1.);
                p.Y+=(active?1.:-1.)*fixed*(22.*std::exp(-d*d*3.)+3.7)*std::sin(u*18.)*std::exp(-u*5.2);
            }
            mesh.points[j]=p;
        }
        mesh.submit(net[active].Get(),true);
    }
    int seconds=FMath::Max(0,FMath::CeilToInt(m.clock));
    int possession=FMath::Clamp(FMath::CeilToInt(m.shotClock),0,99);
    int code=seconds*100+possession,score=m.score[0]+100*m.score[1]+m.period*10000;
    if(lastClock==code && lastScore==score)return;
    lastClock=code;lastScore=score;digits.reset();
    for(int sign:{-1,1}){
        auto led=[&](double x,double y,double z,double width,double height,Tint ink){
            ink.A=.83f;digits.box(pos(sign*x,sign*y,z),.012,width,height,ink);
        };
        auto number=[&](int value,double x,double y,double z,double h,Tint ink){
            constexpr int masks[]={63,6,91,79,102,109,125,7,127,111};
            int bits=masks[value%10];
            for(int k=0;k<7;k++)if(bits&(1<<k)){
                bool horizontal=k==0||k==3||k==6;
                double dy=horizontal?0:(k<3?.24:-.24);
                double dz=horizontal?(k==0?.48:k==3?-.48:0):(k==1||k==5?.24:-.24);
                led(x,y+h*dy,z+h*dz,h*(horizontal?.42:.078),h*(horizontal?.078:.385),ink);
            }
        };
        auto amber=rgb(0xff8617),ice=rgb(0xb2eeff);
        for(int side:{-1,1}){
            int val=m.score[side>0];
            number(val/10,23.67,3.72*side-.38,7.34,1.07,ice);
            number(val,23.67,3.72*side+.38,7.34,1.07,ice);
            number(possession/10,14.04,side*2.84-.094,.525,.26,amber);
            number(possession,14.04,side*2.84+.094,.525,.26,amber);
        }
        number(seconds/600,23.67,-1.13,7.78,.93,amber);
        number(seconds/60,23.67,-.48,7.78,.93,amber);
        number((seconds%60)/10,23.67,.48,7.78,.93,amber);
        number(seconds%10,23.67,1.13,7.78,.93,amber);
        for(double z:{7.61,7.95})led(23.67,0,z,.107,.107,amber);
        number(m.period,23.64,1.02,6.84,.46,ice);
    }
    digits.submit(clock.Get());
}
}
