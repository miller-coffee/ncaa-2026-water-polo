"""Build the in-game rigs from CC0 MPFB base.obj, default weights and targets."""
from pathlib import Path
import numpy as np,json
root=Path('Intermediate/research')
mesh=(root/'base.obj').read_text()
xyz=np.array([line.split()[1:4] for line in mesh.splitlines() if line.startswith('v ')],float)
tex=np.array([line.split()[1:3] for line in mesh.splitlines() if line.startswith('vt ')],float)
tex[:,1]=1.-tex[:,1]
body=mesh.split('g body')[1].split('\ng ')[0]
quads=np.array([[tuple(int(n)-1 for n in p.split('/')[:2]) for p in line.split()[1:]] for line in body.splitlines() if line.startswith('f ')])
weights=json.loads((root/'weights.default.json').read_text())['weights']
skin=np.zeros((len(xyz),7))
for bone,values in weights.items():
    if not values:continue
    idx=next((j for j,prefix in enumerate(['upperarm','lowerarm',('wrist','metacarpal','finger'),'upperleg','lowerleg',('foot','toe')],1) if bone.startswith(prefix)),0)
    d=np.array(values);skin[d[:,0].astype(int),idx]+=d[:,1]
skin/=np.maximum(1e-6,skin.sum(axis=1))[:,None]
def sculpt(v,name,w):
    d=np.loadtxt(root/(name+'.target'))
    v[d[:,0].astype(int)]+=d[:,1:]*w
for n,w in [('caucasian',.45),('african',.35),('asian',.2),('universal',.94)]:
    sculpt(xyz,next(root.glob(n+'*.target')).stem,w)
for n,w in [('torso-vshape-incr',.26),('torso-muscle-dorsi-incr',.35),('torso-muscle-pectoral-incr',.19)]:sculpt(xyz,n,w)
# Retain independent muscle weights, including both sides of the lip seam.
def channel(*prefix):
    result=np.zeros(len(xyz))
    for name,d in weights.items():
        if name.startswith(prefix) and d:
            array=np.array(d)
            result[array[:,0].astype(int)]+=array[:,1]
    return np.clip(result,0,1)
rig=json.loads((root/'rig.default.json').read_text())
p=xyz[:,[2,0,1]]*.1
def knuckle(bone):
    group=rig[bone]['head']['cube_name']
    chunk=mesh.split('g '+group+'\n')[1].split('\ng ')[0]
    idx=np.unique([int(n.split('/')[0])-1 for line in chunk.splitlines() if line.startswith('f ') for n in line.split()[1:]])
    return p[idx].mean(0)
# Bake a closed-hand target by rotating the three phalanges, starting
# at the distal knuckle. Runtime grip blends this with the open palm.
curl=np.zeros_like(p)
for sign,side in ((1,'.L'),(-1,'.R')):
    for finger in range(1,6):
        bones=[f'finger{finger}-{n}'+side for n in (1,2,3)]
        joints=[knuckle(k) for k in bones]
        inward=np.array([-.2,-.69*sign,-.70]) if finger!=1 else np.array([-.52,.42*sign,-.67])
        axis=np.cross(joints[2]-joints[0],inward)
        axis/=np.linalg.norm(axis)
        for n,bone in enumerate(bones):
            w=channel(bone)
            mask=w>0
            q=p[mask].copy()
            for k in range(n,-1,-1):
                angle=([.45,.61,.57] if finger==1 else [1.29,1.56,1.09])[k]
                d=q-joints[k]
                q=joints[k]+d*np.cos(angle)+np.cross(axis,d)*np.sin(angle)+np.outer(d@axis,axis)*(1.-np.cos(angle))
            curl[mask]+=(q-p[mask])*w[mask,None]
motion=np.column_stack((channel("jaw"),channel("oris01","oris07"),channel("oris03","oris05"),
    channel("levator05"),channel("risorius03"),channel("oculi01"),channel("orbicularis03"),
    channel("orbicularis04"),channel("clavicle","shoulder01"),curl))
# The supplied diffuse map has a painted bruise under one eye. Use the
# unmarked half of the head UV island for both sides. Map the whole island
# so interpolation never crosses the bruise at the edge of the eyelid.
# The original coordinates still define LOD clusters and UV seams.
face_uv=np.zeros(len(tex),bool)
face_uv[np.argmin(np.linalg.norm(tex-[.835,.485],axis=1))]=True
uv_quads=quads[:,:,1]
while True:
    count=face_uv.sum()
    face_uv[uv_quads[face_uv[uv_quads].any(axis=1)]]=True
    if face_uv.sum()==count:break
assert 3000 < count < 3400, "Unexpected head UV layout"
mid=(tex[face_uv,1].min()+tex[face_uv,1].max())*.5
clean_tex=tex.copy()
clean_tex[face_uv,1]=mid+np.abs(tex[face_uv,1]-mid)
variants=[{}, {'head-square':.49,'chin-width-incr':.36,'nose-width3-incr':.32},
          {'head-oval':.39,'chin-prominent-incr':.34,'nose-width3-decr':.33},
          {'l-cheek-bones-incr':.61,'r-cheek-bones-incr':.61,'chin-width-decr':.44,'mouth-scale-horiz-incr':.35},
          {'head-square':.31,'chin-prominent-incr':.32,'nose-width3-incr':.57,'mouth-scale-horiz-incr':.31}]
if __name__ == '__main__':
    with open('Content/League/Freestyle.bin','wb') as out:
     out.write(b'WPR2')
     for index,settings in enumerate(variants+[{}]):
        v=xyz.copy()
        for name,w in settings.items():sculpt(v,name,w)
        v=v[:,[2,0,1]]*.1
        # Group complete faces, so the fabric and skin always share a watertight border.
        x,y,z=v[quads[:,:,0]].mean(axis=1).T
        cloth=np.zeros(len(z),int)
        cloth[(z<.204)&(z>-.102)&(np.abs(y)<.32)]=2
        cloth[z>.794+.466*x-.125*np.abs(y)]=1
        # Ease the stair steps at the brow onto the edge of the cap. Move
        # the shared loop once, before separating skin and fabric by material.
        rim=np.intersect1d(quads[cloth==0,:,0],quads[cloth==1,:,0])
        rx,ry,rz=v[rim].T
        bias=np.clip((rx-.066)/.04,0.,1.)
        shift=(.795+.466*rx-.125*np.abs(ry)-rz)*bias
        v[rim,2]+=np.clip(shift*.86,-.0055,.0055)
        v[rim,0]+=.001*bias
        faces=quads[:,[0,1,2,0,2,3]].reshape(-1,3,2)
        flags=cloth.repeat(2)
        for fabric in (False,True):
            f=faces[(flags>0)==fabric]
            flags2=flags[(flags>0)==fabric]
            idx=f[:,:,0].flatten()
            pixels=tex[f[:,:,1].flatten()]
            pos=v[idx]
            code=flags2.repeat(3)[:,None]
            data=np.column_stack((pos,clean_tex[f[:,:,1].flatten()],skin[idx,1:],code,motion[idx]))
            if index==5:
                # Preserve UV islands, including the lip and ear seams.
                key=np.column_stack((np.round(pos/.024),np.floor(pixels*9),code))
                _,remap=np.unique(key,axis=0,return_inverse=True)
                remap=remap.ravel()
                data=np.array([np.bincount(remap,weights=d)/np.bincount(remap) for d in data.T]).T
            else:
                _,first,remap=np.unique(np.column_stack((f.reshape(-1,2),code)),axis=0,return_index=True,return_inverse=True)
                data=data[first]
            tri=remap.reshape(-1,3)
            tri=tri[np.all(np.diff(np.sort(tri,axis=1),axis=1)>0,axis=1)]
            print(index,fabric,len(data),len(tri))
            np.array([len(data),tri.size],dtype='<i4').tofile(out)
            data.astype('<f4').tofile(out);tri.astype('<i4').tofile(out)
