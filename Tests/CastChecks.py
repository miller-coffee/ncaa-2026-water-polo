"""Validate the cast slices against the baked swimmer. Run from the project root."""
import numpy as np

with open('Content/League/Four.bin','rb') as source,open('Content/League/Cast.bin','rb') as f:
    def read(dtype,*shape):
        return np.fromfile(f,dtype,int(np.prod(shape))).reshape(shape)

    assert f.read(4)==b'WPC3' and source.read(4)==b'WPF4'
    source.seek(40,1)
    axes=read('<f4',3,3)
    assert np.allclose(axes@axes.T,np.eye(3),atol=1e-5)

    def triangles(n,count):
        assert count>0 and count%3==0
        tri=read('<i4',count//3,3)
        assert tri.min()==0 and tri.max()==n-1
        assert (tri!=np.roll(tri,1,axis=1)).all()
        return tri

    for section in range(2):
        total,indices=np.fromfile(source,'<i4',2)
        source.seek(int(total)*40+int(indices)*4,1)
        assert read('<i4',1)[0]==total
        basis=read('<f4',total,3,3)
        assert np.isfinite(basis).all()
        counts=[]
        for part in range(4):
            n,count=read('<i4',2)
            ids=read('<i4',n)
            assert min(ids)>=0 and max(ids)<total and len(np.unique(ids))==n
            triangles(n,count)
            counts.append(n)
            if part==2 and section==0:
                assert np.max(abs(basis[ids,1]))>.001
                assert np.max(abs(basis[ids,2]))>.01
        assert counts[0]>counts[1]>0 and counts[2]>counts[3]>0
        print('skin' if not section else 'detail',counts)
    for digit in range(1,10):
        n,count=read('<i4',2)
        points=read('<f4',n,3)
        assert np.isfinite(points).all() and np.min(points[:,2])>.75
        assert points[:,1].min()<-.04 and points[:,1].max()>.04
        triangles(n,count)
    assert not f.read(1)
print('Swimmer and official meshes, facial and hand shapes, and cap markings passed.')
