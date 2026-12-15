#include "PoloView.h"
#include "Async/ParallelFor.h"
#include "Geometry.h"
#include "Four.h"
#include "VenueKit.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

using namespace arena;

struct FPoolBuffers {
    arena::Four four;
    arena::VenueKit kit;
    bool built=false,hasChase=false;
    F3 chaseEye=F3::ZeroVector,chaseFocus=F3::ZeroVector;
    Mesh skin[14],gear[14],water,body,referee,features;
    int rig[14]={},gearCount[14]={};
    TWeakObjectPtr<UDirectionalLightComponent> bounce,stadium[2];
    bool heroLight=false;
};
void APoloView::CreateVenue(){
    Buffers=MakeShared<FPoolBuffers>();
    auto* World=GetWorld();
    auto* Surface=World->SpawnActor<AActor>();
    auto Create=[&](const TCHAR* Path){
        auto* C=NewObject<UProceduralMeshComponent>(Surface);
        if(!Surface->GetRootComponent())Surface->SetRootComponent(C);
        else C->SetupAttachment(Surface->GetRootComponent());
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Path));C->RegisterComponent();return C;
    };
    Water=Create(TEXT("/Game/ClearWater.ClearWater"));
    Water->SetCastShadow(false);
    Spray=Create(TEXT("/Game/WetSkin.WetSkin"));
    Spray->SetCastShadow(false);
    Skin=Create(Buffers->four.ready()?TEXT("/Game/FourSkin.FourSkin"):TEXT("/Game/Dermis.Dermis"));
    if(Buffers->four.ready())OfficialFeatures=Create(TEXT("/Game/FourDetail.FourDetail"));
    for(int i=0;i<14;i++){
        SwimmerSkin.Add(Create(Buffers->four.ready()?TEXT("/Game/FourSkin.FourSkin"):TEXT("/Game/Dermis.Dermis")));
        SwimmerGear.Add(Create(Buffers->four.ready()?TEXT("/Game/FourDetail.FourDetail"):TEXT("/Game/WetSkin.WetSkin")));
    }
    Basin=Create(TEXT("/Game/Porcelain.Porcelain"));
    People=Create(TEXT("/Game/WetSkin.WetSkin"));
    Venue=Create(TEXT("/Game/Deck.Deck"));
    Camera=World->SpawnActor<ACameraActor>();
    Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
    Camera->GetCameraComponent()->SetFieldOfView(55);
    PlayerOwner->bAutoManageActiveCameraTarget=false;
    PlayerOwner->SetViewTarget(Camera);
    for(int i=0;i<2;i++){
        auto* Light=World->SpawnActor<ADirectionalLight>();
        auto* Source=CastChecked<UDirectionalLightComponent>(Light->GetLightComponent());
        Buffers->stadium[i]=Source;
        Source->SetMobility(EComponentMobility::Movable);
        Source->SetIntensity(i?1.59f:3.05f);
        Source->SetLightColor(i?Tint(.65f,.84f,1.f):Tint(1,.97f,.88f));
        Source->SetCastShadows(i==0);
        Light->SetActorRotation(i?FRotator(-33,144,0):FRotator(-52,-39,0));
    }
    // Soft pool bounce for the underside of the brow and jaw. Keep the
    // original two stadium lights during the overhead gameplay camera.
    auto* fill=World->SpawnActor<ADirectionalLight>();
    auto* bounce=CastChecked<UDirectionalLightComponent>(fill->GetLightComponent());
    bounce->SetMobility(EComponentMobility::Movable);
    bounce->SetCastShadows(false);
    bounce->SetLightColor(Tint(.76f,.91f,1.f));
    bounce->SetSpecularScale(.12f);
    bounce->SetIntensity(0.f);
    Buffers->bounce=bounce;
    Mesh deck;
    Tint white=rgb(0xf4f7ed),navy=rgb(0x102b48),blue=rgb(0x0768af),gold=rgb(0xffcb33);
    Mesh floorTiles;
    floorTiles.box(pos(0,0,-2.42),27.45,20.45,.2,rgb(0xa8d8e2));
    for(int sign:{-1,1}){
        floorTiles.box(pos(sign*13.7,0,-1.18),.2,20.36,2.36,rgb(0x93c7d3));
        floorTiles.box(pos(0,sign*10.13,-1.18),27.2,.16,2.36,rgb(0x93c7d3));
        for(int k=-3;k<=3;k++){
            floorTiles.box(pos(sign*11.43,k*2.5,-2.31),.212,1.05,.014,navy);
            floorTiles.box(pos(sign*13.586,k*2.5,-1.23),.038,.22,1.74,navy);
            floorTiles.box(pos(sign*13.58,k*2.5,-.89),.035,1.,.17,navy);
        }
    }
    for(int k=-3;k<=3;k++)floorTiles.box(pos(0,k*2.5,-2.312),22.9,.214,.014,navy);
    floorTiles.submit(Basin);
    Venue->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VenueFinish.VenueFinish")));
    Buffers->built=Buffers->kit.load(Venue,Create);
    if(Buffers->built){RenderPool();return;}
    UE_LOG(LogTemp,Warning,TEXT("Arena cache unavailable. Using practice geometry."));
    Venue->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Deck.Deck")));
    for(int side:{-1,1}){
        deck.box(pos(0,side*15.1,0),80,10,.32,white);
        deck.box(pos(18.6*side,0,0),10,20.3,.32,white);
        for(int j=-52;j<=52;j++){
            double x=j*.24;
            auto c=std::abs(x)>10.45?rgb(0xdb3834):std::abs(x)>6.5?gold:(j%2==0?blue:white);
            deck.oval(pos(x,side*9.97,.05),{.085,.115,.085},c,FQuat::Identity,4);
        }
        for(double x:{0.,6.5,7.5,10.5,12.5}){
            for(int e:{-1,1})deck.box(pos(e*x,side*10.42,.18),.15,.63,.04,x==10.5?rgb(0xe93b26):x==6.5?gold:navy);
        }
        for(int end:{-1,1}){
            deck.box(pos(side*12.5,end*1.5,.47),.085,.085,.94,white);
            deck.box(pos(side*12.92,end*1.5,.08),.92,.12,.16,white);
            for(int k=0;k<6;k++)deck.box(pos(side*12.9,end*1.5,.13*k+.12),.8,.012,.014,navy);
        }
        deck.box(pos(side*12.5,0,.94),.085,3.09,.085,white);
        for(int j=-10;j<=10;j++)deck.box(pos(side*13.3,j*.15,.48),.018,.018,.9,navy);
        for(int j=1;j<=7;j++)deck.box(pos(side*13.3,0,j*.13),.018,3,.018,navy);
        for(int j=-19;j<=19;j++)deck.box(pos(j*1.,side*12.,.17),.014,3.5,.01,rgb(0xacc1c6));
    }
    FRandomStream Rand(42);
    auto fan=[&](polo::V center,polo::V forward,double height,Tint shirt){
        double lean=Rand.FRandRange(-.08f,.08f),size=Rand.FRandRange(.86f,1.12f);
        Tint skin=rgb(Rand.FRand()>.65?0x8f593c:Rand.FRand()>.5?0xc18d6b:0xe6ba95);
        Tint hair=rgb(Rand.FRand()>.7?0x624530:0x292427);
        polo::V lateral={-forward.y,forward.x};
        auto pt=[&](double x,double y,double z){return pos(center+forward*(x+lean*z)+lateral*y,height+.39+size*z);};
        auto rot=FRotationMatrix::MakeFromXZ(pos(forward,0),F3::UpVector).ToQuat();
        deck.oval(pt(0,0,.27),{.14,.204,.319},shirt,rot,4);
        deck.oval(pt(.018,0,.66),{.12,.097,.144},skin,rot,4);
        deck.oval(pt(-.013,0,.733),{.122,.109,.094},hair,rot,4);
        if(Rand.FRand()<.32)deck.oval(pt(.10,0,.739),{.121,.102,.019},shirt,rot,3);
        for(int k:{-1,1}){
            bool raised=Rand.FRand()<.1;
            auto arm=pt(.08,k*.218,raised?.69:.21);
            deck.limb(pt(0,.16*k,.445),arm,.063,shirt,3);
            deck.limb(arm,pt(raised?.06:.29,k*.162,raised?.93:.14),.052,skin,3);
            deck.limb(pt(.032,.101*k,.065),pt(.39,k*.11,.038),.087,rgb(0x354663),3);
        }
    };
    for(int j=0;j<10;j++){
        double y=-12.2-j*.85,z=j*.45;
        deck.box(pos(0,y,z),60,.87,.6,navy);
        for(int k=-43;k<=43;k++){
            if(k%15==0 || Rand.FRand()<.13)continue;
            double x=k*.56;
            Tint c=Rand.FRand()>.5?blue:Rand.FRand()>.6?gold:white;
            fan({x,y},{0,1},z,c);
        }
    }
    for(int j=-8;j<=8;j++){
        deck.box(pos(j*3.7,-11.56,.64),3.68,.1,.99,j%2?navy:blue);
        deck.box(pos(j*3.7,-11.49,1.1),3.68,.04,.055,gold);
        for(int k=0;k<3;k++)deck.box(pos(j*3.7+.1*k,-11.49,.66-k*.14),2.4-k*.45,.05,.05,white);
    }
    // Raised coping, slotted overflow channels, tile grout, goal returns and net roof.
    Tint steel=rgb(0x91aab5),slate=rgb(0x435767);
    for(int s:{-1,1}){
        deck.box(pos(0,s*10.12,.16),27.55,.22,.084,white);
        deck.box(pos(0,s*10.29,.166),27.6,.15,.022,slate);
        for(int k=-255;k<=255;k++)deck.box(pos(k*.054,s*10.29,.18),.032,.16,.018,white);
        for(int k=0;k<9;k++)deck.box(pos(0,s*(10.5+k*.5),30*.0056),32,.009,.01,steel);
        for(int k=0;k<9;k++)deck.box(pos(s*(13.65+k*.5),0,.167),.012,21,.012,steel);
        for(int k=-20;k<=20;k++)deck.box(pos(s*15.52,k*.5,.167),3.88,.012,.012,steel);
        for(int k=-10;k<=10;k++)deck.box(pos(s*12.91,k*.15,.932),.8,.011,.012,navy);
        for(int k=1;k<=6;k++){
            deck.box(pos(s*(12.5+k*.13),0,.932),.012,3,.012,navy);
            for(int l:{-1,1})deck.box(pos(s*(12.5+k*.13),1.5*l,.47),.011,.011,.91,navy);
        }
        for(int l:{-1,1}){
            deck.box(pos(s*12.9,1.5*l,.94),.8,.045,.045,white);
            deck.box(pos(s*13.3,1.5*l,.47),.043,.043,.94,white);
            deck.box(pos(s*12.62,1.5*l,.085),.18,.19,.177,rgb(0xd73332));
        }
        for(int j=0;j<9;j++){
            double x=s*(15.85+j*.91),z=j*.49;
            deck.box(pos(x,0,z),.94,28,.71,navy);
            for(int k=-22;k<=22;k++){
                if(k%11==0 || Rand.FRand()<.11)continue;
                auto c=Rand.FRand()>.53?rgb(0x1262ab):Rand.FRand()>.64?rgb(0xf7b51c):white;
                double y=k*.57+.046*Rand.FRand(),h=z+Rand.FRand()*.16;
                deck.box(pos(x+.19*s,y,z+.72),.12,.52,.63,slate);
                fan({x,y},{-s*1.,0},h,c);
            }
        }
        deck.box(pos(15.14*s,0,.72),.15,28,1.2,navy);
        for(int j=-4;j<=4;j++){
            deck.box(pos(15.04*s,j*3.,.72),.06,2.93,1.12,j%2?blue:navy);
            for(int k=-2;k<=2;k++)deck.limb(pos(14.99*s,j*3.+.22*k-.24,.48),pos(14.99*s,j*3.+.22*k+.24,.95),.07,k==0?gold:white);
        }
        deck.box(pos(25*s,0,6),.5,54,19,slate);
        deck.box(pos(0,s*24,6),54,.5,19,slate);
        for(int j=-6;j<=6;j++){
            deck.box(pos(24.6*s,j*3.7,9.5),.13,3.46,6,rgb(0x8fc4db));
            deck.box(pos(j*3.7,23.6*s,9.5),3.46,.13,6,rgb(0x8fc4db));
            deck.box(pos(24.5*s,j*3.7,8),.16,3.48,.14,white);
            deck.box(pos(j*3.7,23.5*s,8),3.48,.16,.14,white);
        }
        for(int k:{-5,-4,4,5}){
            deck.box(pos(k*4.8,s*8.,13),.32,15,.2,white);
            deck.box(pos(k*4.8+.52,s*8.,13.4),.16,15,.16,steel);
        }
    }
    Venue->SetCastShadow(false);
    deck.submit(Venue);
    RenderPool();
}
void APoloView::RenderPool(){
    using namespace polo;
    auto& m=Game.m;
    bool live=Game.page==Page::Pool || Game.page==Page::Pause || Game.page==Page::Final;
    double t=m.time+(m.celebration>0?GoalSeconds-m.celebration:0);
    double dt=Game.page==Page::Pause?0.:std::min(.05,double(GetWorld()->GetDeltaSeconds()));
    if(FParse::Param(FCommandLine::Get(),TEXT("PoloCheck")))dt=1./60.;
    if(BroadcastFrame || StudyFrame)dt=1./30.;
    bool wind=live && m.winding();
    bool followShot=live && m.inFlight();
    bool glory=live && m.celebration>0;
    double x=clamp(m.ball.p.x*.74,-8.3,8.3),y=1.96+m.ball.p.y*.13,z=0;
    double angle=1.012,heading=0,dist=m.sprint?36.3:35.4;
    if(!live){
        heading=-.65+.27*std::sin(ShowTime*.42);
        angle=.218+.088*std::sin(ShowTime*.31);dist=3.31+.26*std::sin(ShowTime*.42);
        x=m.s[3].p.x-.82*std::cos(heading)+.14;y=m.s[3].p.y-.82*std::sin(heading);z=.098;
        if(Game.page==Page::Home && ShowTime<.18){FocusX=x;FocusY=y;FocusZ=z;Bearing=heading;Pitch=angle;Distance=dist;}
    }
    if(wind || followShot){
        int n=wind?m.owner:m.ball.from;
        auto p=m.s[n].p;
        V toward=(V{12.5*dir(side(n)),0}-p).unit(),right={-toward.y,toward.x};
        double lane=(V{12.5*dir(side(n)),0}-p).len();
        double offset=clamp(1.32-.037*lane,1.,1.22);
        V direction=(toward*(lane+2.12)-right*(offset-.32)).unit();
        heading=std::atan2(direction.x,-direction.y);
        dist=3.08;angle=.113;
        V at=p-toward*2.12+right*offset+direction*(dist*std::cos(angle));
        x=at.x;y=at.y;z=.777;
        if(followShot){
            // Travel with the actual ball, including skips. Start exactly on
            // the shoulder axis and drift behind the flight path at release.
            V travel=m.ball.p-m.launch;
            double u=clamp(travel.len()/2.05,0.,1.);
            u=u*u*(3.-2.*u);
            V path=m.ball.v.unit();
            V chase=m.ball.p+path*.59+V{-path.y,path.x}*.085;
            V target=(at+travel)*(1.-u)+chase*u;
            x=target.x;y=target.y;
            heading+=std::remainder(std::atan2(path.x,-path.y)-heading,2*PI)*u;
            angle+=(.167-angle)*u;
            z+=(.16+.68*m.ball.z-z)*u;
            dist-=.37*u;
        }
    }
    if(glory){
        auto& scorer=m.s[m.scorer];
        double age=GoalSeconds-m.celebration;
        double front=std::atan2(-scorer.face.x,scorer.face.y);
        x=scorer.p.x;y=scorer.p.y;
        if(age<2.48){
            // Low push-in catches the initial punch above the water.
            double u=age/2.48;
            heading=front+.56-.71*u;dist=2.77-.84*u;z=.437+.121*std::sin(PI*u);
            angle=.023-.072*std::sin(u*PI);
        }else{
            // Cut across the swimmer for the turn toward the bench.
            double u=(age-2.48)/(GoalSeconds-2.48);
            heading=front-.78+1.52*u;
            dist=1.88+3.28*u*u;z=.512-.21*u;
            angle=.063+.32*u*u;
        }
    }else if(live && m.lineup>0){
        x=0;y=.92;z=.04;angle=1.065;heading=0;
        dist=32.5+2.9*(1.-m.lineup/LineupSeconds);
    }
    if(StudyFrame>0 && FParse::Param(FCommandLine::Get(),TEXT("FourStudy"))){
        if(StudyFrame<190){
            double u=clamp((StudyFrame-38)/127.,0.,1.);
            u=u*u*(3.-2.*u);
            heading=-1.96+.009*StudyFrame+.38*u;
            angle=.104+.33*u;
            x=m.s[3].p.x+.12-.25*u;y=m.s[3].p.y;z=.367-.302*clamp((StudyFrame-52)/20.,0.,1.)+.19*clamp((StudyFrame-168)/16.,0.,1.);
            dist=1.62+1.09*clamp((StudyFrame-36)/42.,0.,1.)+.66*u;
            VX=VY=0;FocusX=x;FocusY=y;FocusZ=z;Distance=dist;Pitch=angle;Bearing=heading;Close=0;
        }
    }else if(StudyFrame>0 && FParse::Param(FCommandLine::Get(),TEXT("WakeStudy"))){
        dt=1./30.;
        double u=clamp((StudyFrame-45)/155.,0.,1.);
        u=u*u*(3.-2.*u);
        heading=-.62+.74*u;
        angle=.207+1.01*u;
        x=m.s[3].p.x-.32-.68*u;y=m.s[3].p.y-.65*u;z=.055;
        dist=2.85+4.29*u;
        VX=VY=0;FocusX=x;FocusY=y;FocusZ=z;Distance=dist;Pitch=angle;Bearing=heading;Close=0;
    }else if(StudyFrame>0 && StudyFrame<165){
        dt=1./30.;
        double u=clamp((StudyFrame-30)/124.,0,1);
        heading=-.89+.98*u;
        angle=.138+.71*u*u;
        x=m.s[3].p.x-.26;y=0;z=.058;
        dist=2.64+.91*u;
        VX=VY=0;FocusX=x;FocusY=y;FocusZ=z;Distance=dist;Pitch=angle;Bearing=heading;Close=0;
    }else if(StudyFrame>0)dt=1./30.;
    // Analytic critically damped spring with a dead band for the ball bobbing between strokes.
    auto track=[&](double goal,double& actual,double& speed,double band){
        double offset=actual-goal;
        offset-=clamp(offset,-band,band);
        double rate=wind || followShot?23.:!live?9.:7.6;
        double e=std::exp(-rate*dt),v=speed+rate*offset;
        actual+=(offset+v*dt)*e-offset;
        speed=(speed-rate*v*dt)*e;
    };
    bool tight=wind || followShot;
    if(tight && !WasTight){
        StartX=FocusX;StartY=FocusY;StartZ=FocusZ;StartDistance=Distance;
        StartPitch=Pitch;StartBearing=Bearing;ZoomTime=0;
    }
    WasTight=tight;
    track(x,FocusX,VX,tight || !live?0:.85);track(y,FocusY,VY,tight || !live?0:.61);
    double ease=1.-std::exp(-(tight?15.:live?6.:8.)*dt);
    Close+=((tight?1.:0.)-Close)*ease;
    Distance+=(dist-Distance)*ease;FocusZ+=(z-FocusZ)*ease;Pitch+=(angle-Pitch)*ease;
    Bearing+=std::remainder(heading-Bearing,2*PI)*ease;
    if(tight){
        // Interpolate the apparent size in log space. Cap only the visual
        // step so a late frame cannot jump over the opening camera move.
        ZoomTime+=std::min(.035,dt);
        double u=clamp(ZoomTime/.46,0.,1.);
        double v=u*u*(3.-2.*u);
        Close=v;VX=VY=0;
        FocusX=StartX+(x-StartX)*v;FocusY=StartY+(y-StartY)*v;FocusZ=StartZ+(z-StartZ)*v;
        Distance=StartDistance*std::pow(dist/StartDistance,v);
        Pitch=StartPitch+(angle-StartPitch)*v;
        Bearing=StartBearing+std::remainder(heading-StartBearing,2*PI)*v;
    }
    if(glory || BroadcastFrame==1 || (live && m.lineup>0)){
        VX=VY=0;FocusX=x;FocusY=y;FocusZ=z;Distance=dist;Pitch=angle;Bearing=heading;Close=0;
    }
    F3 focus=pos(FocusX,FocusY,FocusZ);
    F3 eye=focus+pos(-std::sin(Bearing)*Distance*std::cos(Pitch),std::cos(Bearing)*Distance*std::cos(Pitch),Distance*std::sin(Pitch));
    double callAge=3.-m.freeThrow;
    bool calling=live && m.freeThrow>0 && callAge<2.61;
    if(calling){
        if(callAge<1.49){
            double sideline=m.refSide?1.:-1.;
            double officialX=m.refX[m.refSide];
            double raise=m.rulingType==Call::Exclusion?clamp((callAge-.81)/.49,0.,1.):0.;
            focus=pos(officialX,sideline*11.,1.665+.19*raise);
            eye=pos(officialX+sideline*(.57-callAge*.58),sideline*(7.62+.245*callAge),1.74-.125*callAge);
        }else{
            auto& player=m.s[m.offender];
            V front=player.face,across={-front.y,front.x};
            focus=pos(player.p,.29);
            eye=pos(player.p+front*(1.88-.19*(callAge-1.49))+across*(.51-.53*(callAge-1.49)),.56);
        }
    }
    // Only the featured athlete uses the reaction portrait. Focus follows
    // the skull socket, not the floating player origin or the water plane.
    // Let the shot reach the net before the scorer's cutaway. This
    // uses the first beat of the existing celebration, not extra dead time.
    if(!glory){
        Buffers->hasChase=followShot && Close>.95;
        if(Buffers->hasChase){Buffers->chaseEye=eye;Buffers->chaseFocus=focus;}
    }
    const bool seeNet=glory && Buffers->hasChase && GoalSeconds-m.celebration<.30;
    if(seeNet){
        double u=(GoalSeconds-m.celebration)/.30;
        focus=Buffers->chaseFocus;
        eye=Buffers->chaseEye+(focus-Buffers->chaseEye)*(.045*u);
    }
    const bool officialShot=calling && callAge<1.49;
    const bool portrait=glory && !seeNet && m.scorer>=0 && Buffers->four.ready();
    auto* lens=Camera->GetCameraComponent();
    auto& pp=lens->PostProcessSettings;
    pp.bOverride_DepthOfFieldFocalDistance=portrait || officialShot;
    pp.bOverride_DepthOfFieldSensorWidth=portrait || officialShot;
    pp.bOverride_DepthOfFieldFstop=portrait || officialShot;
    pp.bOverride_VignetteIntensity=portrait || officialShot;
    if(portrait){
        const double age=GoalSeconds-m.celebration,u=age/GoalSeconds;
        const auto& player=m.s[m.scorer];
        auto ease01=[](double a){a=clamp(a,0.,1.);return a*a*(3.-2.*a);};
        const double turn=.34*std::sin(2.*PI*u-.8)*ease01(u*7.)-.42*ease01((u-.66)*8.);
        V look=player.face*std::cos(turn)+V{-player.face.y,player.face.x}*std::sin(turn);
        V lateral{-look.y,look.x};
        const auto socket=Buffers->four.celebrationEyes(u)*(Heights[side(m.scorer)?Game.away:Game.home][m.scorer%7]/1.747455);
        const F3 eyes=pos(player.p+look*socket.X+lateral*socket.Y,socket.Z);
        double yaw=0.,distance=0.,pitch=0.,fov=0.;
        if(age<1.46){
            // Leave room for the raised fist in the first angle.
            const double dolly=ease01(age/1.46);
            yaw=.55-.45*dolly;distance=3.88-.69*dolly;pitch=.015-.061*dolly;fov=39.;
            focus=pos(player.p,.415+.129*dolly);
        }else if(age<3.79){
            // Cut on the exhale to a longer lens. Keep the cap and jaw
            // comfortably inside the frame as the athlete rises again.
            const double dolly=ease01((age-1.46)/2.33);
            yaw=-.42+.82*dolly;distance=1.67-.19*dolly;pitch=.045-.059*dolly;fov=30.;
            focus=eyes-F3(0,0,4.3);
        }else{
            const double dolly=ease01((age-3.79)/2.61);
            yaw=.79-.98*dolly;distance=2.84+3.65*dolly;pitch=.029+.31*dolly;fov=40.;
            focus=pos(player.p,.433-.23*dolly);
        }
        V toward=look*std::cos(yaw)+lateral*std::sin(yaw);
        eye=focus+pos(toward*(distance*std::cos(pitch)),distance*std::sin(pitch));
        lens->SetFieldOfView(float(fov));
        pp.DepthOfFieldFocalDistance=float((eyes-eye).Size());
        pp.DepthOfFieldSensorWidth=36.f;
        pp.DepthOfFieldFstop=fov<35.?2.26f:1.7f;
        pp.VignetteIntensity=.44f;
    }else if(officialShot){
        lens->SetFieldOfView(float(23.+15.*clamp((callAge-.23)/.81,0.,1.)));
        pp.DepthOfFieldFocalDistance=float((eye-focus).Size())-12.f;
        pp.DepthOfFieldSensorWidth=36.f;
        pp.DepthOfFieldFstop=1.89f;
        pp.VignetteIntensity=.36f;
    }else lens->SetFieldOfView(55.f);
    // A high soft key and a cool back light separate the wet shoulder
    // from the stands. Lock both to the original direction of play.
    if(portrait || Buffers->heroLight){
        const double az=portrait?pos(m.s[m.scorer].face,0).Rotation().Yaw:0.;
        for(int k=0;k<2;k++){
            if(auto* lamp=Buffers->stadium[k].Get()){
                lamp->SetIntensity(portrait?(k?2.02f:1.97f):(k?1.59f:3.05f));
                lamp->SetSpecularScale(portrait?(k?.60f:.43f):1.f);
                lamp->GetOwner()->SetActorRotation(portrait?
                    (k?FRotator(-24.,az-44.,0.):FRotator(-36.,az+132.,0.)):
                    (k?FRotator(-33,144,0):FRotator(-52,-39,0)));
            }
        }
        Buffers->heroLight=portrait;
    }
    if(StudyFrame>0 && FParse::Param(FCommandLine::Get(),TEXT("EyeCheck"))){
        pp.bOverride_DepthOfFieldFocalDistance=false;
        const auto& athlete=m.s[m.scorer];
        focus=pos(athlete.p,.39);
        eye=pos(athlete.p+athlete.face*.81,.40);
        Camera->GetCameraComponent()->SetFieldOfView(37.f);
    }
    const bool venueStudy=StudyFrame>0 && (FParse::Param(FCommandLine::Get(),TEXT("ArenaStudy")) || FParse::Param(FCommandLine::Get(),TEXT("ArenaCheck")));
    if(venueStudy){
        const int shot=(StudyFrame-1)/60;
        const double u=((StudyFrame-1)%60)/60.;
        pp.bOverride_DepthOfFieldFocalDistance=false;
        pp.bOverride_VignetteIntensity=false;
        lens->SetFieldOfView(52);
        if(shot==0){eye=pos(-13.8+u*4.,12.6-u,8.7-3.*u);focus=pos(2.,-1.7,1.32);lens->SetFieldOfView(79);}
        if(shot==1){eye=pos(8.1,-2.64+2.28*u,1.08-.33*u);focus=pos(12.77,0,.65);lens->SetFieldOfView(48);}
        if(shot==2){eye=pos(10.65,-5.1+1.65*u,1.82);focus=pos(17.17,-.6+u,2.08);lens->SetFieldOfView(46);}
        if(shot==3){eye=pos(5.34,-.51+.68*u,.59);focus=pos(4.,.23,.46);lens->SetFieldOfView(40);}
        if(shot==4){eye=pos(9.56,-2.9+.5*u,1.33);focus=pos(12.79,.3,.47);lens->SetFieldOfView(48);}
        if(shot==5){eye=pos(-2.6+3.7*u,3.6,2.5);focus=pos(20.,0,4.58);lens->SetFieldOfView(40);}
    }
    if(StudyFrame && FParse::Param(FCommandLine::Get(),TEXT("TrailerStudy"))){
        const int n=StudyFrame;
        pp.bOverride_DepthOfFieldFocalDistance=false;
        lens->SetFieldOfView(54);
        if(n<=47){
            eye=pos(-5.+n*.095,2.,18.-n*.10);focus=pos(0.,0.,0.);lens->SetFieldOfView(72);
        }else if(n<=93){
            const V p=m.s[3].p;
            eye=pos(p+V{2.65-(n-48)*.014,1.24},.48);
            focus=pos(p,.17);
        }else if(n<=130){
            eye=pos(.14,-5.5+(n-94)*.068,1.23);focus=pos(0.,0.,.07);lens->SetFieldOfView(71);
        }else if(n<=222){
            double u=(n-131)/91.;
            eye=pos(1.24+1.38*u,-8.2+10.*u,3.92-2.45*u);
            focus=pos(6.8,.56*m.ball.p.y,.29);lens->SetFieldOfView(72);
        }else if(n>=277 && n<372){
            double u=(n-277)/95.;
            eye=pos(7.9+u*1.42,-2.34+u*2.28,.71);focus=pos(12.03,0.,.42);lens->SetFieldOfView(51);
        }else if(n>=372 && n<470){
            double u=(n-372)/98.;
            eye=pos(5.+u*5.1,3.38-u*2.31,1.09+u*.31);
            focus=pos(7.33+4.95*clamp((n-399)/40.,0.,1.),.32,.42);lens->SetFieldOfView(61);
        }else if(n>=470){
            eye=pos(3.2+(n-470)*.096,1.7-(n-470)*.028,4.03);
            focus=pos(20.,0.,5.14);lens->SetFieldOfView(33);
        }
    }
    if(StudyFrame>216 && FParse::Param(FCommandLine::Get(),TEXT("CastCheck")) && !FParse::Param(FCommandLine::Get(),TEXT("AllSchools"))){
        pp.bOverride_DepthOfFieldFocalDistance=false;
        eye=pos(11.85,-2.7,2.27);focus=pos(17.17,-.6,2.08);lens->SetFieldOfView(41);
    }
    Camera->SetActorLocationAndRotation(eye,(focus-eye).Rotation());
    auto& buffers=*Buffers;
    if(auto* bounce=buffers.bounce.Get()){
        double gain=portrait?.82:glory || calling || !live || (StudyFrame>0 && !tight)?.68:.42*Close;
        if(gain>.02){
            auto facing=(focus-eye).Rotation();
            facing.Pitch=7.;facing.Yaw+=12.;
            bounce->GetOwner()->SetActorRotation(facing);
        }
        bounce->SetIntensity(gain>.02?float(gain):0.f);
    }
    Mesh& body=buffers.body;Mesh& flesh=buffers.referee;
    body.reset();flesh.reset();
    pool::Contact contact[14]={};
    const unsigned tones[]={0xe7dad2,0xb8a295,0xe5d6ce,0x8d796b,0xd9bca5,0xb99580,0xe9dcd0};
    const F3 sight=focus-eye,forward=sight.GetSafeNormal();
    if(buffers.four.ready()){
        buffers.features.reset();
        buffers.four.officials(body,flesh,buffers.features,m,eye,forward);
        buffers.features.submit(OfficialFeatures);
    }else officials(body,flesh,m);
    // Both densities use the same evaluated joints, water contacts and action clock.
    bool visible[14]={},detailed[14]={};
    const int featured=glory?m.scorer:calling?m.offender:tight?(wind?m.owner:m.ball.from):live?-1:3;
    double closeBy[14]={};
    for(int i=0;i<14;i++){
        if(m.practice && i!=3 && i!=7)continue;
        const auto& a=m.s[i];
        F3 delta=pos(a.p,.24)-eye;
        double along=F3::DotProduct(forward,delta);
        double lateral=std::max(0.,delta.SizeSquared()-along*along);
        double bound=std::max(0.,along)*.75+188.;
        bool draw=along> -150. && lateral<bound*bound;
        if((glory && i!=m.scorer) || (calling && callAge>=1.49 && i!=m.offender)){
            double u=F3::DotProduct(sight,delta)/sight.SizeSquared();
            if(u<1 && (delta-sight*clamp(u,0.,1.)).SizeSquared()<55.*55.)draw=false;
        }
        visible[i]=draw;
        detailed[i]=delta.SizeSquared()<410.*410 || (i==featured && delta.SizeSquared()<920.*920) || (tight && i%7==0 && delta.SizeSquared()<980.*980 && Close>.65);
        if(draw && !detailed[i] && (glory || calling) && along>0. && lateral<(along*.58+38.)*(along*.58+38.))
            closeBy[i]=delta.SizeSquared();
        contact[i].visible=a.out<=0;
        contact[i].center=a.p;
    }
    // Keep the nearest faces in the reaction shot at full resolution.
    for(int k=0;k<3;k++){
        int pick=-1;
        for(int i=0;i<14;i++)if(closeBy[i]>0 && closeBy[i]<720.*720 && (pick<0 || closeBy[i]<closeBy[pick]))pick=i;
        if(pick<0)break;
        detailed[pick]=true;closeBy[pick]=0;
    }
    // All inputs are read-only for this frame. Each job owns one set of
    // buffers. Only the game thread touches the Unreal components.
    F3 displayBall=pos(m.ball.p,m.ball.z);
    ParallelFor(14,[&](int i){
        if(m.practice && i!=3 && i!=7)return;
        auto& skin=buffers.skin[i];auto& gear=buffers.gear[i];
        skin.reset();gear.reset();
        int school=side(i)?Game.away:Game.home;
        Tint shade=rgb(tones[(i*3+side(i))%7]);
        Tint cap=rgb(i%7==0?0xe4242e:side(i)?0xf6fafc:Game.teams[Game.home].color);
        if(buffers.four.ready()){
            buffers.four.animate(gear,skin,m,i,school*7+i%7,CapNumber(i),cap,Heights[school][i%7],
                Frames[school][i%7],detailed[i],contact[i],visible[i],dt,displayBall);
            return;
        }
        swimmer(gear,skin,m,i,shade,cap,detailed[i],Heights[school][i%7],Frames[school][i%7],i+school*7,&contact[i],visible[i]);
    });
    for(int i=0;i<14;i++){
        auto* skin=SwimmerSkin[i].Get();auto* gear=SwimmerGear[i].Get();
        if(skin->IsVisible()!=visible[i]){skin->SetVisibility(visible[i]);gear->SetVisibility(visible[i]);}
        if(!visible[i])continue;
        int rig=buffers.four.ready()?100+CapNumber(i)*2+int(detailed[i]):detailed[i]?((i+7*(side(i)?Game.away:Game.home))%5)+1:6;
        bool reuse=buffers.rig[i]==rig;
        buffers.skin[i].submit(skin,reuse);
        int gearCount=buffers.gear[i].points.Num();
        buffers.gear[i].submit(gear,reuse && buffers.gearCount[i]==gearCount && (buffers.four.ready() || !glory));
        buffers.gearCount[i]=gearCount;
        buffers.rig[i]=rig;
    }
    double step=dt;
    if(BroadcastFrame || StudyFrame || FParse::Param(FCommandLine::Get(),TEXT("CallStudy")))step=1./30.;
    if(Game.page==Page::Pause || Game.page==Page::Final)step=0;
    if(live)step*=m.timeScale();
    auto& surface=PoolWater;
    if(surface.ready && (surface.practice!=m.practice || (m.time<.09 && surface.clock>.4))){
        surface.reset();surface.clock=0;
    }
    surface.practice=m.practice;
    WaterDelta+=step;
    // At 0.26x speed the wave field advances only 15.6 solver steps per
    // wall-clock second. Don't upload 78k unchanged vertices each frame.
    if(!tight || WaterDelta>=pool::Surface::step || !surface.ready){
        auto& water=buffers.water;
        Mesh spray;
        surface.advance(WaterDelta,contact,{m.ball.p,m.ball.z});
        WaterDelta=0;
        constexpr int nx=pool::Surface::nx,ny=pool::Surface::ny,row=nx+1;
        constexpr double grid=1./pool::Surface::cells;
        constexpr int count=row*(ny+1);
        // Coordinates, UVs and topology are invariant. Split the two passes
        // into independent rows and write only height, normal and aeration.
        if(!water.points.Num()){
            water.points.Reserve(count);water.colors.Reserve(count);water.normals.Reserve(count);water.tangents.Reserve(count);
            water.indices.Reserve(nx*ny*6);water.uv.Reserve(count);
            for(int j=0;j<=ny;j++)for(int k=0;k<=nx;k++){
                int q=j*row+k;
                water.emit(pos(k*grid-13.5,j*grid-10,0),F3::UpVector,Tint(.5f,.5f,0,1));
                if(k && j)water.quad(q-row-1,q-row,q,q-1);
            }
        }
        double phase=surface.clock;
        ParallelFor(ny+1,[&](int j){
            for(int k=0;k<=nx;k++){
                double px=k*grid-13.5,py=j*grid-10;
                int q=j*row+k;
                // Low residual chop. Keep the short waves and froth local to impacts.
                double eddy=std::sin(px*.97+py*.61-phase*.84)+.76*std::cos(py*1.52-px*.51+phase*.73);
                double back=.0024*eddy+.0023*std::sin(py*4.25+px*2.8+phase*2.22+eddy)
                            +.0017*std::cos(px*6.1-py*3.6-phase*3.22+1.5*eddy);
                double level=surface.h[q],air=surface.foam[q];
                double fine=surface.grain[q];
                double bubbles=clamp((air-.045)*.84,0.,1.);
                double crest=clamp((level-.033)*14.,0.,.53);
                level+=back+(.007+.014*fine)*bubbles;
                float white=float(clamp(bubbles*(.72+.32*fine)+crest*.64,0.,1.));
                water.points[q].Z=level*100.;
                water.colors[q].B=white;
            }
        });
        for(int q=1;q<count;q++){
            double air=surface.foam[q],fine=surface.grain[q];
            if(air>.18 && fine>.64 && (eye-water.points[q]).SizeSquared()<1200.*1200){
                // Break the foam into small individual flecks at water level.
                double r=.013*std::min(1.,air)*(.56+fine*.8);
                spray.oval(water.points[q]+pos(.022*(fine-.7),.038*(surface.grain[q-1]-.5),.004),
                    {r,r*.72,r*.44},rgb(0xd2f6fb),FQuat::Identity,3);
            }
        }
        ParallelFor(ny-1,[&](int rowIndex){
            for(int k=1;k<nx;k++){
                int q=(rowIndex+1)*row+k;
                F3 normal=F3(water.points[q+row].Z-water.points[q-row].Z,water.points[q-1].Z-water.points[q+1].Z,200.*grid).GetSafeNormal();
                water.normals[q]=normal;
                // The vertex normal bends the reflected environment. Passing the
                // gradient through to the material also bends the refracted view.
                water.colors[q].R=float(.5+.5*normal.X);
                water.colors[q].G=float(.5+.5*normal.Y);
                water.tangents[q].TangentX=F3(-normal.Z,0,normal.X).GetSafeNormal();
            }
        });
        for(const auto& drop:surface.drops){
            double r=drop.radius;
            F3 motion=pos(drop.v,drop.vz);
            spray.oval(pos(drop.p,drop.z),{r,r,r*(1.+motion.Size()*.0042)},rgb(0xc5f2ff),
                FQuat::FindBetweenNormals(F3::UpVector,motion.GetSafeNormal()),3);
        }
        water.submit(Water,true);
        spray.submit(Spray);
    }
    if(buffers.built){
        if(venueStudy && (StudyFrame-1)/60!=4 && (StudyFrame-1)/60!=3)
            displayBall=pos(-2.,2.,.067);
        if(venueStudy && (StudyFrame-1)/60==4){
            double u=(StudyFrame-241)/30.;
            double flight=clamp((u-.36)*3.3,0.,1.);
            double hitTime=std::max(0.,u-.663);
            displayBall=pos(9.95+3.39*flight-.29*(1.-std::exp(-hitTime*5.)),.12+.56*flight,
                std::max(.077,.69-.12*flight-4.91*hitTime*hitTime));
        }
        buffers.kit.update(m,displayBall,step,live,venueStudy);
    }else{
    body.oval(displayBall,{Radius,Radius,Radius},rgb(0xffcb08),FQuat::Identity,10);
    F3 center=displayBall;
    for(int n=0;n<3;n++)for(int k=0;k<32;k++){
        auto seam=[&](int j){
            double angle=PI*j/16.,arc=n*PI/3.+.23*std::sin(2*angle)+t*1.35+(followShot?m.ball.air*10.:0.);
            return center+11.015*F3(std::cos(angle)*std::cos(arc),std::cos(angle)*std::sin(arc),std::sin(angle));
        };
        if((eye-center).SizeSquared()<650.*650)body.limb(seam(k),seam(k+1),.0021,rgb(0x59371b),3);
    }
    }
    flesh.submit(Skin);
    body.submit(People);
}
