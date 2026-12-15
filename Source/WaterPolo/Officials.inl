// Officials share the player's face atlas, eyes, finger rig and forearm topology.
// Local axes point into the water, along the deck, and up. All dimensions in m.
void Four::officials(Mesh& cloth,Mesh& skin,Mesh& features,const polo::Match& m,F3 camera,F3 sight){
    using namespace polo;
    const auto& cast=data->cast;
    auto smooth=[](double x){x=clamp(x,0.,1.);return x*x*(3.-2.*x);};
    auto unit=[](F3 v){return v.GetSafeNormal();};
    const double age=3.-m.freeThrow;
    TArray<int32> topology[2];
    for(int id=0;id<2;id++){
        double sideSign=id?1.:-1.;
        F3 deck=pos(m.refX[id],sideSign*11.02,.16);
        const bool calling=m.freeThrow>0 && m.refSide==id;
        auto rel=deck+F3(0,0,112)-camera;
        double depth=rel.Dot(sight);
        if(depth< -110. || rel.SizeSquared()-depth*depth>FMath::Square(1.02*depth+211.))continue;
        const bool closeUp=rel.Size()<760. || calling;
        const bool eject=calling && m.rulingType==Call::Exclusion;
        double speed=clamp(std::abs(m.pace[id])*.61,0.,1.);
        double phase=m.stride[id],swing=speed*std::sin(phase);
        double time=m.time+(m.freeThrow>0?age:0.);
        const double bob=.018*speed*std::sin(2.*phase)+.002*std::sin(time*3.4+id);
        double blow=calling?smooth(age/.17)*smooth((1.41-age)/.38):0.;
        double signal=calling?smooth((age-.13)/.41)*smooth((2.85-age)/.68):0.;
        double sweep=eject?smooth((age-.58)/.34):signal;
        double sign=sideSign*dir(m.attack);
        const double turn=clamp((m.ball.p.x-m.refX[id])*.085,-.51,.51)*sideSign;
        const double yaw=calling?sign*(.03+.36*sweep):turn;
        const FQuat headQ=FQuat(F3::UpVector,yaw)*FQuat(F3::RightVector,.07+.032*std::sin(time*2.4)-.115*blow);
        const double scale=id?1.065:1.11;
        auto world=[&](F3 p){return deck+F3(sideSign*p.X,sideSign*p.Y,p.Z+bob)*100.;};
        auto point=[&](double a,double b,double z){return world({a,b,z});};
        auto head=[&](F3 p){return F3(.011,0,1.582)+headQ.RotateVector((p-F3(.043,0,.727))*scale);};
        auto onHead=[&](double a,double b,double z){return world(head({a,b,z}));};
        Face identity(id?112:113);
        identity.shade=id?Tint(.44f,.302f,.233f):Tint(.93f,.875f,.83f);
        identity.jaw=id?.96f:.47f;identity.chin=id?.27f:.82f;
        identity.nose=id?.45f:-.52f;identity.depth=id?-.6f:.7f;
        const Tint navy=rgb(0x152640),edge=rgb(0x39566d),white=rgb(0xe8ece8),gold=rgb(0xf6b731);
        const Tint steel=rgb(0xb9c6cc),fabric=rgb(0xd1dbe2),shadow=rgb(0xafbecb);
        const Tint flesh=id?rgb(0x945a42):rgb(0xd29272);
        double blink=std::pow(std::max(0.,std::cos(1.95*time+id*1.7)),294.);
        if(calling)blink=std::max(blink*.27,.8*std::exp(-FMath::Square((age-.33)/.048)));
        F3 lip=head({.151,0,.748});
        F3 whistle=FMath::Lerp(F3(.201,-sign*.083,1.236),lip+headQ.RotateVector(F3(.032,0,-.005)),blow);
        F3 shoulder[2],elbow[2],wrist[2];
        FQuat upper[2],fore[2],hand[2];
        double grip[2],flag[2];
        for(int j=0;j<2;j++){
            double s=j?1.:-1.;
            bool pointArm=s==sign;
            flag[j]=calling && eject && !pointArm?smooth((age-.97)/.38)*smooth((2.92-age)/.42):
                    !calling && s>0 && m.reentry[id]>0?smooth(m.reentry[id]*3.):0.;
            shoulder[j]=F3(.001,s*.209,1.399);
            F3 q(.115+.04*s*swing,s*.269-.17*swing,.858+.038*speed);
            if(calling && pointArm){
                q=FMath::Lerp(q,F3(.51-.41*sweep,s*(.25+.53*sweep),1.29+sweep*(eject?.32:.132)),signal);
            }else if(calling){
                q=FMath::Lerp(q,whistle+F3(.012,.119*s,-.063),smooth(age/.135)*smooth((1.35-age)/.37));
            }
            q=FMath::Lerp(q,F3(.115,.441*s,1.818),flag[j]);
            grip[j]=.16+.78*std::max(flag[j],pointArm?signal:blow);
            // Solve the elbow in a stable bend plane with fixed humerus and forearm lengths.
            F3 dir0=unit(q-shoulder[j]);
            double len=clamp((q-shoulder[j]).Size(),.139,.564);
            wrist[j]=shoulder[j]+dir0*len;
            F3 pole(-.81,s*.51,-1.07);
            if(calling && !pointArm)pole=FMath::Lerp(pole,F3(.89,s*.93,-1.19),blow);
            double along=(.282*.282-.289*.289+len*len)/(2*len);
            elbow[j]=shoulder[j]+dir0*along+unit(pole-dir0*dir0.Dot(pole))*std::sqrt(.282*.282-along*along);
            auto refA=F3(.0194,s*.1951,.577),refB=F3(.0172,s*.3624,.3853),refC=F3(.2111,s*.4983,.2553);
            upper[j]=FQuat::FindBetweenNormals(unit(refB-refA),unit(elbow[j]-shoulder[j]));
            dir0=unit(wrist[j]-elbow[j]);
            fore[j]=FQuat::FindBetweenNormals(unit(refC-refB),dir0);
            F3 target=dir0;
            if(calling && !pointArm)target=FMath::Lerp(target,unit(whistle-wrist[j]),blow);
            if(pointArm && calling)target=FMath::Lerp(target,unit(F3(.43-.33*sweep,s*(.18+.6*sweep),.14)),signal);
            target=unit(FMath::Lerp(target,F3(.56,-s*.38,.44).GetSafeNormal(),flag[j]));
            const F3 restPalm=unit(F3(.0873,s*.0487,-.0538));
            hand[j]=FQuat::FindBetweenNormals(fore[j].RotateVector(restPalm),target)*fore[j];
        }
        for(int section=0;section<2;section++){
            Mesh& dst=section?features:skin;
            const auto& piece=cast.parts[section][closeUp?2:3];
            int base=dst.points.Num();
            for(int j:piece.ids){
                const auto& attr=data->surface[section].attributes[j];
                const auto& rig=cast.basis(section,j);
                F3 p(rig.rest),q;
                Tint c=Tint(attr.r,attr.g,attr.b,section?-attr.team:attr.faceMask);
                F3 shift=identity.shape(p,c,!section,true);
                if(p.Z>.60){
                    if(section && attr.team<-.55f)c*=identity.hair;
                    double lipMask=clamp(1.-FMath::Square((p.Z-.748)/.019)-FMath::Square(p.Y/.037),0.,1.)*smooth((p.X-.10)*25.);
                    q=p+shift+F3(rig.blink)*(.06+.13*blow+.8*blink);
                    q+=F3(.003,-p.Y*.22,(.748-p.Z)*.47)*lipMask*blow;
                    q=head(q);
                }else{
                    int k=p.Y>0;double s=k?1.:-1.;
                    F3 B(.0172,s*.3624,.3853),C(.2111,s*.4983,.2553);
                    double t=(p-B).Dot(unit(C-B));
                    double h=(p-C).Dot(unit(F3(.0873,s*.0487,-.0538)));
                    double curl=grip[k];
                    if(calling && s==sign && h>.065 && p.Z>.201+.21*(p.X-.31)*(-1.) && std::abs(p.Y)<.549)
                        curl*=1.-signal;
                    F3 local=p+F3(rig.grip)*curl;
                    F3 a=elbow[k]+upper[k].RotateVector(local-B)*1.10;
                    F3 b=elbow[k]+fore[k].RotateVector(local-B)*1.08;
                    F3 palm=wrist[k]+hand[k].RotateVector(local-C)*1.075;
                    q=FMath::Lerp(FMath::Lerp(a,b,smooth((t+.049)/.088)),palm,smooth((h+.046)/.066));
                    // Constrain the covered upper arm inside the sleeve even at full extension.
                    const F3 along=unit(elbow[k]-shoulder[k]);
                    double end=(q-elbow[k]).Dot(along);
                    if(end<.012 && t<.092){
                        const auto center=elbow[k]+along*end;
                        auto inset=center+(q-center).GetClampedToMaxSize(.056);
                        q=FMath::Lerp(q,inset,smooth((.012-end)/.032)*smooth((.092-t)/.028));
                    }
                }
                dst.points.Add(world(q));dst.uv.Add({attr.u,attr.v});dst.colors.Add(c);
                if(!section){dst.faceUV.Add({attr.faceU,attr.faceV});dst.expression.Add({.31+.54*blow,0.});}
            }
            for(int i:piece.tri)topology[section].Add(base+i);
        }

        // Sew rings normal to the garment axis. The taper defines the slope at each station.
        const int sides=closeUp?36:12;
        auto sew=[&](int base,int count){
            for(int k=0;k<count;k++){
                int a=base+k,b=base+(k+1)%count;
                cloth.quad(a-count,b-count,b,a);
            }
        };
        struct Ring{double u,x,y;Tint col;};
        auto tailor=[&](F3 a,F3 b,std::initializer_list<Ring> sections,double crease=0.){
            auto axis=unit(b-a),r=unit(F3::CrossProduct(F3::RightVector,axis)),v=F3::CrossProduct(axis,r);
            int n=0;
            for(auto row:sections){
                auto center=FMath::Lerp(a,b,row.u);
                int base=cloth.points.Num();
                for(int k=0;k<sides;k++){
                    double t=k*2*PI/sides,cs=std::cos(t),sn=std::sin(t);
                    double wrinkle=crease*std::sin(t*8+3*row.u)*std::sin(t*3-row.u*5);
                    F3 offset=r*(cs*row.x)+v*(sn*row.y);
                    F3 normal=unit(r*cs/row.x+v*sn/row.y);
                    cloth.emit(world(center+offset+normal*wrinkle),normal*F3(sideSign,sideSign,1.),row.col);
                }
                if(n++)sew(base,sides);
            }
        };
        auto band=[&](F3 a,F3 b,double r,Tint c){
            tailor(a,b,{{0,r,r,c},{1,r,r,c}});
        };
        // The body of the shirt tucks inside the belt. Folds are anchored at the waist.
        tailor({0,0,.94},{.006,0,1.49},{
            {0,.122,.164,shadow},{.063,.142,.177,fabric},{.09,.14,.173,white},
            {.115,.134,.171,fabric},{.15,.141,.178,white},{.39,.146,.186,white},
            {.62,.155,.219,white},{.79,.149,.245,white},{.879,.129,.243,white},
            {.93,.112,.231,white},{1,.081,.093,fabric},{1,.022,.03,shadow}},.004);
        tailor({0,0,1.423},{.002,0,1.484},{{0,.103,.149,fabric},{.42,.104,.137,white},
            {.85,.095,.111,white},{.94,.092,.105,navy},{1,.089,.105,edge},{1,.069,.081,white}});
        for(int j=0;j<2;j++){
            double s=j?1.:-1.;
            auto a=shoulder[j],b=elbow[j],w=wrist[j];
            cloth.oval(world(a),{.088,.081,.068},white,FQuat::Identity,closeUp?11:5);
            tailor(a,b,{{-.16,.071,.061,fabric},{.09,.097,.078,white},
                {.19,.099,.082,white},{.45,.093,.078,white},{.63,.078,.072,fabric},
                {.675,.084,.075,white},{.805,.077,.068,white},{.832,.078,.069,navy},
                {.858,.078,.069,navy},{.87,.078,.069,white},{.905,.077,.067,white},
                {.918,.076,.067,edge},{.92,.048,.047,shadow}},.002);
            // Flat spread collar with contrast piping.
            auto corner=point(.148,s*.088,1.369);
            int pl=cloth.points.Num();
            for(auto v:{point(.118,s*.046,1.484),point(.082,s*.104,1.498),point(.126,s*.132,1.444),corner,point(.153,s*.025,1.425)})
                cloth.emit(v,F3(sideSign*.76,0,.65),white);
            if(s<0)cloth.indices.Append({pl,pl+2,pl+1,pl,pl+3,pl+2,pl,pl+4,pl+3});
            else cloth.indices.Append({pl,pl+1,pl+2,pl,pl+2,pl+3,pl,pl+3,pl+4});
            cloth.limb(corner,point(.153,s*.025,1.425),.0024,navy,3);
            cloth.limb(corner,point(.126,s*.132,1.444),.0024,navy,3);
            if(j){
                auto d=unit(w-b);
                band(w-d*.05,w-d*.022,.037,navy);
                auto f=unit(F3::CrossProduct(d,F3::UpVector));
                auto dial=w-d*.036+f*.041;
                band(dial,dial+f*.007,.023,steel);
                band(dial+f*.007,dial+f*.01,.021,navy);
                cloth.oval(world(dial+f*.01),F3(.016,.016,.016),edge,FQuat::Identity,4);
            }
            if(flag[j]>.02){
                double t=flag[j];
                auto staff=w+F3(.066,-s*.031,.049);
                cloth.limb(world(staff-F3(0,0,.081)),world(staff+F3(0,0,.408*t)),.009,navy);
                for(int l=0;l<=15;l++){
                    double u=l/15.;
                    F3 p=staff+F3(.034*std::sin(u*9.-time*5.)*u,s*u*.351*t,.402*t-.051*u);
                    int off=cloth.points.Num();
                    for(double z:{0.,-.224*t})cloth.emit(world(p+F3(0,0,z)),F3(sideSign,0,0),rgb(l>13?0xffb31b:0xe5312b));
                    if(l)cloth.quad(off-2,off-1,off+1,off);
                }
            }
            F3 hip(0,s*.098,.89),knee(.069+.208*swing*s,s*.111,.497+.038*speed),
                foot(.245*swing*s,s*.126,.092+.061*std::max(0.,s*std::cos(phase))*speed-bob);
            tailor(hip,knee,{{-.19,.125,.091,navy},{.1,.137,.102,navy},{.89,.088,.075,navy},{1.09,.081,.073,navy}},.004);
            tailor(knee,foot,{{-.13,.081,.074,navy},{.11,.082,.071,navy},{.84,.062,.063,navy},{1,.071,.074,navy}},.004);
            cloth.oval(world(foot+F3(.055,0,-.021)),{.151,.06,.059},white);
            cloth.oval(world(foot+F3(.06,0,-.059)),{.153,.064,.028},edge);
            cloth.limb(world(foot+F3(.031,s*.056,.004)),world(foot+F3(.087,s*.057,-.027)),.008,navy);
        }
        tailor({0,0,.798},{0,0,.974},{{0,.107,.164,navy},{.46,.134,.192,navy},{.8,.135,.181,navy},
            {.82,.139,.182,edge},{.95,.138,.181,navy},{1,.138,.181,edge}});
        cloth.box(point(.14,0,.953),.068,.009,.031,steel);
        // Cut a V into the collar and lay the short placket along the front of the chest.
        auto panel=[&](std::initializer_list<F3> pts,Tint c){
            int at=cloth.points.Num();
            for(F3 p:pts)cloth.emit(world(p),F3(sideSign*.95,0,.31),c);
            auto n=F3::CrossProduct(cloth.points[at+1]-cloth.points[at],cloth.points[at+2]-cloth.points[at]);
            if(n.X*sideSign>0)cloth.quad(at,at+1,at+2,at+3);
            else cloth.quad(at,at+3,at+2,at+1);
        };
        for(double s:{1.,-1.}){
            panel({{.155,0,1.352},{.125,0,1.49},{.092,s*.066,1.483},{.148,s*.024,1.40}},shadow);
            // Carry the shadow under the neck into the open top button.
            const int chest=cloth.points.Num();
            for(int h=0;h<7;h++){
                double u=h/6.,width=.048-.046*u;
                for(double v:{0.,.51,1.}){
                    double z=1.494-.111*u;
                    F3 p(.12+.049*u-.007*v*v+.008*std::sin(u*PI),s*v*width,z);
                    auto tone=flesh*float(.56+.26*u-.12*v+.1*std::sin(PI*u));tone.A=1;
                    cloth.emit(world(p),unit(F3(sideSign,.2*v*s*sideSign,.22)),tone);
                }
                for(int l=0;h && l<2;l++){
                    int a=chest+(h-1)*3+l;
                    if(s<0)cloth.quad(a,a+1,a+4,a+3);else cloth.quad(a,a+3,a+4,a+1);
                }
            }
            panel({{.16,0,1.367},{.146,s*.027,1.428},{.15,s*.044,1.425},{.162,s*.013,1.361}},fabric);
            panel({{.162,0,1.365},{.162,s*.013,1.361},{.171,s*.013,1.257},{.171,0,1.25}},fabric);
        }
        for(int j=0;j<3;j++)cloth.oval(point(.172-.003*j,0,1.276+j*.04),{.002,.005,.005},white);
        // Embroidered shield and wave insignia.
        for(int j=0;j<3;j++){
            double r=.038-.004*j;
            auto badge=point(.147+.002*j,.102,1.341);
            cloth.oval(badge,{.003,r,r*1.11},j==1?gold:navy,FQuat(F3::UpVector,.32),10);
        }
        for(int j=0;j<3;j++)for(int k=0;k<8;k++){
            auto wave=[&](int h){
                double w=.0055*(h-4.);
                return point(.156-w*.32,.102+w,1.332+j*.008+.003*std::cos(h*.8));
            };
            cloth.limb(wave(k),wave(k+1),.0019,j==2?gold:white,3);
        }
        // Braided lanyard and polished whistle.
        for(double signY:{-1.,1.}){
            auto prev=point(.12,.096*signY,1.467);
            for(int j=1;j<=12;j++){
                double u=j/12.;
                auto q=world(FMath::Lerp(F3(.12,.096*signY,1.467),whistle,u)+F3(.064,0,-.043-.089*blow)*std::sin(PI*u));
                cloth.limb(prev,q,.0027,navy,3);prev=q;
            }
        }
        auto hub=world(whistle);
        cloth.oval(hub,{.016,.014,.016},navy);
        cloth.limb(hub,world(whistle+headQ.RotateVector({-.035,0,.006})),.009,navy);
        cloth.oval(hub+F3(0,0,1.28),{.009,.008,.004},steel);

        // Fit an undersurface to the area normally hidden inside a water polo cap.
        const FQuat skull=FQuat(F3::UpVector,id?0.:PI)*headQ;
        cloth.oval(onHead(.042,0,.797),{scale*.102,scale*.078,scale*.121},flesh,skull,closeUp?24:8);
        const Tint crop=rgb(id?0x1e1715:0x382d28),grey=rgb(id?0x53433e:0x97857a);
        const int strands=closeUp?168:30,rows=closeUp?25:8;
        FRandomStream barber(901+id);
        double noise[168];
        for(int j=0;j<strands;j++)noise[j]=barber.FRandRange(-1.f,1.f);
        auto hair=[&](int j,double u){
            double t=2.*PI*j/strands+(id?.11:-.57)*u;
            double cs=std::cos(t),sn=std::sin(t);
            double temple=smooth((.97-cs)*4.)*smooth((cs-.2)*5.);
            double root=.864-.119*smooth((.91-cs)*.78)+.012*temple-.004*std::sin(6*t)-.002*noise[j];
            double angle=u*PI*.5;
            double rad=std::cos(angle)*(1.+noise[j]*.009+.004*std::sin(15*t+u*6.));
            double z=root+((id?.923:.932)-root)*std::sin(angle)+.009*sn*u*(1.-u);
            return F3(.043+(.112+(id?.001:.006)*cs)*cs*rad,.088*sn*rad,z);
        };
        for(int l=0;l<=rows;l++){
            double u=std::max(0.,(l-1.)/(rows-1));
            int base=cloth.points.Num();
            for(int j=0;j<strands;j++){
                F3 p=hair(j,u);
                F3 n=unit((p-F3(.043,0,.811))*F3(.8,1.,.72));
                if(l==0)p-=n*.019;
                F3 normal=skull.RotateVector(unit(n+F3(0,noise[j]*.15,0)));
                double silver=clamp((id?.025:.08)+.24*noise[j]+(id?.15:.65)*std::abs(n.Y)*(1.-u),0.,1.);
                cloth.emit(world(head(p)),normal,FMath::Lerp(crop,grey,float(silver)));
            }
            if(l)sew(base,strands);
        }
        if(closeUp){
            for(int j=0;j<strands;j++){
                const auto hue=FMath::Lerp(crop,grey,barber.FRand()*(id?.42f:.89f));
                int base=cloth.points.Num();
                for(int k=0;k<=8;k++){
                    double u=.010+.047*k;
                    auto p=hair(j,u);
                    auto norm=unit(p-F3(.043,0,.822));
                    auto tangent=unit(F3::CrossProduct(norm,F3::UpVector));
                    p+=norm*(.001+.002*std::sin(PI*k/8.));
                    p+=tangent*.005*std::sin(k*.43);
                    for(int s:{-1,1})cloth.emit(world(head(p+tangent*s*(.0013-.000155*k))),skull.RotateVector(norm),hue);
                    if(k)cloth.quad(base+2*k-2,base+2*k-1,base+2*k+1,base+2*k);
                }
            }
        }
        for(double s:{1.,-1.}){
            cloth.oval(onHead(.04,.082*s,.782),{.019,.012,.036},flesh,headQ,closeUp?10:5);
            cloth.oval(onHead(.05,.088*s,.784),{.013,.009,.022},rgb(id?0x643b2c:0xb36c54),headQ,6);
            if(closeUp)for(int j=0;j<14;j++){
                auto rim=[&](int k){
                    double a=k*.35-.53;
                    return onHead(.041+.014*std::cos(a),s*.09,.783+.027*std::sin(a));
                };
                cloth.limb(rim(j),rim(j+1),.0037,flesh,3);
            }
        }
    }
    finishMesh(skin,topology[0],true,F3::RightVector);
    finishMesh(features,topology[1],false,F3::RightVector);
}
