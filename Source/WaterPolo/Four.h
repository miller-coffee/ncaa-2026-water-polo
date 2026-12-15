#pragma once
#include "Geometry.h"

namespace arena {
// Per-match playback state. The underlying clip library is immutable.
class Four {
    struct Library;
    struct Playback;
    TSharedPtr<Playback> playback[14];
    TSharedPtr<Library> data;
public:
    Four();
    bool ready()const{return data.IsValid();}
    F3 celebrationEyes(double u)const;
    void officials(Mesh& cloth,Mesh& skin,Mesh& features,const polo::Match& m,F3 camera,F3 sight);
    void animate(Mesh& trim,Mesh& skin,const polo::Match& match,int player,int identity,int number,Tint cap,double height,double frame,bool detail,
                 pool::Contact& contact,bool draw,double dt,F3& displayBall);
};
}
