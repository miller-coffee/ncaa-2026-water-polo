#pragma once
#include "Match.h"

// Pool coordinates in metres. This solver owns no gameplay RNG or clock state.
namespace pool {
using polo::V;
struct Sample { V p; double z=0; };
struct Contact {
    Sample hand[2],elbow[2],foot[2];
    V center;
    double swim=0;
    bool visible=false;
};
struct Drop {
    V p,v;
    double z,vz,radius;
};
struct Surface {
    static constexpr int cells=12, nx=27*cells, ny=20*cells, row=nx+1, count=row*(ny+1);
    static constexpr double step=1./60;
    std::vector<float> h,prev,nextHeight,foam,grain;
    std::vector<Drop> drops;
    Contact last[14],rendered[14];
    Sample lastBall,renderBall;
    bool ready=false,practice=false;
    double clock=0,carry=0;
    unsigned state=183679;
    double random(){state=1664525u*state+1013904223u;return (state>>8)/16777216.;}
    void reset(){
        prev.assign(count,0);nextHeight.assign(count,0);h.assign(count,0);foam.assign(count,0);
        if(grain.empty()){
            grain.resize(count);
            for(auto& g:grain)g=float(random());
        }
        drops.clear();carry=0;ready=false;
    }
    // Compact, balanced impulse. The shoulders displace water into two
    // ridges and the blade of the hand pulls down a small patch of surface.
    void impulse(V p,double radius,double strength,double froth){
        double cx=p.x*cells+nx*.5,cy=p.y*cells+ny*.5,r=radius*cells;
        double inv=1./(r*r);
        for(int y=std::max(1,int(cy-r));y<=std::min(ny-1,int(cy+r));y++){
            for(int x=std::max(1,int(cx-r));x<=std::min(nx-1,int(cx+r));x++){
                double u=((x-cx)*(x-cx)+(y-cy)*(y-cy))*inv;
                if(u>=1.)continue;
                int q=y*row+x;
                double shape=(1.-u)*(1.-u);
                prev[q]-=float(strength*shape*(1.-4.*u));
                foam[q]=std::min(1.5f,foam[q]+float(froth*shape*(.24+1.43*grain[q])));
            }
        }
    }
    void splash(V p,V drift,double energy,int amount){
        for(int n=0;n<amount && drops.size()<520;n++){
            double a=random()*6.2831853;
            V radial{std::cos(a),std::sin(a)};
            drops.push_back({p+radial*(.02+.067*random()),drift*.26+radial*((.24+random()*1.07)*energy),
                .021+.045*random(),(.32+1.77*random())*energy,.0027+.0084*random()*random()});
        }
    }
    void touch(Sample now,Sample old,double dt,double blend,double weight,bool foot){
        if(std::min(std::abs(now.z),std::abs(old.z))>.24 && now.z*old.z>0)return;
        V d=now.p-old.p;
        double dz=now.z-old.z;
        if(d.dot(d)+dz*dz>.49)return; // camera cuts and formation resets
        double speed=std::min(4.,std::abs(dz)/dt);
        double skim=std::min(3.,d.len()/dt);
        double depth=std::max(0.,1.-std::abs(now.z+.035)/.22);
        double power=weight*(.28+.72*blend);
        if(depth>0){
            double rush=(.31*skim+.46*speed)*depth*power;
            impulse(now.p,foot?.243:.204,(dz<0?-.0048:.0042)*rush*dt/step,.16*rush*dt/step);
        }
        // Interpolate a crossing even if a fast recovery skipped the surface.
        if((old.z>0)!=(now.z>0) && speed>.19){
            V entry=old.p+d*(-old.z/dz);
            double force=power*std::min(1.48,.26+speed*.46+skim*.13);
            impulse(entry,foot?.32:.263,(dz<0?-.027:.02)*force,.91*force);
            if(force>.25)splash(entry,d*(1./dt),force,int((dz<0?17:10)*force));
        }
    }
    void propagate(){
        // Damped wave equation with a small viscosity term on the velocity.
        // c = 1.5 m/s, Courant number .30 on the 8.33 cm grid.
        for(int y=1;y<ny;y++){
            for(int q=y*row+1;q<y*row+nx;q++){
                const float z=h[q],before=prev[q];
                float lap=h[q-1]+h[q+1]+h[q-row]+h[q+row]-4.f*z;
                float lapOld=prev[q-1]+prev[q+1]+prev[q-row]+prev[q+row]-4.f*before;
                float next=z+.976f*(z-before)+.09f*lap+.022f*(lap-lapOld);
                nextHeight[q]=std::clamp(next,-.119f,.119f);
                foam[q]*=.959f;
            }
        }
        prev.swap(h);h.swap(nextHeight);
        // Weakly reflecting gutters. Duplicate the normal derivative at each wall.
        for(int x=1;x<nx;x++){
            h[x]=.92f*h[row+x];h[ny*row+x]=.92f*h[(ny-1)*row+x];
        }
        for(int y=1;y<ny;y++){
            h[y*row]=.92f*h[y*row+1];h[y*row+nx]=.92f*h[y*row+nx-1];
        }

    }
    // Resolve exactly the same water steps at 30, 60 or 120 render fps.
    // Subsample moving contact points so a long frame leaves a trail, not a spike.
    void advance(double dt,const Contact* current,Sample ball){
        if(h.empty())reset();
        dt=std::min(dt,.08);
        if(dt<=0)return;
        clock+=dt;
        if(!ready){
            std::copy(current,current+14,last);
            std::copy(current,current+14,rendered);
            lastBall=renderBall=ball;
            ready=true;
        }
        carry+=dt;
        while(carry>=step-1.e-9){
            carry-=step;
            const double f=std::clamp(1.-carry/dt,0.,1.);
            auto mix=[&](Sample a,Sample b){
                return Sample{a.p+(b.p-a.p)*f,a.z+(b.z-a.z)*f};
            };
            Contact poses[14];
            for(int i=0;i<14;i++){
                auto& p=poses[i];
                const auto& a=rendered[i];
                const auto& b=current[i];
                p=b;
                if(!a.visible || !b.visible || (a.center-b.center).len()>.75)continue;
                p.center=a.center+(b.center-a.center)*f;
                for(int k=0;k<2;k++){
                    p.hand[k]=mix(a.hand[k],b.hand[k]);
                    p.elbow[k]=mix(a.elbow[k],b.elbow[k]);
                    p.foot[k]=mix(a.foot[k],b.foot[k]);
                }
            }
            driveWater(poses,(ball.p-renderBall.p).len()>1.3?ball:mix(renderBall,ball));
            propagate();
        }
        std::copy(current,current+14,rendered);
        renderBall=ball;
    }
private:
    void driveWater(const Contact* current,Sample ball){
        constexpr double dt=step;
        for(auto& drop:drops){
            drop.p=drop.p+drop.v*dt;drop.z+=(drop.vz-4.905*dt)*dt;drop.vz-=9.81*dt;
        }
        drops.erase(std::remove_if(drops.begin(),drops.end(),[](const Drop& a){return a.z<=0;}),drops.end());
        {
            for(int i=0;i<14;i++){
                auto& c=current[i];auto& b=last[i];
                if(!c.visible || !b.visible || (c.center-b.center).len()>.75)continue;
                V delta=c.center-b.center;
                double speed=std::min(3.,delta.len()/dt),drive=std::min(1.38,speed*.51)*dt/step;
                V dir=delta.unit(),across{-dir.y,dir.x};
                if(speed>.12){
                    impulse(c.center+dir*.21,.49,.0066*drive,.027*drive);
                    impulse(c.center-dir*(.12+.39*c.swim),.42,-.004*drive,.013*drive);
                    for(double s:{-1.,1.})
                        impulse(c.center+across*(s*.234),.295,.0056*drive,.071*drive);
                }
                for(int k=0;k<2;k++){
                    touch(c.hand[k],b.hand[k],dt,c.swim,1.,false);
                    touch(c.elbow[k],b.elbow[k],dt,c.swim,.52,false);
                    touch(c.foot[k],b.foot[k],dt,c.swim,.97,true);
                }
            }
            V move=ball.p-lastBall.p;
            if(move.len()<1.3 && ball.z<.15){
                double drive=std::min(1.,move.len()/(dt*1.55))*dt/step;
                impulse(ball.p+move.unit()*.065,.205,.0044*drive,.064*drive);
                if(lastBall.z>.15 && (lastBall.z-ball.z)/dt>.45){
                    impulse(ball.p,.35,-.033,.92);
                    splash(ball.p,move.unit()*1.9,1.,19);
                }
            }
        }
        lastBall=ball;
        std::copy(current,current+14,last);
    }

};
}
