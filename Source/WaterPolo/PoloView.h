#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameModeBase.h"
#include "Game.h"
#include "Surface.h"
#include "PoloView.generated.h"

class UProceduralMeshComponent;
class ACameraActor;
UCLASS()
class APoloMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APoloMode();
};
UCLASS()
class APoloView : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void DrawHUD() override;
    virtual void Tick(float Seconds) override;
    polo::Game Game;
    pool::Surface PoolWater;
    TSharedPtr<struct FPoolBuffers> Buffers;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SwimmerSkin;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SwimmerGear;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> OfficialFeatures;
    double WaterDelta=0,ZoomTime=0;
    double StartX=0,StartY=0,StartZ=0,StartDistance=0,StartPitch=0,StartBearing=0;
    bool WasTight=false;
    int LastKeys[2]={}, Ports[2]={-1,-1};
    bool Connected[2]={}, WasActive=true;
    double ShowTime=0, FocusX=0, Distance=25, FocusY=0;
    double Close=0, Bearing=0, Pitch=.8, FocusZ=0, VX=0,VY=0;
    double Ambience=0, Stroke=0, Voices=0;
    int Serial=0, LastPlay=0;
    UPROPERTY() TObjectPtr<class UAudioComponent> Theme;
    double MenuSince=0,ChangedAt=0;
    bool MusicMuted=false;
    void Music(bool on);
    UPROPERTY(Transient) TObjectPtr<class UMediaPlayer> IntroPlayer;
    UPROPERTY(Transient) TObjectPtr<class UMediaTexture> IntroPicture;
    UPROPERTY(Transient) TObjectPtr<class UMediaSoundComponent> IntroAudio;
    void OpenIntro();
    void CloseIntro(const TCHAR* Reason);
    UFUNCTION() void IntroFinished();
    UFUNCTION() void IntroFailed(FString Url);
    bool IntroDone=false,IntroError=false;
    double IntroProgress=0,IntroLastAdvance=0;
    bool IntroCheck=false,IntroSkipCheck=false;
    int IntroTestFrame=0;
    void LoadBooth();
    void Commentary(double dt,bool entering);
    UPROPERTY() TObjectPtr<UAudioComponent> Narrator;
    FString PendingLine,AnalysisLine;
    int SpokenSerial=0,LinePriority=0;
    double Speaking=0,PendingAge=0,AnalysisDelay=0;
    int BroadcastFrame=0;
    FString Lineup[16][7],Tags[16][7],PositionCode[16][7];
    int LastLabel[14]={};
    int Caps[16][7]={};
    int CommentaryTakes[20]={},ColourTakes[6]={};
    FString PlayerName(int index)const;
    int CapNumber(int index)const;
    FString BoothId(int index)const;
    TMap<FString,TArray<uint8>> Clips;
    TArray<FString> Roster;
    double Heights[16][7]={},Frames[16][7]={};
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Skin;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Basin;
    TArray<FString> Names,Roles,Numbers;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Photos;
    int RosterKey=-1,StudyFrame=0;
    void Crowd(double dt,int old,double freeze,bool start);
    void Clip(const TCHAR* file,float gain,float pitch=1);
    FString SavePath;
    UPROPERTY() TObjectPtr<ACameraActor> Camera;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Water;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Spray;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> People;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Venue;
    void CreateVenue();
    void RenderPool();
    void Interface();
    void Sound(bool Whistle);
};
