"""Run in Blender with Art/Four.blend open. Inspect both elbows in every clip."""
import bpy
import json

scene=bpy.context.scene
rig=next(ob for ob in scene.objects if ob.type=='ARMATURE')
frames=scene.frame_current
maximum=0.
count=0
try:
    for name,(start,length,stride) in json.loads(scene['ClipMap']).items():
        for index in range(length):
            scene.frame_set(start+index*stride)
            for suffix in ('.L','.R'):
                arm,hinge,ulna,hand,axilla=[rig.pose.bones[n+suffix] for n in
                    ('Arm','Hinge','Ulna','Palm','Axilla')]
                assert (hinge.head-arm.head).length<.0001
                assert (arm.tail-ulna.head).length<.0001
                assert (hinge.tail-ulna.head).length<.0001
                assert (ulna.tail-hand.head).length<.0001
                # A hinge preserves its transverse axis during flexion.
                a=hinge.bone.tail_local-hinge.bone.head_local
                b=ulna.bone.tail_local-ulna.bone.head_local
                axis=a.cross(b).normalized()
                actual=hinge.vector.cross(ulna.vector).normalized()
                for bone in (hinge,ulna):
                    rotation=(bone.matrix@bone.bone.matrix_local.inverted()).to_3x3()
                    error=(actual-rotation@axis).length
                    maximum=max(error,maximum)
                    assert error<.001,(name,index,bone.name,error)
                chest=rig.pose.bones['Thorax']
                point=(chest.bone.matrix_local@chest.matrix.inverted())@axilla.head
                assert .16<point.y*(1 if suffix=='.L' else -1)<.204
                assert .45<point.z<.545
                count+=1
finally:
    scene.frame_set(frames)
print('Passed',count,'arm poses, shoulder travel and hinge alignment. Maximum axis error',maximum)
