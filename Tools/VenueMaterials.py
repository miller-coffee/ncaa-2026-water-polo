"""Build materials for the competition hall in AssetPrep."""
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

def custom(code,kind,**pins):
    names=[]
    for name in pins:
        p=u.CustomInput()
        p.set_editor_property('input_name',name)
        names.append(p)
    fx=node('Custom',inputs=names,code=code,output_type=getattr(u.CustomMaterialOutputType,kind))
    for name,value in pins.items():wire(value,fx,name)
    return fx

scalar='CMOT_FLOAT1'
rgb='CMOT_FLOAT3'
def surface(name):
    make(name)
    mat.set_editor_property('two_sided',True)
    return node('VertexColor')
def image(name,normal=False):
    folder=os.path.abspath(os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),'..','Art'))
    task=u.AssetImportTask()
    for k,v in dict(filename=os.path.join(folder,name+'.png'),destination_path='/Game',automated=True,replace_existing=True,save=True).items():
        task.set_editor_property(k,v)
    T.import_asset_tasks([task])
    ref=A.load_asset('/Game/'+name)
    ref.set_editor_property('never_stream',True)
    A.save_loaded_asset(ref,False)
    if normal:
        ref.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
        ref.set_editor_property('srgb',False)
        A.save_loaded_asset(ref,False)
    return node('TextureSample',texture=ref,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR)
c=surface('VenueFinish')
p=dict(tint=c,finish=[c,'A'],uv=node('TextureCoordinate'),ink=image('Circuit'))
output(custom("""
if(finish<.26) return ink;
if(finish<.46) {
 float2 q=uv*2.;
 float2 d=abs(frac(q+.5)-.5);
 float2 aa=max(.001,fwidth(q));
 float2 grout=1.-smoothstep(.002,.005+aa,d);
 float fleck=frac(52.982*frac(dot(floor(uv*317.),float2(.067,.00584))));
 float slab=frac(43758.*sin(dot(floor(q),float2(12.989,78.233))));
 return tint*(.94+.054*slab+.048*fleck-.29*max(grout.x,grout.y));
}
return tint;
""",rgb,**p),'BASE_COLOR')
output(custom("""
if(finish<.26) return ink*(.39+.10*cos(uv.y*1950.));
if(finish>.78 && finish<.9) return tint*3.8;
if(finish>.62 && finish<.76) return tint*(.57+.28*uv.y);
return tint*.038;
""",rgb,**p),'EMISSIVE_COLOR')
output(custom("return k<.26 ? .45 : k<.46 ? .32 : k<.61 ? .27 : k<.76 ? .18 : .55;",scalar,k=[c,'A']),'ROUGHNESS')
output(custom("return k>.47 && k<.61 ? .48 : .018;",scalar,k=[c,'A']),'METALLIC')
end()
surface('MatchRubber')
rubber=image('Current')
output(rubber,'BASE_COLOR')
output(image('Grip',True),'NORMAL')
output(const(.385),'ROUGHNESS')
output(const(.34),'SPECULAR')
output(op('Multiply',rubber,const(.115)),'EMISSIVE_COLOR')
end()
c=surface('EndStand')
face=node('TextureCoordinate',coordinate_index=2)
atlas=node('TextureSample',texture=A.load_asset('/Game/Swimmerdiffuse'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
wire(face,atlas,'UVs')
fabric=custom("""
if(coord.y>.48) return tone*clamp(skin*float3(1.63,2.56,3.21),.17,1.18);
float ao=.73+.25*saturate(coord.x)+.06*sin(coord.x*36.);
return tone*ao;
""",rgb,coord=face,tone=c,skin=atlas)
output(fabric,'BASE_COLOR')
output(op('Multiply',fabric,const(.17)),'EMISSIVE_COLOR')
output(const(.71),'ROUGHNESS')
output(const(.18),'SPECULAR')
# Pre-baked cheer deltas in world cm. Each fan has a separate timing seed.
output(custom("""
float phase=anim.y;
float delay=frac(phase*.317);
float rise=smoothstep(.026+.33*delay,.57+.29*delay,Beat);
float h=weight.y>.48 ? 1. : saturate(weight.x);
float wave=sin(Beat*7.+phase);
float response=saturate((Reaction-.16*delay)*1.16)*rise*(.89+.11*wave);
float sway=sin(Beat*2.6+phase)+.45*sin(Beat*4.2+phase*2.);
float3 drift=h*float3(1.6*sway,.92*sin(phase+Beat*3.3),.95*cos(phase+Beat*2.7));
return float3(xy,anim.x)*response+drift+float3(0,0,h*response*3.5*wave);
""",rgb,xy=node('TextureCoordinate'),anim=node('TextureCoordinate',coordinate_index=1),
weight=node('TextureCoordinate',coordinate_index=2),
Beat=node('ScalarParameter',parameter_name='Beat'),Reaction=node('ScalarParameter',parameter_name='Reaction')),'WORLD_POSITION_OFFSET')
end()
