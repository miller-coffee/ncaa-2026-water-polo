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

# The skin rig for home 4 has its own material. The roster shader stays intact.
make('FourSkin','SUBSURFACE')
folder=os.path.abspath(os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),'..','Art'))
task=u.AssetImportTask()
for k,v in dict(filename=os.path.join(folder,'FourSurface.png'),destination_path='/Game',automated=True,replace_existing=True,save=True).items():
    task.set_editor_property(k,v)
T.import_asset_tasks([task])
tex=A.load_asset('/Game/FourSurface')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
tex.set_editor_property('srgb',False)
A.save_loaded_asset(tex,False)
wet=node('TextureSample',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
wire(op('Multiply',node('TextureCoordinate'),const(11.5)),wet,'UVs')
diff=image('diffuse')
normal=image('NRM',True)
spec=image('SPEC')
def mul(a,b):return op('Multiply',a,b)
def add(a,b):return op('Add',a,b)
tint=node('VertexColor')
tone=add(const(.795),mul([wet,'A'],const(.36)))
# The second UV set is a non-mirrored projection of the original face.
# UV2 carries the evaluated expression. Other body regions have zero mask.
folder=os.path.abspath(os.path.join(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()),'..','Art'))
task=u.AssetImportTask()
for k,v in dict(filename=os.path.join(folder,'FourComplexion.png'),destination_path='/Game',automated=True,replace_existing=True,save=True).items():
    task.set_editor_property(k,v)
T.import_asset_tasks([task])
tex=A.load_asset('/Game/FourComplexion')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
tex.set_editor_property('srgb',False)
A.save_loaded_asset(tex,False)
micro=node('TextureSample',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
task=u.AssetImportTask()
for k,v in dict(filename=os.path.join(folder,'FourChest.png'),destination_path='/Game',automated=True,replace_existing=True,save=True).items():
    task.set_editor_property(k,v)
T.import_asset_tasks([task])
tex=A.load_asset('/Game/FourChest')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
tex.set_editor_property('srgb',False)
A.save_loaded_asset(tex,False)
chest=node('TextureSample',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
baseUV=node('TextureCoordinate')
faceUV=node('TextureCoordinate',coordinate_index=1)
express=node('TextureCoordinate',coordinate_index=2)
wire(faceUV,micro,'UVs')
# The next tile is projected over the sternum, in rest space.
wire(faceUV,chest,'UVs')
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
mask=[tint,'A']
skin=mul(mul(diff,tint),tone)
common="""
float2 mm=coord*float2(180.,-210.)+float2(-90.,880.);
float w=abs(mm.x), z=mm.y;
float lips=exp(-pow(abs(z-749.-1.5*exp(-pow(abs(w-7.)*.2,2.)))*.122,2.))*(1.-smoothstep(20.,29.,w));
float compression=saturate(pose.x);
float openJaw=saturate(pose.y);
float pressure=lerp(compression,openJaw,.3);
float groove=(detail.g-.5)*(.34+.66*pressure);
float orbit=exp(-pow(abs(w-32.)/18.,2.)-pow(abs(z-815.)/11.,2.));
float ala=exp(-pow(abs(w-10.)/9.,2.)-pow(abs(z-777.)/9.,2.));
float cheek=exp(-pow(abs(w-44.)/21.,2.)-pow(abs(z-792.)/17.,2.));
float thin=facial*saturate(.45*orbit+.65*ala+.33*lips+.23*cheek);
float fur=step(1.001,coord.y)*fiber.r;
float tuck=exp(-pow(abs(w-25.)/4.6,2.)-pow(abs(z-749.-.035*mm.x)/3.3,2.));
"""
fields=dict(coord=faceUV,detail=micro,pose=express,facial=mask,fiber=chest)
alb=custom(common+"""
float pigment=clamp(1.+(detail.r-.51)*.96,.34,1.28);
float blood=(detail.b-.27)*(.82+.46*pressure);
float3 hue=float3(1.+.09*blood,1.-.26*blood,1.-.18*blood);
float3 faceSkin=albedo*hue*lerp(float3(.9,.97,1.04),float3(1.,.99,.98),saturate(pigment));
faceSkin*=pigment*(1.-.51*groove);
faceSkin*=lerp(float3(1,1,1),float3(.957,1.055,1.135),lips);
faceSkin*=1.-tuck*(.09+.16*pressure);
faceSkin*=lerp(float3(1,1,1),float3(.95,.937,.99),orbit);
return lerp(albedo*(1.-.84*fur),faceSkin,facial);
""",rgb,albedo=skin,**fields)
output(alb,'BASE_COLOR')
# Region-dependent red light transport through thinner tissue. Keep the
# chin and bony planes denser, and preserve high-frequency wet highlights.
output(custom(common+"""
float3 scatter=lerp(float3(.65,.285,.193),float3(1.12,.446,.302),saturate(.19*facial+thin));
return albedo*scatter;
""",rgb,albedo=alb,**fields),'SUBSURFACE_COLOR')
output(custom(common+"""
return clamp(.67-.142*facial-.30*thin+.14*tuck*facial+.12*fur,.23,.82);
""",scalar,**fields),'OPACITY')
output(add(const(.266),mul([spec,'R'],const(.154))),'SPECULAR')
baseRough=add([wet,'B'],op('Subtract',const(.076),mul([spec,'R'],const(.135))))
output(custom(common+"""
float sweat=smoothstep(.57,.83,film);
float dry=smoothstep(0.,.22,.51-detail.r);
float faceRough=clamp(.445+.092*dry-.138*lips-.225*sweat+.38*(r-.42)+.04*groove,.185,.58);
return lerp(r+.14*fur,faceRough+.042*orbit+.072*tuck,facial);
""",scalar,r=baseRough,film=[micro,'A'],**fields),'ROUGHNESS')
detail=mul(op('Subtract',wet,const((.5,.5,0.))),const((1.8,1.8,0.)))
output(custom(common+"""
// Convert the height differential to the same tangent frame as the baked normals.
float h=facial*((film-.5)*(.66+1.95*smoothstep(.565,.79,film))-.52*groove)+.19*fur;
float2 ax=ddx(uv)*2048.,ay=ddy(uv)*2048.;
float d=ax.x*ay.y-ax.y*ay.x;
float2 slope=float2(ay.y*ddx(h)-ax.y*ddy(h),ax.x*ddy(h)-ay.x*ddx(h))*d/(d*d+.17);
float3 n=normalTex*float3(.76,.76,1.)+microSlope;
n.xy*=lerp(1.,.66,facial);
n.xy-=clamp(slope,-.52,.52);
return normalize(n);
""",rgb,film=[micro,'A'],uv=baseUV,normalTex=normal,microSlope=detail,**fields),'NORMAL')
output(mul(alb,const((.051,.065,.087))),'EMISSIVE_COLOR')
end()
