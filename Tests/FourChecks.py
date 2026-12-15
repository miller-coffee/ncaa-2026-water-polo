"""Run from the project root with Python and NumPy after exporting the swimmer."""
import numpy as np
data,indices,motion,links,joints=[],[],[],[],[]
with open('Content/League/Four.bin','rb') as f:
    def read(kind,*shape):
        return np.fromfile(f,kind,int(np.prod(shape))).reshape(shape)
    assert f.read(4)==b'WPF4'
    counts=read('<i4',10)
    assert np.all((counts>1)&(counts<500))
    for i in range(2):
        n,ii=read('<i4',2)
        assert 0<n<100000 and 0<ii<600000 and ii%3==0
        data.append(read('<f4',n,10))
        indices.append(read('<i4',ii//3,3))
    n=sum(map(len,data))
    skin=read('u1',n,8)
    assert np.all(skin[:,:4]<18) and np.all(skin[:,4:].sum(axis=1)==255)
    expressions=[]
    for count in counts:
        points=[]
        clip=[]
        for j in range(count):
            points.append(read('<f4',8,3))
            joint=read('<f4',18,7)
            assert np.isfinite(joint).all()
            assert np.allclose(np.linalg.norm(joint[:,3:],axis=1),1,atol=1.e-5)
            joints.append(joint)
            expressions.append(read('<f4',2))
            clip.append(read('<i2',n,3))
        links.append(np.array(points))
        motion.append(np.array(clip,dtype='f')/20000.)
    assert not f.read(1), "unexpected trailing performance data"

joints=np.array(joints)
contacts=np.concatenate(links)
# Both elbows and the head must coincide with their named pivots.
assert np.allclose(contacts[:,[1,4,7]],joints[:,[6,13,3],:3],atol=1.e-5)
# The ball attachment must stay on the same arc relative to the palm.
reach=np.linalg.norm(contacts[:,6]-joints[:,14,:3],axis=1)
assert np.ptp(reach)<.0001 and .10<reach[0]<.15
# Exercise every pair of timed sculls and crawl samples, including when
# possession and crawl have opposing wrist orientations. The guide must
# keep each of the three spherical interpolations away from a sign flip.
sets=np.split(joints,np.cumsum(counts)[:-1])
def slerp(a,b,t):
    dot=(a*b).sum(axis=-1,keepdims=True)
    assert np.abs(dot).min()>.08, "ambiguous wrist rotation"
    theta=np.arccos(np.clip(np.abs(dot),0.,.9999999))
    return (a*np.sin((1.-t)*theta)+b*np.sign(dot)*np.sin(t*theta))/np.sin(theta)
palm=lambda i:sets[i][:,13:15,3:].astype(float)
for t in np.linspace(0,1,21):
    start=slerp(palm(2),palm(0),t)[:,None]
    end=slerp(palm(0)[:,None],palm(1)[None,:],t)
    mid=slerp(start,end,t)
    assert np.allclose(np.linalg.norm(mid,axis=-1),1.,atol=.0001)
    if t>0:
        turn=np.abs((mid*previous).sum(axis=-1))
        assert turn.min()>.97, "wrist flipped during transition"
    previous=mid
for a,b in ((5,6),(6,7),(8,9),(9,10),(12,13),(13,14),(15,16),(16,17)):
    length=np.linalg.norm(joints[:,a,:3]-joints[:,b,:3],axis=1)
    assert np.ptp(length)<.001, (a,b,length.min(),length.max())
for attributes,faces in zip(data,indices):
    assert np.isfinite(attributes).all()
    assert faces.min()>=0 and faces.max()<len(attributes)
for i,(clip,points) in enumerate(zip(motion,links)):
    assert np.isfinite(points).all()
    assert np.max(np.linalg.norm(np.diff(clip,axis=0),axis=-1))<.25, i
    if i in (0,1,2,7,8,9):
        assert np.allclose(clip[0],clip[-1],atol=.002), i
        assert np.allclose(points[0],points[-1],atol=.002), i
for before,after in ((2,3),(3,4),(2,5),(3,9),(9,4)):
    assert np.allclose(motion[before][-1],motion[after][0],atol=.002)
    assert np.allclose(links[before][-1],links[after][0],atol=.002)
for hand in [0,3]:
    z=links[1][:,hand,2]
    assert z.min()<-.35 and z.max()>.055
print(f"Passed - {n} vertices, {sum(counts)} samples, six loops, five transitions, both crawl recoveries, {counts[0]*counts[1]} wrist paths")

# Check the actual openings in head space through the celebration.
face=motion[7][:,len(data[0]):]
heads=sets[7][:,3]
p=face-heads[:,None,:3]
q=-heads[:,None,3:6]
v=p+2*np.cross(q,np.cross(q,p)+p*heads[:,None,6:])
eye=np.isclose(data[1][:,6],-.08)
for side in [-1,1]:
    mask=eye&(v[0,:,2]*side>0)
    center=mask&(abs(data[1][:,0])<.22)
    aperture=np.ptp(v[:,center,1],axis=1)
    closed=aperture<.0019
    assert aperture.min()<.0007 and aperture.max()>.006
    assert np.count_nonzero(closed[1:] & ~closed[:-1])==4
    assert np.ptp(v[:,center,2].mean(axis=1))>.003
# Verify the head-local focus target used for the cinematic camera.
target=np.array([.098,.09386,-.00356])
assert np.max(np.linalg.norm(v[:,eye].mean(axis=1)-target,axis=1))<.004
teeth=np.isclose(data[1][:,6],-.29)
assert np.ptp(np.ptp(v[:,teeth,1],axis=1))>.015
# Distinguish jaw travel from movement of the entire dental arch.
travel=np.linalg.norm(np.ptp(v[:,teeth],axis=0),axis=1)
assert np.count_nonzero(travel<.00025)>400 and np.count_nonzero(travel>.015)>400
# Upper arch in head space. Limit projected width and require the sides
# to turn behind the front incisors instead of a straight tooth strip.
arch=v[0,teeth][travel<.00025].copy()
arch[:,2]-=.5*(arch[:,2].max()+arch[:,2].min())
assert .042<np.ptp(arch[:,2])<.049
frontRow=arch[abs(arch[:,2])<.005,0].mean()
for side in (-1,1):
    back=arch[arch[:,2]*side>.020,0]
    assert len(back)>20 and frontRow-back.mean()>.010
tongue=np.isclose(data[1][:,6],-.51)
assert np.ptp(v[:,tongue,1].mean(1))>.010
signals=np.split(np.asarray(expressions),np.cumsum(counts)[:-1])[7]
assert len(signals)==193 and np.isfinite(expressions).all()
assert np.min(expressions)>=0 and np.max(expressions)<=1
assert np.all(np.ptp(signals,axis=0)>.7)
assert np.abs(np.diff(signals,axis=0)).max()<.18
print("Passed - stable upper teeth, articulated jaw, tongue motion and smooth expression signals")
# The guard vents use negative UV.x on team-colour geometry. They
# should remain rigid in head space, unlike the ties below the chin.
guards=(data[1][:,0]<-1.9)&(data[1][:,6]>.5)
for side in (-1,1):
    pad=guards&(v[0,:,2]*side>0)
    assert pad.sum()>500 and np.ptp(v[:,pad],axis=0).max()<.00025
    assert .088<np.max(v[0,pad,2]*side)<.099
navy=(data[1][:,2]<.13)&(data[1][:,4]>.018)&(data[1][:,6]==0)
tie=navy&(v[0,:,1]<-.014)&(v[0,:,1]>-.08)&(abs(v[0,:,2])<.025)
assert tie.sum()>100
tieY=v[:,tie,1].mean(1)
assert .011<np.ptp(tieY)<.025 and np.corrcoef(tieY,signals[:,1])[0,1]<-.98
chest=data[0][:,8]>1.01
assert chest.sum()>200 and data[0][chest,9].max()==0
assert data[0][:,8].max()<=2
print("Passed - both guard profiles, tie travel relative to jaw and separate chest UVs")
# Track the same surface vertices through the fist pump. This catches a
# collapse at the hinge that a test of bone lengths alone would miss.
for arm in (5,12):
    pivot=sets[7][:,arm+1,:3]
    skinPoints=motion[7][:,:len(data[0])]
    region=np.linalg.norm(skinPoints[0]-pivot[0],axis=1)<.061
    assert np.count_nonzero(region)>40
    # Pass the ball correction smoothly through the throwing elbow.
    follow=data[0][region,5]
    if arm==12:assert follow.min()>.19 and follow.max()<.32
    else:assert follow.max()==0
    radius=np.linalg.norm(skinPoints[:,region]-pivot[:,None,:],axis=2)
    assert np.ptp(np.median(radius,axis=1))<.005
    assert radius.min()>.018 and radius.max()<.075
print("Passed - four blinks, gaze shift, face focus, dental arch, both elbows and ball adjustment")

