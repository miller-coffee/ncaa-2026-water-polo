"""Blender export of roster rest shapes, referee gestures, cap markings and two mesh densities."""
import sys, struct, json
from pathlib import Path
import bpy, numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path("Tools").resolve()))
from FourTopology import rig,objects,get,topology
gear,body=objects
start=len(gear.data.vertices)
parts=[topology(i) for i in (False,True)]
# Supply articulated fingers for the officials. Each finger folds about its own knuckles.
rest=np.vstack([get(ob.data.vertices,'co',3) for ob in objects])
blink=np.vstack([get(ob.data.shape_keys.key_blocks["Blink"].data,'co',3) for ob in objects])-rest
bend=rest*0
for s,suf in [(1,'.L'),(-1,'.R')]:
    for digit in range(1,6):
        names=[f'finger{digit}-{i}'+suf for i in (1,2,3)]
        a,b,c=[rig.data.bones[n].head_local for n in names]
        axis=(c-a).cross(Vector((-.2,-.69*s,-.70)) if digit!=1 else Vector((-.52,.42*s,-.67))).normalized()
        transform=Matrix.Identity(4)
        for j,name in enumerate(names):
            v=rig.data.bones[name].head_local
            angle=([.39,.54,.54] if digit==1 else [1.13,1.36,.99])[j]
            transform=transform@Matrix.Translation(v)@Matrix.Rotation(angle,4,axis)@Matrix.Translation(-v)
            group=body.vertex_groups.get(name)
            if group is None:continue
            for vert in body.data.vertices:
                for g in vert.groups:
                    if g.group==group.index:
                        bend[start+vert.index]+=np.array(transform@vert.co-vert.co)*g.weight
# Vector strokes in the plane tangent to each temple. Project the whole width to the surface.
paths=['','26,24 52,3 52,97;22,97 81,97','12,25 18,11 32,4 58,3 77,9 86,21 86,33 80,44 13,96 90,96','12,13 33,3 61,4 80,12 85,24 79,36 64,46 39,48;50,48 74,53 87,65 87,80 76,92 54,98 29,96 10,86','72,99 72,3 8,65 94,65','88,4 21,4 16,46 37,40 64,41 80,48 88,64 86,80 68,95 40,98 15,91 8,83','81,8 62,3 39,6 22,17 12,35 10,64 17,85 34,96 62,97 81,88 89,72 85,55 68,45 45,44 23,51 11,62','9,4 91,4 33,99','50,47 23,39 14,26 19,12 35,4 64,4 81,12 86,26 77,39 50,47 22,54 11,68 14,83 30,95 50,98 70,95 86,83 89,68 78,54 50,47','18,92 37,97 61,94 78,83 88,65 90,36 83,15 66,4 38,3 19,12 11,28 15,45 32,55 55,56 77,49 89,38']
tree=BVHTree.FromPolygons(rest[start:],[p.vertices[:] for p in body.data.polygons])
def number(d):
    pts=[];faces=[]
    for s in (-1,1):
        for stroke in paths[d].split(';'):
            poly=np.array([list(map(int,p.split(','))) for p in stroke.split()])
            poly=np.column_stack([.102+s*.00034*(poly[:,0]-50),.893-.000432*poly[:,1]])
            line=[]
            for a,b in zip(poly,poly[1:]):line.extend(np.linspace(a,b,max(2,int(np.linalg.norm(a-b)/.0032)),endpoint=False))
            line=np.array(line+[poly[-1]])
            tang=np.gradient(line,axis=0)
            for j,(p,t) in enumerate(zip(line,tang)):
                for k in (-1,1):
                    x,z=p+k*.00355*np.array([-t[1],t[0]])/np.linalg.norm(t)
                    hit,n,_,_=tree.ray_cast(Vector((x,s*.18,z)),Vector((0,-s,0)))
                    assert hit
                    pts.append(hit+n*.0016)
                a=len(pts)-4
                if j:faces.extend([[a,a+1,a+3],[a,a+3,a+2]])
    return pts,faces
def compact(idx,tri):
    active,order=np.unique(tri.ravel(),return_inverse=True)
    return idx[active],order.reshape(-1,3)
def sections(i,part):
    data,tri=part;ids=data[:,0].astype(int)
    x,y,z=rest[ids].T;w=abs(y);gid=np.where(ids<start,ids,-1)
    original=np.arange(len(ids))
    num=np.zeros(len(ids),bool)
    for a,b in json.loads(gear['NumeralRanges']):num|=(gid>=a)&(gid<b)
    tri=tri[~num[tri].any(axis=1)]
    high=compact(original,tri)
    # Keep seams and material boundaries separate when reducing sub-pixel details.
    face=data[:,7]<0
    ref=(face & (data[:,7]>-.6)) if i else ((z>.615)&(w<.109)) | ((w>.257)&(z>.108)&(w-z>-.196))
    if i:ref&=(x>.075)&(w<.069)
    refs=compact(original,tri[ref[tri].all(axis=1)])
    if i:tri=tri[((gid<0)| (data[:,7]==1) | (data[:,7]==0) | (data[:,7]>-.14))[tri].all(axis=1)]
    step=np.where(z>.65,.010,np.where((w>.37)&(z>.08),.015,.026))
    if i:step=np.where(gid>=0,.008,.011)
    clusters=np.column_stack([np.round(rest[ids]/step[:,None]),np.round(data[:,7]*100),gid>=0])
    _,g=np.unique(clusters,axis=0,return_inverse=True);g=g.ravel()
    def avg(a):return np.bincount(g,weights=a)[g]/np.bincount(g)[g]
    dist=sum((a-avg(a))**2 for a in (x,y,z))
    order=np.argsort(-dist);remap=np.empty(len(ids),int);remap[g[order]]=order
    tri=remap[g[tri]]
    tri=tri[(tri!=np.roll(tri,-1,axis=1)).all(axis=1)]
    low=compact(original,tri)
    # Mid-distance officials retain silhouette, eyes and arms.
    raw=part[1];limit=raw[ref[raw].all(axis=1)]
    reduced=remap[g[limit]]
    reduced=reduced[(reduced!=np.roll(reduced,-1,axis=1)).all(axis=1)]
    return (high,low,refs,compact(original,reduced))
path=Path('Content/League/Cast.bin')
with path.with_suffix('.part').open('wb') as out:
    out.write(b'WPC3')
    head=rig.data.bones['Head']
    np.array(head.matrix_local.to_3x3(),'<f4').tofile(out)
    def write(ids,tri,kind):
        out.write(struct.pack('<ii',len(ids),len(tri)*3))
        np.asarray(ids,dtype=kind).tofile(out)
        np.asarray(tri,dtype='<i4').tofile(out)
    for i,part in enumerate(parts):
        data=part[0];ids=data[:,0].astype(int)
        out.write(struct.pack('<i',len(ids)))
        np.column_stack([rest,blink,bend])[ids].astype('<f4').tofile(out)
        for idx,tri in sections(i,part):
            print('section',i,len(idx),len(tri))
            write(idx,tri,'<i4')
    for d in range(1,10):write(*number(d),'<f4')
path.with_suffix('.part').replace(path)
print('Cast exported',path.stat().st_size)
