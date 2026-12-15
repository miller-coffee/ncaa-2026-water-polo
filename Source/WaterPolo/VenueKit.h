#pragma once
#include "Geometry.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace arena {
struct VenueKit {
    using Component=UProceduralMeshComponent;
    Mesh nets[2],digits;
    TArray<F3> home[2];
    TWeakObjectPtr<Component> net[2],ball,clock;
    TWeakObjectPtr<UMaterialInstanceDynamic> fans;
    double spin=.24,elapsed=0,reaction=0;
    int active=-1,lastClock=-1,lastScore=-1;
    bool load(Component* hall,TFunctionRef<Component*(const TCHAR*)> create);
    void update(const polo::Match& m,F3 center,double step,bool live,bool showcase);
};
}
