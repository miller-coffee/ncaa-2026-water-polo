"""Validate the exported arena and the visible competition dimensions."""
from pathlib import Path
import numpy as np
import struct
path=Path('Content/League/Arena.bin')
with path.open('rb') as f:
    signature,nparts,nseats=struct.unpack('<4sII',f.read(12))
    assert signature==b'WVA1' and 4<nparts<=100 and 0<nseats<=3000
    parts=[]
    dtype=np.dtype([('p','<f4',3),('n','<f4',3),('uv','<f4',2),('response','<f4',3),('rgb','u1',3),('kind','u1')])
    for i in range(nparts):
        n,count=struct.unpack('<II',f.read(8))
        assert 0<n<1800000 and count%3==0
        data=np.fromfile(f,dtype,n)
        triangles=np.fromfile(f,'<i4',count)
        assert len(data)==n and len(triangles)==count
        assert 0<=triangles.min() and triangles.max()<n
        for field in ('p','uv','n','response'):assert np.isfinite(data[field]).all()
        assert np.allclose(np.linalg.norm(data['n'],axis=1),1.,atol=.01)
        if i>=4:
            assert .1<np.max(data['response'][:,2])<1.3
            assert np.min(data['p'][:,2])>-.025
            assert np.max(data['p'][:,2])<1.42
        parts.append(data)
    for seat in range(nseats):
        x,y,z,yaw,scale,tone,model,shirt=struct.unpack('<6fII',f.read(32))
        assert abs(x)>15.6 or abs(y)>12.
        assert .85<scale<1.1 and 4<=model<nparts and tone>0
        assert x*np.cos(yaw)+y*np.sin(yaw)<-8.
    assert not f.read(1)
hall,frame,net,ball=parts[:4]
assert np.count_nonzero(hall['kind']==42)>75
assert np.allclose(np.linalg.norm(ball['p'],axis=1),.11,atol=.00001)
assert np.all((ball['uv']>=0)&(ball['uv']<=1))
# Check the clear goal opening against Simulation.cpp in local metres.
x,y,z=frame['p'].T
post=(x<0)&(np.abs(x)<.045)&(z<.92)&(z>.8)&(abs(y)>1.49)
assert abs(np.min(abs(y[post]))-1.5)<.0001
bar=(abs(x)<.045)&(z>.89)&(abs(y)>1.57)
assert abs(np.min(z[bar])-.90)<.0001
pocket=net['p'][net['kind']>232]
assert np.min(pocket[:,0])>.5 and np.max(pocket[:,0])<1.
assert np.ptp(pocket[:,1])>2.98
assert len(np.unique(pocket[:,2]))>20
print(f"Passed: {nseats} seats, {nparts-4} crowd poses, lighting and UV attributes, 22 cm ball, 3 x 0.9 m goal, back net.")
