#pragma once
#include "Geometry.h"

namespace arena {
// Per-match playback state. The underlying clip library is immutable.
class Four {
    struct Library;
    struct Playback;
    TSharedPtr<Playback> playback;
    TSharedPtr<Library> data;
    float block=0;
    bool shot=false;
public:
    Four();
    bool ready()const{return data.IsValid();}
    F3 celebrationEyes(double u)const;
    void animate(Mesh& trim,Mesh& skin,const polo::Match& match,Tint cap,double height,
                 pool::Contact& contact,bool draw,double dt,F3& displayBall);
};
}
