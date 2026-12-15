"""Author tournament boards, competition ball graphics and moulded grip in UV space."""
from PIL import Image,ImageDraw,ImageFont
import numpy as np
from pathlib import Path
out=Path('Art')
navy='#071932';teal='#00d9d0';blue='#06477e';light='#e8f6fa';gold='#ffca39'
font='C:/Windows/Fonts/arialbd.ttf'
heavy='C:/Windows/Fonts/ariblk.ttf'
def words(d,x,y,s,size,ink,face=heavy):
    d.text((x,y),s,font=ImageFont.truetype(face,size),fill=ink,anchor='mm',stroke_width=0)
def mark(d,x,y,r):
    for j,c in enumerate((teal,light,gold)):
        a=x+(j-1)*r*.48
        d.polygon([(a-.52*r,y+.61*r),(a+.02*r,y-.46*r),(a+.44*r,y-.61*r),(a-.1*r,y+.46*r)],fill=c)
def graphics():
    sheet=Image.new('RGB',(2048,2048),navy);d=ImageDraw.Draw(sheet)
    for i,(title,size) in enumerate([('WATER POLO',161),('CHAMPIONSHIP',147),('COLLEGE AQUATICS',126),('2026',184),('FINALS',166),('HOME',168),('GUEST',168),('PERIOD',169)]):
        top=256*i;y=top+128
        if i in (0,1,2,3,4):
            for col in range(2048):
                a=col/2048
                d.line((col,top,col,top+255),fill=(4,int(18+54*a),int(45+86*a)))
            for k in range(9):
                xx=np.arange(0,2048,5)
                yy=top+207+13*k+37*np.sin(.0062*xx+.29*k)
                d.line(list(zip(xx.tolist(),yy.tolist())),(7,79+10*k,141+7*k),width=6)
            d.rectangle((0,top+3,2047,top+9),fill=teal)
            mark(d,189,y,133)
            words(d,1070,y-7,title,size,light)
            for j in range(3):
                x=1940-j*58;d.polygon([(x-64,top+246),(x+46,top+10),(x+83,top+10),(x-27,top+246)],fill=(gold,teal,'#1377ae')[j])
        else:words(d,1024,y-5,title,size,light)
    sheet.save(out/'Circuit.png')
def rubber():
    rng=np.random.default_rng(260)
    h,w=1024,2048
    v,u=np.mgrid[:h,:w].astype(np.float32)
    t=np.pi*(.5-(v+.5)/h);a=(u+.5)*2*np.pi/w
    panel=a*6/(2*np.pi)+.21*np.sin(2*t+.3)
    f=panel%1.
    lon=np.minimum(f,1.-f)*np.cos(t)*341.
    lat=(abs(t)-.99)*326.
    cap=lat>0
    edge=np.minimum(abs(lat),np.where(cap,2000.,lon))
    col=np.zeros((h,w,3),dtype='f')+[255.,203.,7.]
    # Ink crescents wrap from the lower edge to the shoulder of alternating panels.
    side=(panel.astype(int)%2==0)
    sweep=.13+.22*np.sin(1.94*(t+.7))
    ink=((f<sweep)&side&~cap)|((1.-f<.076)&~side&~cap)
    col[ink]=[12,42,86]
    col[(abs(f-sweep)<.018)&side&~cap]=[27,181,199]
    col[(abs(f-sweep-.047)<.009)&side&~cap]=[248,242,204]
    col[cap & (lat<21)]=[10,49,92]
    col[cap & (lat>=21)&(lat<=26)]=[245,241,197]
    col[cap & (lat>26)&(lat<38)]=[9,125,175]
    col[edge<2.38]=[62,44,28]
    ball=Image.fromarray(col.astype('u1'))
    d=ImageDraw.Draw(ball)
    for i in range(6):
        x=int((i+.58-.21*np.sin(.3))*w/6)
        if i%2:
            words(d,x,498,'CURRENT',44,navy)
            words(d,x,537,'C O M P E T I T I O N',16,navy,font)
            d.line((x-99,520,x+99,520),fill=navy,width=3)
            words(d,x,577,'5',43,navy)
        else:
            mark(d,x,461,47)
            words(d,x,521,'WP 26',42,navy)
            words(d,x,554,'MATCH BALL',18,navy,font)
    for k in (0,1):
        words(d,w//2,338+k*348,'•',18,navy)
    # Offset rows of moulded pebbles follow the reducing circumference.
    row=np.floor(v/5)
    count=np.maximum(6.,np.rint(w*np.sin(np.pi*(row*5+2.5)/h)/5))
    dx=(((u+.5)*count/w+.5*(row%2))%1.-.5)*2
    dy=((v+.5)/5%1.-.5)*2
    dot=np.clip(1.-dx*dx-dy*dy,0,1)**.65
    relief=.37*dot+.036*rng.normal(size=t.shape)-2.55*np.exp(-(edge/3.1)**2)
    tone=.976+.074*dot+.011*rng.normal(size=t.shape)-.32*np.exp(-(edge/4.5)**2)
    Image.fromarray(np.clip(np.asarray(ball)*tone[:,:,None],0,255).astype('u1')).save(out/'Current.png')
    dy,dx=np.gradient(relief)
    norm=np.stack((-dx,-dy,np.ones_like(dx)),axis=2)
    norm/=np.linalg.norm(norm,axis=2)[:,:,None]
    Image.fromarray(np.uint8(127.5+127.48*norm)).save(out/'Grip.png')
if __name__=='__main__':
    graphics()
    rubber()
