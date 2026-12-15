"""Export the open Arena.blend to the game. Local coordinates in metres."""
from pathlib import Path
import struct
import bpy
import numpy as np
def read(items,field,n,kind='f'):
    data=np.empty((len(items),n),kind)
    items.foreach_get(field,data.ravel())
    return data
scene=bpy.context.scene
parts=sorted([o for o in scene.objects if 'KitIndex' in o],key=lambda o:o['KitIndex'])
seats=sorted([o for o in scene.objects if 'Supporter' in o],key=lambda o:o.name)
path=Path('Content/League/Arena.bin')
tmp=path.with_suffix('.part')
with tmp.open('wb') as out:
    out.write(struct.pack('<4sII',b'WVA1',len(parts),len(seats)))
    for index,ob in enumerate(parts):
        assert ob['KitIndex']==index
        mesh=ob.data
        mesh.calc_loop_triangles()
        tri=read(mesh.loop_triangles,'vertices',3,'i')
        p=read(mesh.vertices,'co',3)
        normals=read(mesh.vertices,'normal',3)
        uv=np.zeros((len(p),2),'f')
        uv[read(mesh.loops,'vertex_index',1,'i')[:,0]]=read(mesh.uv_layers['Surface'].data,'uv',2)
        uv[:,1]=1.-uv[:,1]
        if index==3:normals=p/.11
        if np.any(np.linalg.norm(normals,axis=1)<.5):
            normals[np.linalg.norm(normals,axis=1)<.5]=(0,0,1)
        delta=np.zeros_like(p)
        if index>=4:delta=read(mesh.shape_keys.key_blocks['Cheer'].data,'co',3)-p
        record=np.zeros((len(p),12),'<f4')
        record[:,:11]=np.column_stack((p,normals,uv,delta))
        assert np.isfinite(record).all()
        col=read(mesh.color_attributes['Pigment'].data,'color',4)
        colors=record.view('u1')[:,44:]
        colors[:,:3]=np.rint(255*np.clip(col[:,:3],0.,1.)**(1/2.2))
        colors[:,3]=read(mesh.attributes['Finish'].data,'value',1,'i')[:,0]
        out.write(struct.pack('<II',len(p),tri.size))
        record.tofile(out);tri.tofile(out)
    for seat in seats:
        out.write(struct.pack('<6fII',*seat.location,seat.rotation_euler.z,seat.scale.x,seat['Shade'],seat['Supporter'],seat['Shirt']))
tmp.replace(path)
print('Arena library:',len(parts),'parts,',len(seats),'spectators,',path.stat().st_size,'bytes')
