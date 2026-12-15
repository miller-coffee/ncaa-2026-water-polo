#pragma once
#include "ProceduralMeshComponent.h"
#include "Match.h"
#include "Surface.h"
namespace arena {
using F3=FVector;
using Tint=FLinearColor;
inline F3 pos(double x,double y,double z){return F3(-y,x,z)*100;}
inline F3 pos(polo::V p,double z){return pos(p.x,p.y,z);}
inline Tint rgb(unsigned x){return Tint::FromSRGBColor(FColor((x>>16)&255,(x>>8)&255,x&255));}
struct Mesh {
    TArray<F3> points,normals;
    TArray<int32> indices;
    TArray<FVector2D> uv,faceUV,expression;
    TArray<Tint> colors;
    TArray<FProcMeshTangent> tangents;
    void reset(){
        points.Reset();normals.Reset();indices.Reset();uv.Reset();faceUV.Reset();expression.Reset();colors.Reset();tangents.Reset();
    }
    void emit(F3 p,F3 n,Tint c){
        points.Add(p);normals.Add(n);colors.Add(c);uv.Add({p.X*.01,p.Y*.01});
        tangents.Add(FProcMeshTangent(F3::CrossProduct(n,F3(0,1,0)).GetSafeNormal(),false));
    }
    void quad(int a,int b,int c,int d){indices.Append({a,c,b,a,d,c});}
    void box(F3 center,double x,double y,double z,Tint color){
        F3 sizes(y*50,x*50,z*50);
        for(int k=0;k<3;k++)for(int sign:{-1,1}){
            F3 n(0),u(0),v(0);n[k]=sign;u[(k+1)%3]=1;v[(k+2)%3]=sign;
            int at=points.Num();
            for(auto corner:{n-u-v,n+u-v,n+u+v,n-u+v})emit(center+corner*sizes,n,color);
            quad(at,at+1,at+2,at+3);
        }
    }
    void oval(F3 center,F3 size,Tint color,FQuat rot=FQuat::Identity,int rings=7){
        int base=points.Num(),slices=rings*2;
        for(int j=0;j<=rings;j++){
            double phi=PI*(double(j)/rings-.5),rad=std::cos(phi);
            for(int k=0;k<slices;k++){
                double a=2*PI*k/slices;
                F3 n(rad*std::cos(a),rad*std::sin(a),std::sin(phi));
                emit(center+rot.RotateVector(n*size)*100,rot.RotateVector((n/size).GetSafeNormal()),color);
                if(j){
                    int p=base+(j-1)*slices+k,q=base+(j-1)*slices+(k+1)%slices;
                    quad(p,q,q+slices,p+slices);
                }
            }
        }
    }
    void limb(F3 a,F3 b,double radius,Tint color,int rings=5){
        oval((a+b)*.5,F3(radius,radius,(a-b).Size()*.005+radius*.46),color,
            FQuat::FindBetweenNormals(F3::UpVector,(b-a).GetSafeNormal()),rings);
    }
    void submit(UProceduralMeshComponent* comp,bool update=false){
        if(!faceUV.IsEmpty()){
            if(update && comp->GetNumSections())
                comp->UpdateMeshSection_LinearColor(0,points,normals,uv,faceUV,expression,{},colors,tangents,false);
            else comp->CreateMeshSection_LinearColor(0,points,indices,normals,uv,faceUV,expression,{},colors,tangents,false,false);
            return;
        }
        if(update && comp->GetNumSections())
            comp->UpdateMeshSection_LinearColor(0,points,normals,uv,colors,tangents,false);
        else comp->CreateMeshSection_LinearColor(0,points,indices,normals,uv,colors,tangents,false,false);
    }
};
void swimmer(Mesh&,Mesh&,const polo::Match&,int,Tint,Tint,bool,double,double,int,pool::Contact*,bool);
void officials(Mesh&,Mesh&,const polo::Match&);
}
