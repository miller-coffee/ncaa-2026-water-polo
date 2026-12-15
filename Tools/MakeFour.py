"""Author the original home #4 in Blender. Run from the Unreal project root."""
import sys, math, json
from pathlib import Path
sys.path.insert(0,str(Path('Tools').resolve()))
sys.dont_write_bytecode=True
import bpy
from mathutils import Vector, Matrix, Quaternion
from mathutils.bvhtree import BVHTree
import numpy as np
from BakeAthlete import quads, xyz, weights, motion, clean_tex, root, knuckle, sculpt, channel
from math import pi,sin,cos,sqrt
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.fps=30
scene.unit_settings.system='METRIC'
bpy.context.preferences.filepaths.save_version=0
rng=np.random.default_rng(676)
V=Vector
def unit(x):return V(x).normalized()
def rx(a):return Matrix.Rotation(a,3,'X')
def ry(a):return Matrix.Rotation(a,3,'Y')
def rz(a):return Matrix.Rotation(a,3,'Z')
def sat(x):return max(0.,min(1.,x))
def ease(x):
    x=sat(x)
    return x*x*(3.-2.*x)
def g(a,b,width):return np.exp(-((a-b)/width)**2)
def clip(a):return np.clip(a,0,1)
def rgb(h):return np.array([((h>>n&255)/255.)**2.2 for n in (16,8,0)])
def object_mesh(name,points,faces):
    data=bpy.data.meshes.new(name)
    data.from_pydata(points,[],faces)
    data.update()
    obj=bpy.data.objects.new(name,data)
    scene.collection.objects.link(obj)
    data.polygons.foreach_set('use_smooth',np.ones(len(faces),bool))
    return obj
def attribute(obj,name,arr):
    a=obj.data.attributes.new(name,'FLOAT','POINT')
    a.data.foreach_set('value',np.array(arr,dtype=np.float32).ravel())
def colors(obj,arr):
    a=obj.data.color_attributes.new('Pigment','FLOAT_COLOR','POINT')
    a.data.foreach_set('color',np.column_stack([arr,np.ones(len(arr))]).astype('f').ravel())
def material(name,kind,rough,base=None):
    mat=bpy.data.materials.new(name)
    mat['surface']=kind
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    wire=mat.node_tree.links.new
    bs=nodes.get("Principled BSDF")
    bs.inputs["Roughness"].default_value=rough
    bs.inputs["Coat Weight"].default_value=.076 if kind!=2 else .04
    bs.inputs["Coat Roughness"].default_value=.19
    attr=nodes.new('ShaderNodeVertexColor');attr.layer_name='Pigment';attr.location=(-920,280)
    if kind==0:
        bs.inputs["Subsurface Weight"].default_value=.073
        bs.inputs["Subsurface Scale"].default_value=.011
        def texture(tag,y):
            n=nodes.new("ShaderNodeTexImage")
            n.location=(-925,y)
            n.image=bpy.data.images.load(str((root/('Swimmer'+tag+'.png')).resolve()))
            if tag!='diffuse':n.image.colorspace_settings.name='Non-Color'
            n.image.pack()
            return n.outputs[0]
        mul=nodes.new('ShaderNodeMixRGB');mul.blend_type='MULTIPLY';mul.location=(-420,300);mul.inputs[0].default_value=1
        wire(attr.outputs[0],mul.inputs[1]);wire(texture("diffuse",0),mul.inputs[2])
        # Packed tangent slopes, roughness and pigmentation shared with FourSkin in UE.
        bs.inputs["Subsurface Weight"].default_value=.32
        bs.inputs["Subsurface Scale"].default_value=.0044
        bs.inputs["Subsurface Radius"].default_value=(1.,.39,.205)
        bs.inputs["Coat Weight"].default_value=.082
        bs.inputs["Coat Roughness"].default_value=.25
        uv=nodes.new('ShaderNodeTexCoord');uv.location=(-1550,550)
        scale=nodes.new('ShaderNodeVectorMath');scale.operation='SCALE';scale.location=(-1330,560)
        scale.inputs['Scale'].default_value=11.5;wire(uv.outputs['UV'],scale.inputs[0])
        wet=nodes.new('ShaderNodeTexImage');wet.location=(-1070,640)
        wet.image=bpy.data.images.load(str(Path("Art/FourSurface.png").resolve()))
        wet.image.colorspace_settings.name='Non-Color';wet.image.alpha_mode='CHANNEL_PACKED'
        wet.image.pack();wire(scale.outputs[0],wet.inputs[0])
        tone=nodes.new('ShaderNodeMath');tone.operation='MULTIPLY_ADD';tone.location=(-695,640)
        tone.inputs[1].default_value=.36;tone.inputs[2].default_value=.795
        wire(wet.outputs[1],tone.inputs[0])
        tint=nodes.new('ShaderNodeMixRGB');tint.blend_type='MULTIPLY';tint.location=(-220,480);tint.inputs[0].default_value=1.
        wire(mul.outputs[0],tint.inputs[1]);wire(tone.outputs[0],tint.inputs[2]);wire(tint.outputs[0],bs.inputs['Base Color'])
        sep=nodes.new('ShaderNodeSeparateColor');sep.location=(-740,380);wire(wet.outputs[0],sep.inputs[0])
        rough=nodes.new('ShaderNodeMath');rough.operation='MULTIPLY_ADD';rough.location=(-360,-430)
        rough.inputs[1].default_value=-.135;rough.inputs[2].default_value=.076
        wire(texture('SPEC',-640),rough.inputs[0])
        comb=nodes.new('ShaderNodeMath');comb.operation='ADD';comb.location=(-165,-380)
        wire(rough.outputs[0],comb.inputs[0]);wire(sep.outputs[2],comb.inputs[1]);wire(comb.outputs[0],bs.inputs['Roughness'])
        micro=nodes.new('ShaderNodeVectorMath');micro.operation='MULTIPLY_ADD';micro.location=(-610,95)
        micro.inputs[1].default_value=(.90,-.90,0);micro.inputs[2].default_value=(-.45,.45,0)
        wire(wet.outputs[0],micro.inputs[0])
        combine=nodes.new('ShaderNodeVectorMath');combine.operation='ADD';combine.location=(-384,-84)
        wire(texture('NRM',-320),combine.inputs[0]);wire(micro.outputs[0],combine.inputs[1])
        nrm=nodes.new("ShaderNodeNormalMap");nrm.location=(-190,-150);nrm.inputs['Strength'].default_value=.85
        wire(combine.outputs[0],nrm.inputs['Color']);wire(nrm.outputs[0],bs.inputs['Normal'])
        wire(nrm.outputs[0],bs.inputs['Coat Normal'])
        # Hero projection. A separate UV prevents mirrored follicles at
        # the nose and keeps the fold map locked to the moving cheek.
        global pressureNode
        faceCoords=nodes.new('ShaderNodeUVMap');faceCoords.uv_map="Face";faceCoords.location=(-1540,1420)
        atlas=nodes.new('ShaderNodeTexImage');atlas.location=(-1300,1420)
        atlas.image=bpy.data.images.load(str(Path("Art/FourComplexion.png").resolve()))
        atlas.image.colorspace_settings.name="Non-Color";atlas.image.alpha_mode="CHANNEL_PACKED";atlas.image.pack()
        wire(faceCoords.outputs[0],atlas.inputs[0])
        attention=nodes.new('ShaderNodeAttribute');attention.attribute_name='FaceMask';attention.location=(-1020,1670)
        sepFace=nodes.new('ShaderNodeSeparateColor');sepFace.location=(-1030,1370)
        wire(atlas.outputs[0],sepFace.inputs[0])
        pressureNode=nodes.new('ShaderNodeValue');pressureNode.location=(-1010,910)
        pressureNode.label='Cheek tension'
        def calc(kind,a,b,x,y):
            mathNode=nodes.new('ShaderNodeMath');mathNode.location=(x,y);mathNode.operation=kind
            for i,value in enumerate((a,b)):
                if isinstance(value,float):mathNode.inputs[i].default_value=value
                else:wire(value,mathNode.inputs[i])
            return mathNode.outputs[0]
        groove=calc('SUBTRACT',sepFace.outputs[1],.5,-800,1230)
        groove=calc('MULTIPLY',groove,pressureNode.outputs[0],-610,1160)
        density=calc('ADD',sepFace.outputs[0],.49,-798,1450)
        density=calc('SUBTRACT',density,calc('MULTIPLY',groove,.51,-408,1160),-182,1340)
        color=nodes.new('ShaderNodeMixRGB');color.location=(46,970);color.blend_type='MULTIPLY'
        wire(attention.outputs['Fac'],color.inputs[0]);wire(tint.outputs[0],color.inputs[1])
        wire(density,color.inputs[2]);wire(color.outputs[0],bs.inputs['Base Color'])
        chest=nodes.new('ShaderNodeTexImage');chest.location=(-904,2170)
        chest.image=bpy.data.images.load(str(Path("Art/FourChest.png").resolve()))
        chest.image.colorspace_settings.name='Non-Color';chest.image.alpha_mode="CHANNEL_PACKED";chest.image.pack()
        wire(faceCoords.outputs[0],chest.inputs[0])
        xyzNode=nodes.new('ShaderNodeSeparateXYZ');xyzNode.location=(-1210,1890)
        wire(faceCoords.outputs[0],xyzNode.inputs[0])
        channels=nodes.new('ShaderNodeSeparateColor');channels.location=(-544,2110)
        wire(chest.outputs[0],channels.inputs[0])
        strands=calc('MULTIPLY',calc('LESS_THAN',xyzNode.outputs[1],-.001,-533,1800),channels.outputs[0],-316,1970)
        fur=nodes.new('ShaderNodeMixRGB');fur.location=(283,1490)
        wire(strands,fur.inputs[0]);wire(color.outputs[0],fur.inputs[1])
        fur.inputs[2].default_value=(.039,.018,.012,1.)
        wire(fur.outputs[0],bs.inputs['Base Color'])
        fine=nodes.new('ShaderNodeBump');fine.location=(215,-32)
        fine.inputs['Distance'].default_value=.00029
        wire(attention.outputs['Fac'],fine.inputs['Strength'])
        wire(calc('SUBTRACT',atlas.outputs[1],groove,-158,776),fine.inputs['Height'])
        wire(nrm.outputs[0],fine.inputs['Normal'])
        wire(fine.outputs[0],bs.inputs['Normal']);wire(fine.outputs[0],bs.inputs['Coat Normal'])
        bs.location=(486,430);nodes.get("Material Output").location=(876,430)
        mat.diffuse_color=(.56,.3,.175,1)
    elif base is not None:
        mat.diffuse_color=(*rgb(base),1)
        bs.inputs['Base Color'].default_value=mat.diffuse_color
    else:wire(attr.outputs[0],bs.inputs['Base Color'])
    return mat
# The neutral MPFB cage is in metres, facing +X with Z up.
v=xyz.copy()
for n,w in [('head-square',.28),('chin-width-incr',.30),('chin-prominent-incr',.31),
            ('r-cheek-bones-incr',.5),('l-cheek-bones-incr',.46),('nose-width3-incr',.14),
            ('mouth-scale-horiz-incr',.24),('torso-muscle-dorsi-incr',.1),('torso-muscle-pectoral-incr',.13)]:
    sculpt(v,n,w)
p=v[:,[2,0,1]]*.1
x,y,z=p.T.copy()
w=abs(y)
# Rib cage, costal margin, clavicles, serratus, pectoral insertions and abdominal wall.
front=clip((x-.04)/.07)*clip((.208-w)/.043)
relief=.011*g(z,.493,.067)*g(w,.085,.071)-.006*g(w,0,.014)*g(z,.48,.129)
relief-=.0047*g(z,.431+.019*(w/.16)**2,.012)*g(w,.082,.08)
relief+=.0046*g(z,.569+.077*w,.012)*g(w,.094,.082)
relief-=.006*g(z,.59,.033)*g(w,.032,.03)
for j in range(3):
    relief+=.005*g(w,.044,.036)*g(z,.401-j*.058-.11*w,.029)
    relief+=.0035*g(w,.116,.029)*g(z,.374-j*.029+.42*(w-.104),.012)
relief-=.0032*g(w,.002,.008)*g(z,.315,.103)
p[:,0]+=front*relief
p[:,1]*=1+.054*g(z,.421,.094)*g(w,.161,.043)+.041*g(z,.27,.098)*g(w,.131,.044)
p[:,0]-=clip(-x/.07)*(.009*g(w,.085,.064)*g(z,.512,.1)-.005*g(w,0,.019)*g(z,.46,.15))
# More volume where the deltoid wraps into the upper arm. Keep elbow and wrist landmarks fixed.
for s in (-1,1):
    for origin,end,radius in [([.019,s*.2,.577],[.017,s*.367,.385],.18),([.017,s*.367,.385],[.211,s*.503,.255],.115)]:
        d=np.subtract(end,origin);u=np.clip((p-origin)@d/(d@d),0,1)
        radial=(p-origin)-np.outer(u,d)
        coeff=clip(2.3-np.linalg.norm(radial,axis=1)/.057)*clip((w-.123)/.057)*clip(y*s*100)
        p+=radial*(coeff*radius*g(u,.37,.48))[:,None]
# Deltoid contour above the biceps, deltopectoral groove, and triceps belly.
xx,yy,zz=p.T.copy()
ww=abs(yy)
cap=g(ww,.223,.064)*g(zz,.576-.52*(ww-.222),.067)
outer=clip((ww-.186)/.068)
p[:,0]+=.008*cap*np.tanh((xx-.016)/.038)
p[:,1]+=.009*cap*outer*np.sign(yy)
p[:,2]+=.006*cap*clip((zz-.519)/.066)
p[:,0]-=.005*g(ww,.152+.61*(.548-zz),.015)*g(zz,.539,.055)*clip((xx-.045)/.044)
p[:,0]+=.009*g(ww,.271,.071)*g(zz,.464,.061)*np.tanh((xx-.016)/.034)
# Facial planes. Preserve the high-density loops at the eye and mouth openings.
skinface=clip((x-.056)/.053)
p[:,0]+=skinface*(.0036*g(z,.786,.022)*g(w,.044,.023)-.0034*g(z,.759,.015)*g(w,.05,.015)
                 +.002*g(w,.01,.013)*g(z,.773,.021)+.0022*g(z,.722,.017)*g(w,0,.032))
p[:,1]+=.0027*g(z,.773,.027)*g(w,0,.018)*skinface
p[:,2]+=.0019*g(z,.747,.017)*g(y,.027,.014)*skinface
# Vermilion volume, Cupid's bow, philtrum and the mentolabial crease.
oralFace=clip((x-.136)/.021)
p[:,0]+=oralFace*(.0012*g(z,.743,.0039)*g(w,0,.017)
    +.00076*g(z,.754,.0031)*g(w,.008,.009)-.00134*g(z,.733,.0038)*g(w,0,.018)
    +.00083*g(w,.005,.0026)*g(z,.765,.007)-.00062*g(w,0,.0028)*g(z,.764,.006))
p[:,2]+=oralFace*(.00058*g(w,.006,.004)-.00032*g(w,0,.003))*g(z,.754,.005)
# Keep the moving lid margins on the cornea. Carve the sulcus above
# them, roll the lower lid over the globe and blend into the cheek.
socket=skinface*g(w,.032,.018)
sulcus=.8258-.014*1000*(w-.033)**2+.017*y
rimZ=.804+.012*1000*(w-.034)**2
p[:,0]+=socket*(.00216*g(z,.831,.0048)-.00195*g(z,sulcus,.00254)
                 +.00126*g(z,rimZ+.0045,.0026)-.00165*g(z,rimZ,.00268))
p[:,0]-=.0012*skinface*g(w,.018,.006)*g(z,.812,.008)
# Taper into the commissure and preserve a little volume in the lower lip.
pocket=skinface*g(w,.025,.005)*g(z,.749+.035*y,.0046)
p[:,0]+=-.00203*pocket+.00125*skinface*g(w,.03,.005)*g(z,.742,.006)
p[:,2]+=.00062*pocket
idx,reverse=np.unique(quads[:,:,0],return_inverse=True)
faces=reverse.reshape(-1,4)
verts=p[idx]
q=verts[faces].mean(1)
surf=np.zeros(len(faces),'i')
# Competition jammers fully enclose the pelvis with a broad, contrasting side panel.
suit=(q[:,2]<.201)&(q[:,2]>-.175)&(abs(q[:,1])<.295)
surf[suit]=2
surf[suit & (abs(q[:,1])>.171)]=3
surf[q[:,2]>.79+.472*q[:,0]-.122*abs(q[:,1])]=1
def rim(mask):
    return np.intersect1d(faces[mask],faces[~mask])
edge=rim(surf==1)
a,b,c=verts[edge].T
verts[edge,2]+=(.791+.472*a-.122*abs(b)-c)*np.maximum(.8,clip((a-.063)/.046))*.91
# Relax the elastic edges, while keeping the cap and shorts sewn to the skin.
for band,h in ((rim(suit),.205),):
    verts[band,2]=np.where(verts[band,2]>.05,h,-.17)
covered=np.unique(faces[suit])
centre=np.array([.023,0,.05])
verts[covered,0]=.023+(verts[covered,0]-.023)*1.043
verts[covered,1]*=1.03
shell=np.unique(faces[surf==1])
verts[shell]+=(verts[shell]-[.05,0,.795])*.036
verts[shell,0]+=.0013*np.sin(161*verts[shell,1]+24*verts[shell,2])*g(verts[shell,2],.866,.043)
body=object_mesh("04 • Competition body",verts,faces)
body.data.uv_layers.new(name="Skin")
skinUV=clean_tex[quads[:,:,1]].copy()
# The clean orbital side has a small painted cut above the lip. Use the
# opposite side of the symmetry line for the mouth's UV island. Split
# on quad boundaries to avoid stretching UVs across the mark.
u0,v0=(skinUV.mean(1)*2048).T
lipPatch=(u0>1807)&(u0<1872)&(abs(v0-1058.5)<46)
skinUV[lipPatch,:,1]=2.*1058.5/2048.-skinUV[lipPatch,:,1]
body.data.uv_layers.active.data.foreach_set('uv',(skinUV*[1,-1]+[0,1]).astype('f').ravel())
faceLayer=body.data.uv_layers.new(name="Face")
uvface=np.column_stack((np.clip(.5+verts[:,1]/.18,0.,1.), np.clip(1.-(.88-verts[:,2])/.21,0.,1.)))
# Tile below face UV holds the sternum in a separate projection.
# Keep UV1 continuous where the chest meets the bare shoulders. Splitting
# the mesh there would also split Unreal's computed shading normals.
thorax=(verts[:,0]>.026)&(verts[:,2]<.639)&(verts[:,2]>.15)&(abs(verts[:,1])<.194)
uvface[thorax,0]=clip(.5+verts[thorax,1]/.4)
uvface[thorax,1]=-clip((.64-verts[thorax,2])/.48)
faceLayer.data.foreach_set('uv',uvface[faces].astype('f').ravel())
body.data.uv_layers.active_index=0
body.data.uv_layers[0].active_render=True
attribute(body,'FaceMask',clip((verts[:,0]-.051)/.053)*clip((verts[:,2]-.675)/.036)*clip((.867-verts[:,2])/.023)*clip((.075-abs(verts[:,1]))/.016))
dermis=material('Skin • Pool light',0,.44)
team=material('Cap • Team colour',1,.38,0x1976c9)
navy=material('Jammers • Midnight',2,.48,0x0d2036)
panel=material('Jammers • Team inset',1,.43,0x1976c9)
detail=material('Equipment • Satin',3,.41)
for mat in [dermis,team,navy,panel]:body.data.materials.append(mat)
body.data.polygons.foreach_set('material_index',surf)
# Slight cool stubble along the mandible and warmer circulation over cheekbones.
x,y,z=verts.T;w=abs(y)
face=clip((x-.021)/.072)
beard=face*clip((z-.677)/.027)*clip((.755+.042*clip((w-.024)/.037)-z)/.018)
beard*=1-clip((.028-w)/.007)*clip((z-.725)/.016)
beard+=face*.63*g(z,.761,.0048)*g(w,.014,.014)
flush=face*g(z,.79,.027)*g(w,.046,.018)
shade=np.tile([.653,.568,.52],(len(idx),1))
shade*=1.-beard[:,None]*rng.uniform( .21,.31,(len(idx),1))*[1,.83,.69]
shade*=1.+flush[:,None]*[.067,-.05,-.042]
shade*=1.+(g(z,.805,.017)*g(w,.032,.021)*face)[:,None]*.049
shade*=1.-(g(z,.811,.008)*g(w,.019,.006)*face)[:,None]*[.088,.12,.088]
shade*=1.-(g(z,.49,.103)*g(w,0,.019)*front[idx])[:,None]*.08
# Warmer sun-exposed skin, subtle capillary colour at the elbows and nose.
sun=clip((z-.395)/.152)*clip((.695-z)/.075)+.58*g(z,.39,.092)*clip((w-.224)/.09)
shade*=1.-sun[:,None]*[.043,.096,.126]
red=face*g(w,.016,.022)*g(z,.777,.013)+g(w,.355,.042)*g(z,.39,.045)
shade*=1.+red[:,None]*[.019,-.076,-.069]
shade*=1.-(g(w,.153,.035)*g(z,.496,.047)*clip((.07-x)/.063))[:,None]*.17
shade*=1.-(face*g(z,.831,.008)*g(w,.035,.031))[:,None]*[.16,.20,.22]
# Blood tone at the lip border, beard shadow, and diffuse brow roots.
lipTint=face*g(z,.748+.0018*g(w,.007,.005),.009)*clip((.03-w)/.009)
shade*=1.-lipTint[:,None]*[.175,.04,-.045]
browRoot=face*g(z,.832+.0043*np.sin(np.pi*(w-.013)/.044),.00355)*clip((w-.009)/.01)*clip((.059-w)/.01)
shade*=1.-browRoot[:,None]*[.78,.84,.85]
shade*=1.-(.24*face*g(z,.732,.0045)*g(w,0,.019))[:,None]
shade*=1.-(.24*face*g(z,.772,.0029)*g(w,.0085,.004))[:,None]
shade*=1.-(.14*face*g(z,.791,.008)*g(w,.049,.018))[:,None]
shade*=1.-(face*g(z,.718,.017)*g(w,.015,.036))[:,None]*[.075,.054,.023]
shade*=1.-(face*g(z,.823,.003)*g(w,.033,.013))[:,None]*[.24,.29,.27]
colors(body,shade)
# Facial actions are additive and independently editable in the shape editor.
m=motion[idx];masks={}
def shape(obj,name,delta):
    if not obj.data.shape_keys: obj.shape_key_add(name="Basis")
    key=obj.shape_key_add(name=name,from_mix=False)
    base=np.empty(len(key.data)*3,'f')
    obj.data.shape_keys.key_blocks[0].data.foreach_get("co",base)
    key.data.foreach_set('co',(base+np.asarray(delta,'f').ravel()).astype('f'))
    masks.setdefault(name,[]).append(key)
    if obj is body:facialOffsets[name]=np.asarray(delta,'f')
facialOffsets={}
# The condyle rotates and translates forward slightly under load. A second
# corrective puts the jaw back on its arc halfway between shut and open.
def hinge(P,amt=1.):
    pivot=np.array([.038,0.,.783])
    rot=np.asarray(ry(.25*amt))
    return (np.asarray(P)-pivot)@rot.T+pivot+[.0034*amt,.00048*amt,-.00065*amt]-P
def bow(P):
    return hinge(P,.5)-.5*hinge(P)
jaw=clip(m[:,0]+1.06*m[:,1])
corner=clip(m[:,3]*1.52+m[:,4]*.49)
lower=clip(m[:,1]*1.15)*clip((.752-z)/.006)
upper=m[:,2]*clip((z-.745)/.006)
oral=g(w,.023,.011)*g(z,.748,.009)*face
pad=face*g(w,.033,.012)*g(z,.754,.014)
shape(body,'Call',jaw[:,None]*hinge(verts)+np.outer(upper,[.00064,0,.00235]))
shape(body,'JawArc',jaw[:,None]*bow(verts))
shape(body,'Smile',np.column_stack((-.005*corner,.00505*corner*clip(w*106)*np.sign(y),
    .0104*corner+.0039*m[:,4]+(.00435+.00145*g(w,0,.004))*upper)))
# Separate upper lip curl, chin tension, oral seal, nostril flare, and
# corner dimpling. A smile can persist after the mandible has closed.
sideSign=np.sign(y)
wing=face*g(w,.013,.007)*g(z,.774,.008)
pull=upper*(.55+.45*g(w,.012,.01))
shape(body,'Sneer',np.column_stack((-.00095*pull+.0015*wing,
      sideSign*(.00215*wing+.00076*pull),.0031*pull+.0015*wing)))
shape(body,'Chin',np.column_stack((.0029*lower+.00195*jaw*g(z,.724,.008),-.0014*lower*sideSign,.0031*lower)))
shape(body,'Seal',np.column_stack((.0011*(lower+upper),-.00065*sideSign*(lower+upper),.0021*m[:,1]-.00105*upper)))
tuck=face*g(w,.025,.0055)*g(z,.749+.035*y,.0045)
smileFold=face*g(w,.031+.28*(.749-z),.00385)*g(z,.749,.01)
shape(body,'Dimple',np.column_stack((-.00198*pad-.00181*smileFold-.00121*tuck,
      sideSign*(.00147*pad+.00102*tuck),.00125*pad+.00135*tuck+.00072*sideSign*tuck)))
shape(body,'Stretch',np.column_stack((-.00165*lower-.00155*oral,sideSign*(.00223*oral+.00133*lower),-.0019*lower)))
shape(body,'Blink',np.column_stack((.0014*(m[:,6]+m[:,7]),w*0,.00355*m[:,7]-.00865*m[:,6])))
shape(body,'Focus',np.outer(m[:,5]*clip((.05-w)/.035),[.0007,0,-.0044]))
shape(body,'Appeal',np.outer(m[:,5]*clip((.05-w)/.035)*np.where(y>0,1,.68),[0,0,.007])-np.outer(corner,[0,0,.005]))
shape(body,'Inhale',np.column_stack((.008*front[idx]*g(z,.456,.129),.016*y*g(z,.41,.13)*clip((.2-w)/.055),.004*front[idx]*g(z,.475,.086))))
# Lift the upper cheek around the socket, crease the nose, and permit
# one corner of the mouth to lead the other in a smile.
cheek=face*g(w,.046,.023)*g(z,.791,.021)
furrow=face*g(w,.018+(.775-z)*.54,.0047)*g(z,.764,.016)
brow=m[:,5]*clip((.055-w)/.038)
shape(body,'Lift',np.column_stack((.00064*brow,0*w,.0034*brow*np.where(y>0,1.13,.77))))
shape(body,'Joy',np.column_stack((.0052*cheek-.00272*furrow-.0011*smileFold+.00124*socket[idx]*g(z,.808,.0033),.0014*cheek*np.sign(y),
    .0059*cheek+.00156*m[:,7]+.00145*m[:,2]+.00077*tuck)))
smirk=corner*clip(y/.021)
shape(body,'Smirk',np.column_stack((-.002*smirk,.004*smirk,.0034*smirk+.00127*sideSign*tuck)))
lip=face*g(z,.75,.013)*g(w,0,.036)
shape(body,'Round',np.column_stack((.0041*lip,-.27*y*lip,.0021*m[:,1])))
# Fine facial/hardware surfaces are separate from the subsurface skin material.
pts=[];polys=[];tints=[];parts=[];bind=[];deltas={name:[] for name in masks}
optics={};finishes=[]
for name in ('LookLeft','LookRight','LookUp','Tongue','TieLeft','TieRight'):deltas[name]=[]
def emit(point,tint,part=3,bone='Head',**offsets):
    pts.append(tuple(point));tints.append(tint);parts.append(part);bind.append(bone)
    for key,group in deltas.items():group.append(offsets.get(key,(0,0,0)))
    return len(pts)-1
def tile(a,b,c,d,flip=False):polys.append((a,d,c,b) if flip else (a,b,c,d))
def tube(path,r,col,part=3,sides=6,bone='Head',**delta):
    path=list(map(V,path))
    for j,c in enumerate(path):
        tangent=unit(path[min(j+1,len(path)-1)]-path[max(0,j-1)])
        perp=tangent.orthogonal().normalized() if j==0 else unit(perp-tangent*perp.dot(tangent))
        other=tangent.cross(perp)
        for k in range(sides):
            phi=k*2*pi/sides
            index=emit(c+(perp*cos(phi)+other*sin(phi))*(r[j] if isinstance(r,list) else r),col,part,bone,**delta)
            if j:
                nextid=index+1 if k<sides-1 else index-sides+1
                tile(index-sides,nextid-sides,nextid,index)
def ring(center,radius,wire,col,part=3):
    tube([V(center)+V((radius*cos(t),0,radius*sin(t))) for t in np.linspace(0,2*pi,25)],wire,col,part)
def strip(rows,flip=False):
    for top,bottom in zip(rows,rows[1:]):
        for a,b,c,d in zip(top,top[1:],bottom[1:],bottom):tile(a,b,c,d,flip)
snow=rgb(0xf4f3eb);ink=rgb(0x112539)
# Trace the cap shell in 3D, including the binding below the forehead.
numeralRanges=[]
tree=BVHTree.FromPolygons(verts,faces)
def cast(origin,d):
    hit,normal,_,_=tree.ray_cast(V(origin),V(d))
    if hit is None:raise ValueError(origin)
    return hit+normal*.001
# A rolled elastic edge follows the helmet boundary and masks the stepped UV seam.
rimPoints=verts[edge]
angles=np.arctan2(rimPoints[:,1],rimPoints[:,0]-.047)
band=[]
for a in np.linspace(0,2*pi,145):
    weights0=np.exp((np.cos(angles-a)-1)*160.)
    centre=np.average(rimPoints,axis=0,weights=weights0)
    direction=V((cos(a),sin(a),.472*cos(a)-.122*abs(sin(a))))
    band.append(cast(centre+np.array(direction)*.022,-direction))
tube(band,.0024,snow,1,8)
for s in (-1,1):
    seam=[cast((x,.034*s,1.04),(0,0,-1)) for x in np.linspace(-.038,.137,38)]
    tube(seam,.00135,rgb(0xc7ddec),1)
    firstNumeral=len(pts)
    # Number four follows the curvature of the cap.
    for a,b in [((.108,.893),(.137,.865)),((.137,.865),(.093,.865)),((.108,.893),(.108,.851))]:
        path=[]
        for t in np.linspace(0,1,12):
            xx,zz=np.array(a)*(1-t)+np.array(b)*t
            if s<0:xx=.23-xx
            xx-=.012
            path.append(cast((xx,s*.19,zz),(0,-s,0)))
        tube([p-V((0,s*.00165,0)) for p in path],.00303,snow,3,8)
    numeralRanges.append((firstNumeral,len(pts)))
    # A shallow cupped shell, sewn flange and two offset arcs of drains.
    # Work in the tilted plane of the ear. The outer lip tucks into the
    # cloth and the inside of each opening steps down into a dark liner.
    def cup(r,t,depth=0,light=1.):
        c,h=cos(t),sin(t)
        xx=.046+.035*r*c-.0045*r*h
        zz=.800+.042*r*h
        yy=.094-.013*r*r+.0026*h*r-.002*c*r+depth
        v=emit((xx,s*yy,zz),snow,1)
        optics[v]=(-2.-light,0.)
        return v
    def lip(profile):
        strip([[cup(r,t,d,b) for t in np.linspace(0,2*pi,65)] for r,d,b in profile],s<0)
    lip([(.002,-.004,.08),(.104,-.004,.09),(.104,-.0008,.34),(.125,.00012,.95),
         (.146,.00026,1.06),(.206,0,.85)])
    lip([(.465,0,.87),(.50,.00035,.99),(.568,0,.84)])
    lip([(.806,0,.88),(.845,.00053,1.05),(.877,-.0003,.69),(.886,-.00155,.40),
         (.921,-.00055,.76),(.97,.00034,1.),(1.,-.001,.87),(1.04,-.005,.64),
         (1.05,-.011,.46),(1.,-.022,.32)])
    for r0,r1,count,offset in ((.206,.465,8,.12),(.568,.806,12,.0)):
        for j in range(count):
            center=2*pi*j/count+offset
            half=pi/count
            # Connect each vent boundary to the outside of its patch.
            # Rounded corners and a wider opening below the ear.
            def loop(shrink,drop,brightness):
                result=[]
                for i in range(25):
                    a=2*pi*i/24
                    du,dv=cos(a),sin(a)
                    if shrink==0:
                        denom=max(abs(du),abs(dv))
                        du/=denom;dv/=denom
                    else:
                        du=np.sign(du)*abs(du)**.65*shrink*(.61 if count==8 else .66)
                        dv=np.sign(dv)*abs(dv)**.65*shrink*(.81 if sin(center)<-.8 else .7)
                    result.append(cup(.5*(r0+r1+dv*(r1-r0)),center+half*du,drop,brightness))
                return result
            strip([loop(0,0,.86),loop(1.08,.00028,1.03),loop(1,-.00027,.57),
                   loop(.96,-.00245,.17),loop(.9,-.0042,.065),loop(.001,-.0043,.055)],s<0)
    # A bound fabric flange covers the exposed lobe behind the tie.
    tube([(.046+.0358*cos(t)-.0045*sin(t),s*(.076+.003*sin(t)),.800+.043*sin(t))
          for t in np.linspace(0,2*pi,57)],.00125,rgb(0x17345b),3,6)
    def spline(controls):
        p=np.array([controls[0]]+controls+[controls[-1]])
        path=[]
        for a,b,c,d in zip(p,p[1:],p[2:],p[3:]):
            for t in (0.,.25,.5,.75):
                path.append(V(.5*(2*b+t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*(b-c)+d-a))))))
        return path+[V(controls[-1])]
    firstStrap=len(pts)
    def binding(controls,width,tail=False):
        path=spline(controls)
        rows=[]
        for i,pt in enumerate(path):
            axis=unit(path[min(i+1,len(path)-1)]-path[max(i-1,0)])
            # Hold the flat webbing against the mandible as it turns under it.
            k=i/(len(path)-1)
            if not i:
                across=unit(axis.cross(V((.08,s,-.22)))) if not tail else unit(axis.cross(V((1.,0.,0.))))
            else:across=unit(across-axis*axis.dot(across))
            normal=unit(axis.cross(across))
            half=width*(1.-.2*sin(k*pi)-.13*k)
            rows.append([emit(pt+across*(half*u)+normal*.00113*v,rgb(col))
                for u,v,col in [(-1,0,0x142336),(-.91,-.86,0x27436a),(-.74,-1,0x466383),(0,-1.08,0x234473),
                    (.74,-1,0x466383),(.91,-.86,0x27436a),(1,0,0x12253e),(.91,.86,0x27436a),
                    (.74,1,0x49678a),(0,1.08,0x254271),(-.74,1,0x49678a),(-.91,.86,0x27436a),(-1,0,0x142336)]])
        strip(rows)
    binding([(.06,s*.075,.773),(.069,s*.067,.755),(.079,s*.0605,.741),
             (.088,s*.053,.728),(.096,s*.043,.716),(.104,s*.030,.707),
             (.108,s*.017,.701),(.109,s*.004,.698),(.109,-s*.002,.698)],.0069)
    if s==1:
        # An asymmetric reef knot and two short tucked ends.
        binding([(.108,-.007,.698),(.112,-.004,.697),(.113,.002,.7),(.107,.006,.699)],.005,True)
        tube([(.109+.0048*cos(a),.001+.0026*cos(a),.698+.0044*sin(a))
              for a in np.linspace(0,2*pi,20)],.00255,rgb(0x253b5d),3,7)
        firstTail=len(pts)
        binding([(.109,.001,.697),(.109,.01,.693),(.105,.018,.69),(.102,.024,.684)],.00375,True)
        binding([(.106,-.002,.696),(.108,-.003,.688),(.102,-.001,.681)],.00345,True)
        for k in range(firstTail,len(pts)):
            xx,yy,zz=pts[k]
            drag=ease((.696-zz)/.016)
            deltas['TieLeft'][k]=(-.004*drag,.005*drag,.0016*drag)
            deltas['TieRight'][k]=(.003*drag,-.005*drag,-.0014*drag)
    for k in range(firstStrap,len(pts)):
        point=pts[k]
        fall=ease((.772-point[2])/.059)
        deltas['Call'][k]=tuple(hinge(np.array(point))*fall)
        deltas['JawArc'][k]=tuple(bow(np.array(point))*fall)
    # Aperture, curved lens, pigmented iris and paired catchlights. Iris
    # motion is strongest at the pole and falls off at the canthi.
    firstEye=len(pts)
    rows=[]
    for u in np.linspace(-1,1,53):
        arc=1-u*u;ey=(.033+.01345*u)*s
        line=.817+.00065*u-.00147*arc
        row=[]
        for a in np.linspace(0,1,20):
            ez=line+arc*(-.00305+.00965*a)
            dy=ey-.0324*s;dz=ez-.81785
            radius=np.hypot(dy,dz)
            pupil=radius/.00563
            color=rgb(0xab9e97)*(.34+.66*arc)
            color*=1.+np.array([.14,-.05,-.04])*g(u,-.76,.21)
            if pupil<1.:
                angle=math.atan2(dz,dy)
                rays=.91+.24*cos(angle*23+8*pupil)+.18*sin(angle*46+pupil*10)
                color=rgb(0x75583b)*rays*(.72+.29*sin(15*pupil))
                color*=1.-.72*ease((pupil-.81)/.17)
                if pupil<.50:color=rgb(0x151414)
            color*=.965-.67*a**2.4
            xx=.1463-.00425*u-.0056*u*u+.00053*sin(a*pi)*arc+.00062*g(pupil,0,.86)
            travel=g(u,0,.88)*arc
            shift=.00275*travel
            slant=(-.00425-.0112*u)*s/.01345
            step=(slant*shift,shift,0)
            point=emit((xx,ey,ez),color,Blink=(-.002*arc,0,line-ez),
                       LookLeft=step,LookRight=tuple(-v for v in step),
                       LookUp=(0,0,.00077*travel),Joy=(0,0,.0017*(1-a)*arc))
            optics[point]=(dy/.00563,dz/.00563)
            row.append(point)
        rows.append(row)
    strip(rows,s>0)
    finishes.append((firstEye,len(pts),.08))
    firstBrow=len(pts)
    # Each strand is rooted on the brow ridge, including at the temple.
    # Interpolate the underlying face keys so the hairs move with the skin.
    for j in range(171):
        t=j/170
        y0=(.0125+.044*t)*s
        arch=.8311+.0046*sin(pi*t)-.00085*t+.00048*s*sin(pi*t*1.6)
        z0=arch+rng.uniform(-.00235,.0018)*(1.-.59*t)*(.75+.25*ease(t*9))
        height=.00231*(1.-.66*t)*rng.uniform(.63,1.26)
        spread=rng.uniform(.0021,.0046)*s*(.35+t*.8)
        points=[];patch=[]
        for u0 in [0.,.47,1.]:
            yy=y0+spread*u0
            zz=z0+height*u0+.00039*sin(u0*pi)-.002*t*t*u0
            hit,normal,faceid,_=tree.ray_cast(V((.22,yy,zz)),V((-1,0,0)))
            if hit is None:break
            points.append(hit+normal*(.00029+.00023*sin(u0*pi)))
            ids=faces[faceid]
            diff=verts[ids,1:]-np.array([yy,zz])
            coeff=1./(.000001+np.square(diff).sum(axis=1))
            patch.append((ids,coeff/coeff.sum()))
        if len(points)!=3:continue
        start=len(pts)
        thickness=(1.-.43*t)*rng.uniform(.74,1.19)
        tube(points,[.000234*thickness,.000271*thickness,.000058],rgb(0x664936)*rng.uniform(.66,1.42),3,4)
        for k,(ids,c) in enumerate(patch):
            for name in ('Lift','Focus','Appeal','Blink','Joy'):
                change=c@facialOffsets[name][ids]
                for q0 in range(start+k*4,start+k*4+4):deltas[name][q0]=tuple(change)
    # Soft lash shadow on the upper lid and a narrow lower wet margin.
    for upper in [True,False]:
        rows=[]
        for u in np.linspace(-1,1,39):
            arc=1-u*u;ey=(.033+.01345*u)*s;line=.817+.00065*u-.00147*arc
            h=(.00660 if upper else -.00305)*arc
            row=[]
            for a in [0.,.5,1.]:
                offset=(a-.32)*arc*(.00139 if upper else -.00104)
                tint=rgb(0x4d382e if upper else 0xbf8771)*(.77+.30*a)
                row.append(emit((.14691-.00425*u-.0056*u*u-.00022*a,ey,line+h+offset),tint,
                           Blink=(.00007,0,-h),Joy=(0,0,(.0 if upper else .0017)*arc)))
            rows.append(row)
        strip(rows,(s>0)==upper)
    # Tapered wet lashes curve from the lash line. Their roots ride the
    # upper lid at every blink instead of sliding over the eyeball.
    lashRng=np.random.default_rng(213+s)
    for u in np.linspace(-.73,.94,37):
        u+=lashRng.uniform(-.012,.012)
        arc=1-u*u
        length=lashRng.uniform(.0016,.00345)*(.84+.28*u)
        root0=V((.14674-.00425*u-.0056*u*u,s*(.033+.01345*u),.817+.00065*u+.00513*arc))
        blinkZ=-.0066*arc
        path=[root0+V((length*t, s*(.12+.49*u)*length*t, length*(.56*t*t-.31*t))) for t in (0.,.55,1.)]
        tube(path,[.000185,.000138,.000045],rgb(0x46312a),3,3,Blink=(.00007,0,blinkZ))
    finishes.append((firstBrow,len(pts),.57))
# Upper teeth stay in the skull. Each tooth has broad contact faces,
# rounded edges, a darker neck and a translucent enamel rim.
oralStart=len(pts)
def mandible(p):
    return dict(Call=tuple(hinge(np.array(p))),JawArc=tuple(bow(np.array(p))))
# Model just the visible part of each arcade. The inner pair is broad,
# lateral incisors shorter and the canine turns away from the camera.
# Distances across the arch are projected widths, not crown diameters.
for lowerArch in (False,True):
    for side in (-1,1):
        edges=([.00002,.00545,.01095,.01552,.0185] if lowerArch else
               [.00002,.00762,.01402,.0192,.0232])
        for order,(inner,outer) in enumerate(zip(edges,edges[1:])):
            rows=[]
            for t in np.linspace(-1,1,15):
                row=[]
                for a in [0.,.04,.095,.18,.33,.53,.69,.84,1.]:
                    radius=(.00052,.00065,.00044,.00076)[order]
                    bevel=radius*t**4+.00012*t+.000092*side
                    if order==2:bevel+=.00077*abs(t+.12)
                    neck=1.-.051*(1-a)**8-.079*a**3
                    y0=side*(inner+outer+(outer-inner)*neck*t)*.5
                    dz=.00925*a-.00216+bevel+[0,.00099,.00048,.00142][order]+.000124*cos(4*order+side)
                    if lowerArch:dz=-.00366-.00635*a-bevel
                    relief=.00037*(1.-t*t)+.0003*sin(pi*a)-.00032*t**6
                    turn=abs(y0)/(.020 if lowerArch else .02365)
                    depth=.1517-.026*(1.-sqrt(1.-turn**2))+relief-.0021*lowerArch
                    p0=(depth,y0,.7487+dz)
                    # Corners turn into the shadow of the cheeks. Blend the
                    # tone down the arch rather than lighting each tooth equally.
                    light=(.25+.7*g(a,.26,.37))*(1.-.22*t**6)*(.94-.089*order)
                    light*=1.-.976*ease((turn-.602)/.377)
                    light*=1.-.42*ease((turn-.68)/.22)*a
                    tint=rgb(0xd9cbb9)*light*(.88-.28*lowerArch)
                    tint*=np.array([1.,.98+.018*g(a,0,.16),.93+.14*g(a,0,.16)])
                    row.append(emit(p0,tint,**(mandible(p0) if lowerArch else {})))
                rows.append(row)
            strip(rows,lowerArch==(side>0))
finishes.append((oralStart,len(pts),.29))
cavity=len(pts)
# A round muscular tongue behind the lower teeth. The tip lifts on the
# intake of breath while the base and lower incisors follow the jaw.
for tongue in (False,True):
    rows=[]
    for u in np.linspace(-1,1,47):
        row=[]
        for a in np.linspace(0,1,16):
            arc=1-u*u
            if tongue:
                tint=rgb(0xc06866)*(.34+.53*arc)*(.24+.77*sin(pi*a)**.68)
                tint*=1.-.26*g(u,0,.093)
                tint*=.98+.035*sin(u*153+137*a)
                p0=(.146-.013*u*u-.019*a*a,.0275*u,.739+.0138*sin(1.89*a)*(1.-.47*u*u)-.00096*g(u,0,.11))
                keys=mandible(p0)
                keys['Tongue']=(.0021*arc,0,.0049*(1.-.6*u*u)*(1.-a*.23))
                keys['Call']=tuple(np.asarray(keys['Call'])+[.0003,0,.0061*(1.-.66*u*u)])
            else:
                p0=(.114+.008*u*u*ease(a*3),(.016+.020*ease(a*2.8))*u,.721+.041*a)
                tint=rgb(0x6c3233)*(.49+.55*(1.-a))*(.55+.45*arc)
                keys=dict(Call=(0,0,-.017*(1.-a)))
            row.append(emit(p0,tint,**keys))
        rows.append(row)
    strip(rows)
    finishes.append((cavity,len(pts),.51 if tongue else .54))
    cavity=len(pts)
gear=object_mesh("04 • Cap trim, guards and facial detail",pts,polys)
gear["NumeralRanges"]=json.dumps(numeralRanges)
for mat in [team,detail]:gear.data.materials.append(mat)
gear.data.polygons.foreach_set('material_index',np.array([int(parts[f[0]]!=1) for f in polys],'i'))
colors(gear,tints)
finish=np.zeros(len(pts))
coord=np.zeros((len(pts),2))
for lo,hi,code in finishes:finish[lo:hi]=code
for j,xy in optics.items():coord[j]=xy
attribute(gear,'Finish',finish)
attribute(gear,'IrisX',coord[:,0])
attribute(gear,'IrisZ',coord[:,1])
for name,delta in deltas.items():
    if np.any(delta):shape(gear,name,delta)
# One armature, one editable timeline. Anatomical joint centres follow MPFB helpers.
arm=bpy.data.armatures.new("Four • Deformation")
rig=bpy.data.objects.new("Four • Athlete",arm)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
rig.select_set(True);arm.display_type='STICK'
bpy.ops.object.mode_set(mode='EDIT')
def bone(name,start,end,parent=None):
    b=arm.edit_bones.new(name)
    b.head=V(start);b.tail=V(end)
    if parent:b.parent=arm.edit_bones[parent]
def joint(name):return V(knuckle(name))
sides=[(1,'.L'),(-1,'.R')]
pel,midchest,base,ear=map(V,[(0,0,.116),(0,0,.35),(.018,0,.602),(.043,0,.727)])
bone('Pelvis',pel,midchest)
bone('Thorax',midchest,base,'Pelvis')
bone('Neck',base,ear,'Thorax')
bone('Head',ear,(.05,0,.92),'Neck')
for s,suf in sides:
    rootA,elbow,wrist,hip,knee,foot=[joint(n+suf) for n in ('upperarm01','lowerarm01','wrist','upperleg01','lowerleg01','foot')]
    bone('Scapula'+suf,base,rootA,'Thorax')
    bone('Arm'+suf,rootA,elbow,'Scapula'+suf)
    bone('Forearm'+suf,elbow,wrist,'Arm'+suf)
    bone('Hinge'+suf,rootA,elbow,'Arm'+suf)
    bone('Ulna'+suf,elbow,wrist,'Hinge'+suf)
    bone('Axilla'+suf,(.019,.19*s,.452),(.019,.19*s,.512),'Thorax')
    bone('Palm'+suf,wrist,joint('finger3-1'+suf),'Forearm'+suf)
    for digit in range(1,6):
        chain=[f'finger{digit}-{k}'+suf for k in [1,2,3]]
        for k,n in enumerate(chain):
            start=joint(n)
            bone(n,start,joint(chain[k+1]) if k<2 else start+(start-joint(chain[1]))*.9,chain[k-1] if k else 'Palm'+suf)
    bone('Thigh'+suf,hip,knee,'Pelvis')
    bone('Calf'+suf,knee,foot,'Thigh'+suf)
    bone('Foot'+suf,foot,(.174,.2*s,-.81),'Calf'+suf)
bpy.ops.object.mode_set(mode='OBJECT')
def remap(n):
    for old,new in [(('upperarm',),'Arm'),(('lowerarm',),'Forearm'),(('foot','toe'),'Foot'),
                    (('clavicle','shoulder'),'Scapula'),(('upperleg',),'Thigh'),(('lowerleg',),'Calf'),
                    (('metacarpal','wrist'),'Palm')]:
        if n.startswith(old):return new+n[-2:]
    if n.startswith('finger'):return n
    if n.startswith(('spine04','spine05','root','pelvis')):return 'Pelvis'
    if n.startswith(('spine','breast')):return 'Thorax'
    if n.startswith('neck'):return 'Neck'
    return 'Head'
wg={n.name:np.zeros(len(p)) for n in arm.bones}
for name,d in weights.items():
    if d:
        arr=np.array(d)
        wg[remap(name)][arr[:,0].astype(int)]+=arr[:,1]
wg={n:w[idx] for n,w in wg.items()}
# Shape the three deltoid heads and tendons. Four additional pose controls
# preserve upper-arm volume and move the pec and shoulder blade during reach.
for s,suf in sides:
    side=clip(y*s*100)
    # Separate proximal hinge from pronation at the wrist. Smoothstep the
    # transfer along the radius so a palm turn cannot collapse the elbow.
    A,B,C=[np.array(joint(n+suf)) for n in ('upperarm01','lowerarm01','wrist')]
    d=(C-B)/np.linalg.norm(C-B)
    upper=(B-A)/np.linalg.norm(B-A)
    axis=upper+d;axis/=np.linalg.norm(axis)
    along=(verts-B)@axis
    fore=(verts-B)@d
    distal=clip((fore-.019)/.161)
    distal=distal**2*(3.-2.*distal)
    wa,wf=wg['Arm'+suf],wg['Forearm'+suf]
    region=side*g(along,.0,.075)*clip((w-.23)/.048)
    hinge=clip((along+.068)/.136)
    hinge=hinge**2*(3.-2.*hinge)
    split=(wa+wf)*hinge
    offset=.82*region*(split-wf)
    wa-=offset;wf+=offset
    wg['Ulna'+suf]=wf*(1.-distal)
    wg['Forearm'+suf]=wf*distal
    # Condyles on either side of the joint. The back of the elbow emerges
    # under flexion while the biceps belly bunches above the crease.
    lateral=np.cross(upper,d);lateral/=np.linalg.norm(lateral)
    frontDir=d-upper;frontDir/=np.linalg.norm(frontDir)
    across=(verts-B)@lateral
    inner=(verts-B)@frontDir
    tip=side*g(along,-.005,.027)*g(across,0,.028)*clip(-inner/.035)
    condyle=side*g(along,.002,.037)*np.tanh(across/.036)
    belly=side*g(along,-.093,.061)*clip(inner/.034)
    crease=side*g(along,.005,.019)*clip(inner/.032)
    locality=clip((.187-np.linalg.norm(verts-B,axis=1))/.064)
    shape(body,'Bend'+suf,locality[:,None]*(np.outer(.005*belly-.006*tip-.004*crease,frontDir)
          +np.outer(.0025*condyle,lateral)))
    cap=side*g(w,.217,.067)*g(z,.587-.50*(w-.215),.055)
    ridge=side*g(w,.156+.64*(.54-z),.014)*g(z,.539,.042)
    pec=side*g(w,.133,.056)*g(z,.496+.27*(w-.125),.063)*clip((x-.031)/.048)
    blade=side*g(w,.123,.064)*g(z,.525,.072)*clip((-x-.015)/.042)
    # Rising deltoid, lengthening pectoral insertion and sliding scapular border.
    # Shape the shaft along the local axes. Taper the triceps into the
    # tendon, retain the epicondyles and ease out to the forearm belly.
    lengthwise=(verts-A)@upper
    radial=verts-A-np.outer(lengthwise,upper)
    elbowRad=verts-B-np.outer(along,axis)
    influence=clip((wa+wf)/.8)
    profile=(.099*g(lengthwise,.111,.071)+.039*g(lengthwise,.173,.042))*influence
    profile*=clip((.23-lengthwise)/.056)*clip((lengthwise-.021)/.061)
    contour=radial*(-profile[:,None])
    contour-=elbowRad*(.135*g(along,-.006,.043)*influence)[:,None]
    contour+=np.outer(-.0055*tip+.002*belly,frontDir)
    contour+=np.outer(.0038*condyle*locality,lateral)
    # Keep the face, torso and legs outside the bend correctives.
    contour*=clip((.255-np.linalg.norm(verts-B,axis=1))/.043)[:,None]
    shape(body,'Contour'+suf,contour)
    # Take up the loose fold under the triceps as the arm rises.
    # The inner surface of the arm lengthens, the outer cap rounds off.
    under=side*clip((w-.194)/.047)*g(w,.254,.055)*g(z,.439,.058)
    crown=side*g(w,.253,.044)*g(z,.567,.044)
    shape(body,'Raise'+suf,np.column_stack((
        (.005*cap-.007*under)*np.tanh((x-.014)/.032)-.005*pec-.004*blade,
        s*(.003*cap+.005*pec+.017*under+.004*crown), .003*cap+.019*pec+.012*blade+.018*under+.003*crown)))
    shape(body,'Reach'+suf,np.column_stack((
        .006*pec-.008*blade+.004*cap,-s*(.005*pec-.012*blade),
        .005*pec-.006*blade)))
    # Remove the upper-arm influence across the collarbone. Return most of
    # that motion to the scapula, and anchor its medial end to the rib cage.
    near=clip((.241-w)/.086)*clip((z-.428)/.094)
    medial=wg['Arm'+suf]*near*.76
    wg['Arm'+suf]-=medial
    wg['Scapula'+suf]+=.72*medial
    wg['Thorax']+=.28*medial
    shoulder=wg['Scapula'+suf]
    anchor=shoulder*clip((.196-w)/.11)*.39
    shoulder-=anchor;wg['Thorax']+=anchor
    # Drive the inner axillary fold along the ribs instead of rotating it
    # with the humerus around the shoulder socket. Work on the original
    # arm/torso seam so the adjacent lat and pec blend into the moving fold.
    cuff=side*clip((z-.389)/.064)*clip((.57-z)/.062)*clip((w-.135)/.041)*clip((.253-w)/.047)
    cuff*=.77*clip((.126-abs(x-.019))/.052)
    ax=wg['Axilla'+suf]
    for group in (wg['Thorax'],shoulder,wa):
        transfer=group*cuff
        group-=transfer
        ax+=transfer
    # Roll into the elbow plane progressively down the upper arm.
    dist=(verts-A)@upper
    roll=clip((dist-.058)/.126)
    roll=roll**2*(3-2*roll)
    wg['Hinge'+suf]=wa*roll
    wa*=1.-roll
# Hold skull and cap rigid. The cervical region blends progressively up to the jaw.
neck=clip((z-.628)/.101)
wg['Head']+=wg['Neck']*neck;wg['Neck']*=1-neck
for n,b in wg.items():b[b<.005]=0
total=sum(wg.values());wg['Thorax'][total<.01]+=1
total=sum(wg.values())
for n,b in wg.items():
    b/=total
    group=body.vertex_groups.new(name=n)
    for j in np.flatnonzero(b):group.add([int(j)],float(b[j]),'REPLACE')
for name in set(bind):gear.vertex_groups.new(name=name).add([i for i,b in enumerate(bind) if b==name],1.,'REPLACE')
# Share a ball-socket adjustment smoothly along the throwing arm.
# A hinge and the two forearm bones must agree at their common pivot.
A,B,C=[np.array(joint(n+'.L')) for n in ('upperarm01','lowerarm01','wrist')]
def progress(start,end):
    d=end-start
    t=clip((verts-start)@d/(d@d))
    return t*t*(3.-2.*t)
follow=.24*progress(A,B)*(wg['Arm.L']+wg['Hinge.L'])
follow+=(.24+.76*progress(B,C))*(wg['Ulna.L']+wg['Forearm.L'])
follow+=sum(b for n,b in wg.items() if n.endswith('.L') and n.startswith(('Palm','finger')))
attribute(body,'HandFollow',clip(follow))
for obj in [body,gear]:
    obj.parent=rig
    mod=obj.modifiers.new('Volume preserving skin','ARMATURE')
    mod.object=rig;mod.use_deform_preserve_volume=True
# Light surface pass removes skinning creases without softening the lip and eyelid loops.
group=body.vertex_groups.new(name="Shoulder fairing")
fair=clip((.67-z)/.048)*clip((z-.266)/.092)*clip((w-.081)/.087)*clip((.44-w)/.065)
# Preserve the olecranon and lateral ridges through a deep bend.
fair*=1.-.64*g(w,.36,.063)*g(z,.378,.063)
for i in np.flatnonzero(fair):group.add([int(i)],float(fair[i]),'REPLACE')
# A restrained smoothing pass at the mouth, temple and chin reduces
# sharp folds when smiling and shouting are combined.
expressionZone=face*clip((.795-z)/.023)*clip((z-.68)/.022)
expressionZone*=1.-.95*g(z,.748,.006)*clip((.036-w)/.011)
expressionZone=np.maximum(expressionZone,.73*g(w,.063,.018)*g(z,.795,.035))
relax=body.vertex_groups.new(name='Expression falloff')
for i in np.flatnonzero(expressionZone>.005):relax.add([int(i)],float(expressionZone[i]),'REPLACE')
faceMod=body.modifiers.new('Expression folds','SMOOTH')
faceMod.vertex_group=relax.name;faceMod.factor=.39;faceMod.iterations=2
sm=body.modifiers.new('Axilla smoothing','SMOOTH');sm.vertex_group=group.name;sm.factor=.52;sm.iterations=5
smooth=body.modifiers.new('Portrait subdivision','SUBSURF')
smooth.levels=0;smooth.render_levels=1
rest={n.name:n.matrix_local.copy() for n in arm.bones}
pos={n.name:n.head_local.copy() for n in arm.bones}
def rigid(R,a,b):
    m=R.to_4x4()
    m.translation=b-R@a
    return m
def align(u,v):
    return unit(u).rotation_difference(unit(v)).to_matrix()
def axes(x,z):
    a=unit(x);b=unit(V(z).cross(a))
    return Matrix((a,b,a.cross(b))).transposed()
def axis_from(d):return d.to_3x3().normalized()
def lerp(a,b,t):return a*(1-t)+b*t
def armStroke(t,s):
    # Shoulder-first entry, extension, anchored forearm, adduction,
    # hand accelerates past the hip, exits relaxed behind the elbow.
    keys=[
        ((.94,.29,.13),(.93,-.21,-.37)),
        ((.99,.18,-.02),(.99,-.13,-.19)),
        ((.97,.25,-.1),(.87,-.16,-.49)),
        ((.84,.4,-.36),(.39,-.34,-.88)),
        ((.53,.55,-.65),(.03,-.63,-.82)),
        ((.08,.62,-.81),(.21,-.74,-.72)),
        ((-.52,.5,-.71),(.25,-.66,-.73)),
        ((-.83,.33,-.44),(.05,-.39,-.94)),
        ((-.98,.22,-.04),(-.45,-.1,-.89)),
        ((-.91,.28,.36),(-.84,.16,-.52)),
        ((-.67,.42,.65),(-.71,.60,-.32)),
        ((-.39,.52,.78),(-.22,.83,-.37)),
        ((.05,.44,.89),(.54,.64,-.36)),
        ((.37,.45,.81),(.83,.25,-.30)),
        ((.71,.41,.59),(.94,-.12,-.19)),
        ((.87,.35,.39),(.96,-.24,-.13))]
    part=t*8/pi%16;k=int(part);u=part-k
    def sample(j):
        a,b,c,d=[V(keys[(k+i)%16][j]) for i in (-1,0,1,2)]
        vec=b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*b-3*c+d-a)))
        vec.y*=s
        return vec.normalized()
    return sample(0),sample(1)
def ik(origin,goal,hint,l1,l2):
    axis=unit(goal-origin)
    length=min((goal-origin).length,l1+l2-.0007)
    x=(length**2+l1*l1-l2*l2)/(2*length)
    return origin+x*axis+unit(hint-hint.dot(axis)*axis)*sqrt(max(0,l1*l1-x*x)),origin+axis*length
def pose(clip,t):
    mats={};correctives={}
    stroke=(clip=='Crawl')
    setshot=clip=='Set'
    holding=clip in ('Possession','Load','Set')
    load=ease(t) if clip=='Load' else float(setshot)
    throwing=clip in ('Shot','Pass')
    release=t if throwing else 0.
    snap=ease(t/.46) if throwing else 0.
    recover=ease((t-.54)/.46) if throwing else 0.
    high=load+((1.-snap) if clip=='Shot' else 0.)
    guard=ease(t) if clip=='Block' else 0.
    goal=clip=='Celebrate';foul=clip=='Appeal'
    def beat(x,a,b,c,d):return ease((x-a)/(b-a))-ease((x-c)/(d-c))
    punch=beat(t,.015,.11,.19,.31) if goal else 0.
    cheer=beat(t,.245,.39,.63,.86) if goal else 0.
    reach=beat(t,.64,.76,.85,.98) if goal else 0.
    regret=beat(t,.34,.53,.79,.99) if foul else 0.
    phase=2*pi*t
    kick=phase*(6 if goal else 3 if foul else 1)
    swell=sin(kick+.21)
    effort=.74*high+.45*guard+.37*stroke
    lean=.086+.035*sin(kick-.5)
    if setshot:lean-=.029*sin(phase)
    if stroke:lean=1.27+.03*sin(2*phase)
    lean+=.23*sin(pi*release)-.11*punch+.16*regret-.052*cheer
    twist=(-.43*sin(phase+.15) if stroke else .061*sin(kick))+.39*high-.51*snap*(1.-recover)-.2*punch+.32*cheer-.5*reach
    if setshot:twist+=.055*sin(phase)
    tilt=rx(.08*high-.05*punch)
    chestR=tilt@ry(lean)@rz(twist)
    height=(-.025+.014*sin(2*phase-.46) if stroke else .141+.016*swell)+.151*high+.12*snap*(1-recover)+.164*guard+.188*punch+.15*cheer+.054*reach
    if setshot:height+=.012*(1.-cos(phase))
    chest=rigid(chestR,V((0,0,.577)),V((0,0,height)))
    mats['Thorax']=chest
    hipR=ry(lean*.995)@rz(twist*.54)
    mats['Pelvis']=rigid(hipR,midchest,chest@midchest)
    nod=.09*stroke+.36*regret-.13*punch+.049*sin(phase*5)*cheer+.072*high+.081*snap
    turn=.085*sin(kick+.5)+.21*cheer+.26*reach-.20*high+.22*regret*sin(phase*3.)
    # Let gaze lead the head, then tip the head back through the yell.
    cock=.032*sin(kick-.4)-.048*regret
    if goal:
        cock+=.073*beat(t,.204,.283,.355,.46)-.066*beat(t,.465,.579,.686,.802)
        turn+=.095*beat(t,.025,.079,.129,.20)-.12*beat(t,.52,.61,.699,.81)
        nod+=.106*beat(t,.194,.246,.283,.34)-.091*beat(t,.337,.391,.47,.561)
    headR=rz(turn)@ry(nod)@rx(cock)
    neckR=ry(.5*(nod+lean))@rz((turn+twist)*.5)
    mats['Neck']=rigid(neckR,base,chest@base)
    mats['Head']=rigid(headR,ear,mats['Neck']@ear+V((.009*stroke,0,.027*stroke)))
    for s,suf in sides:
        armName='Arm'+suf;fore='Forearm'+suf;hand='Palm'+suf
        jointA,jointB,jointC=pos[armName],pos[fore],pos[hand]
        lenA=(jointA-jointB).length;lenB=(jointC-jointB).length
        ph=phase+(pi if s<0 else 0)
        anchor=chest@jointA
        if stroke:
            # The shoulder rolls forward before the catch, then withdraws during pull.
            anchor+=V((.052*cos(ph-.49),-.016*s*cos(ph),.023*sin(ph+.42)))
        wrist=anchor+V((.234+.118*cos(kick*2),s*(.19+.084*sin(kick*2)),-.196+.046*sin(2*kick+.65)))
        hint=V((-.14,s*.33,-.2))
        palm=V((.13,s*.04,-.043))
        inward=V((.13,-.26*s,-1))
        grip=.085
        if s>0 and (holding or throwing):
            # Match the catch and raised ball sockets in Match::hand / height.
            carry=V((.045,.31,.56/1.1-.074))
            loaded=V((-.218,.308,.95/1.1-.083))
            if setshot:loaded+=V((-.023*sin(phase),.017*sin(phase),.013*sin(phase)))
            wind=loaded if clip=='Shot' else carry
            if throwing:
                wrist=lerp(wind,V((.498,.163,.597 if clip=='Shot' else .431)),snap)
                wrist=lerp(wrist,V((.36,-.058,.212)),ease((t-.41)/.23))
                wrist=lerp(wrist,anchor+V((.23,.196,-.194)),recover)
            else:wrist=lerp(carry,loaded,load)+V((.034*sin(pi*load),.122*sin(pi*load),.083*sin(pi*load)))
            hint=lerp(V((-.24,.275,-.185)),V((-.11,.24,-.23)),snap)
            palm=lerp(V((.23,-.11,.96)),V((1.,-.16,-.43)),snap)
            inward=lerp(V((.89,-.21,-.19)),V((-.27,-.34,-.9)),snap)
            grip=.235*(1-snap)
        elif s<0 and (high or throwing):
            wrist=lerp(wrist,V((.378,-.333,.285)),high)
            if setshot:wrist+=V((.026*sin(phase),.04*sin(phase*2),-.019*(1-cos(phase))))
        if guard or goal or foul:
            up=guard+cheer+(punch+regret if s>0 else 0.)
            if s>0:
                wrist=lerp(wrist,V((.162,.324,.785)),punch)
                wrist=lerp(wrist,V((.249,.342,.574)),regret)
            wrist=lerp(wrist,V((.21,.352*s,.779)),guard)
            wrist=lerp(wrist,V((.13+.065*sin(phase*4),(.491+.075*swell)*s,.712+.05*swell)),cheer)
            if s<0:
                # Counterbalance the punch with a wide scull at the surface.
                support=punch*(1.-cheer)
                wrist=lerp(wrist,V((.25+.052*sin(kick),-.44+.064*cos(kick),.012)),support)
                hint=lerp(hint,V((-.16,-.32,-.032)),support)
                palm=lerp(palm,V((.15,.071,-.036)),support)
                wrist=lerp(wrist,V((.448,-.435,.375)),reach)
            hint=lerp(hint,V((-.298,.346*s,.012)),up)
            palm=lerp(palm,V((.082,.165*s,.996)),up)
            inward=lerp(inward,V((1,-s*.23,-.06)),up)
            if s>0:grip+=.91*punch
        if stroke:
            a,b=armStroke(ph,s)
            elbow=anchor+a*lenA;end=elbow+b*lenB
            palm=unit(b+V((.085,-.035*s,-.14*max(0,-sin(ph)))))
            inward=V((palm.z,-s*.23,-palm.x))
            grip=.048+.12*max(0,-sin(ph))
        else:
            # Clavicular elevation begins with the elbow rather than the wrist.
            probe,_=ik(anchor,wrist,hint,lenA,lenB)
            lift=ease(((probe-anchor).z/lenA+.58)/1.34)
            protract=sat((wrist.x-anchor.x-.034)/.43)
            anchor+=chestR@V((.032*protract-.016*high*(s>0),-.019*s*lift,.048*lift+.007*protract))
            elbow,end=ik(anchor,wrist,hint,lenA,lenB)
        if goal or guard:
            palm=unit(lerp(palm,unit(end-elbow),.49*up))
        local=chestR.transposed()@unit(elbow-anchor)
        correctives['Contour'+suf]=1.
        correctives['Raise'+suf]=ease((local.z+.62)/1.27)
        correctives['Reach'+suf]=ease((local.x+.03)/.95)
        scap=align(chestR@(jointA-base),anchor-chest@base)@chestR
        mats['Scapula'+suf]=rigid(scap,base,chest@base)
        armR=align(chestR@(jointB-jointA),elbow-anchor)@chestR
        mats[armName]=rigid(armR,jointA,anchor)
        handR=axes(palm,inward)@axes((.15,.048*s,-.098),(-.20,-.69*s,-.70)).transposed()
        foreR=align(armR@(jointC-jointB),end-elbow)@armR
        # Use the plane through shoulder, elbow and wrist to orient
        # both condyles. The proximal deltoid follows the swing, while the
        # distal humerus and ulna always share a single flexion axis.
        hum=unit(elbow-anchor)
        foreDir=unit(end-elbow)
        old=unit(hum.cross(armR@(jointC-jointB)))
        new=unit(hum.cross(foreDir))
        roll=math.atan2(hum.dot(old.cross(new)),old.dot(new))
        distalR=Matrix.Rotation(roll,3,hum)@armR
        mats['Hinge'+suf]=rigid(distalR,jointA,anchor)
        hingeR=align(distalR@(jointC-jointB),end-elbow)@distalR
        mats['Ulna'+suf]=rigid(hingeR,jointB,elbow)
        # Translate the lat/pec insertion upward and toward the chest
        # as the scapula rotates. Dampen the swing near the ribs.
        ax0=pos['Axilla'+suf]
        lift=ease((local.z+.73)/1.57)
        sweep=local.x
        axR=chestR.to_quaternion().slerp(armR.to_quaternion(),.20*lift+.14*abs(sweep)).to_matrix()
        axShift=V((.041*sweep,-s*(.011*lift+.004*abs(sweep)),.077*lift+.013*max(sweep,0)))
        mats['Axilla'+suf]=rigid(axR,ax0,chest@(ax0+axShift))
        correctives['Bend'+suf]=ease((unit(elbow-anchor).angle(unit(end-elbow))-.34)/1.51)
        twistR=align(handR@(jointC-jointB),end-elbow)@handR
        foreR=foreR.to_quaternion().slerp(twistR.to_quaternion(),.54).to_matrix()
        mats[fore]=rigid(foreR,jointB,elbow)
        mats[hand]=rigid(handR,jointC,end)
        for digit in range(1,6):
            names=[f'finger{digit}-{n}'+suf for n in (1,2,3)]
            normal=V((-.2,-.69*s,-.70)) if digit!=1 else V((-.52,.42*s,-.67))
            axis=unit((pos[names[2]]-pos[names[0]]).cross(normal))
            parent=hand
            for k,name in enumerate(names):
                strength=grip*(.91+.023*digit)
                angle=([.43,.61,.57] if digit==1 else [1.27,1.55,1.08])[k]*strength
                mats[name]=mats[parent]@rigid(Matrix.Rotation(angle,3,axis),pos[name],pos[name])
                parent=name
        thigh,shin,foot=['Thigh'+suf,'Calf'+suf,'Foot'+suf]
        b=kick+(pi if s<0 else 0)
        if stroke:
            k=ph*3-.8
            theta=-.094+.17*sin(k);beta=theta+.052+.421*(.5+.5*cos(k+.62))**2
            top=V((-cos(theta),.035*s,sin(theta)));low=V((-cos(beta),-.02*s,sin(beta)))
            toes=V((-cos(beta-.18),-.12*s,sin(beta-.18)))
        else:
            top=V((.26+.079*cos(b),s*(.219+.073*sin(b)),-.182+.064*sin(b-.2)))
            low=V((-.176+.196*sin(b),s*(-.05+.252*cos(b)),-.281-.078*cos(b-.6)))
            toes=V((.093*sin(b),s*.154,-.096))
        parent='Pelvis'
        for n,restAxis,newAxis in [(thigh,pos[shin]-pos[thigh],top),(shin,pos[foot]-pos[shin],low),(foot,V((.16,0,-.06)),toes)]:
            mat=align(hipR@restAxis,newAxis)@hipR
            mats[n]=rigid(mat,pos[n],mats[parent]@pos[n])
            parent=n
    blink=beat(t,.466,.493,.507,.545) if foul else 0.
    lift=joy=asym=left=right=up=roundLip=0.
    shout=0.
    if goal:
        # Recognition, first yell, a breath in, then find the bench and grin.
        blink=max(beat(t,.039,.052,.057,.074),beat(t,.298,.311,.315,.337),
                  beat(t,.57,.584,.589,.612),beat(t,.835,.846,.848,.865))
        shout=(.92*beat(t,.047,.097,.171,.248)+.33*beat(t,.185,.223,.231,.276)
               +.95*beat(t,.329,.392,.468,.554)+.19*beat(t,.638,.698,.78,.872))
        shout*=.944+.056*sin(phase*12.)
        lift=.92*beat(t,.002,.028,.061,.093)+.76*beat(t,.24,.31,.385,.435)+.57*reach
        joy=.62*punch+.82*cheer+.92*reach
        asym=.54*beat(t,.175,.25,.292,.35)+.76*beat(t,.565,.657,.819,.94)
        roundLip=.83*beat(t,.044,.07,.11,.166)+.62*beat(t,.324,.366,.399,.452)
        left=.59*beat(t,.014,.032,.103,.123)+.84*beat(t,.254,.271,.384,.4)+.32*beat(t,.411,.427,.451,.473)
        right=.49*beat(t,.125,.143,.185,.234)+.88*beat(t,.552,.569,.75,.78)
        up=.61*punch+.32*cheer
    elif stroke:
        blink=.65*beat(t,.40,.43,.45,.49)
        left=.37*beat(t,.025,.16,.23,.38)
        right=.38*beat(t,.55,.69,.77,.91)
        up=.55
    elif holding:
        left=.19*(1.-cos(phase))
    expression=dict(Call=sat(.073+.064*swell+shout+.12*stroke+.13*effort-.18*regret),
        Blink=sat(.105+.205*effort+.132*shout+.081*joy+.12*regret+blink),Focus=sat(.16+effort+.43*shout-.12*lift),
        Inhale=.5+.5*sin(kick-.63),Appeal=regret,Smile=sat(.84*cheer+.49*punch+.81*reach+.28*asym),
        Lift=lift,Joy=joy,Smirk=asym,Round=roundLip,LookLeft=left,LookRight=right,LookUp=up)
    if goal:
        # Each action has its own attack and release. Upper lip curls ahead
        # of peak jaw opening and cheeks remain lifted as it settles.
        def pulse(*spans):
            return sum(value*beat(t,a,b,c,d) for a,b,c,d,value in spans)
        breath=pulse((.213,.266,.292,.337,.75),(.543,.578,.595,.644,.72))
        attack=pulse((.017,.048,.104,.166,.86),(.302,.345,.385,.478,.92))
        releaseFace=pulse((.122,.212,.252,.305,.69),(.383,.491,.535,.647,.94),(.647,.739,.799,.936,.79))
        shout=pulse((.048,.102,.139,.229,.88),(.168,.19,.198,.251,.36),
                    (.311,.371,.397,.474,.86),(.409,.445,.466,.529,.68),
                    (.606,.678,.720,.83,.27))
        shout*=.988+.024*sin(phase*12.2)
        lift=pulse((.001,.027,.05,.112,.87),(.223,.264,.296,.352,.61),(.57,.617,.683,.753,.38))
        joy=pulse((.055,.111,.19,.261,.7),(.343,.416,.514,.637,.90),(.633,.699,.813,.952,.69))
        asym=pulse((.135,.185,.216,.265,.58),(.393,.511,.555,.622,.69),(.599,.659,.78,.917,.68))
        roundLip=pulse((.022,.043,.077,.129,.89),(.266,.303,.333,.38,.89),(.4,.416,.43,.472,.27))
        expression.update(
            Call=sat(.073+.064*swell+shout-.058*breath+.13*releaseFace),
            Lift=lift,Joy=joy,Smirk=asym,Round=roundLip,
            Smile=sat(.31*joy+.84*releaseFace+.12*attack),
            Focus=sat(.16+.38*attack-.14*lift+.07*releaseFace),
            Blink=sat(.105+blink+.16*attack+.135*joy),
            Sneer=sat(.51*attack+.43*joy+.28*releaseFace),
            Chin=.16*roundLip+.32*breath+.072*releaseFace,
            Dimple=sat(.77*releaseFace+.41*joy+.22*attack),
            Seal=pulse((.223,.264,.282,.316,.56),(.544,.574,.588,.614,.48)),
            Stretch=sat(.41*shout+.31*joy),
            Tongue=pulse((.081,.139,.157,.232,.61),(.334,.395,.408,.451,.74),
                         (.427,.47,.492,.554,.38),(.632,.677,.699,.765,.29)),
            Inhale=sat(.5+.45*sin(kick-.63)+.32*breath))
    else:
        expression.update(Sneer=.16*effort,Chin=.12*effort,Dimple=0.,Seal=0.,Stretch=0.,Tongue=0.)
    expression['JawArc']=4.*expression['Call']*(1.-expression['Call'])
    # Damp the motion of the wet ends, relative to the knot on the jaw.
    sway=.26*sin(kick+.28) if not goal else .57*sin(phase*4-.7)*sin(pi*t)**2+.27*sin(kick+.28)
    expression.update(TieLeft=max(0.,sway),TieRight=max(0.,-sway))
    expression.update(correctives)
    return mats,expression
clips=[('Tread',30),('Crawl',48),('Possession',30),('Load',13),('Shot',16),('Pass',12),('Block',10),('Celebrate',192),('Appeal',45),('Set',30)]
# Keep the complete 30 fps facial performance for the celebration close-up.
manifest={};frame=1
for name,count in clips:
    stride=2 if name=='Appeal' else 1
    manifest[name]=[frame,count+1,stride]
    scene.timeline_markers.new(name,frame=frame)
    previous={}
    for k in range(count+1):
        tick=frame+k*stride
        mats,express=pose(name,k/count)
        for b in rig.pose.bones:
            n=b.name
            rel=mats[b.parent.name].inverted()@mats[n] if b.parent else mats[n]
            basis=rest[n].inverted()@rel@rest[n]
            rot=basis.to_quaternion()
            if n in previous and rot.dot(previous[n])<0:rot.negate()
            previous[n]=rot
            b.rotation_quaternion=rot;b.location=basis.translation
            b.keyframe_insert(data_path="rotation_quaternion",frame=tick,group=n)
            if not n.startswith('finger'):b.keyframe_insert(data_path="location",frame=tick,group=n)
        pressureNode.outputs[0].default_value=sat(.48*express["Smile"]+.46*express["Joy"]+.24*express["Focus"]+.21*express["Sneer"])
        pressureNode.outputs[0].keyframe_insert(data_path='default_value',frame=tick)
        for ch,keys in masks.items():
            for key in keys:
                key.value=express[ch];key.keyframe_insert(data_path="value",frame=tick,group=ch)
    frame=tick+4
scene['ClipMap']=json.dumps(manifest)
scene.frame_start=1;scene.frame_end=frame-4
rig.animation_data.action.name="04 | Water polo • Movement library"
for ob in (body,gear):
    ob.data.shape_keys.animation_data.action.name='04 | '+ob.name+' • Expressions'
scene.frame_set(manifest['Possession'][0]+5)
# Portrait lighting for the editable Blender file.
def light(name,loc,power,size,color):
    data=bpy.data.lights.new(name,'AREA')
    data.energy=power;data.size=size;data.color=color
    ob=bpy.data.objects.new(name,data);scene.collection.objects.link(ob)
    ob.location=loc;ob.rotation_euler=(V((0,0,.26))-ob.location).to_track_quat('-Z','Y').to_euler()
    ob.hide_set(True)
light('Soft key',(1.8,-2.2,2.4),133,1.8,(1,.86,.77))
light('Pool bounce',(1.8,1.7,.5),71,1.9,(.68,.84,1))
light('Edge',(-1.3,.82,1.2),167,1.2,(.59,.8,1))
world=bpy.data.worlds.new('Midnight');scene.world=world
world.use_nodes=True
world.node_tree.nodes.get('Background').inputs[0].default_value=(.014,.034,.061,1)
camera=bpy.data.objects.new('Portrait',bpy.data.cameras.new('Portrait'))
scene.collection.objects.link(camera);scene.camera=camera;camera.hide_set(True)
camera.location=(2.22,-.81,.53)
camera.rotation_euler=(V((0,0,.247))-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.lens=85
scene.render.resolution_x=1200;scene.render.resolution_y=1000
scene.render.resolution_percentage=100
scene.render.engine='CYCLES';scene.cycles.samples=16;scene.cycles.use_denoising=True
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            view=area.spaces.active
            view.overlay.show_overlays=False
            view.shading.color_type='MATERIAL'
            view.region_3d.view_rotation=camera.rotation_euler.to_quaternion()
            view.region_3d.view_location=(0,0,.013)
            view.region_3d.view_distance=2.5
            view.clip_start=.009
rig.select_set(False);body.select_set(True);bpy.context.view_layer.objects.active=body
note=bpy.data.texts.new('START HERE')
note.write('FOUR / Water Polo 2026\n\nUse timeline markers to jump between takes. Alt H in the viewport reveals studio lights.\nThe overlay toggle shows the armature. The cap and jammers are sewn into the body mesh.\nThe game reads the evaluated performance via Tools/ExportFour.py.\n\nSource anatomy, weights and texture maps derived from the CC0 MakeHuman community resources.\nOriginal character.\n')
Path('Art').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(Path('Art/Four.blend').resolve()),compress=True)
print('Saved',len(arm.bones),'bones,',len(idx)+len(pts),'vertices',manifest)
