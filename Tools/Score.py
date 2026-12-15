"""Breakwater, a 32 bar original electronic instrumental and UI cues. 24 kHz mono."""
import numpy as np
from pathlib import Path
D=Path('Content/League/Audio')
rate=24000
rng=np.random.default_rng(9874)
s=np.sin
tau=2*np.pi
beat=.5
out=np.zeros(64*rate)
def save(name,y):
    (np.clip(y,-.98,.98)*32767).astype('<i2').tofile(D/(name+'.pcm'))
def wave(length):
    return np.arange(round(length*rate))/rate
def layer(time,w):
    start=round(time*rate)%len(out)
    l=min(len(w),len(out)-start)
    out[start:start+l]+=w[:l]
    if l<len(w):out[:len(w)-l]+=w[l:]
def note(time,key,dur,gain,kind):
    t=wave(dur);f=440*2**((key-69)/12)
    p=tau*f*t;end=np.minimum((dur-t)*26,1)
    if kind=='bass':
        a=np.tanh(1.25*s(p)+.42*s(2*p)+.17*s(p*3))*np.exp(-1.3*t)
        a*=1.-.75*np.exp(-23*((t+time)%beat))
    elif kind=='pad':
        a=(s(p*.997)+s(p*1.004)+.48*s(2*p)+.22*s(3*p))*.51
        a*=np.minimum(t*4,1)*np.minimum((dur-t)*2,1)*(.33+.67*(1-np.exp(-7*((time+t)%beat))))
    else:
        a=(s(p+1.6*s(2*p)*np.exp(-19*t))+.36*s(2.006*p)+.13*s(3*p))*np.exp(-5.3*t)
    layer(time,gain*a*np.minimum(1,t*170)*end)
t=wave(.46);kick=np.sin(tau*(49*t+2.83*(1-np.exp(-47*t))))*np.exp(-10*t)
t=wave(.28);noise=rng.normal(0,1,len(t));snare=(.38*s(tau*181*t)+.32*noise)*np.exp(-17*t)
for delay in [0,.008,.018]:
    snare+=.18*np.roll(noise,int(delay*rate))*np.exp(-np.abs(t-delay)*100)
t=wave(.125);hat=np.diff(rng.normal(size=len(t)+1))*np.exp(-36*t)
roots=[38,34,41,36,38,34,36,33]
chords=[[53,57,60,64],[53,57,62,65],[53,57,60,67],[52,55,60,62],
        [53,57,62,65],[53,57,60,62],[52,55,60,64],[52,57,60,64]]
hook=[74,72,69,65,67,69,72,69,74,77,76,72,69,67,64,65]
for bar in range(32):
    start=2*bar;root=roots[bar%8]
    for n in chords[bar%8]:note(start,n,2.42,.081,'pad')
    for j in ([0,3,6,8,11,14] if bar%4!=3 else [0,3,6,10,12,15]):
        note(start+j*.125,root+([0,12,0,0,7,12][[0,3,6,8,11,14].index(j)] if j in [3,11,14] else 0),.254,.32,'bass')
    if bar not in [15,16,17,31]:
        for j in ([0,6,8,11,14] if bar%4==3 else [0,4,8,12]):layer(start+j*.125,kick*.66)
        for j in [4,12]:layer(start+j*.125,snare*.57)
        for j in range(0,16,1 if 8<=bar<16 or bar>=24 else 2):
            layer(start+j*.125+.009*(j%2),hat*(.065 if j%4==2 else .019))
    if bar<16 or bar>=20:
        for k,j in enumerate([0,3,7,10]):
            pitch=hook[(bar*4+k)%16]+(-12 if bar<4 else 0)
            for repeat in range(3):note(start+.125*j+repeat*.375,pitch,.73,.139*(.32**repeat),'lead')
    if bar in [7,15,19,23,30]:
        t=wave(1.9);layer(start+.08,rng.normal(size=len(t))*.042*(t/1.9)**3*np.minimum(1,(1.9-t)*9))
out=np.tanh(out*1.12)
out[:480]*=np.linspace(0,1,480);out[-480:]*=np.linspace(1,0,480)
save('Breakwater',out)
for name,pitches in [('Tick',[830,1244]),('Accept',[554,830,1108]),('Return',[698,466])]:
    t=wave(.25);y=0
    for j,f in enumerate(pitches):
        u=np.maximum(0,t-j*(.008 if name=='Tick' else .042))
        y+=.24*s(tau*f*u)*np.exp(-u*(63 if name=='Tick' else 30))*np.minimum(1,u*610)
    save(name,y)
t=wave(.9);y=np.zeros_like(t)
for start,length in [(0,.13),(.185,.13),(.38,.48)]:
    x=t-start;y+=np.where((x>=0)&(x<length),(.15*s(tau*2860*x+1.42*s(183*x))+.055*s(tau*3106*x))*np.clip(x*85,0,1)*np.clip((length-x)*25,0,1),0)
save('Eject',y)
