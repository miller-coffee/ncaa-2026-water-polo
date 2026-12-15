"""Run inside Tools/AssetPrep.uproject after providing the MPFB textures in Intermediate/research."""
import unreal as u
import os
E=u.MaterialEditingLibrary
A=u.EditorAssetLibrary
T=u.AssetToolsHelpers.get_asset_tools()
P=u.MaterialProperty
def make(name,model='DEFAULT_LIT'):
    global mat,idx
    idx=0
    mat=A.load_asset('/Game/'+name) if A.does_asset_exist('/Game/'+name) else T.create_asset(name,'/Game',u.Material,u.MaterialFactoryNew())
    E.delete_all_material_expressions(mat)
    mat.set_editor_property('shading_model',getattr(u.MaterialShadingModel,'MSM_'+model))
def node(kind,**settings):
    global idx
    idx+=1
    n=E.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),-1600+(idx%5)*310,240*(idx//5))
    for k,v in settings.items():n.set_editor_property(k,v)
    return n
def const(v):
    if isinstance(v,tuple):return node('Constant3Vector',constant=u.LinearColor(*v))
    return node('Constant',r=v)
def src(n):
    return (n,'') if not isinstance(n,list) else n
def wire(n,t,k):
    o,name=src(n)
    if not E.connect_material_expressions(o,name,t,k):raise RuntimeError('wire '+str(k)+' '+str(t)+' '+str(E.get_material_expression_input_names(t)))
def output(n,p):
    o,name=src(n)
    if not E.connect_material_property(o,name,getattr(P,'MP_'+p)):raise RuntimeError(p)
def op(kind,a,b):
    v=node(kind);wire(a,v,'A');wire(b,v,'B');return v
def end():
    E.layout_material_expressions(mat)
    # Compile for the Windows target in the cook step.
    A.save_loaded_asset(mat,False)
    print('AQUATIC '+mat.get_name())

# Only the home 4 detail component uses this shader. Alpha codes are set
# in Four.cpp. Keep specular off the pupils, brows and inside of the mouth.
make('FourDetail')
mat.set_editor_property('two_sided',True)
col=node('VertexColor')
def custom(code,kind,**pins):
    names=[]
    for name in pins:
        p=u.CustomInput()
        p.set_editor_property('input_name',name)
        names.append(p)
    fx=node('Custom',inputs=names,code=code,output_type=getattr(u.CustomMaterialOutputType,kind))
    for name,value in pins.items():wire(value,fx,name)
    return fx
a=[col,'A']
scalar='CMOT_FLOAT1'
rgb='CMOT_FLOAT3'
coords=node('TextureCoordinate')
output(custom('return c > .92 ? (uv.x < -1. ? .315 : .485) : (c>.47 && c<.56 ? .37 : .59);',scalar,c=a,uv=coords),'ROUGHNESS')
output(custom('return c > .92 ? .32 : (c>.47 && c<.56 ? .12 : .015);',scalar,c=a),'SPECULAR')
output(custom("""
if(c<.92) return tint*(c<.18 ? .16 : c<.44 ? .33 : c<.56 ? .49 : c<.78 ? .72 : .84);
if(uv.x < -1.) return tint*clamp(-uv.x-2.,.055,1.1);
float2 stitch=uv*float2(1670.,1465.);
float2 fade=1.-smoothstep(.7,3.1,fwidth(stitch));
return tint*(.83+.014*dot(fade,sin(stitch)));
""",rgb,c=a,tint=col,uv=coords),'BASE_COLOR')
# Use a curved iris plane. The clerestory reflection drifts with view
# angle and attenuates at the lid, and the iris stays readable in shadow.
light=custom("""
if(c>.18) return tint*(c<.44 ? .205 : c<.56 ? .048 : c<.78 ? .065 : .015);
float2 xy=iris.xy;
float rr=length(xy);
float shade=saturate(.95-.39*xy.y);
float3 n=normalize(norm);
float3 v=normalize(view);
float rim=pow(1.-saturate(abs(dot(n,v))),4.);
float shift=clamp(dot(n,v)-.84,-.4,.12);
float2 center=float2(-.23+shift*.41,.315+shift*.23);
float2 p=xy-center;
float fw=min(.32,.28*length(fwidth(xy)));
float key=1.-smoothstep(.075,.17+fw,length(p*float2(.83,1.12)));
float fill=1.-smoothstep(.025,.098+fw,length(xy-float2(.34,.16)));
float strip=exp(-38.*abs(xy.y+.47+.17*xy.x*xy.x))*saturate(1.-abs(xy.x));
float reflection=(key*.87+fill*.32+.084*strip)/(1.+fw*4.);
return tint*.59*shade+float3(.78,.91,1.)*(reflection+.02*rim);
""",rgb,c=a,tint=col,iris=node('TextureCoordinate'),norm=node('PixelNormalWS'),view=node('CameraVectorWS'))
output(light,'EMISSIVE_COLOR')
end()
