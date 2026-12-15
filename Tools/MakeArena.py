"""Generate the original tournament hall and linked crowd library. Run in Blender from project root."""
from pathlib import Path
from math import sin,cos,pi,sqrt
from mathutils import Vector as V
import random,struct,json,runpy
import numpy as np
import bpy
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
rand=random.Random(7124)
tau=2*pi
white=0xf1f4ea; steel=0x8cabb7; wood=0xb77849; ink=0x081a30; navy=0x102a49
sea=0x049fba; blue=0x145484; amber=0xffab19; red=0xe44032; slate=0x3f5567
bank=[]
def clean():
    global pts,polys,cols,uvs,pose
    pts=[];polys=[];cols=[];uvs=[];pose=[]
def emit(p,c,k=246,uv=(0.,0.),other=None):
    pts.append(tuple(p));cols.append((c,k));uvs.append(uv)
    pose.append(tuple(other) if other is not None else tuple(p))
    return len(pts)-1
def quad(a,b,c,d):
    polys.append((a,b,c,d))
def panel(origin,right,up,c,k=246,mark=-1):
    o,u,v=map(V,(origin,right,up))
    j=len(pts)
    for x,y in ((0,0),(1,0),(1,1),(0,1)):
        p=o+x*u+y*v
        uv=(x,y)
        if mark>=0:uv=(.003+.994*x,(mark+.97-.94*y)/8)
        if k==90:uv=(p.x,p.y)
        emit(p,c,k,uv)
    quad(j,j+1,j+2,j+3)
def box(x,y,z,w,d,h,c,k=246):
    x-=w/2;y-=d/2;z-=h/2
    panel((x,y,z+h),(w,0,0),(0,d,0),c,k)
    panel((x,y+d,z),(w,0,0),(0,-d,0),c,k)
    panel((x+w,y,z),(0,d,0),(0,0,h),c,k)
    panel((x,y+d,z),(0,-d,0),(0,0,h),c,k)
    panel((x+w,y+d,z),(-w,0,0),(0,0,h),c,k)
    panel((x,y,z),(w,0,0),(0,0,h),c,k)
def sweep(path,r,c,k=246,n=6,other=None,ends=False):
    # Transport an orthonormal section along a rail, strand or articulated limb.
    def rings(points):
        pts0=list(map(V,points));out=[]
        for i,p in enumerate(pts0):
            t=(pts0[min(i+1,len(pts0)-1)]-pts0[max(i-1,0)]).normalized()
            a=t.orthogonal().normalized() if i==0 else (a-t*a.dot(t)).normalized()
            b=t.cross(a)
            radius=r if isinstance(r,(float,int)) else r[i]
            out.extend(p+radius*(cos(tau*j/n)*a+sin(tau*j/n)*b) for j in range(n))
        return out
    a=rings(path);b=rings(other) if other else a
    if other:
        # Pair the nearest point on each ring so the sleeves and knees
        # retain their cross section midway through a cheer.
        for j,(p,q) in enumerate(zip(path,other)):
            lo=j*n
            ring=b[lo:lo+n]
            offset=min(range(n),key=lambda k:sum(((a[lo+i]-p)-(ring[(i+k)%n]-q)).length_squared for i in range(n)))
            b[lo:lo+n]=ring[offset:]+ring[:offset]
    start=len(pts)
    for i,(p,q) in enumerate(zip(a,b)):
        emit(p,c,k,(i%n/n,i//n),q)
    connect(start,n,len(path))
    if ends:
        polys.append(tuple(reversed(range(start,start+n))))
        polys.append(tuple(range(len(pts)-n,len(pts))))
def rod(a,b,r,c,k=246,n=6):sweep([a,b],r,c,k,n)
def connect(start,n,rows):
    for j in range(rows-1):
        for i in range(n):
            a=start+j*n+i;b=start+j*n+(i+1)%n
            quad(a,b,b+n,a+n)
def save(name,kind):
    data=bpy.data.meshes.new(name)
    data.from_pydata(pts,[],polys);data.update()
    ob=bpy.data.objects.new(name,data);scene.collection.objects.link(ob)
    ob['KitIndex']=len(bank);bank.append(ob)
    col=np.array([[(c>>i&255)/255 for i in (16,8,0)]+[k/255] for c,k in cols],dtype='f')
    # Store linear colour for Blender with an independent surface classification.
    data.attributes.new('Finish','INT','POINT').data.foreach_set('value',np.rint(col[:,3]*255).astype('i'))
    col[:,:3]**=2.2;col[:,3]=1
    data.color_attributes.new('Pigment','FLOAT_COLOR','POINT').data.foreach_set('color',col.ravel())
    tex=np.array(uvs,'f');tex[:,1]=1-tex[:,1]
    loops=np.empty(len(data.loops),'i');data.loops.foreach_get('vertex_index',loops)
    data.uv_layers.new(name="Surface").data.foreach_set('uv',tex[loops].ravel())
    data.polygons.foreach_set('use_smooth',np.ones(len(polys),bool))
    data.materials.append(paint)
    if kind=='ball':
        data.materials[0]=rubber
    if kind=='hall':
        data.materials.append(board)
        ids=np.array([int(cols[p[0]][1]==42) for p in polys],'i')
        data.polygons.foreach_set('material_index',ids)
    if kind=='fan':
        ob.shape_key_add(name='Basis')
        ob.shape_key_add(name='Cheer').data.foreach_set('co',np.array(pose,'f').ravel())
    print(name,len(pts),len(polys))
    clean()
    return ob
def material(name,texture=None):
    mat=bpy.data.materials.new(name);mat.use_nodes=True
    nodes=mat.node_tree.nodes;bs=nodes.get('Principled BSDF')
    if texture:
        tex=nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(Path('Art',texture+'.png').resolve()));tex.image.pack()
    else:
        tex=nodes.new('ShaderNodeVertexColor');tex.layer_name='Pigment'
    tex.location=(-480,210)
    mat.node_tree.links.new(tex.outputs[0],bs.inputs['Base Color'])
    if texture=='Current':
        normal=nodes.new('ShaderNodeTexImage');normal.location=(-720,-180)
        normal.image=bpy.data.images.load(str(Path('Art/Grip.png').resolve()));normal.image.colorspace_settings.name="Non-Color";normal.image.pack()
        n=nodes.new('ShaderNodeNormalMap');n.location=(-310,-150)
        mat.node_tree.links.new(normal.outputs[0],n.inputs[1]);mat.node_tree.links.new(n.outputs[0],bs.inputs['Normal'])
        bs.inputs['Roughness'].default_value=.38
    return mat
paint=material('Venue | enamel, fabric and concrete')
# Let linked seats preview their own shirt colour without duplicating
# geometry. Finish code 1 is the kit and 18 is the head's skin island.
nodes=paint.node_tree.nodes
link=paint.node_tree.links.new
pigment=next(n for n in nodes if n.type=='VERTEX_COLOR')
pigment.location=(-1030,250)
finish=nodes.new('ShaderNodeAttribute');finish.attribute_name='Finish';finish.location=(-1330,-220)
info=nodes.new('ShaderNodeObjectInfo');info.location=(-1300,520)
def isKind(code,x,y):
    eq=nodes.new('ShaderNodeMath');eq.operation='COMPARE';eq.location=(x,y)
    link(finish.outputs['Fac'],eq.inputs[0]);eq.inputs[1].default_value=code;eq.inputs[2].default_value=.15
    return eq.outputs[0]
def modulate(base,tint,mask,x,y):
    mix=nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.location=(x,y)
    link(mask,mix.inputs[0]);link(base,mix.inputs[1]);link(tint,mix.inputs[2])
    return mix.outputs[0]
jersey=modulate(pigment.outputs[0],info.outputs['Color'],isKind(1,-1020,0),-730,370)
complexion=nodes.new('ShaderNodeTexImage');complexion.location=(-1010,-370)
complexion.image=bpy.data.images.load(str(Path('Intermediate/research/Swimmerdiffuse.png').resolve()))
complexion.image.pack()
combined=modulate(jersey,complexion.outputs[0],isKind(18,-670,-170),-375,340)
link(combined,nodes.get('Principled BSDF').inputs['Base Color'])
board=material('Venue | championship boards','Circuit')
rubber=material('Match | moulded grip','Current')
clean()
# A local facade coordinate system. Positive depth goes toward the wall.
def xyz(depth,horiz,z):
    return (sign*depth,sign*horiz,z) if end else (-sign*horiz,sign*depth,z)
def block(d,x,z,th,w,h,col,k=246):
    box(*xyz(d,x,z),*((th,w) if end else (w,th)),h,col,k)
def post(d,x,z,d1,x1,z1,r=.021,c=steel):
    rod(xyz(d,x,z),xyz(d1,x1,z1),r,c,138)
def logo(d,x,z,w,h,i):
    # Lower left as seen from the pool.
    p=V(xyz(d,x-w/2,z-h/2));q=V(xyz(d,x+w/2,z-h/2))
    panel(p,q-p,(0,0,h),white,42,i)
seats=[]
for end in (True,False):
    for sign in (-1,1):
        lip=13.5 if end else 10.
        apron=15.04 if end else 11.7
        wall=24.55 if end else 21.55
        width=23.1 if end else 29.7
        block(lip+5,0,0,10,20 if end else 50,.32,0xb4c5c9,90)
        block(lip+.08,0,.16,.16,20 if end else 27,.095,white)
        block(lip+.256,0,.163,.19,20 if end else 27,.018,slate)
        for j in range(-165 if end else -223,166 if end else 224):
            block(lip+.256,j*.06,.182,.19,.035,.016,0xe2e7dc)
        block(lip+.389,0,.168,.057,20 if end else 27,.01,sea)
        if not end:
            for i in (-12.5,-10.5,-7.5,-6.5,0.,6.5,7.5,10.5,12.5):
                c=red if abs(i)==10.5 else amber if abs(i)==6.5 else navy
                block(10.71,i,.174,.69,.125,.014,c)
            for i in (-13.,13.):
                for j in (-.22,.22):
                    sweep([xyz(10.81,i+j,.16),xyz(10.81,i+j,.62),xyz(10.77,i+j,.74),
                           xyz(10.68,i+j,.78),xyz(10.21,i+j,.78),xyz(10.04,i+j,.69),xyz(9.94,i+j,.54),xyz(9.94,i+j,-1.1)],.026,steel,138,9)
                for j in range(3):block(9.93,i,-.15-.29*j,.13,.45,.035,steel,138)
            post(9.94,-12.55,.048,9.94,12.55,.048,.017,ink)
            for j in range(-89,90):
                x=.14*j
                c=red if abs(x)>10.45 else amber if abs(x)>6.5 else (blue if (j//3)%2 else white)
                sweep([xyz(9.94,x+o,.048) for o in (-.064,-.048,.048,.064)],[.047,.079,.079,.047],c,222,8)
        else:
            for j in [-1,1]:
                block(14.21,j*2.84,.33,.21,.14,.38,steel,138)
                block(14.22,j*2.84,.52,.33,.57,.43,navy)
                block(14.065,j*2.84,.52,.035,.52,.381,0x030b19)
                block(14.18,j*2.84,.183,.4,.57,.04,slate)
        # Boards, coping trim and guard rail. Keep the referee lane clear.
        block(apron,0,.65,.16,width,1.04,ink)
        block(apron-.091,0,.211,.08,width,.055,sea)
        block(apron-.1,0,1.143,.07,width,.029,amber)
        count=5 if end else 7
        for j in range(count):
            span=width/count
            x=(j-(count-1)/2)*span
            if end and j==count//2:
                # Keep the keeper and yellow aiming mark legible through the net.
                block(apron-.094,x,.669,.022,span-.03,.86,0x071d35)
                for k in range(6):
                    block(apron-.109,x,.39+k*.034,.009,span-.052,.008,0x0f4360)
                for side in (-1,1):
                    for k in range(3):
                        d=side*(1.84+.13*k)
                        post(apron-.114,d-.07,.46,apron-.114,d+.07,.813,.028,(0x124a67,sea,0x6cc4dc)[k])
            else:logo(apron-.092,x,.665,span-.061,.851,[1,3,0,3,1,2,0][j])
        # Raked concrete bowl with split staircases and folded seats.
        columns=40 if end else 50
        rows=9 if end else 10
        for row in range(rows):
            d=apron+.65+row*.89
            z=.37+row*.475
            block(d,0,z-.305,.91,width,.61,slate)
            block(d-.435,0,z-.042,.055,width,.083,0x627583)
            for j in range(columns):
                x=(j-(columns-1)*.5)*.575
                if (j+1)%10 in (0,1):
                    block(d-.231,x,z+.122,.438,.576,.237,0x647684)
                    block(d-.43,x,z+.24,.046,.57,.012,amber)
                    if (j+1)%10==0:
                        post(d,x+.287,z,d,x+.287,z+.911)
                        if row:post(d-.89,x+.287,z+.436,d,x+.287,z+.911,.026)
                    continue
                cc=rand.choice([0x1a3954,0x114475,0x116287,0x173c60])
                block(d+.196,x,z+.627,.084,.469,.48,cc)
                block(d+.146,x,z+.852,.026,.416,.022,0x7394b0)
                block(d-.037,x,z+.379,.452,.47,.071,cc)
                if rand.random()<.093:continue
                px,py,pz=xyz(d-.03,x+rand.uniform(-.021,.021),z)
                seats.append((px,py,pz,(pi if end else -pi/2)+(pi if sign<0 else 0)+rand.uniform(-.205,.205),
                              rand.uniform(.9,1.061),rand.uniform(.63,1.04)*(1.-row*.024),
                              4+rand.randrange(24)+(0 if row<3 else 24),
                              rand.choice([0x025797,0x0567ad,0x142641,0xebbd39,0x245481,0x77c1d9,0xd59c46,0xe9e9de,0x263d5e,0x356480,0xcc5749,0x426579,0xe9edef,0x2c3748,0x6b8298,0x0a467a])))
        for j in range(-7,8):
            x=j*width/15
            post(apron+.11,x,.87,apron+.11,x,1.321)
        post(apron+.11,-width/2,1.318,apron+.11,width/2,1.318,.033)
        # Box entrances at the joins between the side and end stands.
        if end:
            for j in (-1,1):
                x=j*12.77
                block(16.6,x,1.61,2.4,2.64,3.13,navy)
                block(15.366,x,1.49,.085,2.28,2.69,0x050e1a)
                for off in (-1,1):
                    block(15.31,x+.793*off,1.51,.062,.633,2.67,0x152c44)
                    block(15.26,x+.456*off,1.52,.05,.041,2.71,steel)
                block(15.26,x,2.846,.053,2.23,.041,0xaffcf6,210)
                block(15.26,x,3.02,.066,.41,.162,0x10946b,210)
        # High clerestory, slatted timber acoustic band, exposed roof trusses.
        span=42.8 if end else 49.
        block(wall,0,4.9,.27,span,13.4,0x172f46)
        # Timber-lined corner bays join the two rakes.
        for edge in (-1,1):
            for j in range(12):
                block(wall-.325,edge*(width/2+.38*j),2.68,.14,.293,5.3,0x9e6840)
        block(wall-.22,0,5.68,.16,span,.49,0x0b2033)
        block(wall-.43,0,5.43,.34,span,.095,steel,138)
        block(wall-.5,0,5.86,.15,span,.042,0x97efff,210)
        for j in range(-19,20):
            x=j*span/39.
            for dz in (0.,2.34):
                block(wall-.196,x,7.24+dz,.064,span/39-.044,2.28,rand.choice([0x7fbcd6,0x96d2de,0xb2d5e1,0x7baecb]),175)
            block(wall-.26,x,8.42,.086,span/39,.075,slate)
            block(wall-.26,x-span/78,8.4,.164,.066,4.99,navy)
            if j%3==0 and not (end and abs(x)<5.8):
                block(wall-.57,x,6.22,.68,.246,12.22,wood)
                block(wall-.929,x,6.22,.03,.087,12.22,0xe5b578)
                post(wall-.84,x,9.09,wall-5.06,x,12.26,.132,0x925329)
                post(wall-1.01,x,9.23,wall-5.09,x,12.41,.059,0xe1a668)
        for j in range(19):
            block(wall-.182,0,4.265+j*.054,.078,span,.033,wood)
        block(wall-2.93,0,12.51,6.17,span,.28,0x273644)
        block(wall-5.2,0,11.77,.13,span,.11,slate)
        for j in range(-9,10):
            x=span*j/19
            block(wall-5.22,x,11.58,.32,1.8,.119,0xe1faff,210)
            for jj in (-.63,.63):post(wall-5.22,x+jj,11.71,wall-5.22,x+jj,12.42,.011)
        if end:
            block(24.085,0,7.67,.46,11.27,3.69,0x030911)
            block(23.83,0,7.57,.072,10.95,3.18,0x061121)
            block(23.77,0,9.13,.064,10.93,.046,sea,210)
            for j in (-1,1):
                logo(23.75,j*3.72,8.43,3.32,.57,5 if j<0 else 6)
                block(23.77,j*2.,7.58,.05,.029,2.49,0x275777)
            logo(23.75,-.36,6.81,2.13,.48,7)
        else:
            for i in range(-3,4):
                logo(wall-1.05,i*6.8,6.62,6.77,1.05,[0,1,3,2][i%4])
# The trough, markers and water are separate live Unreal components.
hall=save('01 | Championship hall','hall')
# Extrude a rounded aluminium frame and floating base, with metal
# attachments and a sewn outer selvedge. The open mouth faces -X.
def roundBeam(start,finish,wide,high,r,c,k=246):
    a,b=V(start),V(finish);axis=(b-a).normalized()
    u=V((1,0,0)) if abs(axis.x)<.5 else V((0,1,0))
    v=axis.cross(u);j=len(pts)
    for center in (a,b):
        for q in range(4):
            for step in range(4):
                th=(q+step/3)*pi/2
                local=u*((wide/2-r)*(1 if q in (0,3) else -1)+r*cos(th))+v*((high/2-r)*(1 if q in (0,1) else -1)+r*sin(th))
                emit(center+local,c,k)
    connect(j,16,2)
    for offset in (0,16):
        ids=list(range(j+offset,j+offset+16))
        polys.append(tuple(ids if offset else ids[::-1]))
for side in (-1,1):
    y=side*1.54
    roundBeam((0,y,-.093),(0,y,.908),.084,.08,.009,white)
    roundBeam((.439-.531,y,.035),(.97,y,.035),.176,.172,.04,white)
    roundBeam((.08,y,.033),(.186,y,.033),.181,.181,.039,red)
    roundBeam((.828,y,.033),(.92,y,.033),.18,.18,.039,blue)
    sweep([(.03,y,.932),(.49,y,.932),(.559,y,.914),(.589,y,.869),(.863,y,.153),(.86,y,.107)],.023,white,246,10)
    rod((.05,y,.146),(.595,y,.855),.012,steel,138)
    for z in (.134,.833):
        sweep([(-.048,y,z),(-.043,y,z)],.009,steel,138,10,ends=True)
    for k in range(9):box(.047,y,.11+k*.095,.014,.085,.01,steel,138)
    for xx in (.205,.787):
        for off in (-.037,.037):
            sweep([(xx,y+off,.12),(xx,y+off,.126)],.009,steel,138,8,ends=True)
    rod((.86,y,.129),(1.009,y,.154),.009,navy)
roundBeam((0,-1.58,.94),(0,1.58,.94),.084,.08,.009,white)
roundBeam((.575,-1.545,.912),(.575,1.545,.912),.032,.042,.01,white)
roundBeam((.863,-1.54,.024),(.863,1.54,.024),.047,.055,.01,steel,138)
for k in range(-15,16):box(.046,k*.096,.922,.012,.011,.052,0x857f76,138)
for side in (-1,1):
    for j in range(3):
        box(-.043,side*(1.44-j*.049),.942,.004,.029,.037,[navy,sea,amber][j])
frame=save('02 | Floating goal','frame')
# Individually swept cords follow a slack pocket. Keep the side and
# roof returns fixed when the rear sheet deforms after a goal.
def back(u,t):
    y=1.493*(u*2.-1.)
    z=.028+.873*t
    depth=.859-.285*t+.173*sin(pi*t)*sin(pi*u)**.67
    return (depth,y,z-.036*sin(pi*u)*t)
def weave(grid,m,n,k=193):
    for i in range(m+1):
        sweep([grid(i/m,j/n) for j in range(n+1)],.0045,0x284156,k,5)
    for j in range(n+1):
        sweep([grid(i/m,j/n) for i in range(m+1)],.00435,0x16324a,k,5)
weave(back,38,11,246)
for side in (-1,1):
    def cheek(u,t):
        x,y,z=back((side+1)*.5,t)
        return (.044+(x-.044)*u,y+.029*side*sin(u*pi)*sin(t*pi),z)
    weave(cheek,9,11)
def canopy(u,t):
    x,y,z=back(u,1.)
    return (.044+(x-.044)*t,y,.921+(z-.921)*t-.049*sin(t*pi)*sin(pi*u))
weave(canopy,38,7)
for i in range(39):
    u=i/38
    for j in range(12):
        p0=V(back(u,j/11))
        rod(p0-V((0,.006,.003)),p0+V((0,.006,.003)),.0067,0x41536a,246,5)
net=save('03 | Knotted basket','net')
for o in (frame,net):o.location.x=12.5
# UV rows duplicate only the longitudinal seam. Radius matches Match.h.
n,m=128,64
for j in range(m+1):
    phi=pi*(.5-j/m)
    for i in range(n+1):
        a=tau*i/n
        p=V((cos(a)*cos(phi),sin(a)*cos(phi),sin(phi)))
        idx=emit(p*.11,white,2,(1.-i/n,j/m))
        if i and j:quad(idx-n-2,idx-1,idx,idx-n-1)
ball=save('04 | Current 5','ball');ball.location=(0,0,.12)
# Reduce the same CC0 MPFB head source used by the swimmer pipeline.
# Preserve the skin UV island and spend more vertices on the first rows.
import sys
sys.path.insert(0,str(Path('Tools').resolve()))
from BakeAthlete import xyz as neutral,quads,clean_tex,sculpt,variants
def spectatorHead(dense,variant):
    v=neutral.copy()
    for name,val in variants[variant%len(variants)].items():sculpt(v,name,val)
    v=v[:,[2,0,1]]*.1
    faces=quads[v[quads[:,:,0],2].mean(axis=1)>.685]
    ids,rev=np.unique(faces[:,:,0],return_inverse=True)
    geo=bpy.data.meshes.new('Head reduction')
    geo.from_pydata(v[ids].tolist(),[],rev.reshape(-1,4).tolist())
    geo.uv_layers.new(name='Pigment').data.foreach_set('uv',clean_tex[faces[:,:,1]].astype('f').ravel())
    ob=bpy.data.objects.new('Reduce',geo);scene.collection.objects.link(ob)
    dec=ob.modifiers.new('Facial topology','DECIMATE')
    dec.ratio=.14 if dense else .043
    ev=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    ev.calc_loop_triangles()
    points=np.array([list(p.co)+[0.,0.] for p in ev.vertices])
    for uv,loop in zip(ev.uv_layers[0].data,ev.loops):points[loop.vertex_index,3:]=uv.uv
    tris=np.array([list(face.vertices) for face in ev.loop_triangles])
    bpy.data.objects.remove(ob,do_unlink=True);bpy.data.meshes.remove(geo)
    return points,tris
heads=[spectatorHead(j<5,j%5) for j in range(10)]
# Spectators face +X. Model both rest and applause positions on the same
# topology so a continuous vertex animation can run in a single draw per tier.
for variant in range(48):
    near=variant<24;i=variant%12
    alternate=variant%24>=12
    headTurn=.27*sin(variant*2.335)
    skin=rand.choice([0x794830,0xb17451,0xe9b18d,0xebc4a1,0x8b5642,0xd08e66,0x8a5944])
    hair=rand.choice([0x302625,0x241f22,0x694537,0x261916,0xbc8449,0x91887a])
    pants=rand.choice([0x17253b,0x5b636e,0x4c6482,0x202635])
    width=rand.uniform(.88,1.06);rise=rand.uniform(.12,.31) if i%5 else .055
    lean=rand.uniform(.016,.105);tilt=rand.uniform(-.072,.072)
    lightTop=0xe1e8ee
    def lathe(levels,n,c,k=246,follow=True):
        start=len(pts)
        for x,y,z,a,b in levels:
            lift=max(0,min(1,(z-.19)/.25)) if follow else 0.
            top=max(0,min(1,(z-.42)/.51)) if follow else 0.
            for j in range(n):
                angle=j*tau/n
                xx=x+a*cos(angle)+lean*top
                yy=y+b*sin(angle)+tilt*top
                emit((xx,yy,z),c,k,other=(xx-.77*lean*top+.079*lift,yy-tilt*top*.65,z+rise*lift))
        connect(start,n,len(levels))
    def oval(x,y,z,a,b,h,c,k=246,n=6):
        lathe([(x,y,z+h*q,a*f,b*f) for q,f in ((-1,.08),(-.51,.86),(.36,.93),(1,.09))],n,c,k)
    def torso(profile,c,k=246):
        lathe([(x,0,z,a,b*width) for z,x,a,b in profile],8 if near else 6,c,k)
    torso([(.39,0,.132,.175),(.5,0,.119,.169),(.642,0,.137,.166),(.787,0,.147,.192),(.904,0,.113,.209),(.949,0,.094,.129),(.957,0,.073,.075)],lightTop,1)
    torso([(.928,0,.076,.144),(.953,0,.083,.088),(.965,0,.07,.073)],white if i%3==1 else ink)
    torso([(.936,0,.068,.068),(1.04,.01,.057,.06)],skin)
    if i%3==2:torso([(.732,0,.147,.19),(.756,0,.15,.195)],0xe5d9a8)
    if near:
        # Sleeve and chest trim follow the torso into the raised pose.
        if alternate:
            for zz,c in [(.771,ink),(.795,white),(.815,ink)]:
                torso([(zz,0,.148,.195),(zz+.014,0,.148,.195)],c)
        elif i%3!=2:
            for j in range(3):
                x=.151;y=-.042+j*.027
                sweep([V((x+lean*.87,y+tilt*.87,.796)),V((x+lean*.96,y-.027+tilt*.96,.866))],
                      .009,white if j<2 else 0xffbd30,246,5,[V((x+lean*.20+.079,y+tilt*.3,.796+rise)),V((x+.079+lean*.22,y-.027+tilt*.34,.866+rise))],True)
    skull=len(pts)
    # Jaw, cheeks, temples, hair silhouettes and facial landmarks.
    headFaces,triangles=heads[variant%5+(0 if near else 5)]
    first=len(pts)
    wide=[1.06,1.04,.983,1.0,1.08,1.13,1.015,1.077,1.03,1.,1.05,1.15][i]
    for xx,yy,zz,u,v in headFaces:
        px=(xx-.035)*.98
        py=yy*wide
        pz=zz+.287
        emit((px+lean,py+tilt,pz),skin,18,(u,v),(px+.23*lean+.079*min(1.,rise/.12),py+tilt*.35,pz+rise))
    for tri in triangles:polys.append(tuple(first+int(k) for k in tri))
    if i!=8:
        # A swept hairline that drops at the ears and the nape.
        start=len(pts)
        for r,level in [(1.,0.),(1.03,.36),(.83,.72),(.51,.95),(.015,1.)]:
            for j in range(12):
                a=j*tau/12
                zz=1.091+.058*cos(a)+.008*sin(3*a+i)
                zz+=(1.22+.011*(i%3)-zz)*level
                xx=.018+r*.112*cos(a);yy=r*.092*sin(a)
                emit((xx+lean,yy+tilt,zz),hair,246,other=(xx+.23*lean+.079,yy+tilt*.35,zz+rise))
        connect(start,12,5)
    if i in (2,3,9,10):
        oval(-.065,0,1.057,.056,.097,.17,hair,n=9)
        if i==3:oval(-.086,0,1.206,.061,.062,.066,hair)
    if (i+(2 if alternate else 0))%4==0 or i==7:
        torso([(1.134,.014,.133,.112),(1.21,.016,.132,.109),(1.247,.014,.068,.063),(1.251,.014,.005,.005)],white,1)
        oval(.119,0,1.14,.075,.088,.009,ink if i==4 else white,1)
    for s in (-1,1):
        if near:
            oval(.018,.085*s,1.083,.016,.012,.026,skin,n=7)
            oval(.108,.033*s,1.103,.006,.012,.0049,0xb19685,n=6)
            oval(.115,.032*s,1.103,.004,.005,.0044,0x231e1b,n=5)
            if alternate and i%3==0:
                for u in range(5):
                    oval(.039-u*.009,.078*s,1.072-u*.016,.025,.011,.034,hair,n=5)
        else:oval(.111,.033*s,1.104,.006,.012,.0046,0x452e23,n=5)
        if near:
            oval(.107,.036*s,1.119,.01,.019,.004,hair,n=5)
        if i in (0,6):
            oval(.116,s*.038,1.103,.009,.033,.021,0x17222f,n=7)
    oval(.122,0,1.035,.006,.021,.004 if i%3 else .009,0x713c32,n=6)
    if near and i%3==0:oval(.127,0,1.038,.005,.014,.0024,0xf3dcca,n=6)
    if near and i in (0,6):oval(.119,0,1.109,.004,.023,.003,ink,n=6)
    if near and alternate and i in (1,5,8,11):
        oval(.097,0,1.015,.027,.043,.026,hair,n=8)
        for s in (-1,1):oval(.093,.041*s,1.031,.026,.017,.028,hair,n=6)
    for k in range(skull,len(pts)):
        for xyz,a,cx,cy in ((pts,headTurn,lean,tilt),(pose,headTurn*.37,lean*.23+.079*min(1.,rise/.12),tilt*.35)):
            x,y,z=xyz[k];x-=cx;y-=cy
            xyz[k]=(cx+x*cos(a)-y*sin(a),cy+x*sin(a)+y*cos(a),z)
    if near and i%2:oval(.142,.066,.804,.006,.018,.018,0xb1c3cc,n=6)
    def joint(c0,c1,scale,col,k=246):
        start=len(pts)
        for h,r in ((-.96,.22),(-.41,.92),(.45,.9),(.97,.19)):
            for j in range(7):
                a=tau*j/7
                p=V((scale[0]*r*cos(a),scale[1]*r*sin(a),scale[2]*h))
                emit(c0+p,col,k,other=c1+p)
        connect(start,7,4)
    for s in (-1,1):
        leanArm=rand.uniform(.04,.12)
        shoulder=V((lean*.83,s*.166*width+tilt*.75,.881))
        elbow=V((leanArm+.073,s*.236,.664))
        hand=V((.353,s*.125,.613))
        if i%4==0:hand=V((.326,.048*s,.844))
        if i==3:hand=V((.243,.075*s,1.0))
        if i in (6,9) and s==1:elbow.z=.99;hand=V((.197,.256,1.263))
        raised=V((.103,.165*s*width,.887+rise))
        bend=V((.213,.314*s,1.043+rise))
        fist=V((.182,.314*s,1.284+rise))
        if i%3 and not (s<0 and i%4==1):
            # Start an upward gesture with the elbow already flexed out.
            elbow=V((.147,.327*s,.798))
            hand=V((.337,.28*s,.938))
        if i%3==0 or (s<0 and i%4==1):
            bend=V((.205,.195*s,.762+rise));fist=V((.345,.053*s,.994+rise))
        if i in (4,8) and s<0:
            bend=V((.245,.287*s,.868+rise));fist=V((.391,.124*s,1.036+rise))
        joint(shoulder,raised,(.087,.091,.082),lightTop,1)
        joint(elbow,bend,(.053,.054,.054),skin)
        joint(hand,fist,(.046,.043,.055),skin)
        sleeve=shoulder.lerp(elbow,.63)
        sleeveUp=raised.lerp(bend,.63)
        # Round the sleeve over the deltoid with caps over the arm seams.
        collar=shoulder.lerp(sleeve,.27)
        collarUp=raised.lerp(sleeveUp,.27)
        sweep([shoulder-(sleeve-shoulder).normalized()*.042,collar,sleeve],[.055,.091,.071],lightTop,1,8,
              [raised-(sleeveUp-raised).normalized()*.044,collarUp,sleeveUp],True)
        sweep([collar,sleeve,elbow,elbow.lerp(hand,.32),hand],[.049,.056,.05,.049,.028],skin,246,6,
              [collarUp,sleeveUp,bend,bend.lerp(fist,.32),fist],True)
        sweep([hand-(hand-elbow).normalized()*.022,hand,hand+(hand-elbow).normalized()*.073],
              [.027,.045,.025],skin,246,5,[fist-(fist-bend).normalized()*.022,fist,fist+(fist-bend).normalized()*.073],True)
        if near:
            def digit(base,arm,dy,length):
                a=(base-arm).normalized()
                return [base+a*.029+V((0,dy*.56,0)),base+a*length+V((0,dy,0)),base+a*(length+.014)+V((-.006,dy,-.009))]
            for z in range(4):
                spread=(z-1.5)*.017
                sweep(digit(hand,elbow,spread,.092),[.012,.009,.006],skin,246,4,
                      digit(fist,bend,spread*1.4,.147 if i%4==1 and z==0 else .091),True)
            if (i+s)%4==0:sweep([elbow.lerp(hand,.79),elbow.lerp(hand,.89)],.038,ink,246,7,[bend.lerp(fist,.79),bend.lerp(fist,.89)])
        hip=V((0,s*.088,.457));knee=V((.36,.117*s,.432));foot=V((.353,.127*s,.096))
        high=hip+V((.078,0,rise))
        raisedKnee=knee+V((-.057,0,.073))
        joint(knee,raisedKnee,(.077,.076,.075),pants)
        sweep([hip,knee,foot],[.091,.072,.044],pants,246,7,[high,raisedKnee,foot],True)
        sweep([foot-V((.06,0,0)),foot+V((.122,0,-.031))],[.064,.049],white,246,5,ends=True)
    actor=save('Supporter %02d'%(variant+1),'fan')
    actor.hide_render=True;actor.hide_set(True)
supporters=bpy.data.collections.new('Grandstand seating')
scene.collection.children.link(supporters)
for j,seat in enumerate(seats):
    x,y,z,heading,scale,brightness,variant,shirt=seat
    inst=bpy.data.objects.new('Seat %04d'%j,bank[variant].data)
    inst.location=(x,y,z);inst.rotation_euler.z=heading;inst.scale=(scale,)*3
    inst.color=tuple(((shirt>>k&255)/255.)**2.2 for k in (16,8,0))+(1.,)
    inst['Shirt']=shirt;inst['Shade']=brightness;inst['Supporter']=variant
    supporters.objects.link(inst)
for obj in (net,frame):
    mirror=bpy.data.objects.new(obj.name+' | west',obj.data);scene.collection.objects.link(mirror)
    mirror.location.x=-12.5;mirror.rotation_euler.z=pi
# Stand-in confined to the editable scene. The game uses its own wave solver.
poolMesh=bpy.data.meshes.new('Water plane')
poolMesh.from_pydata([(-13.5,-10,0),(13.5,-10,0),(13.5,10,0),(-13.5,10,0)],[],[(0,1,2,3)])
poolObject=bpy.data.objects.new('Preview | pool level',poolMesh);scene.collection.objects.link(poolObject)
preview=bpy.data.materials.new('Preview | reflective pool');preview.use_nodes=True
preview.diffuse_color=(.009,.38,.49,1.)
nodes=preview.node_tree.nodes;wire=preview.node_tree.links.new
bs=nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.004,.266,.348,1)
bs.inputs['Roughness'].default_value=.112
bs.inputs['Metallic'].default_value=.29
tex=nodes.new('ShaderNodeTexNoise');tex.location=(-640,-150)
tex.inputs['Scale'].default_value=89.;tex.inputs['Detail'].default_value=3.
ripple=nodes.new('ShaderNodeBump');ripple.location=(-300,-80)
ripple.inputs['Strength'].default_value=.54;ripple.inputs['Distance'].default_value=.034
wire(tex.outputs['Fac'],ripple.inputs['Height']);wire(ripple.outputs['Normal'],bs.inputs['Normal'])
poolMesh.materials.append(preview)
scene.world=bpy.data.worlds.new('Pool daylight');scene.world.color=(.42,.55,.77)
sun=bpy.data.lights.new('Clerestory','SUN');sun.energy=2.2
light=bpy.data.objects.new('Clerestory',sun);light.rotation_euler=(.53,-.5,.52);scene.collection.objects.link(light)
camera=bpy.data.objects.new('Waterline',bpy.data.cameras.new('Waterline'));scene.collection.objects.link(camera)
camera.location=(-11.,8.3,5.);camera.rotation_euler=(V((2.,-.5,1.))-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.lens=27;scene.camera=camera
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            area.spaces.active.region_3d.view_perspective='CAMERA'
            area.spaces.active.overlay.show_overlays=False
            area.spaces.active.shading.color_type='VERTEX'
scene['Readme']='Pool water, officials, scoreboard digits and team colours are added by the game. Edit the linked seat masters or the Cheer shape key, then run ExportArena.py.'
for img in bpy.data.images:
    path="//"+img.name
    img.filepath="//"+"x"*120
    img.filepath=path
    for packed in img.packed_files:
        packed.filepath="//"+"x"*120
        packed.filepath=path
bpy.ops.wm.save_as_mainfile(filepath=str(Path('Art/Arena.blend').resolve()),compress=True)
runpy.run_path(str(Path('Tools/ExportArena.py').resolve()))
