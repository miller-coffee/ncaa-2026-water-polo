"""Bake evaluated Blender rig and shape keys for WaterPolo's procedural mesh renderer."""
from pathlib import Path
import bpy, struct, json
import numpy as np
from mathutils import Vector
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
# Preserve the main joint frames so the player can change stroke without
# folding the shoulder, forearm or legs through the torso on a linear chord.
bones=['Pelvis','Thorax','Neck','Head']+[n+s for s in ('.R','.L') for n in
        ('Scapula','Arm','Forearm','Palm','Thigh','Calf','Foot')]
def influences():
    weights=[]
    for obj in objects:
        groups=[g.name for g in obj.vertex_groups]
        for vertex in obj.data.vertices:
            row=np.zeros(len(bones))
            for slot in vertex.groups:
                group=groups[slot.group]
                # Helpers are baked into the mesh. For cross-clip blending,
                # route them through the corresponding parent joint.
                if group.startswith('Hinge'):group='Arm'+group[-2:]
                if group.startswith('Axilla'):group='Thorax'
                if group.startswith('Ulna'):group='Forearm'+group[-2:]
                if group.startswith('finger'):group='Palm'+group[-2:]
                if group in bones:row[bones.index(group)]+=slot.weight
            order=np.argsort(-row)[:4]
            assert row[order].sum()>.01
            quant=np.floor(row[order]/row[order].sum()*255.).astype(int)
            quant[0]+=255-quant.sum()
            weights.append([*order,*quant])
    return np.array(weights,dtype='u1')
# Positions are signed fixed point in metres. Preserve topology across every take.
sections=[topology(detail) for detail in (False,True)]
path=Path('Content/League/Four.bin')
temp=path.with_suffix('.part')
with temp.open('wb') as out:
    out.write(b'WPF4')
    for frame,count,stride in clips.values():out.write(struct.pack('<i',count))
    for data,tri in sections:
        print('Surface',data.shape,tri.shape)
        out.write(struct.pack('<ii',len(data),tri.size))
        data[:,1:].astype('<f4').tofile(out)
        tri.astype('<i4').tofile(out)
    remap=np.concatenate([part[:,0].astype(int) for part,_ in sections])
    influences()[remap].tofile(out)
    for name,(start,count,stride) in clips.items():
        last=None;maxjump=0
        for k in range(count):
            scene.frame_set(start+k*stride)
            deps=bpy.context.evaluated_depsgraph_get()
            result=[]
            for obj in objects:
                ev=obj.evaluated_get(deps)
                assert len(ev.data.vertices)==len(obj.data.vertices)
                coords=get(ev.data.vertices,'co',3)
                # Exchange the two cap numbers in head space for Unreal's left-handed axes.
                if 'NumeralRanges' in obj:
                    head=rig.pose.bones['Head']
                    T=np.array(head.matrix @ head.bone.matrix_local.inverted())
                    normal=T[:3,1]
                    for lo,hi in json.loads(obj['NumeralRanges']):
                        pts=coords[lo:hi]
                        pts-=2*np.outer((pts-T[:3,3])@normal,normal)
                result.append(coords)
            points=np.concatenate(result)[remap]
            if last is not None:maxjump=max(maxjump,np.linalg.norm(points-last,axis=1).max())
            if k==0:first=points
            last=points
            links=[]
            for side in ('.R','.L'):
                b=rig.pose.bones
                palm=b['Palm'+side]
                links.extend([palm.head.lerp(palm.tail,1.28),b['Forearm'+side].head,b['Foot'+side].tail])
            palm=b['Palm.L']
            pose=palm.matrix@palm.bone.matrix_local.inverted()
            # Contact patch on the palm, plus one ball radius in the grip direction.
            links.append(pose@(palm.bone.head_local+Vector((.15,.048,-.098)).normalized()*.075+Vector((-.20,-.69,-.70)).normalized()*.097))
            links.append(b['Head'].head)
            np.array(links,'<f4').tofile(out)
            pose=[]
            for name0 in bones:
                bone=b[name0]
                q=bone.matrix.to_quaternion().normalized()
                pose.append([*bone.head,q.x,q.y,q.z,q.w])
            np.array(pose,'<f4').tofile(out)
            keys=next(ob for ob in objects if "HandFollow" in ob.data.attributes).data.shape_keys.key_blocks
            pressure=min(1.,.48*keys['Smile'].value+.46*keys['Joy'].value+.24*keys['Focus'].value+.21*keys['Sneer'].value)
            np.array([pressure,keys['Call'].value],'<f4').tofile(out)
            assert np.isfinite(points).all() and np.abs(points).max()<1.62
            np.rint(points*20000).astype('<i2').tofile(out)
        print(name,'peak movement (m)',round(float(maxjump),3),'endpoint difference',round(float(np.linalg.norm(first-last,axis=1).max()),4))
        if name in ('Tread','Possession','Crawl'):assert np.linalg.norm(first-last,axis=1).max()<.002
temp.replace(path)
print('Written',path,path.stat().st_size)
