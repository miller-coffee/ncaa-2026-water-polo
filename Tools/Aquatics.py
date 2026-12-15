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
def image(suffix,normal=False):
    name='Swimmer'+suffix
    if not A.does_asset_exist('/Game/'+name):
        task=u.AssetImportTask()
        folder=os.path.abspath(os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),'..','Intermediate','research'))
        for k,v in dict(filename=os.path.join(folder,name+'.png'),destination_path='/Game',automated=True,save=True).items():task.set_editor_property(k,v)
        T.import_asset_tasks([task])
    tex=A.load_asset('/Game/'+name)
    if normal:
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('srgb',False)
        A.save_loaded_asset(tex,False)
    return node('TextureSample',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR)
make('ClearWater','SINGLE_LAYER_WATER')
water=node('SingleLayerWaterMaterialOutput')
names=E.get_material_expression_input_names(water)
print('AQUATIC water inputs '+str(names))
for i,v in enumerate([(.00026,.00069,.00103),(.0080,.00164,.00081),.12,(1.,1.,1.)]):wire(const(v),water,names[i])
col=node('VertexColor')
# R/G encode the current free surface gradient, B is entrained air.
# Shape the bubbles per pixel so the grid doesn't show through at water level.
def effect(text,kind):
    pins=[]
    for name in ['Field','PoolXY','Seconds']:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    fx=node('Custom',inputs=pins,code=text,output_type=getattr(u.CustomMaterialOutputType,kind))
    wire(col,fx,'Field')
    wire(node('TextureCoordinate'),fx,'PoolXY')
    wire(node('Time'),fx,'Seconds')
    return fx
froth=effect("""
float2 p=PoolXY.xy;
float t=Seconds;
float2 s=Field.rg*2.-1.;
p+=.029*s+.014*float2(sin(p.y*33.-1.8*t),sin(p.x*28.+t));
float2 offset=sin(p*float2(43.,57.)+p.yx*float2(-27.,31.)+t*.91);
offset+=.61*cos(p.yx*float2(97.,77.)-p*33.-t*.65+offset*.86);
float2 a=p*float2(94.,113.)+offset*2.15;
float coarse=sin(a.x+a.y*.27-t*.95)*cos(a.y-a.x*.31+t*.8);
float grit=sin(a.x*2.3-a.y*.57+t*.76)*sin(a.y*1.67+a.x*.92);
float2 cell=frac((p+.004*grit)*72.)-.5;
float rim=1.-smoothstep(.02,.16,abs(length(cell)-.28));
float amount=Field.b*(.79+.41*coarse+.29*grit+.46*rim);
return .024+.91*smoothstep(.094,1.04,amount)+.045*Field.b;
""",'CMOT_FLOAT1')
output(froth,'OPACITY')
output(op('Add',const((.016,.119,.163)),op('Multiply',froth,const((.83,.83,.81)))),'BASE_COLOR')
mat.set_editor_property('refraction_method',u.RefractionMode.RM_PIXEL_NORMAL_OFFSET)
output(const(1.048),'REFRACTION')
micro=effect("""
float2 p=PoolXY.xy;
float t=Seconds;
float2 slope=Field.rg*2.-1.;
float rush=saturate(length(slope)*2.6+Field.b);
float a=sin(p.x*12.7+p.y*6.6+t*3.1);
float b=cos(p.y*19.1-p.x*8.9-t*4.5+.92*a);
float2 h=sin(p*float2(41,29)+p.yx*17.-t*5.2+1.63*b);
float2 ripples=(.018+.047*rush)*h+(.032+.060*rush)*float2(a,b);
return normalize(float3(ripples-.39*slope,1.));
""",'CMOT_FLOAT3')
output(micro,'NORMAL')
# Broken reflections from the high strip lights and clerestory glazing.
ports=[]
for p in ['Nrm','ViewDir','Coord','Clock']:
    inp=u.CustomInput()
    inp.set_editor_property('input_name',p)
    ports.append(inp)
shine=node('Custom',inputs=ports,code="""
float2 uv=Coord.xy;
float2 ripple=sin(uv*float2(38.,31.)+uv.yx*7.+Clock*float2(4.,-5.))*.018;
float3 N=normalize(Nrm+float3(ripple,0));
float3 ray=reflect(-ViewDir,N);
float2 roof=uv+ray.xy*10./max(.19,ray.z);
float2 strip=abs(frac(roof*float2(.154,.217))-.5);
float band=(1.-smoothstep(.014,.064,strip.x))*(1.-smoothstep(.32,.49,strip.y));
float horizon=pow(1.-saturate(dot(ViewDir,N)),3.);
float gleam=pow(saturate(dot(ray,normalize(float3(.32,-.28,.82)))),165.);
return float3(.39,.85,1.)*(.004+.056*horizon+(.071+.11*horizon)*band+.21*gleam);
""",output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
for key,n in zip(['Nrm','ViewDir','Coord','Clock'],[node('PixelNormalWS'),node('CameraVectorWS'),node('TextureCoordinate'),node('Time')]):wire(n,shine,key)
output(shine,'EMISSIVE_COLOR')
output(op('Add',const(.115),op('Multiply',froth,const(.37))),'ROUGHNESS');output(const(.36),'SPECULAR')
end()
make('Porcelain')
# Calibrated in metres. Only the floor uses this material.
time=node('Time')
uv=node('TextureCoordinate')
xy=u.CustomInput()
xy.set_editor_property('input_name','pool')
tm=u.CustomInput()
tm.set_editor_property('input_name','seconds')
code="""
float2 cell=abs(frac(pool*4.0+.5)-.5);
float jointMask=smoothstep(.002,.017,min(cell.x,cell.y));
float2 p=pool*4.24;
float t=seconds*.76;
p+=.34*sin(p.yx*1.73+t)+.26*cos(p*2.43-t);
float3 q=float3(p.x,p.y,p.x+p.y);
float3 a=sin(q+float3(1,-.88,.65)*t);
float3 b=cos(float3(p.y-p.x,p.x*.56+p.y,p.y*.84-p.x*1.31)*1.65+t*.78);
float f=abs(dot(a,b))+.08*abs(a.z);
return (.87+.13*jointMask)*(.94+.075*a.x+.048*b.y+.62*exp(-f*11.));
"""
caustic=node('Custom',inputs=[xy,tm],code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT1)
wire(uv,caustic,'pool');wire(time,caustic,'seconds')
output(op('Multiply',node('VertexColor'),caustic),'BASE_COLOR')
output(const(.61),'ROUGHNESS')
end()
make('Dermis','SUBSURFACE')
tint=node('VertexColor')
diff=image('diffuse')
n=image('NRM',True)
s=image('SPEC')
alb=op('Multiply',op('Multiply',diff,tint),const(1.08))
output(alb,'BASE_COLOR')
output(op('Multiply',alb,const((.37,.15,.098))),'SUBSURFACE_COLOR')
output(const(.82),'OPACITY')
output(op('Add',const(.215),op('Multiply',[s,'R'],const(.19))),'SPECULAR')
output(op('Subtract',const(.60),op('Multiply',[s,'R'],const(.27))),'ROUGHNESS')
output(op('Multiply',n,const((.47,.47,1.))),'NORMAL')
end()
