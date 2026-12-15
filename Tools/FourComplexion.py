"""Generate the swimmer's UV1 maps from anatomical landmarks in millimetres.
R: pigment and follicle occlusion, G: dynamic folds, B: vascular warmth,
A: relief of the water film, lip striations and beard follicles.
"""
from FourSurface import np, n, rng, noise, write, Path
def g(x,r):return np.exp(-np.square(x/r))
def clamp(x):return np.clip(x,0,1)
def build():
    v,u=np.mgrid[:n,:n]
    y=(u+.5)*180/n-90
    z=880-(v+.5)*210/n
    w=abs(y)
    # Sparse shaft shadows. Orient them downward and away from the chin.
    flecks=np.zeros_like(y)
    for i in range(18000):
        a,b=rng.uniform(0,n,2);r=rng.uniform(.33,.95)
        lo=int(a);hi=int(b)
        if min(lo,hi,n-lo,n-hi)<6:continue
        dx=u[hi-5:hi+6,lo-5:lo+6]-a
        dy=v[hi-5:hi+6,lo-5:lo+6]-b
        angle=rng.normal(.26*np.sign(a-n*.5),.38)
        shaft=g(dx*np.cos(angle)-dy*np.sin(angle),r)*g(dx*np.sin(angle)+dy*np.cos(angle),r*rng.uniform(1.42,3.25))
        flecks[hi-5:hi+6,lo-5:lo+6]+=shaft*rng.uniform(.42,1.)
    mottling=noise(12)
    thin=noise(1.3)
    pore=noise(.54)
    lip=g((z-749-1.7*g(w-7,5)),7.9)*clamp((29-w)/8)
    smile=w-16.4-.54*(776-z)+.0068*(z-765)**2+.37*mottling+.45*np.sign(y)
    # The fold deepens toward the nose, fades across the corner of the lip.
    folds=(.84*g(smile,1.22)-.44*g(smile-2.2,2.3))*g(z-760,16)
    folds+=.47*g(w-30.2+.25*(z-748),1.6)*g(z-745,6)
    folds+=.51*g(z-732-.09*w,1.3)*g(w,14)
    for j in range(3):
        lower=808-j*2+.011*(w-34)**2+.35*mottling
        folds+=.38*g(z-lower,.59)*g(w-38,10)
        f=816+(w-45)*(.28-.31*j)+.24*mottling
        folds+=.47*g(z-f,.67)*g(w-52,5.4)
    for j in range(2):
        folds+=.28*g(z-838-5*j-.002*y*y-.58*mottling,.74)*g(y,32)
    folds+=.53*g(w-6-.2*(z-833),1.25)*g(z-833,5.8)
    # Beard fades out under the eyes and at the lip border.
    beard=clamp((754+clamp((w-31)/20)*34-z+mottling*2)/13)*clamp((z-682)/19)
    beard*=1-g(w,20)*g(z-750,19)
    beard+=.78*g(z-762+.14*w,4)*g(w-13,11)
    beard=clamp(beard)*(1.-lip)
    brow=g(z-832-4.4*np.sin(np.pi*(w-13)/44),2.65)*clamp((w-10)/7)*clamp((57-w)/10)
    shades=.53+.037*noise(38)+.032*mottling+.022*thin+.029*pore
    shades-=beard*(.123+.43*flecks+.036*thin)+.29*brow
    shades-=.16*g(w-32,13)*g(z-823,3)+.45*g(w-8,4.2)*g(z-773.3,2.1)
    # Lid sulcus, infraorbital rim and the hollow toward the bridge.
    # Keep the lower lid bright enough to read against the deeper trough.
    orbit=g(w-32,16)
    crease=z-825.8+.014*(w-33)**2-.017*y-.14*thin
    trough=z-803.6-.012*(w-34)**2+.22*mottling
    shades-=orbit*(.204*g(crease,.98)+.079*g(crease-1,4.4)+.119*g(trough,2.5))
    shades+=.084*orbit*g(trough-3.5,2.)
    shades-=.112*g(w-19,5)*g(z-814,8)
    folds+=.46*orbit*g(crease,1.05)+.35*g(trough,1.25)*orbit
    # Oral commissure and the crease meeting the depressor below it.
    corner=g(w-25,4.6)*g(z-749-.035*y,3.45)
    seam=g(w-26+.22*(z-747),1.42)*g(z-745-.035*y,5.6)
    folds+=.57*seam+.32*corner
    shades-=.20*corner+.087*seam
    shades+=.062*g(w-30,3.2)*g(z-742,5.1)
    # Freckling only on exposed skin and never mirrored across the nose.
    shades-=.31*clamp(flecks-.28)*g(z-795,21)
    flush=.25+.068*mottling+.03*thin+.19*g(w-42,20)*g(z-792,16)
    flush+=.24*g(w,16)*g(z-779,9)+.13*g(z-837,9)+.34*lip
    flush+=.12*orbit*g(crease,5.)+.1*corner+.053*orbit*g(trough,3.)
    ridges=np.cos(y*4.6+.4*thin+.7*mottling+.13*(z-748)*np.sin(y*.51))
    # Surface tension forms an oval highlight and a soft edge on each bead.
    film=.5+.032*thin+.021*pore-.096*beard*flecks+.11*ridges*lip
    for i in range(194):
        a,b=rng.uniform(0,n,2)
        h=int(b);k=int(a)
        if min(h,k,n-h,n-k)<32 or (abs(z[h,k]-817)<8 and w[h,k]<48):continue
        r=rng.uniform(1.3,6.7);dy=(v[h-30:h+31,k-30:k+31]-b)/(r*rng.uniform(1.,2.4))
        dx=(u[h-30:h+31,k-30:k+31]-a)/r
        film[h-30:h+31,k-30:k+31]+=.49*np.sqrt(clamp(1.-dx**2-dy**2))
    write(Path('Art/FourComplexion.png'),np.stack((shades,.5+.49*folds,flush,film),axis=2))
def chest():
    # Rest-space 400 x 480 mm patch. Short, wet, tapered hairs follow the
    # sternum and then curve out over the upper portion of the pectorals.
    depth=np.zeros((n,n)); shade=depth.copy()
    for j in range(1550):
        if j<584:
            x=rng.normal(0,30)
            z=rng.normal(475,46)
        elif j<1310:
            x=rng.normal(0,70)
            z=rng.normal(521-.38*abs(x),27)
        else:
            x=rng.normal(0,11)
            z=rng.normal(263,50)
        if abs(x)>138 or not 197<z<575:continue
        turn=np.tanh(x/19)*(.98 if z>410 else .17)+rng.normal(0,.46)
        length=rng.uniform(4.2,13.)*(1.-.34*abs(x)/138)
        a,b=(x/400+.5)*n,(640-z)*n/480
        side=rng.normal(0,.22)*length
        d=rng.uniform(.17,.71)
        radius=rng.uniform(.41,.8)
        # Evaluate distance to the curved shaft in the hair's local frame.
        width=int(np.ceil(2.8*length+4))
        i,k=int(b),int(a)
        rect=np.s_[i-width:i+width,k-width:k+width]
        yy,xx=np.ogrid[i-width:i+width,k-width:k+width]
        dx,dy=(xx-a)*400/n,(yy-b)*480/n
        t=clamp((dx*np.sin(turn)+dy*np.cos(turn))/length)
        along=dx*np.sin(turn)+dy*np.cos(turn)-t*length
        cross=dx*np.cos(turn)-dy*np.sin(turn)-side*4*t*(1-t)
        r=radius*(1.-.53*t)
        shaft=g(cross,r*.47)*g(along,.32)
        depth[rect]=np.maximum(depth[rect],shaft)
        shade[rect]+=d*(shaft+.16*g(cross-.24,.65)*g(along,.7))
    write(Path('Art/FourChest.png'),np.stack((shade,depth,.5+np.gradient(depth,axis=1),
                                            .5+np.gradient(depth,axis=0)),axis=2))
if __name__=='__main__':
    build()
    chest()
