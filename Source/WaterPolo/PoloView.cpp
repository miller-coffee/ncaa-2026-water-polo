#include "PoloView.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Windows/WindowsHWrapper.h"
#include <Xinput.h>

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, WaterPolo, "WaterPolo");
APoloMode::APoloMode(){
    DefaultPawnClass=nullptr;
    HUDClass=APoloView::StaticClass();
}
void APoloView::BeginPlay(){
    Super::BeginPlay();
    PrimaryActorTick.bCanEverTick=true;
    SetActorTickEnabled(true);
    TArray<FString> Rows;
    FFileHelper::LoadFileToStringArray(Rows,*(FPaths::ProjectContentDir()/TEXT("League/teams.csv")));
    for(int i=1;i<Rows.Num() && i<=16;i++){
        TArray<FString> Col;
        Rows[i].ParseIntoArray(Col,TEXT(","));
        if(Col.Num()!=5)continue;
        auto& T=Game.teams[i-1];
        T.name=TCHAR_TO_UTF8(*Col[1]);T.code=TCHAR_TO_UTF8(*Col[2]);
        T.rating=FCString::Atoi(*Col[3]);T.color=FCString::Strtoui64(*Col[4],nullptr,16);
    }
    FFileHelper::LoadFileToStringArray(Roster,*(FPaths::ProjectContentDir()/TEXT("League/roster.tsv")));
    // The same published team and cap identify the HUD label and every
    // spoken cue. The independently designed swimmer meshes stay generic.
    TArray<FString> lines;
    FFileHelper::LoadFileToStringArray(lines,*(FPaths::ProjectContentDir()/TEXT("League/lineup.tsv")));
    for(auto& row:lines){
        TArray<FString> cols;
        row.ParseIntoArray(cols,TEXT("\t"),false);
        if(cols.Num()!=4)continue;
        int slot=FCString::Atoi(*cols[1]);
        if(slot<0 || slot>6)continue;
        for(int j=0;j<16;j++)if(cols[0]==UTF8_TO_TCHAR(Game.teams[j].code.c_str())){
            Lineup[j][slot]=cols[3];
            int split=cols[3].Find(TEXT(" "));
            Tags[j][slot]=(split>0?cols[3].Left(1)+TEXT(". ")+cols[3].Mid(split+1):cols[3]).ToUpper();
            // Unreal's default uppercasing can leave accented roster letters lowercase.
            for(auto& c:Tags[j][slot])if(c==0xe1 || c==0xe9 || c==0xf3)c-=32;
            static const TCHAR* formation[]={TEXT("GK"),TEXT("W"),TEXT("DR"),TEXT("PT"),TEXT("DR"),TEXT("W"),TEXT("CTR")};
            PositionCode[j][slot]=formation[slot];
            Caps[j][slot]=FCString::Atoi(*cols[2]);
        }
    }
    for(int j=0;j<16;j++){
        TArray<int> numbers;
        TArray<double> height,weight;
        for(auto& line:Roster){
            TArray<FString> col;
            line.ParseIntoArray(col,TEXT("\t"),false);
            if(col.Num()<5 || col[0]!=UTF8_TO_TCHAR(Game.teams[j].code.c_str()))continue;
            ++Game.sizes[j];
            for(int k=1;k<7;++k)if(col[2]==Lineup[j][k]){
                FString role=col[3].ToUpper();
                auto& tag=PositionCode[j][k];
                if(role.StartsWith(TEXT("UT")))tag=TEXT("UT");
                else if(role.Contains(TEXT("DEF")) || role==TEXT("CD") || role==TEXT("D"))tag=TEXT("DEF");
                else if(role.StartsWith(TEXT("C")) || role.StartsWith(TEXT("2")))tag=TEXT("CTR");
                else if(role.StartsWith(TEXT("ATT")))tag=TEXT("ATT");
                else if(role.StartsWith(TEXT("DR")))tag=TEXT("DR");
                else if(role==TEXT("WING"))tag=TEXT("W");
            }
            if(col.Num()<10 || col[9].IsEmpty() || !col[1].IsNumeric())continue;
            numbers.Add(FCString::Atoi(*col[1]));
            height.Add(FCString::Atod(*col[9])*.01);
            weight.Add(col.Num()>10?FCString::Atod(*col[10]):0.);
        }
        int filled=0;
        for(int k=0;k<7;k++){
            int ix=numbers.Find(Caps[j][k]);
            if(ix<0 && k)ix=numbers.IndexOfByPredicate([](int n){return n>7;});
            if(ix<0 && k)ix=numbers.IndexOfByPredicate([](int n){return n!=1;});
            double h=ix>=0?height[ix]:1.90;
            Heights[j][k]=h;
            Frames[j][k]=ix>=0 && weight[ix]>0?FMath::Clamp(std::sqrt(weight[ix]/(h*h*24.)),.91,1.11):.96+.018*((j+3*k)%6);
            if(ix>=0){++filled;numbers[ix]=1;}
        }
        UE_LOG(LogTemp,Display,TEXT("Swimmer heights %s: %d/7"),UTF8_TO_TCHAR(Game.teams[j].code.c_str()),filled);
    }
    for(auto clip:{TEXT("StadiumToLobby"),TEXT("Accept"),TEXT("Return"),TEXT("Tick"),TEXT("Eject"),TEXT("Call"),TEXT("Cheer"),TEXT("Chant"),TEXT("Applause"),TEXT("Stands"),TEXT("Stroke"),TEXT("Splash")}){
        FFileHelper::LoadFileToArray(Clips.FindOrAdd(clip),*(FPaths::ProjectContentDir()/TEXT("League/Audio")/(FString(clip)+TEXT(".pcm"))));
    }
    LoadBooth();
    SavePath=FPaths::ProjectSavedDir()/TEXT("SaveGames/Tournament.txt");
    FString Data;
    Game.hasSave=FFileHelper::LoadFileToString(Data,*SavePath) && Game.cup.load(TCHAR_TO_UTF8(*Data));
    Game.m.start(1,false,true,120);Game.m.s[3].p={-8,0};
    CreateVenue();
    PlayerOwner->SetInputMode(FInputModeGameOnly());
    PlayerOwner->bShowMouseCursor=false;
    OpenIntro();
}
void APoloView::OpenIntro(){
    // Batch captures must keep their existing timeline and HUD state.
    const auto* cmd=FCommandLine::Get();
    for(auto option:{TEXT("CastCheck"),TEXT("NoIntro"),TEXT("NoLoadingScreen"),TEXT("NoStartupMovies"),TEXT("TrailerStudy"),
        TEXT("ArenaCheck"),TEXT("ArenaStudy"),TEXT("FourFaces"),TEXT("EyeCheck"),TEXT("ShotProfile"),
        TEXT("ShotStudy"),TEXT("BroadcastStudy"),TEXT("CallStudy"),TEXT("FourStudy"),TEXT("WakeStudy"),
        TEXT("SwimStudy"),TEXT("PoloRosterCheck"),TEXT("PoloCheck")})
        if(FParse::Param(cmd,option))return;
    IntroSkipCheck=FParse::Param(cmd,TEXT("IntroSkipCheck"));
    IntroCheck=IntroSkipCheck || FParse::Param(cmd,TEXT("IntroCheck"));
    const FString path=FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("League/WaterPoloTrailer.mp4"));
    if(!IFileManager::Get().FileExists(*path)){
        UE_LOG(LogTemp,Warning,TEXT("Intro file unavailable. Opening menu."));
        return;
    }
    IntroPlayer=NewObject<UMediaPlayer>(this);
    IntroPlayer->PlayOnOpen=true;
    IntroPlayer->OnEndReached.AddDynamic(this,&APoloView::IntroFinished);
    IntroPlayer->OnMediaOpenFailed.AddDynamic(this,&APoloView::IntroFailed);
    IntroPicture=NewObject<UMediaTexture>(this);
    IntroPicture->NewStyleOutput=true;
    IntroPicture->AutoClear=true;
    IntroPicture->ClearColor=FLinearColor::Black;
    IntroPicture->SetMediaPlayer(IntroPlayer);
    IntroPicture->UpdateResource();
    IntroAudio=NewObject<UMediaSoundComponent>(this);
    IntroAudio->SetMediaPlayer(IntroPlayer);
    if(IntroCheck)IntroAudio->SetEnableEnvelopeFollowing(true);
    IntroAudio->RegisterComponent();
    IntroAudio->Start();
    IntroLastAdvance=FPlatformTime::Seconds();
    if(!IntroPlayer->OpenFile(path))CloseIntro(TEXT("open failed"));
}
void APoloView::IntroFinished(){IntroDone=true;}
void APoloView::IntroFailed(FString){IntroError=true;}
void APoloView::CloseIntro(const TCHAR* Reason){
    if(!IntroPlayer)return;
    UE_LOG(LogTemp,Display,TEXT("Intro exit: %s at %.3fs"),Reason,IntroProgress);
    IntroPlayer->OnEndReached.RemoveDynamic(this,&APoloView::IntroFinished);
    IntroPlayer->OnMediaOpenFailed.RemoveDynamic(this,&APoloView::IntroFailed);
    IntroAudio->Stop();
    IntroAudio->SetMediaPlayer(nullptr);
    IntroAudio->DestroyComponent();
    IntroPicture->SetMediaPlayer(nullptr);
    IntroPlayer->Close();
    IntroPlayer=nullptr;IntroPicture=nullptr;IntroAudio=nullptr;
}
void APoloView::EndPlay(const EEndPlayReason::Type Reason){
    CloseIntro(TEXT("shutdown"));
    Super::EndPlay(Reason);
}
FString APoloView::PlayerName(int index)const{
    const FString& full=Lineup[index<7?Game.home:Game.away][index%7];
    return full.IsEmpty()?FString::Printf(TEXT("Cap %d"),CapNumber(index)):full;
}
int APoloView::CapNumber(int index)const{
    int n=Caps[index<7?Game.home:Game.away][index%7];
    return n>0?n:1+index%7;
}
FString APoloView::BoothId(int index)const{
    if(index<0 || index>=14)return FString();
    const auto& team=Game.teams[index<7?Game.home:Game.away];
    return FString(UTF8_TO_TCHAR(team.code.c_str()))+FString::FromInt(CapNumber(index));
}
void APoloView::LoadBooth(){
    TArray<uint8> bank;
    if(!FFileHelper::LoadFileToArray(bank,*(FPaths::ProjectContentDir()/TEXT("League/Audio/Booth.bin")))){
        UE_LOG(LogTemp,Warning,TEXT("Commentary bank unavailable"));
        return;
    }
    int at=0,total=0;
    while(at+8<=bank.Num()){
        int32 len=0,size=0;
        FMemory::Memcpy(&len,bank.GetData()+at,4);at+=4;
        if(len<1 || len>90 || at+len+4>bank.Num())break;
        FString key(len,reinterpret_cast<const ANSICHAR*>(bank.GetData()+at));at+=len;
        FMemory::Memcpy(&size,bank.GetData()+at,4);at+=4;
        if(size<=0 || size%2 || size>bank.Num()-at)break;
        Clips.FindOrAdd(key).Append(bank.GetData()+at,size);
        at+=size;total++;
    }
    UE_LOG(LogTemp,Display,TEXT("Broadcast bank: %d lines"),total);
}
void APoloView::Commentary(double dt,bool entering){
    using namespace polo;
    auto& m=Game.m;
    auto& event=m.broadcast;
    if(entering || Game.page!=Page::Pool || !Game.commentary){
        if(IsValid(Narrator))Narrator->FadeOut(.06f,0.f);
        Narrator=nullptr;PendingLine.Reset();AnalysisLine.Reset();Speaking=0;LinePriority=0;
        SpokenSerial=entering && Game.commentary?0:event.serial;
        if(Game.page!=Page::Pool || !Game.commentary)return;
    }
    Speaking-=dt;PendingAge+=dt;AnalysisDelay-=dt;
    // Never build up a backlog during a rapid exchange. Higher priority calls
    // can cut a routine touch short, and a goal always gets the floor.
    if(event.serial!=SpokenSerial){
        SpokenSerial=event.serial;
        int priority=1;
        FString key,actor=BoothId(event.first);
        FString spoken=TEXT("name-")+actor,receiver=TEXT("name-")+BoothId(event.second);
        const int turn=CommentaryTakes[int(event.kind)]++%60;
        auto alt=[](const TCHAR* group,int variant){return FString(group)+FString::FromInt(variant%3);};
        auto colour=[&](const TCHAR* group,int slot){return alt(group,ColourTakes[slot]++);};
        AnalysisLine.Reset();
        switch(event.kind){
        case Report::Take:
            key=turn%2?spoken+TEXT("+")+alt(TEXT("collect"),turn/2):TEXT("take-")+actor;
            break;
        case Report::Restart: key=alt(TEXT("restart"),turn)+TEXT("+")+spoken;priority=2;break;
        case Report::Pass:
            key=(turn%2?spoken+TEXT("+")+alt(TEXT("link"),turn/2):TEXT("pass-")+actor)+TEXT("+")+receiver;
            priority=2;break;
        case Report::Steal: key=alt(TEXT("steal"),turn)+TEXT("+")+spoken;priority=2;break;
        case Report::Save: key=alt(TEXT("save"),turn)+TEXT("+")+spoken;priority=3;break;
        case Report::Block: key=alt(TEXT("block"),turn)+TEXT("+")+spoken;priority=3;break;
        case Report::Miss:
            key=turn%2?spoken+TEXT("+")+alt(TEXT("wide"),turn/2):TEXT("miss-")+actor;
            priority=3;break;
        case Report::Frame: key=spoken+TEXT("+")+alt(TEXT("post"),turn);priority=3;break;
        case Report::Foul:
            key=(turn%2?spoken+TEXT("+")+alt(TEXT("whistle"),turn/2):TEXT("foul-")+actor)+TEXT("+")+receiver;
            priority=4;
            if(m.rulingType==Call::Penalty)AnalysisLine=colour(TEXT("penalty"),0);
            if(m.rulingType==Call::Exclusion)AnalysisLine=colour(TEXT("extra"),1);
            AnalysisDelay=1.56;
            break;
        case Report::Goal:{
            const FString shout=TEXT("shout")+FString::FromInt(turn%6);
            if(turn%3==0)key=TEXT("score-")+actor+TEXT("+")+shout;
            else if(turn%3==1)key=shout+TEXT("+")+spoken+TEXT("+")+alt(TEXT("finish"),turn/3);
            else key=spoken+TEXT("+")+alt(TEXT("finish"),turn/3);
            priority=5;
            int t=side(event.first),margin=m.score[t]-m.score[1-t];
            AnalysisLine=margin==1?colour(TEXT("lead"),2):margin==0?colour(TEXT("tie"),3):
                margin<0?colour(TEXT("trail"),4):colour(TEXT("extend"),5);
            AnalysisDelay=2.33;
            break;
        }
        default:break;
        }
        if(!key.IsEmpty() && !actor.IsEmpty()){
            if(Speaking>0 && (priority>=4 || (priority>LinePriority && Speaking>.66))){
                if(IsValid(Narrator))Narrator->FadeOut(.063f,0.f);
                Speaking=.07;
            }
            PendingLine=key;PendingAge=0;
        }
    }
    if(Speaking>0)return;
    FString key;
    if(!PendingLine.IsEmpty()){
        if(PendingAge<.98)key=PendingLine;
        PendingLine.Reset();
        LinePriority=(event.kind==Report::Take?1:event.kind==Report::Pass || event.kind==Report::Restart ||
            event.kind==Report::Steal?2:3);
    }else if(!AnalysisLine.IsEmpty() && AnalysisDelay<=0){
        if(m.celebration>0 || m.freeThrow>0)key=AnalysisLine;
        AnalysisLine.Reset();LinePriority=1;
    }
    if(key.IsEmpty())return;
    TArray<FString> parts;
    key.ParseIntoArray(parts,TEXT("+"),true);
    auto* wave=NewObject<USoundWaveProcedural>(this);
    wave->SetSampleRate(24000);wave->NumChannels=1;
    int32 audioBytes=0;
    for(auto& part:parts){
        auto* bytes=Clips.Find(part);
        if(!bytes || !bytes->Num()){
            UE_LOG(LogTemp,Warning,TEXT("No commentary audio for %s"),*part);
            return;
        }
        wave->QueueAudio(bytes->GetData(),bytes->Num());
        audioBytes+=bytes->Num();
    }
    wave->Duration=audioBytes/48000.f;
    float gain=m.celebration>0 && parts.Num()>1?.94f:.77f;
    Narrator=UGameplayStatics::SpawnSound2D(this,wave,gain);
    Speaking=wave->Duration+.105;
    if(IsValid(Narrator)){
        FTimerHandle stop;
        GetWorldTimerManager().SetTimer(stop,Narrator.Get(),&UAudioComponent::Stop,wave->Duration+.08f,false);
    }
    UE_LOG(LogTemp,Display,TEXT("Booth %d %s %.3f playing=%d"),BroadcastFrame,*key,wave->Duration,int(IsValid(Narrator)));
}
void APoloView::Music(bool on){
    if(!on || MusicMuted){
        if(IsValid(Theme)){Theme->FadeOut(.44f,0.f);Theme=nullptr;}
        return;
    }
    if(IsValid(Theme) && Theme->IsPlaying())return;
    auto* bytes=Clips.Find(TEXT("StadiumToLobby"));
    if(!bytes || !bytes->Num())return;
    auto* wave=NewObject<USoundWaveProcedural>(this);
    wave->SetSampleRate(48000);wave->NumChannels=2;wave->Duration=bytes->Num()/192000.f;
    wave->QueueAudio(bytes->GetData(),bytes->Num());
    Theme=UGameplayStatics::SpawnSound2D(this,wave,.42f);
    if(Theme){
        FTimerHandle end;
        GetWorldTimerManager().SetTimer(end,Theme.Get(),&UAudioComponent::Stop,wave->Duration,false);
        UE_LOG(LogTemp,Display,TEXT("Stadium to Lobby menu audio %f s stereo playing=%d"),wave->Duration,int(Theme->IsPlaying()));
    }
}
void APoloView::Sound(bool Whistle){
    USoundWaveProcedural* Wave=NewObject<USoundWaveProcedural>(this);
    Wave->SetSampleRate(24000);Wave->NumChannels=1;
    int Count=Whistle?8300:4100;
    Wave->Duration=Count/24000.f;
    TArray<int16> Samples;
    FRandomStream R(982);
    double Noise=0;
    for(int n=0;n<Count;n++){
        double t=n/24000.;
        Noise=Noise*.76+R.FRandRange(-1.f,1.f)*.24;
        double Amp=Whistle?.13*std::sin(17600*t+std::sin(220*t)*1.8):Noise*(.6+.25*std::sin(84*t));
        if(!Whistle)Amp+=.46*std::sin(1100*t+47*(1-std::exp(-36*t)))*std::exp(-32*t);
        Samples.Add(int16(32000*Amp*std::sin(PI*n/Count)));
    }
    Wave->QueueAudio((uint8*)Samples.GetData(),Samples.Num()*2);
    if(auto* Audio=UGameplayStatics::SpawnSound2D(this,Wave)){
        FTimerHandle End;
        GetWorldTimerManager().SetTimer(End,Audio,&UAudioComponent::Stop,Wave->Duration+.08f,false);
    }
}
void APoloView::Clip(const TCHAR* file,float gain,float pitch){
    const auto* bytes=Clips.Find(file);
    if(!bytes || !bytes->Num())return;
    USoundWaveProcedural* wave=NewObject<USoundWaveProcedural>(this);
    wave->SetSampleRate(24000);wave->NumChannels=1;
    wave->Duration=bytes->Num()/48000.f;
    wave->QueueAudio(bytes->GetData(),bytes->Num());
    if(auto* source=UGameplayStatics::SpawnSound2D(this,wave,gain,pitch)){
        FTimerHandle end;
        GetWorldTimerManager().SetTimer(end,source,&UAudioComponent::Stop,wave->Duration/pitch+.065f,false);
    }
}
void APoloView::Crowd(double dt,int old,double freeze,bool start){
    auto& m=Game.m;
    Stroke-=dt;Voices-=dt;
    if(start || (freeze>0 && m.freeze<=0 && m.sprint)){Sound(true);Serial=m.refSerial;Voices=2.;LastPlay=0;}
    if(Ambience<=0){Clip(TEXT("Stands"),.62f);Ambience=26.83;}
    if(m.refSerial!=Serial){if(m.rulingType==polo::Call::Exclusion)Clip(TEXT("Eject"),.76f);else Sound(true);Serial=m.refSerial;Clip(TEXT("Cheer"),.48f,.94f);}
    if(m.freeze>0 && freeze<=0){
        if(m.celebration>0){
            Clip(TEXT("Cheer"),1.51f,.96f);Clip(TEXT("Applause"),.66f);Clip(TEXT("Chant"),.54f,.89f);
        }else{
            Sound(true);
            if(m.message=="SAVE")Clip(TEXT("Applause"),.32f);
        }
    }
    if(old!=m.owner && !start && m.freeze<=0){
        if(m.owner<0){
            Sound(false);
            Clip(TEXT("Splash"),m.ball.shot?.63f:.25f,m.ball.shot?1.45f:1.14f);
            if(m.ball.shot && Voices<1.){Clip(TEXT("Cheer"),.57f,1.08f);Voices=4.;}
        }else if(m.lineup<=0){
            Clip(TEXT("Splash"),.45f,FMath::FRandRange(.89f,1.1f));
            if(m.notice>1.35 && (m.message=="SAVE" || m.message=="BLOCK" || m.message=="STEAL"))Clip(TEXT("Applause"),.23f,1.12f);
        }
    }
    int play=0;
    for(auto& p:m.plays)if(p.left>0)play+=p.code;
    if((play && play!=LastPlay) || (Voices<=0 && m.hold>.4 && !m.practice)){
        Clip(TEXT("Call"),.54f,FMath::FRandRange(.86f,1.14f));Voices=FMath::FRandRange(9.f,16.f);
    }
    LastPlay=play;
    if(m.notice>1.5-dt && (m.message=="DEFLECTION" || m.message=="OFF THE FRAME")){
        Clip(TEXT("Splash"),.59f,1.46f);Clip(TEXT("Chant"),.33f,1.15f);
    }
    if(Stroke<=0){
        double power=0;
        for(auto& a:m.s)power+=a.v.len();
        power=polo::clamp(power*.065,0.,1.);
        Clip(TEXT("Splash"),.115f+.27f*power,FMath::FRandRange(.68f,1.17f));
        Stroke=FMath::FRandRange(.41f,.76f)-.29*power;
    }
}
void APoloView::Tick(float Seconds){
    Super::Tick(Seconds);
    if(!Camera)return;
    using namespace polo;
    double dt=FMath::Min(Seconds,.08f);
    Input Pads[2];
    XINPUT_STATE States[4]={};
    bool Present[4]={};
    for(int j=0;j<4;j++)Present[j]=XInputGetState(j,&States[j])==ERROR_SUCCESS;
    for(int j=0;j<2;j++){
        if(Ports[j]<0 || !Present[Ports[j]]){
            for(int k=0;k<4;k++)if(Present[k] && k!=Ports[1-j]){Ports[j]=k;break;}
        }
        Connected[j]=Ports[j]>=0 && Present[Ports[j]];
        if(Connected[j]){
            auto& Pad=States[Ports[j]].Gamepad;
            auto Axis=[](int x,int y){V v{x/32768.,-y/32768.};return v.len()<.21?V{}:v;};
            Pads[j].move=Axis(Pad.sThumbLX,Pad.sThumbLY);
            Pads[j].aim=Axis(Pad.sThumbRX,Pad.sThumbRY);
            Pads[j].held=Pad.wButtons|(Pad.bRightTrigger>50?RT:0);
        }
    }
    auto Key=[this](FKey K){return PlayerOwner->IsInputKeyDown(K);};
    int& Keys=Pads[0].held;
    if(Key(EKeys::Enter)||Key(EKeys::E))Keys|=A;
    if(Key(EKeys::BackSpace)||Key(EKeys::Q))Keys|=B;
    if(Key(EKeys::Up))Keys|=Up;
    if(Key(EKeys::Down))Keys|=Down;
    if(Key(EKeys::Left))Keys|=Left;
    if(Key(EKeys::Right))Keys|=Right;
    if(Key(EKeys::SpaceBar))Keys|=RT;
    if(Key(EKeys::LeftShift))Keys|=RB;
    if(Key(EKeys::Tab))Keys|=LB;
    if(Key(EKeys::X))Keys|=X;
    if(Key(EKeys::R))Keys|=Y;
    if(Key(EKeys::P)||Key(EKeys::Escape))Keys|=Menu;
    V Movement{double(Key(EKeys::D)-Key(EKeys::A)),double(Key(EKeys::S)-Key(EKeys::W))};
    if(Movement.len()>0)Pads[0].move=Movement;
    V Aim{double(Key(EKeys::L)-Key(EKeys::J)),double(Key(EKeys::K)-Key(EKeys::I))};
    if(Aim.len()>0)Pads[0].aim=Aim;
    // Hold A over the transition in the automated skip test. Use the very
    // same pressed-edge path as a physical XInput button.
    if(IntroSkipCheck && IntroProgress>=2.5 && IntroTestFrame<10)Pads[0].held|=A;
    for(int j=0;j<2;j++){
        Pads[j].pressed=Pads[j].held&~LastKeys[j];
        Pads[j].released=LastKeys[j]&~Pads[j].held;
        LastKeys[j]=Pads[j].held;
    }
    if(IntroPlayer){
        double now=FPlatformTime::Seconds();
        double pos=IntroPlayer->GetTime().GetTotalSeconds();
        if(pos>IntroProgress){
            if(IntroCheck && ((IntroProgress<1.5 && pos>=1.5) || (IntroProgress<45 && pos>=45))){
                UE_LOG(LogTemp,Display,TEXT("Intro check: %.3fs of %.3fs audio %.5f"),pos,IntroPlayer->GetDuration().GetTotalSeconds(),IntroAudio->GetEnvelopeValue());
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(pos<45?TEXT("IntroPlay.png"):TEXT("IntroEnd.png")),false,false);
            }
            IntroProgress=pos;
            IntroLastAdvance=now;
        }
        if((Pads[0].pressed|Pads[1].pressed)&A)CloseIntro(TEXT("A skip"));
        else if(IntroDone)CloseIntro(TEXT("complete"));
        else if(IntroError || IntroPlayer->HasError() || now-IntroLastAdvance>8.)CloseIntro(TEXT("playback unavailable"));
        else return;
        // Preserve LastKeys until release and consume all input on this frame.
        Pads[0]={};Pads[1]={};
    }
    ShowTime+=dt;Ambience-=dt;
    if(IntroCheck){
        if(++IntroTestFrame==25){
            UE_LOG(LogTemp,Display,TEXT("Intro check: home=%d music=%d"),int(Game.page==Page::Home),int(IsValid(Theme) && Theme->IsPlaying()));
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("IntroMenu.png"),false,false);
        }
        if(IntroTestFrame==30)FPlatformMisc::RequestExit(false);
    }
    auto Prev=Game.page;
    auto& M=Game.m;
    int Old=M.owner;
    double Freeze=M.freeze,PriorLineup=M.lineup;
    bool Active=FApp::HasFocus();
    if(!Active && WasActive && Prev==Page::Pool){Game.page=Page::Pause;Game.paused=0;}
    WasActive=Active;
    static int profileFrame=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("CastCheck"))){
        const bool all=FParse::Param(FCommandLine::Get(),TEXT("AllSchools"));
        const int n=++StudyFrame,frameCount=all?5:9,index=(n-1)/frameCount,k=all?index%14:index;
        if(index>=(all?112:25)){FPlatformMisc::RequestExit(false);return;}
        if((n-1)%frameCount==0){
            Game.page=Page::Pool;Game.mode=0;
            if(all){Game.home=(index/14)*2;Game.away=Game.home+1;}
            M.start(1,false,false,120);M.setup(0);M.owner=-1;M.time=1.6;
            if(k<14){
                for(int j=0;j<14;j++)M.s[j].p={-dir(side(k))*6.,(j-6.5)*1.24};
                M.scorer=k;M.s[k].p={4.*dir(side(k)),0};M.s[k].face={double(dir(side(k))),0.};
                const double beats[]={2.32,1.81,3.34,2.12,2.87,3.59,2.51};
                M.celebration=GoalSeconds-(all?beats[(index*3+index/7*2)%7]:beats[k%3]);
                M.ball.p={12.5*dir(side(k)),.52};
            }else if(k<24){
                M.refSide=(k-14)/5;M.refX[M.refSide]=.6;
                M.freeThrow=3.-(.09+.30*((k-14)%5));M.offender=10;M.attack=M.refSide;
                M.rulingType=Call::Exclusion;
            }
        }
        if(n%frameCount==0){
            const auto file=all?FString::Printf(TEXT("School%03d.png"),index):FString::Printf(TEXT("Cast%02d.png"),index);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/file,false,false);
        }
    }else if(FParse::Param(FCommandLine::Get(),TEXT("TrailerStudy"))){
        // Scripted exhibition. Capture separate takes without the HUD or tournament state.
        int n=++StudyFrame;
        Pads[0]={};Pads[1]={};
        if(n==1 || n==131 || n==223 || n==277 || n==372 || n==470){
            Game.page=Page::Pool;Game.mode=2;Game.versus=true;
            M.start(2,true,false,120);
            if(n==1){
                for(int k=1;k<=6;k++){M.s[k].p.x=-8.6;M.s[k+7].p.x=8.6;}
            }else{
                M.setup(0);
                M.period=4;M.score[0]=8;M.score[1]=8;M.clock=n==470?4.:13.;
                for(int k=1;k<=6;k++){
                    M.s[k].p={k==6?9.2:5.4,(k==6?0.:(k-3)*3.)};
                    M.s[k+7].p=M.s[k].p+V{1.84,k==3?-2.2:.83};
                }
                M.s[7].p={11.92,0};M.take(3);
                M.u[1].manual=true;M.u[1].id=10;
                if(n==223)M.foul(10,false);
                if(n==277 || n==372){
                    M.s[6].p.y=3.8;M.s[13].p.y=3.2;
                    M.s[3].p={6.85,0.};M.take(3);
                }
            }
        }
        if(n<=130){Pads[0].move={1,0};Pads[1].move={-1,0};Pads[0].held=RB;Pads[1].held=RB;}
        if(n==146 || n==181)M.pass(n==146?1:4,false);
        if(n>=277 && n<470){
            int frame=n-(n<372?277:372);
            if(frame==4)Pads[0].pressed=RT;
            if(frame>=4 && frame<32){
                Pads[0].held=RT;Pads[0].aim={frame<26?-.8:(n<372?-.13:.89),.36};
            }
            if(frame==32)Pads[0].released=RT;
        }
        Game.update(1./30,Pads,true);
        if(n%10==0)UE_LOG(LogTemp,Display,TEXT("Spot %d owner %d ball %.2f %.2f event %d"),n,M.owner,M.ball.p.x,M.ball.p.y,int(M.broadcast.kind));
        if(n<=525)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Promo")/FString::Printf(TEXT("Spot%04d.png"),n),false,false);
        if(n==528)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("ArenaCheck")) || FParse::Param(FCommandLine::Get(),TEXT("ArenaStudy"))){
        bool check=FParse::Param(FCommandLine::Get(),TEXT("ArenaCheck"));
        static int arenaFrame=0;
        int n=++arenaFrame;
        if(n==1){Game.mode=3;Game.page=Page::Pool;M.start(1,false,true,120);
            M.s[3].p={4.,0};M.s[3].face={1.,0.};M.s[7].p={-11.,0};M.take(3);}
        if(n>(check?36:360)){FPlatformMisc::RequestExit(false);return;}
        StudyFrame=check?((n-1)/3)*30+(((n-1)/3)==8?24:13):n;
        int shot=(StudyFrame-1)/60;
        M.score[0]=shot>=4?9:8;M.score[1]=7;M.period=3;M.clock=101.;M.shotClock=17;
        M.scorer=3;M.time=StudyFrame/30.;
        M.celebration=0;
        if(shot==3){M.take(3);M.s[3].face={1.,0.};M.s[3].p={4.,0};}
        else {M.owner=-1;M.ball.p={12.62,.68};M.ball.z=.57;}
        if(shot==2 || shot>=5)M.celebration=GoalSeconds-1.2-(StudyFrame-1)%60/30.;
        if(shot==4 && StudyFrame>=260)M.celebration=GoalSeconds-(StudyFrame-260)/30.;
        if(!check || n%3==0)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Venue")/FString::Printf(TEXT("Arena%04d.png"),check?n/3:n),false,false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("FourFaces"))){
        int n=++StudyFrame;
        if(n==1){
            Game.mode=3;Game.page=Page::Pool;M.start(1,false,true,120);
            M.s[3].p={6.3,0};M.s[3].face={1.,0.};M.scorer=3;M.owner=-1;
            M.ball.p={12.5,0};M.ball.z=.07;
        }
        int k=(n-1)/4;
        constexpr int times[]={3,12,29,39,46,52,59,67,75,81,88,96,106,113,121,144,168,190};
        if(k>=UE_ARRAY_COUNT(times)){FPlatformMisc::RequestExit(false);return;}
        M.celebration=GoalSeconds-times[k]/30.;
        if(n%4==0)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Face%03d.png"),times[k]),false,false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("EyeCheck"))){
        // Fixed portrait sequence for checking lid closure and both lighting directions.
        int n=++StudyFrame,k=(n-1)/5;
        if(n==1){Game.page=Page::Pool;M.start(1,false,false,120);}
        for(int id=0;id<14;id++)M.s[id].p={-5.,id-6.5};
        int subject=k%14;
        M.scorer=subject;M.celebration=GoalSeconds;
        auto& player=M.s[subject];player.p={4.,0.};
        player.face={double(dir(side(subject))),0.};
        M.time=(3.14+.118*((subject+(subject>=7?7:0))%7))*4-subject*.64+(k==14?0.:.7);
        if(n%5==0 && k<=14)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Eyes%02d.png"),k),false,false);
        if(n==78)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("ShotProfile"))){
        int frame=profileFrame++%90;
        Pads[0]={};Pads[1]={};
        if(frame==0){
            Game.mode=2;Game.versus=true;Game.page=Page::Pool;
            M.start(2,true,false,120);M.setup(0);
            for(int k=1;k<7;k++){
                M.s[k].p=M.formation(k)+V{6.,0};
                M.s[7+k].p=M.s[k].p+V{1.21,.54};
            }
            M.s[3].p={7.4,1.3};M.s[10].p={8.55,1.7};M.take(3);
        }
        if(frame==28)Pads[0].pressed=RT;
        if(frame>=28 && frame<73){Pads[0].held=RT;Pads[0].aim={-.71,-.32};}
        if(frame==73)Pads[0].pressed=B;
        Game.update(1./60,Pads,true);
        if(profileFrame==450)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("ShotStudy"))){
        int n=++BroadcastFrame;Pads[0]={};Pads[1]={};
        if(n==1){
            Game.page=Page::Pool;Game.mode=2;Game.versus=true;
            M.start(2,true,false,120);M.setup(0);
            M.s[3].p={5.9,-.12};M.s[10].p={5.43,-2.6};
            M.take(3);M.u[1].manual=true;M.u[1].id=10;
        }
        if(n==58)Pads[0].pressed=RT;
        if(n>=58 && n<=85){
            Pads[0].held=RT;Pads[0].aim={n<80?-.88:.76,-.08};
        }
        if(n==85){Pads[0].held=0;Pads[0].released=RT;}
        Game.update(1./30,Pads,true);
        if(n<=353)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Shots")/FString::Printf(TEXT("Shot%04d.png"),n),false,false);
        if(n==356)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("BroadcastStudy"))){
        int n=++BroadcastFrame;Pads[0]={};Pads[1]={};
        if(n==1){
            Game.page=Page::Pool;Game.mode=2;Game.versus=true;
            M.start(2,true,false,120);M.setup(0);
            M.s[3].p={4.5,-3.2};M.s[4].p={8.,.8};
            M.s[10].p={5.4,-4.9};M.s[11].p={8.73,1.3};
            M.take(3);
        }
        if(n==47)M.pass(4,false);
        if(n==80){M.u[1].id=11;M.u[1].manual=true;}
        if(n>=80 && n<106)Pads[1].move={-.4,.72};
        if(n==106 && M.owner>=0)M.foul(M.attack?3:11,true);
        if(n==206 && M.owner>=0)M.shoot({-.86,-.05},0.);
        Game.update(1./30,Pads,true);
        if(n<=492)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Broadcast")/FString::Printf(TEXT("Play%04d.png"),n),false,false);
        if(n==495)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("CallStudy"))){
        static int n=0;
        ++n;Pads[0]={};Pads[1]={};
        if(n==59 || n==81 || n==103)Pads[0].pressed=Down;
        if(n==124)Pads[0].pressed=Up;
        if(n==145){
            M.start(2,true,false,120);M.setup(0);Game.mode=2;Game.versus=true;Game.page=Page::Pool;
            int guard=M.u[1].id;
            M.s[3].p={1.45,-.5};M.s[guard].p={.77,-.52};M.s[guard].face={1,0};
            Pads[1].pressed=A;
        }
        Game.update(1./30,Pads,true);
        if(n>=25 && n<247)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("CallStudy")/FString::Printf(TEXT("Call%04d.png"),n-25),false,false);
        if(n==249)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("FourStudy"))){
        int n=++StudyFrame;Pads[0]={};Pads[1]={};
        if(n==1){
            Game.mode=3;Game.page=Page::Pool;
            M.start(1,false,true,120);M.s[3].p={.86,0};M.s[7].p={11.9,0};M.take(3);
        }
        if(n>53 && n<=163){Pads[0].move={1,0};if(n>109)Pads[0].held=RB;}
        if(n==190)Pads[0].pressed=RT;
        if(n>=190 && n<=217){Pads[0].held=RT;Pads[0].aim={n<212?-.83:.76,-.04};}
        if(n==217){Pads[0].held=0;Pads[0].released=RT;}
        Game.update(1./30,Pads,true);
        if(n%15==0)UE_LOG(LogTemp,Display,TEXT("FourStudy %d dribble %.3f wind %.3f goal %.3f"),n,M.s[3].dribble,M.wind,M.celebration);
        if(n<=432)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Four")/FString::Printf(TEXT("Four%04d.png"),n),false,false);
        if(n==435)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("WakeStudy"))){
        ++StudyFrame;
        if(StudyFrame==1){
            Game.mode=3;Game.page=Page::Pool;
            M.start(1,false,true,120);M.s[3].p={-6.,-2.2};M.s[7].p={11.93,.25};
        }
        Pads[0]={};
        double turn=clamp((StudyFrame-133)/56.,0.,1.);
        double theta=1.64*turn*turn*(3.-2.*turn);
        if(StudyFrame<=213)Pads[0].move={std::cos(theta),std::sin(theta)};
        if(StudyFrame>107 && StudyFrame<205)Pads[0].held=RB;
        Game.update(1./30,Pads,true);
        if(StudyFrame>=30 && StudyFrame<285)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Wake")/FString::Printf(TEXT("Turn%04d.png"),StudyFrame-30),false,false);
        if(StudyFrame==287)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("SwimStudy"))){
        ++StudyFrame;
        if(StudyFrame==1){
            Game.mode=3;Game.page=Page::Pool;
            M.start(1,false,true,120);M.s[3].p={-.65,0};M.s[7].p={11.93,.25};
        }
        Pads[0]={};Pads[1]={};
        if(StudyFrame<=153)Pads[0].move={1.,0};
        if(StudyFrame==165)Pads[0].pressed=RT;
        if(StudyFrame>=165 && StudyFrame<193){Pads[0].held=RT;Pads[0].aim={-.84,-.53};}
        if(StudyFrame==193)Pads[0].released=RT;
        Game.update(1./30,Pads,true);
        if(StudyFrame>=30 && StudyFrame<290)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Study")/FString::Printf(TEXT("Swim%04d.png"),StudyFrame-30),false,false);
        if(StudyFrame==292)FPlatformMisc::RequestExit(false);
    }else if(FParse::Param(FCommandLine::Get(),TEXT("PoloRosterCheck"))){
        static int frame=0,loaded=0,rows=0;
        Game.page=Page::Gallery;
        if(++frame%4==0){
            for(const auto& photo:Photos){++rows;if(photo)++loaded;}
            if(++Game.sheet*8>=Game.sizes[Game.roster]){
                Game.sheet=0;
                if(++Game.roster==16){
                    UE_LOG(LogTemp,Display,TEXT("PoloCheck: roster %d names, %d images"),rows,loaded);
                    Game.roster=0;FPlatformMisc::RequestExit(false);
                }
            }
        }
    }else if(FParse::Param(FCommandLine::Get(),TEXT("PoloCheck"))){
        // Render the real HUD and camera through a sequence of synthetic pad events.
        static int Frame=0;
        ++Frame;
        Pads[0]={};Pads[1]={};
        if(Frame==1)UE_LOG(LogTemp,Display,TEXT("PoloCheck: P1 %d P2 %d"),int(Connected[0]),int(Connected[1]));
        switch(Frame){
            case 48: case 50: case 116: case 120: case 158: case 160:
            case 219: case 223: case 261: case 263: case 319: case 323:
            case 331: Pads[0].pressed=A;break;
            case 114: case 217: case 317: Pads[0].pressed=Menu;break;
            case 115: case 218: case 318: Pads[0].pressed=Up;break;
            case 118: case 221: case 321: Pads[0].pressed=Down;break;
            case 139: case 241: Pads[1].pressed=Menu;break;
            case 51: case 161: case 264: Game.m.setup(0);break;
            case 334: Pads[0].pressed=RT;break;
            case 580: M.start(2,true,false,120);M.setup(1);M.s[10].p={-6.,-.4};M.s[3].p={-8.,1.3};Game.mode=2;Game.versus=true;break;
            case 583: Pads[1].pressed=RT;break;
            case 390: Pads[0].released=RT;break;
            case 418:
                if(M.celebration<=0){M.setup(0);M.owner=-1;M.ball.from=3;M.ball.p={12.6,.8};M.ball.z=.44;M.ball.shot=true;M.ball.v={18,0};}
                break;
            case 479: Game.page=Page::Teams;Game.paused=0;Pads[0].pressed=X;break;
            case 507: Game.page=Page::Pool;M.start(1,false,false,120);M.setup(0);M.s[10].p=M.s[3].p+V{.68,.35};M.foul(10,true);break;
            case 531: Pads[0].pressed=X;break;
            case 641: M.setup(0);M.s[M.u[1].id].p=M.s[3].p+V{-.68,0};Pads[1].pressed=A;break;

        }
        if(Frame>=531 && Frame<580)Pads[0].move={1,0};
        if(Frame>=583 && Frame<641){Pads[1].held=RT;Pads[1].aim={-.77,-.65};Pads[0].held=Y;}
        if(Frame>=334 && Frame<390){Pads[0].held=RT;Pads[0].aim={.83,-.76};}
        Game.update(1./60,Pads,true);
        if(Frame==45 || Frame==49 || Frame==110 || Frame==150 || Frame==210 || Frame==310 || Frame==385 || Frame==465 || Frame==498 || Frame==525 || Frame==579 || Frame==635 || Frame==712 || Frame==759 || Frame==819){
            UE_LOG(LogTemp,Display,TEXT("PoloCheck: frame %d page %d mode %d"),Frame,int(Game.page),Game.mode);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Pool%d.png"),Frame),false,false);
        }
        if(Frame==830)FPlatformMisc::RequestExit(false);
    }
    else if(Active)Game.update(dt,Pads,Connected[1],Ports[0]>=0 && !Connected[0]);
    bool menu=Game.page!=Page::Pool && Game.page!=Page::Pause && Game.page!=Page::Final;
    if(Game.page!=Prev)MenuSince=ShowTime;
    if(Prev==Page::Home && (Pads[0].pressed&X))MusicMuted=!MusicMuted;
    Music(menu);
    if((menu || Game.page==Page::Pause || Prev!=Page::Pool) && Prev!=Page::Pool){
        int action=Pads[0].pressed|Pads[1].pressed;
        if(action&(B|A|Menu|X))Clip(action&B?TEXT("Return"):TEXT("Accept"),.51f);
        else if(action&(Up|Down|Right|Left)){
            ChangedAt=ShowTime;Clip(TEXT("Tick"),.48f,action&(Up|Right)?1.09f:.975f);
        }
    }
    if(Prev!=Page::Home && Game.page==Page::Home){
        M.start(1,false,true,120);M.s[3].p={-8,0};
    }else if(Prev==Page::Home && Game.page==Page::Home){
        // A continuous warm-up swim keeps the menu subject in frame.
        Input demo[2]={};
        demo[0].move={1,0};
        M.step(FParse::Param(FCommandLine::Get(),TEXT("CallStudy"))?1./30:dt,demo);
        if(M.s[3].p.x>9.5){M.s[3].p.x-=18;M.ball.p.x-=18;FocusX-=18;}
    }
    if(Game.page==Page::Pool){
        Crowd(dt,Old,Freeze,Prev!=Page::Pool && Prev!=Page::Pause);
        if(PriorLineup>0 && M.lineup<=0)Sound(true);
    }
    Commentary(BroadcastFrame?1./30:dt,Prev!=Page::Pool && Prev!=Page::Pause && Game.page==Page::Pool);
    if(Game.dirty){
        auto& Files=IFileManager::Get();
        Files.MakeDirectory(*FPaths::GetPath(SavePath),true);
        FString Tmp=SavePath+TEXT(".tmp");
        if(FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(Game.cup.save().c_str()),*Tmp) && Files.Move(*SavePath,*Tmp,true))Game.dirty=false;
    }
    if(Game.quit)FPlatformMisc::RequestExit(false);
    double beforePool=FPlatformTime::Seconds();
    RenderPool();
    if(profileFrame)UE_LOG(LogTemp,Display,TEXT("ShotPerf %d %.3f %.3f %.4f"),profileFrame,1000.*Seconds,1000.*(FPlatformTime::Seconds()-beforePool),Close);
}
void APoloView::DrawHUD(){Super::DrawHUD();if(Canvas && Camera && !StudyFrame)Interface();}
