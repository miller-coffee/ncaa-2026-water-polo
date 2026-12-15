#include "PoloView.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "MediaTexture.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void APoloView::Interface(){
    using namespace polo;
    using Color=FLinearColor;
    using Str=FString;
    float scale=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    float ox=(Canvas->SizeX-1280*scale)/2,oy=(Canvas->SizeY-720*scale)/2;
    Color navy(.005f,.016f,.043f,.94f),blue(.02f,.11f,.25f,.96f),white(1,1,1),teal(.03f,.93f,.85f),yellow(1,.72f,.04f),dim(.46f,.68f,.82f);
    auto rect=[&](float x,float y,float w,float h,Color c){DrawRect(c,ox+x*scale,oy+y*scale,w*scale,h*scale);};
    auto label=[&](Str text,float x,float y,float size,Color c,bool center=false){
        auto font=FCoreStyle::GetDefaultFontStyle(size>=24?TEXT("Bold"):TEXT("Regular"),FMath::RoundToFloat(scale*size*.61f));
        FCanvasTextItem item(FVector2D(ox+x*scale,oy+y*scale),FText::FromString(text),font,c);
        item.Font=GEngine->GetLargeFont();
        item.bCentreX=center;
        Canvas->DrawItem(item);
    };
    if(IntroPicture){
        DrawRect(Color::Black,0,0,Canvas->SizeX,Canvas->SizeY);
        if(IntroPicture->GetResource())
            DrawTexture(IntroPicture,ox,oy,1280*scale,720*scale,0,0,1,1,white,BLEND_Opaque);
        rect(1156,679,26,26,Color(.08f,.64f,.23f));
        label(TEXT("A"),1169,680,21,white,true);
        label(TEXT("Skip"),1193,679,21,white);
        return;
    }
    auto code=[&](int i)->Str{return i<0?TEXT("TBD"):UTF8_TO_TCHAR(Game.teams[i].code.c_str());};
    auto name=[&](int i)->Str{return UTF8_TO_TCHAR(Game.teams[i].name.c_str());};
    auto screen=[&](V p,double z){
        FVector2D v(-300,-300);
        PlayerOwner->ProjectWorldLocationToScreen(FVector(-p.y*100,p.x*100,z*100),v);
        return FVector2D((v.X-ox)/scale,(v.Y-oy)/scale);
    };
    auto line2d=[&](float x,float y,float endX,float endY,float w,Color c){
        DrawLine(ox+x*scale,oy+y*scale,ox+endX*scale,oy+endY*scale,c,scale*w);
    };
    double entrance=ShowTime-MenuSince;
    float pulse=.5+.5*std::sin(ShowTime*3.);
    auto row=[&](int i,int selected,Str text,float y){
        bool on=i==selected;
        float x=61-37*std::exp(-10*std::max(0.,entrance-i*.026));
        if(on){
            x+=7.-6.*std::exp(-17.*(ShowTime-ChangedAt));
            for(int n=9;n>0;n--)rect(x-n*1.8f,y-n*1.6f,430+n*3.5f,45+n*3.2f,Color(.01f,.78f,.86f,.013f+.006f*pulse));
            rect(x,y,430,45,teal);
            rect(x,y,6,45,white);
            float beam=std::fmod(ShowTime*134.,604.)-82;
            if(beam>21 && beam<390)for(int k=0;k<9;k++)line2d(x+beam+k*4,y,x+beam-18+k*4,y+45,4,Color(.03f+.14f*(1.f-k/9.f),.93f,.85f+.065f*(1.f-k/9.f)));
            line2d(x+398,y+15,x+406,y+22,3,navy);line2d(x+406,y+22,x+398,y+29,3,navy);
        }else rect(x,y+45,423,1,Color(.36f,.85f,1,.145f));
        label(text,x+18,y+9,25,on?navy:white);
    };
    auto& m=Game.m;
    Page page=Game.page;
    auto& cup=Game.cup;
    if(page==Page::Gallery){
        if(RosterKey!=Game.roster*100+Game.sheet){
            RosterKey=Game.roster*100+Game.sheet;
            Names.Reset();Numbers.Reset();Roles.Reset();Photos.Reset();
            int found=0;
            for(auto& line:Roster){
                TArray<Str> cols;
                line.ParseIntoArray(cols,TEXT("\t"),false);
                if(cols.Num()<5 || cols[0]!=code(Game.roster))continue;
                if(found++<Game.sheet*8)continue;
                Names.Add(cols[2]);Numbers.Add(cols[1]);Roles.Add(cols[3].Replace(TEXT(" Is Captain (C)"),TEXT("  (C)")));
                if(cols.Num()>9 && !cols[9].IsEmpty()){
                    int inches=FMath::RoundToInt(FCString::Atod(*cols[9])/2.54);
                    Roles.Last()+=Str::Printf(TEXT("   %d' %d\""),inches/12,inches%12);
                }
                TArray<uint8> data;
                if(!cols[4].IsEmpty())FFileHelper::LoadFileToArray(data,*(FPaths::ProjectContentDir()/TEXT("League/Portraits")/FPaths::GetCleanFilename(cols[4])));
                Photos.Add(data.Num()?FImageUtils::ImportBufferAsTexture2D(data):nullptr);
                if(!Photos.Last() && !cols[4].IsEmpty())UE_LOG(LogTemp,Warning,TEXT("Portrait decode failed %s"),*cols[4]);
                if(Names.Num()==8)break;
            }
        }
        rect(-ox/scale,-oy/scale,1280+2*ox/scale,720+2*oy/scale,Color(.004f,.014f,.036f));
        label(TEXT("2026    /    MEN'S WATER POLO"),57,25,18,teal);
        label(name(Game.roster),55,49,38,white);
        label(Str::Printf(TEXT("ROSTER     %d / %d"),Game.sheet+1,(Game.sizes[Game.roster]+7)/8),1070,61,20,dim);
        for(int n=0;n<Names.Num();n++){
            float x=56+(n%4)*295,y=109+267*(n/4);
            rect(x,y,281,253,blue);
            if(UTexture2D* photo=Photos[n]){
                float ratio=float(photo->GetSizeX())/photo->GetSizeY();
                float w=FMath::Min(281.f,184.f*ratio),h=w/ratio;
                DrawTexture(photo,ox+(x+(281-w)*.5)*scale,oy+(y+(184-h)*.5)*scale,w*scale,h*scale,0,0,1,1);
            }else label(TEXT("Photo unavailable"),x+140,y+80,18,dim,true);
            rect(x,y+184,281,69,navy);rect(x,y+184,281,2,teal);
            label(Names[n],x+11,y+193,Names[n].Len()>24?16:20,white);
            label(Roles[n],x+11,y+221,16,dim);
            if(!Numbers[n].IsEmpty()){
                rect(x,y,51,32,navy);label(Numbers[n],x+25,y+4,20,teal,true);
            }
        }
        label(TEXT("Left / Right    School           Up / Down    Page           B    Back"),56,661,21,dim);
        return;
    }
    if(page==Page::Pool){
        if(m.freeThrow<=0 || m.freeThrow<1.5){
        rect(32,27,378,68,navy);rect(32,27,6,34,teal);rect(32,61,6,34,white);
        label(code(Game.home),50,30,25,white);label(code(Game.away),50,63,25,white);
        for(int i=0;i<2;i++)label(Str::FromInt(m.score[i]),169,30+33*i,25,white,true);
        int sec=FMath::Max(0,FMath::CeilToInt(m.clock));
        label(m.practice?TEXT("PRACTICE"):Str::Printf(TEXT("%s%d    %d:%02d"),m.period>4?TEXT("OT"):TEXT("Q"),m.period>4?m.period-4:m.period,sec/60,sec%60),212,47,23,white);
        rect(353,27,57,68,yellow);
        label(Str::FromInt(FMath::Max(0,FMath::CeilToInt(m.shotClock))),381,44,30,navy,true);
        }
        if(m.celebration>0 || m.freeThrow>0){
            bool goal=m.celebration>0,major=m.rulingType==Call::Exclusion;
            int id=goal?m.scorer:m.offender,team=side(id)?Game.away:Game.home;
            double elapsed=goal?GoalSeconds-m.celebration:3.-m.freeThrow;
            Color ink=goal?teal:major?Color(1.f,.18f,.084f):yellow;
            float x=42-555*std::exp(-15*elapsed);
            rect(x,536,485,132,navy);rect(x,536,7,132,ink);
            rect(x+7,536,478,36,blue);
            label(code(team)+Str::Printf(TEXT("    /    CAP %02d"),CapNumber(id)),x+23,543,19,white);
            label(goal?TEXT("SCORER"):TEXT("OFFICIAL CALL"),x+313,543,18,ink);
            label(PlayerName(id),x+22,575,PlayerName(id).Len()>22?28:PlayerName(id).Len()>18?32:38,white);
            Str detail=goal?Str(TEXT("GOAL")):Str(UTF8_TO_TCHAR(m.ruling.c_str()));
            if(!goal)detail+=major?TEXT("    /    20 SEC"):m.penalty>=0?TEXT("    /    5 M"):TEXT("    /    FREE THROW");
            label(detail,x+23,622,25,ink);
            if(goal){rect(1090,632,148,42,navy);label(TEXT("A    Skip"),1164,640,21,white,true);}
            else{
                rect(850,601,388,67,navy);
                rect(850,663,388*m.freeThrow/3.,5,ink);
                Str sideText=code(m.attack?Game.away:Game.home);
                label(sideText+Str::Printf(TEXT("    /    RESTART   %.1f s"),m.freeThrow),871,609,19,white);
                bool humanSide=m.attack==0 || Game.versus;
                label(humanSide?TEXT("X    Resume early"):TEXT("Defense backing off"),871,636,19,ink);
            }
            return;
        }
        // Place compact tags in pool space. Test the cap and ball clearances
        // before reserving a slot, and favour the previous one while swimming.
        if(!m.winding() && !m.inFlight() && Close<.075){
            int outCount=0;
            for(const auto& swimmer:m.s)if(swimmer.out>0)++outCount;
            struct Tag {
                FVector2D cap,center;
                Str name,role;
                double half=0;
                int human=-1;
                bool pass=false,placed=false;
            } tags[14];
            auto ball=screen(m.ball.p,m.ball.z);
            for(int i=0;i<14;i++){
                if(m.s[i].out>0 || (m.practice && i!=3 && i!=7))continue;
                auto& tag=tags[i];
                int team=side(i)?Game.away:Game.home;
                tag.cap=screen(m.s[i].p,.33);
                tag.name=Tags[team][i%7];tag.role=PositionCode[team][i%7];
                tag.human=m.human(i);
                for(int j=0;j<m.users;j++)if(m.owner==m.u[j].id && m.u[j].target==i)tag.pass=true;
                double width=0;
                for(auto ch:tag.name)width+=ch=='I'||ch=='.'||ch==' '?4.:ch=='W'||ch=='M'?11.:8.;
                tag.half=(width+42+(tag.human>=0?23:0)+(tag.pass?14:0))*.5;
            }
            for(int priority=0;priority<2;priority++)for(int i=0;i<14;i++){
                auto& tag=tags[i];
                if(!tag.half || (tag.human>=0?0:1)!=priority)continue;
                double best=1e8;
                int slot=0;
                for(int k=0;k<56;k++){
                    double offset=tag.half+16+23*(k/8),dy=29+23*(k/8);
                    double dx[]={0,0,-offset,offset,-offset*.81,offset*.81,-offset*.81,offset*.81};
                    double ys[]={-dy,dy,0,0,-dy,-dy,dy,dy};
                    double x=clamp(tag.cap.X+dx[k%8],tag.half+9,1271-tag.half);
                    double y=clamp(tag.cap.Y+ys[k%8],108,m.lineup>0?579:633);
                    double deltaX=std::max(0.,std::abs(x-tag.cap.X)-tag.half);
                    double cost=std::hypot(deltaX,y-tag.cap.Y)+.45*std::abs(x-tag.cap.X)+k*.12;
                    if(k==LastLabel[i])cost-=15;
                    if(std::abs(ball.X-x)<tag.half+18 && std::abs(ball.Y-y)<27)cost+=3000;
                    if(outCount && x-tag.half<255 && y<111+26*outCount)cost+=1000;
                    if(m.lineup>0 && i%7){
                        // At halfway, fan the two columns out across their own halves.
                        double idealX=tag.cap.X-dir(side(i))*(tag.half+28);
                        cost+=3*std::abs(idealX-x)+2*std::abs(tag.cap.Y-y);
                    }
                    for(auto& other:tags)if(other.half){
                        if(std::abs(other.cap.X-x)<tag.half+18 && std::abs(other.cap.Y-y)<24)cost+=1200;
                        if(other.placed && std::abs(other.center.X-x)<tag.half+other.half+4 && std::abs(other.center.Y-y)<22)cost+=5000;
                    }
                    if(cost<best){best=cost;tag.center={x,y};slot=k;}
                }
                LastLabel[i]=slot;tag.placed=true;
                double end=clamp(tag.cap.X,tag.center.X-tag.half+4,tag.center.X+tag.half-4);
                FVector2D to(end,tag.center.Y);
                auto start=tag.cap+(to-tag.cap).GetSafeNormal()*12.;
                line2d(start.X,start.Y,to.X,to.Y,1,side(i)?Color(.83f,.92f,1.f):Color(.035f,.63f,.65f));
            }
            for(int i=0;i<14;i++)if(tags[i].placed){
                auto& tag=tags[i];
                Color ink=side(i)?white:teal;
                auto control=tag.human==1?yellow:teal;
                double x=tag.center.X-tag.half,y=tag.center.Y;
                rect(x,y-9,2*tag.half,18,Color(.003f,.014f,.036f,tag.human>=0?.95f:.69f));
                rect(x,y-9,3,18,ink);
                if(tag.human>=0){
                    rect(x,y+9,2*tag.half*m.s[i].stamina,2,control);
                    label(tag.human?TEXT("P2"):TEXT("P1"),x+7,y-8,15,control);
                    x+=23;
                }
                if(tag.pass){label(TEXT("A"),x+7,y-8,15,yellow);x+=14;}
                label(tag.name,x+7,y-8,14,white);
                label(tag.role,tag.center.X+tag.half-16,y-8,14,ink,true);
            }
        }
        if(m.lineup>0){
            int school=m.attack?Game.away:Game.home;
            rect(748,597,496,86,navy);rect(748,597,496,4,teal);
            label(code(school)+TEXT("    /    HALFWAY RESTART"),996,610,24,white,true);
            label(PlayerName(m.owner)+Str::Printf(TEXT("     •     %.1f s"),m.lineup),996,644,21,teal,true);
            rect(748,680,496*m.lineup/LineupSeconds,3,teal);
            return;
        }
        if(m.refTime>0 || m.penalty>=0){
            rect(795,27,453,64,navy);rect(795,27,5,64,yellow);
            label(PlayerName(m.offender)+Str::Printf(TEXT("     /     %s  #%d"),*code(m.refTeam?Game.away:Game.home),CapNumber(m.offender)),815,31,PlayerName(m.offender).Len()>20?16:19,white);
            label(UTF8_TO_TCHAR(m.ruling.c_str()),815,53,23,yellow);
        }
        int line=0;
        for(int k=0;k<14;k++)if(m.s[k].out>0){
            rect(32,99+line*26,218,25,navy);
            label(Str::Printf(TEXT("%s   #%d    OUT   %ds"),*code(k<7?Game.home:Game.away),CapNumber(k),int(FMath::CeilToInt(m.s[k].out))),42,101+line*26,19,yellow);line++;
        }
        for(int j=0;j<m.users;j++){
            if(m.winding() || m.inFlight() || Close>.075)continue;
            int id=m.u[j].id;if(id<0)continue;
            Color c=j?yellow:teal;
            auto& play=m.plays[m.u[j].team];
            if(play.left>2. && play.runner>=0){
                auto a=screen(m.s[play.runner].p,.2),b=screen(play.goal,.2);
                for(int n=1;n<12;n++){auto p=a+(b-a)*(n/12.);rect(p.X,p.Y,4,4,c);}
                label(TEXT("+"),b.X,b.Y-11,24,c,true);
            }
        }
        auto b=screen(m.ball.p,m.ball.z+.21);
        if(!m.winding() && !m.inFlight())rect(b.X-4,b.Y-4,8,4,yellow);
        if(m.notice>0 && m.refTime<=0){rect(444,33,392,42,navy);label(UTF8_TO_TCHAR(m.message.c_str()),640,41,24,white,true);}
        if(m.winding() || m.inFlight()){
            int shooter=m.winding()?m.owner:m.ball.from;
            int keeper=(1-side(shooter))*7;
            for(int id:{shooter,keeper}){
                int school=side(id)?Game.away:Game.home;
                Color ink=side(id)?white:teal;
                int rowY=(id==shooter?30:52)+(m.refTime>0 || m.penalty>=0?72:0);
                rect(1005,rowY,243,21,Color(.003f,.014f,.036f,.72f));
                rect(1005,rowY,3,21,ink);
                label(Tags[school][id%7],1016,rowY+1,16,white);
                label(PositionCode[school][id%7],1226,rowY+1,16,ink,true);
            }
        }
        if(m.shooter>=0){
            if(m.users>1){
                // Preserve off-ball awareness in the shoulder view.
                rect(1062,463,186,227,navy);rect(1074,476,162,200,blue);
                rect(1074,575,162,2,dim);rect(1143,473,24,4,white);rect(1143,676,24,4,white);
                for(int n=0;n<14;n++){
                    if(m.s[n].out>0)continue;
                    auto p=m.s[n].p;
                    float px=1155+dir(m.attack)*p.y*8,py=576-dir(m.attack)*p.x*8;
                    int human=m.human(n);
                    Color col=human>=0?(human?yellow:teal):(side(n)?white:Color(.08f,.45f,.88f));
                    if(human>=0){
                        rect(px-11,py-9,22,18,navy);
                        label(human?TEXT("P2"):TEXT("P1"),px,py-8,15,col,true);
                    }else rect(px-3,py-3,6,6,col);
                }
            }
            auto target=screen({dir(m.attack)*Half,dir(m.attack)*m.aim.x*1.34},.46+.31*m.aim.y);
            for(int k=0;k<24;k++){
                float dx=10*std::cos(k*PI/12.),dy=10*std::sin(k*PI/12.);
                rect(target.X+dx-2,target.Y+dy-2,4,4,navy);
                rect(target.X+dx-1,target.Y+dy-1,2,2,yellow);
            }
            rect(target.X-2,target.Y-2,4,4,white);
            rect(456,603,368,88,navy);
            label(m.shooter?TEXT("P2     AIM   /   RELEASE  RT"):TEXT("P1     AIM   /   RELEASE  RT"),640,614,20,white,true);
            rect(509,655,262,10,blue);rect(509+262*(.68-m.window()),655,524*m.window(),10,teal);
            rect(506+262*m.timing(),648,6,24,white);
        }else if(!m.inFlight() && !m.winding()){
            rect(32,653,565,38,navy);
            label(m.sprint?TEXT("Swim toward midfield     RB  Sprint"):Game.versus?TEXT("A  Pass / steal    Y  Lead / block    RT  Shoot    LB  Switch"):m.attack==1?TEXT("A  Steal     Y  Contest     LB  Switch     D-pad  Defense"):TEXT("A  Pass     Y  Lead     RT  Shoot     LB  Switch     D-pad  Plays"),46,662,19,white);
        }
        return;
    }
    if(page==Page::Bracket){
        rect(30,30,1220,660,navy);
        label(TEXT("NATIONAL TOURNAMENT"),60,51,40,white);
        const TCHAR* Rounds[]={TEXT("ROUND OF 16"),TEXT("QUARTERFINALS"),TEXT("SEMIFINALS"),TEXT("FINAL")};
        for(int r=0;r<4;r++){
            int x=63+r*295,count=8>>r;
            label(Rounds[r],x,116,19,teal);
            for(int k=0;k<count;k++){
                int id=16-(16>>r)+k,y=147+(2*k+1)*244/count-26;
                auto& g=cup.games[id];bool active=cup.current()==id;
                rect(x,y,246,54,active?teal:blue);
                for(int sideIndex=0;sideIndex<2;sideIndex++){
                    int team=sideIndex?g.away:g.home,goals=sideIndex?g.b:g.a;
                    Color col=active?navy:goals>=0 && cup.winner(id)!=team?dim:white;
                    label(team<0?TEXT("TBD"):Str::FromInt(team+1)+TEXT("     ")+code(team),x+10,y+3+24*sideIndex,20,col);
                    if(goals>=0)label(Str::FromInt(goals),x+215,y+3+24*sideIndex,20,col,true);
                }
            }
        }
        label(cup.round==4?TEXT("CHAMPION    ")+name(cup.winner(14)):TEXT("A   Play next match     B   Main menu"),62,644,24,white);
        if(Game.dirty)label(TEXT("Save pending"),990,644,20,yellow);
        return;
    }
    // Offset strips keep the live pool visible behind the menu.
    rect(-ox/scale,-oy/scale,536+ox/scale,720+2*oy/scale,Color(.002f,.009f,.027f,.966f));
    for(int n=0;n<56;n++){
        float fade=1.-n/56.f;
        rect(535+n*3,-oy/scale,3.1f,720+2*oy/scale,Color(.002f,.009f,.027f,.96f*fade*fade));
        rect(535-n*4,-oy/scale,4.1f,720+2*oy/scale,Color(.003f,.35f,.61f,.18f*fade*fade));
    }
    for(int n=0;n<16;n++){
        double a=ShowTime*.56+n*.19;
        for(int j=0;j<41;j++){
            float x=j*14;
            auto crest=[&](float xx){return 681+n*2.4+11*std::sin(xx*.009+a)+4*std::sin(xx*.015-a);};
            line2d(x,crest(x),x+14,crest(x+14),1,Color(.006f,.085f+.003f*n,.165f,.092f));
        }
    }
    for(int n=0;n<3;n++)line2d(64+n*12,83,77+n*12,57,7,n==2?yellow:teal);
    label(TEXT("NCAA     /     2026"),124,57,24,teal);
    float tx=56-28*std::exp(-9.*entrance);
    label(TEXT("WATER POLO"),tx+3,97,68,Color(.035f,.34f,.42f,.53f));
    label(TEXT("WATER POLO"),tx,94,68,white);
    rect(61,184,431,1,Color(.41f,.78f,1,.32f));rect(61,183,73+21*pulse,3,teal);
    Str footer=TEXT("A   Select       B   Back");
    if(page==Page::Home){
        const TCHAR* items[]={TEXT("Solo"),TEXT("Couch co-op"),TEXT("Local versus"),TEXT("Shooting practice"),TEXT("Resume tournament"),TEXT("Controls"),TEXT("Exit game")};
        for(int i=0;i<7;i++)row(i,Game.cursor,i==4 && !Game.hasSave?TEXT("Resume  /  No save yet"):items[i],218+i*52);
        footer=TEXT("D-pad   Navigate        A   Select");
        rect(902,611,336,69,navy);rect(902,611,3,69,teal);
        for(int k=0;k<7;k++){
            float v=MusicMuted?3.:7.+23*std::abs(std::sin(ShowTime*6.283+k*.71));
            rect(925+k*5,645-v*.5,3,v,teal);
        }
        label(TEXT("STADIUM TO LOBBY"),981,620,20,white);
        label(MusicMuted?TEXT("X    Play menu music"):TEXT("X    Mute menu music"),981,649,17,dim);
    }else if(page==Page::Join){
        label(TEXT("CONTROLLER SETUP"),62,230,25,teal);
        label(TEXT("P1     Home"),62,293,29,white);
        label(Game.joined?(Game.versus?TEXT("P2     Away"):TEXT("P2     Home")):TEXT("P2     Press Menu to join"),62,346,27,yellow);
        if(Game.joined && !Game.tournament)label(TEXT("P2   Left / Right to change sides"),62,420,20,dim);
        footer=TEXT("P1   A   Continue       B   Back");
    }else if(page==Page::Teams){
        const TCHAR* levels[]={TEXT("Rookie"),TEXT("Varsity"),TEXT("Elite")};
        Str lines[]={TEXT("Home     ")+name(Game.home),Game.tournament?Str(TEXT("Seeded opponent")):(Game.versus?TEXT("P2     "):TEXT("Away     "))+name(Game.away),
          Game.mode==3?TEXT("Practice"):Game.tournament?TEXT("Tournament"):TEXT("Quick Match"),
          Str::Printf(TEXT("Quarter     %d min"),Game.duration()/60),Str(TEXT("AI     "))+levels[Game.level],
          Game.assist?TEXT("Timing assist     On"):TEXT("Timing assist     Off")};
        for(int i=0;i<6;i++)row(i,Game.paused,lines[i],224+i*54);
        label(TEXT("Left / Right    Change      X    Rosters"),64,576,20,dim);
        footer=Game.tournament?TEXT("A   Start new bracket       B   Back"):TEXT("A   Start       B   Back");
    }else if(page==Page::Pause){
        label(Game.missing?TEXT("Reconnect controller"):TEXT("PAUSED"),60,229,30,yellow);
        row(0,Game.paused,TEXT("Resume"),295);
        row(1,Game.paused,Game.assist?TEXT("Timing assist     On"):TEXT("Timing assist     Off"),350);
        row(2,Game.paused,TEXT("Leave match"),405);
        label(Game.commentary?TEXT("X    Commentary    On"):TEXT("X    Commentary    Off"),76,489,22,teal);
    }else if(page==Page::Final){
        label(TEXT("FINAL SCORE"),60,230,26,teal);
        label(code(Game.home)+TEXT("    ")+Str::FromInt(m.score[0]),60,292,49,white);
        label(code(Game.away)+TEXT("    ")+Str::FromInt(m.score[1]),60,360,49,white);
        footer=Game.tournament?TEXT("A   View bracket"):TEXT("A   Main menu");
    }else{
        const TCHAR* help[]={TEXT("Left stick    Swim       RB    Sprint"),TEXT("Right stick    Target / aim"),TEXT("A    Pass / steal       Y    Lead / block"),TEXT("LB    Switch       LB + stick    Select"),TEXT("Hold RT    Aim       B    Cancel"),TEXT("Release RT inside the green zone"),TEXT("D-pad    Attack  /  Defense"),TEXT("Up    Drive  /  Switch"),TEXT("Right    Pick and roll  /  Press"),TEXT("Left    Clear out  /  Drop"),TEXT("Down    Reset       Menu    Pause")};
        for(int i=0;i<11;i++)label(help[i],60,215+34*i,21,i==6?teal:white);
    }
    label(footer,62,636,21,dim);
}
