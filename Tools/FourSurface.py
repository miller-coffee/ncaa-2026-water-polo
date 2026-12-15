"""Procedural periodic microrelief for the wet athlete. Requires NumPy."""
from pathlib import Path
import numpy as np
import zlib, struct
rng=np.random.default_rng(4026)
n=1024
def noise(width):
    amp=np.fft.fftfreq(n)**2
    a=np.fft.ifft2(np.fft.fft2(rng.normal(size=(n,n)))*np.exp(-19.739*width**2*(amp[:,None]+amp[None,:]))).real
    return a/a.std()
def spots(count,r0,r1,elongation):
    # Wrap each bead at the tile boundary. Randomly stretch along skin folds.
    field=np.zeros((n,n))
    for i in range(count):
        x,y=rng.uniform(0,n,2)
        r=rng.uniform(r0,r1)
        w=int(np.ceil(r*elongation+1))
        v=np.arange(-w,w+1)
        dx=(v[None,:]-x%1)/r
        dy=(v[:,None]-y%1)/(r*rng.uniform(1,elongation))
        a=np.maximum(0,1.-dx*dx-dy*dy)**1.4
        index=np.ix_((v+int(y))%n,(v+int(x))%n)
        field[index]=np.maximum(field[index],a)
    return field
def chunk(label,s):
    return struct.pack('>I',len(s))+label+s+struct.pack('>I',zlib.crc32(label+s))
def write(path,rgba):
    rows=np.array(np.clip(rgba,0,1)*255+.5,dtype='u1')
    stream=b''.join(b'\0'+row.tobytes() for row in rows)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,6,0,0,0))
        +chunk(b'IDAT',zlib.compress(stream,8))+chunk(b'IEND',b''))
def build():
    pore=spots(19000,.65,1.8,1.42)
    beads=spots(215,1.1,5.4,1.8)
    tissue=noise(16)
    small=noise(2.2)
    h=.074*noise(.68)+.08*small+.15*noise(6)-.34*pore+2.25*beads
    slope=lambda axis:.25*(np.roll(h,1,axis)-np.roll(h,-1,axis))
    rough=.39+.032*tissue+.026*small+.042*pore-.25*np.sqrt(beads)
    pigment=.5+.052*noise(42)+.047*tissue+.044*small-.16*pore-.3*spots(48,1.4,5.,1.25)
    write(Path('Art/FourSurface.png'),np.stack([.5+slope(1),.5+slope(0),rough,pigment],axis=2))
if __name__=='__main__':build()
