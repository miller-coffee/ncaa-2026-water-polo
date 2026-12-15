"""Shared vertex order for the performance and cast exports. Run inside Blender."""
import bpy, json
import numpy as np
scene=bpy.context.scene
clips=json.loads(scene['ClipMap'])
assert list(clips)==['Tread','Crawl','Possession','Load','Shot','Pass','Block','Celebrate','Appeal','Set']
rig=next(o for o in scene.objects if o.type=='ARMATURE')
objects=sorted([ob for ob in scene.objects if ob.type=='MESH' and ob.parent==rig], key=lambda ob:ob.name)
def get(seq,key,n,dtype='f'):
    result=np.empty((len(seq),n),dtype)
    seq.foreach_get(key,result.ravel())
    return result
def topology(detail):
    parts=[];tris=[];offset=0;count=0
    for ob in objects:
        mesh=ob.data
        mesh.calc_loop_triangles()
        loops=get(mesh.loop_triangles,'loops',3,'i')
        vert=get(mesh.loops,'vertex_index',1,'i').ravel()
        uv=get(mesh.uv_layers[0].data,'uv',2) if mesh.uv_layers.active else np.zeros((len(vert),2),'f')
        uv[:,1]=1-uv[:,1]
        kind=np.array([s.material['surface'] for s in ob.material_slots])
        mode=kind[get(mesh.loop_triangles,'material_index',1,'i').ravel()]
        mask=(mode!=0)==detail
        if np.any(mask):
            ids=loops[mask].ravel()
            v=vert[ids]
            mat=mode[mask].repeat(3)
            rgba=get(mesh.color_attributes['Pigment'].data,'color',4)[v,:3]
            # Calibrate for the brighter stadium key relative to the Blender studio.
            rgba[mat==0]*=[.84,.827,.812]
            rgba[mat==2]=[.004,.016,.04]
            rgba[mat==1]=[1,1,1]
            reach=get(mesh.attributes['HandFollow'].data,'value',1)[v] if 'HandFollow' in mesh.attributes else np.zeros((len(v),1))
            coords=uv[ids].copy()
            surface=(mat==1).astype('f')
            if 'Finish' in mesh.attributes:
                for axis,name in enumerate(('IrisX','IrisZ')):
                    coords[:,axis]=get(mesh.attributes[name].data,'value',1)[v,0]
                finish=get(mesh.attributes['Finish'].data,'value',1)[v,0]
                surface[finish>0]=-finish[finish>0]
            facial=np.zeros((len(v),3),'f')
            if not detail:
                # Face atlas coordinates stay attached to the unposed cage.
                x,y,z=get(mesh.vertices,'co',3)[v].T
                clip=lambda a:np.clip(a,0.,1.)
                mask=clip((x-.051)/.053)*clip((z-.675)/.036)*clip((.867-z)/.023)*clip((.075-abs(y))/.016)
                projected=get(mesh.uv_layers['Face'].data,'uv',2)[ids]
                projected[:,1]=1.-projected[:,1]
                facial=np.column_stack((projected,mask))
            key=np.column_stack([v,coords,mat,facial])
            _,first,remap=np.unique(key,axis=0,return_index=True,return_inverse=True)
            data=np.column_stack([v+offset,coords,rgba,reach,surface,facial])[first]
            parts.append(data)
            tri=remap.reshape(-1,3)+count
            for lo,hi in json.loads(ob.get("NumeralRanges","[]")):
                reflected=(v[::3]>=lo)&(v[::3]<hi)
                tri[reflected]=tri[reflected,::-1]
            tris.append(tri)
            count+=len(data)
        offset+=len(mesh.vertices)
    return np.concatenate(parts),np.concatenate(tris)
