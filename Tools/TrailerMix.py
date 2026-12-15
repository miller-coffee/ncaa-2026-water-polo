"""Build the stereo trailer mix at 48 kHz. Cue times refer to the original song."""
from pathlib import Path
import wave
import numpy as np

R=48000
base=Path('Content/League/Audio')
def read(name):
    return np.fromfile(base/(name+'.pcm'),'<i2').astype(np.float32)/32768.
song=read('StadiumToLobby').reshape(-1,2)
N=R*48
track=np.zeros((N,2),np.float32)
track[:len(song)-162*R]=song[162*R:]
rng=np.random.default_rng(26)
t=162+np.arange(N)/R
vol=np.interp(t,[162,162.47,173,178.1,178.2,178.65,179.2,186.98,187.6,189.29,189.42,195.17,195.4,197.4,197.6,198.34,200.6,204.63,204.7,209.68,209.955],[0,.98,1,.95,.69,.69,.99,1,.43,.48,.95,.95,.72,.92,.71,.86,.96,.99,.86,.9,0])
track*=vol[:,None]
def place(at,x,level=1,pan=0,fade=.025,room=False):
    start=round((at-162)*R)
    n=min(len(x),N-start)
    if n<1:return
    src=x[:n]*level*np.minimum(1,np.arange(n,0,-1)/(R*fade))
    track[start:start+n]+=src[:,None]*np.sqrt([1-pan,1+pan])
    if room:
        for i,sec in enumerate([.073,.122,.186,.274,.342,.436,.617,.81]):
            dur=min(n,N-start-round(sec*R))
            if dur>0:track[start+round(sec*R):start+round(sec*R)+dur,i%2]+=src[:dur]*(.33*.765**i)
def fx(at,key,level=1,pitch=1,pan=0,dur=20,off=0):
    a=read(key)[round(off*24000):round((off+dur)*24000)]
    x=np.interp(np.arange(0,len(a)-1,pitch/2),np.arange(len(a)),a)
    if key=='Splash':
        x=np.convolve(x,np.hanning(10)/4.5,'same')*.72
    place(at,x*np.minimum(1,np.arange(len(x))/(R*.018)),level,pan,min(.42,len(x)/R*.23),key in ['Splash','Eject'])
def bass(at,strength=1,drop=1):
    a=np.arange(R)/R
    env=np.minimum(a*300,1)*np.exp(-5.3*a)
    wave=np.sin(2*np.pi*drop*(47*a+1.92*(1-np.exp(-a*53))))+.36*np.sin(2*np.pi*92*a)
    place(at,wave*env,.25*strength,0,.16,True)
def sweep(at,dur=.36,level=1):
    x=np.arange(int(R*dur))/R
    for channel in [-1,1]:
        w=rng.standard_normal(len(x))
        w=np.convolve(w,np.hanning(23)/6,'same')-np.convolve(w,np.hanning(160)/48,'same')
        env=(x/dur)**2.45
        place(at-dur,w*env,.175*level,channel*.81,.015)
        place(at,w[::-1]*env[::-1],.079*level,-channel*.81,.08)
def whistle(at):
    a=np.arange(int(R*.34))/R
    place(at,.092*np.sin(17600*a+1.8*np.sin(220*a))*np.sin(np.pi*a/.34),1,0,.05,True)
fx(162,'Stands',.74,.97,-.27,25)
fx(184,'Stands',.53,1.04,.29,21)
fx(162,'Cheer',1.14,1.07,.4,5.2)
fx(164.92,'Applause',.24,1.06,-.12,1.9)
fx(167.81,'Splash',.68,.74,-.45)
fx(169.35,'Chant',.41,1.06,.24)
whistle(171.4)
fx(171.52,'Call',.43,1,-.41,4.25)
fx(172.01,'Stroke',4.4,.92,.24)
for i,at in enumerate([172.27,173.23,173.68,174.12,174.64,175.04,175.82,176.23,176.87,177.56,180.74,181.2,181.68,182.1,182.61,183.07,183.48,185.07,186.18,191.98,192.49,193.31,193.74,195.25,197.51,198.63,201.97]):
    fx(at,'Splash',.67 if i%3 else .84,.84+rng.random()*.63,(-1)**i*.45)
fx(178.15,'Eject',.78,.98)
fx(178.48,'Cheer',1.12,1.11,.24,4)
fx(180.5,'Stroke',5.2,1.18,-.25,3.48)
fx(185.97,'Cheer',1.55,1.08,.16,1.61)
fx(186.04,'Applause',.42,.94,-.26,1.42)
for i in range(4):
    bass(187.63+i*.448,.74,1.5)
    fx(187.63+i*.448,'Tick',.66,.91)
fx(191.18,'Cheer',1.02,.84,.29,4.16)
fx(192.42,'Call',.49,.93,-.38,2.8)
fx(197.49,'Cheer',1.72,.95,-.2,7.37)
fx(197.57,'Applause',.42,1.02,.26,5.42)
fx(198.28,'Chant',.63,.94,.09)
fx(201.86,'Cheer',1.14,1.1,.35,4.33)
for hit in [162.5,166.09,169.68,171.47,173.27,178.2,180.45,186.06,189.42,191.21,195.25,197.5,198.38,201.97,204.65,206.44]:
    bass(hit,1.21 if hit in [197.5,204.65] else .87)
    sweep(hit,.60 if hit in [197.5,204.65] else .34)
for hit in [164.29,167.88,175.29,176.86,183.59,184.49,187.62,193.45,194.35,195.7,196.14,199.51,203.2]:
    sweep(hit,.23,.65)
sweep(204.65,1.38,.8)
# Soft ceiling catches coincident peaks without pumping the entire music bed.
track*=np.minimum(1,(t-162)/.29)[:,None]
track=.924*np.tanh(track*1.23)
print('Seconds, peak, RMS',N/R,np.abs(track).max(),np.std(track))
with wave.open('Intermediate/SpotMix.wav','wb') as f:
    f.setparams((2,2,R,0,'NONE','not compressed'))
    f.writeframes((track*32767).astype('<i2').tobytes())
