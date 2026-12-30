# Makes the walls, the ceiling, the corner and the stand of version 1.03 (BioShockReborn\textures). See README.txt here.
# Stone, wood, paper and metal are cut out of the Remaster's own pictures at their full size. Where things lie and how bright and colored they are follows the game of 2007: those are the numbers below.
import sys,os; H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import numpy as np, cv2
from PIL import Image
from make import pst,blur,lum,noise,see,G,arr,OUT
import make
sm=lambda a,b,x: (lambda t: t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def A(*c): return np.array(c,np.float32)
_s={}
def src(level,path):      # a picture of the Remaster at its full size, 0..255, four channels
    if path not in _s: _s[path]=(arr(G(level,0),path,4096)*255).astype(np.float32)
    return _s[path]
def seam(x,w=64):      # makes a piece repeat without an edge, both ways: the far edge fades into what comes before the near one
    for ax in (0,1):
        n=x.shape[ax]-w; a=np.take(x,range(n),ax).copy(); t=np.linspace(0,1,w,dtype=np.float32); t=t.reshape((-1,1,1) if ax==0 else (1,-1,1)); head=np.take(x,range(w),ax)*t+np.take(x,range(n,n+w),ax)*(1-t); ix=[slice(None)]*3; ix[ax]=slice(0,w); a[tuple(ix)]=head; x=a
    return x
def tile(x,h,w): return np.tile(x,(h//x.shape[0]+1,w//x.shape[1]+1,1))[:h,:w]
def at(x,u,v): return cv2.remap(x,(u%x.shape[1]).astype(np.float32),(v%x.shape[0]).astype(np.float32),cv2.INTER_LINEAR,borderMode=cv2.BORDER_WRAP)
def wblur(x,s): p=int(s*3)+2; p=min(p,min(x.shape[:2])); y=np.pad(x,((p,p),(p,p))+((0,0),)*(x.ndim-2),mode='wrap'); return blur(y,s)[p:-p,p:-p]
def grain(x,s,lo=.55,hi=1.6): return np.clip(x/np.maximum(wblur(x,s),6),lo,hi)      # what is left of a picture without its large lights and shades
def normal(h,k,extra=None):      # a height (0 low, 1 high) as a relief; extra: a relief to lay over it
    dx=(np.roll(h,-1,1)-np.roll(h,1,1))/2*k; dy=(np.roll(h,-1,0)-np.roll(h,1,0))/2*k; n=np.dstack([-dx,-dy]);
    if extra is not None: n=n+extra
    l=np.sqrt((n**2).sum(2)+1); return np.dstack([n[...,0]/l,n[...,1]/l,1/l])*127.5+127.5
def slope(n): z=np.maximum(n[...,2]/127.5-1,.25); return np.dstack([(n[...,0]/127.5-1)/z,(n[...,1]/127.5-1)/z])
def poly(N,ps,ss=4):      # polygons as a soft mask; points 0..1, they may go over the edge
    m=np.zeros((N,N),np.uint8)
    for p in ps: cv2.fillPoly(m,[np.rint(np.array(p)*N*16).astype(np.int32)],255,cv2.LINE_AA,4)
    return m.astype(np.float32)/255
# ------------------------------------------------------------------ wood, cut from the frames of the paper doors
def wood():
    t=src('3-Arcadia','hyd_architecture.Hyd_ShojiDoor_Diffuse')[...,:3]; g=[]
    for x0,x1,y0,y1 in ((640,835,720,1330),(868,985,720,1980)): g.append(seam(grain(t[y0:y1,x0:x1],22,.5,1.5).mean(2,keepdims=True),24))
    return g
# ---- the ceiling of Andrew Ryan's office, and all floors of the same pattern. N points, four tiles a side, all lying flat
def parquet():
    N=2048; T=N//4; W=wood(); rng=np.random.default_rng(7); y,x=np.mgrid[0:N,0:N].astype(np.float32); tx=((x+.5)%T)/T*2-1; ty=((y+.5)%T)/T*2-1; I=(x//T).astype(int); J=(y//T).astype(int); O=np.zeros((N,N,3),np.float32); Hh=np.full((N,N),.8,np.float32)
    ax=np.maximum(abs(tx),abs(ty)); ay=np.minimum(abs(tx),abs(ty)); q=ax+ay; oct_=(tx>0)*1+(ty>0)*2+(abs(tx)>abs(ty))*4; quad=(tx>0)*1+(ty>0)*2; par=((I+(tx>0))+(J+(ty>0)))%2
    side=lambda x0,y0,x1,y1: ((ay-y0)*(x1-x0)-(ax-x0)*(y1-y0))/np.hypot(x1-x0,y1-y0)      # how far beyond a line, in half tiles
    a=side(.30,.138,.973,.346); b=side(.285,.200,.797,.5700); c=1.355-q      # the light rays lie between a and b, up to c
    px=2/T; part=np.zeros((N,N),int)      # 0 the brown between the rays, 1 a ray, 2 the pieces at its end, 3 the arm of the star, 4 frame, 5 the middle
    part[(a>0)&(b<0)&(c>0)]=1; part[(a>0)&(b<0)&(c<=0)]=2; part[b>=0]=3; part[q<.445]=4; part[q<.335]=5
    k2=(abs(ax-.755)+ay); part[(part==0)&(k2<.235)]=6      # a square standing on its point in the brown
    ang={0:None}; col={0:(103,57,29),1:(163,101,20),2:(116,72,39),3:None,4:(72,34,15),5:(109,65,34),6:(103,57,29)}; var={0:.10,1:.07,2:.16,3:.07,4:.08,5:.17,6:.09}
    idx=(I*4+J)*8*8+part*8+oct_; idx=np.where((part==3)|(part==4)|(part==5),(I*4+J)*64+part*8+quad,idx)
    sgx=np.where(tx>0,1.,-1.); sgy=np.where(ty>0,1.,-1.); sw=abs(ty)>abs(tx)
    for i in np.unique(idx):
        m=idx==i; p=(i%64)//8; o=i%8; e=np.flatnonzero(m.ravel())[0]; s=(sgx.ravel()[e],sgy.ravel()[e]); up=sw.ravel()[e] and p not in(3,4,5)
        d={0:(1,.12),1:(.88,.42),2:(.7,-.7),3:(.72,.70),4:(.7071,-.7071),5:(.7071,.7071),6:(.7,.7)}[p]
        if p==5 and o in(1,2): d=(.7071,-.7071)
        d=np.array([d[1],d[0]] if up else d,float)*s; d/=np.hypot(*d); d=d@np.array([[np.cos(t:=rng.normal(0,.035)),-np.sin(t)],[np.sin(t),np.cos(t)]]); g=W[rng.integers(len(W))]; sc=1.0; xs,ys=x[m],y[m]; u=(xs*-d[1]+ys*d[0])*sc+rng.integers(4000); v=(xs*d[0]+ys*d[1])*sc+rng.integers(4000)
        f=at(g,u[None],v[None]).reshape(-1,1); base=A(*(col[p] or ((64,27,12) if par.ravel()[e] else (91,48,23)))); r=np.clip(1+rng.normal(0,var[p]),.8,1.28); red=max(-.03,rng.normal(.02,.08)) if p in(0,2,6) else rng.normal(0,.02); k=1.35 if p==1 else 1.6; O[m]=base*r*A(1+red,1,1-red)*f**k; Hh[m]+=rng.normal(0,.0)
    # the seams between the pieces, thin and dark, and the joints between the tiles
    E=np.zeros((N,N),np.float32); L=lambda d,w: np.clip(1.3-abs(d)/(w*px),0,1); out=q>.44; w=1.7; E=np.maximum(E,L(a,w)*out*(ax<1)); E=np.maximum(E,L(b,w)*out); E=np.maximum(E,L(c*.7071,w)*((a>0)&(b<0))); E=np.maximum(E,L((k2-.235)*.7071,1.3)*(part%6==0)*.5); E=np.maximum(E,L((q-.445)*.7071,w)); E=np.maximum(E,L((q-.335)*.7071,w)); E=np.maximum(E,L(ay,1.4)*.75); E=np.maximum(E,L(1-ax,2.6))
    O*=(1-.72*E[...,None]); pores=noise(N,256,3,3,.6); O*=(1-.35*sm(.80,.9,pores))[...,None]; big=noise(N,3,5,4); O*=(.93+.14*big)[...,None]; mot=noise(N,44,6,5,.62); wild=np.isin(part,(0,2,5,6)); O*=np.where(wild,.70+.60*mot,.92+.16*mot)[...,None]
    O*=(A(103,59,27)/O.reshape(-1,3).mean(0)*.35+.65); see('parquet',O); pst('parquet',O)
    g=lum(O/np.maximum(wblur(O,5),4)); J=np.clip(1.3-np.minimum(1-ax,ay)/(2.2*px),0,1); hgt=-E*1.2-J*.9+np.clip(g-1,-.4,.4)*.35; pst('parquet_norm',normal(blur(hgt,.9),2.9)); return O
# ------------------------------------------------------------------ metal rails: rows of light and dark lines with the wear of the Remaster's own rails. l: (height, half width, strength)
def rail(n0,n1,N,lines,wear,seed):
    y=(np.arange(n0,n1)+.5)/N; s=np.zeros(len(y),np.float32)
    for c,w,k in lines: s+=k*np.exp(-((y-c)/w)**2)
    r=np.random.default_rng(seed); s=np.repeat(s[:,None],N,1); s=s*(.52+.85*noise(N,20,seed,6,.68)[n0:n1])*(.80+.4*np.roll(noise(N,5,60,3),n0,0)[n0:n1]); return brass(s*wear[...,0]*1.22),s*1.12
# ------------------------------------------------------------------ the stone walls of Olympus Heights: six slabs between golden rails, a row of fans at the bottom
def brass(s):      # olive where it is dull, gold where it is worn bright
    s=np.clip(s,0,1.25); return np.stack([np.interp(s,[0,.12,.4,.75,1.25],c) for c in ((15,34,86,162,232),(13,30,76,130,190),(6,14,38,66,104))],2).astype(np.float32)
def cracks(H_,W_,n,seed,wide=1.):      # thin branching lines
    r=np.random.default_rng(seed); m=np.zeros((H_*2,W_*2),np.float32); todo=[]
    for _ in range(n): e=r.integers(4); p=[r.random()*W_*2,0.] if e==0 else [r.random()*W_*2,H_*2.] if e==1 else [0.,r.random()*H_*2] if e==2 else [W_*2.,r.random()*H_*2]; todo.append((p,np.arctan2(H_-p[1],W_-p[0])+r.normal(0,.5),r.uniform(.5,1.5)*H_*2,r.uniform(.6,1.25)*wide))
    while todo:
        (px,py),d,l,w=todo.pop(); d0=d
        while l>0 and w>.25:
            st=r.uniform(9,26); d=d0+(d-d0)*.75+r.normal(0,.33); qx,qy=px+np.cos(d)*st,py+np.sin(d)*st; a=np.zeros_like(m); th=max(1,int(round(w*2.4))); x0,x1=int(min(px,qx))-8,int(max(px,qx))+9; y0,y1=int(min(py,qy))-8,int(max(py,qy))+9; x0,y0=max(x0,0),max(y0,0)
            if x1<=x0 or y1<=y0 or x0>=W_*2 or y0>=H_*2: break
            t=np.zeros(m[y0:y1,x0:x1].shape,np.uint8); cv2.line(t,(int(px)-x0,int(py)-y0),(int(qx)-x0,int(qy)-y0),255,th,cv2.LINE_AA); m[y0:y1,x0:x1]=np.maximum(m[y0:y1,x0:x1],t/255*min(1,.35+w*.55)); px,py=qx,qy; l-=st; w*=r.uniform(.93,1.02)
            if r.random()<.085 and w>.4: todo.append(((px,py),d+r.choice([-1,1])*r.uniform(.5,1.1),l*r.uniform(.3,.8),w*r.uniform(.45,.75)))
    return cv2.resize(m,(W_,H_),interpolation=cv2.INTER_AREA)
def stone():
    N=2048; t=src('6-Resi','Res_architecture.highrent_wall_noTrim_diffuse')[...,:3]; tn=slope(src('6-Resi','Res_architecture.highrent_wall_noTrim_normal')); w=src('6-Resi','Res_architecture.highrent_wall_diffuse')[...,:3]; O=np.zeros((N,N,3),np.float32); Hh=np.zeros((N,N),np.float32); X=np.zeros((N,N,2),np.float32); S=np.zeros((N,N),np.float32)
    rows=((int(.0685*N),int(.3575*N)),(int(.4125*N),int(.7030*N))); xs=(0,int(N/3),int(2*N/3),N)
    # which of the Remaster's nine stones, and whether it is turned over: broken corners come to lie under the dirt at the edges or are filled
    pick=(((0,0,0,0),(1,0,1,0),(0,2,0,1)),((2,2,1,1),(1,1,0,1),(0,1,1,1))); fine=noise(N,96,21,5,.7); mid=noise(N,24,22,5,.6); big=noise(N,5,23,4); warmth=sm(.45,.78,noise(N,4,25,4)); spots=noise(N,300,24,3,.9); dust=noise(N,512,26,2,.8); mt=lum(grain(tile(seam(src('4-Recreation','Rec_Theater.thea_arch_column')[40:500,1255:1870,:3],50),N,N),30,.5,1.6)); blot=noise(N,9,27,6,.62)
    lie=lambda c,q,o,g:cv2.resize(noise(N,c,q,o,g)[:,:N//2],(N,N),interpolation=cv2.INTER_CUBIC); eq=lambda z:np.clip((z-z.mean())/z.std()*.2+.5,0,1)      # lying clouds, twice as wide as high
    cloud=eq(lie(26,71,7,.80)*.66+noise(N,220,72,3,.8)*.34); mott=eq(lie(44,73,6,.74)); pale=eq(lie(64,74,5,.78)); pits=eq(np.maximum(eq(blur(noise(N,512,75,1),1.6)),eq(blur(noise(N,230,77,1),2.2))-.04)*.9+noise(N,512,78,2,.8)*.1); nest=eq(noise(N,13,76,4,.6))
    for j,(y0,y1) in enumerate(rows):
        for i in range(3):
            x0,x1=xs[i],xs[i+1]; h,wd=y1-y0,x1-x0; r_,c_,fx,fy=pick[j][i]; a=t[r_*683+14:r_*683+14+655,c_*683+14:c_*683+14+655]; n=tn[r_*683+14:r_*683+14+655,c_*683+14:c_*683+14+655].copy()
            if fx: a=a[:,::-1]; n=n[:,::-1]*A(-1,1)
            if fy: a=a[::-1]; n=n[::-1]*A(1,-1)
            oy=(655-h)//2; a=a[oy:oy+h]; n=n[oy:oy+h]; pad=wd-a.shape[1]; a=np.pad(a,((0,0),(pad//2,pad-pad//2),(0,0)),mode='reflect'); n=np.pad(n,((0,0),(pad//2,pad-pad//2),(0,0)),mode='reflect')
            # the gray, broken places are filled with the stone next to them
            sat=a.max(2)-a.min(2); bad=((sat<13)&(lum(a)<62))|(lum(a)<34); bad=cv2.morphologyEx(bad.astype(np.uint8),cv2.MORPH_OPEN,np.ones((5,5))); bad=cv2.dilate(bad,np.ones((13,13))); a8=cv2.inpaint(np.clip(a,0,255).astype(np.uint8)[...,::-1].copy(),bad,5,cv2.INPAINT_TELEA)[...,::-1].astype(np.float32); bs=blur(bad.astype(np.float32),3)[...,None]; good=np.roll(np.roll(a,h//3,0),wd//3,1); gb=np.roll(np.roll(bad,h//3,0),wd//3,1); d=a8/np.maximum(blur(a8,40),8); d2=good/np.maximum(blur(good,40),8); d=np.where((bs>.02)&(gb[...,None]==0),d*(1-bs)+(d2*d/np.maximum(blur(d,4),.2))*bs,d); d=np.clip(d,.45,1.45)
            vein=np.clip(1-lum(d),0,1); d=lum(d)[...,None]*(.85+.15*d/np.maximum(lum(d)[...,None],.1))
            ty=(np.arange(h)+.5)/h; tt=np.repeat(ty[:,None],wd,1); f=fine[y0:y1,x0:x1]; m=mid[y0:y1,x0:x1]; b=big[y0:y1,x0:x1]; e=np.minimum(tt,1-tt)
            base=A(192,160,113) if j==0 else (A(177,142,97),A(183,148,102),A(163,130,89))[i]; ff=base*(.93+.17*b)[...,None]; warm=warmth[y0:y1,x0:x1]; ff=ff*(1+warm[...,None]*A(.03,-.02,-.10)+(1-warm[...,None])*A(.005,-.005,.0)); mo=mott[y0:y1,x0:x1][...,None]-.5; pa=pale[y0:y1,x0:x1][...,None]-.5; ff=ff*(1+mo*A(.10,-.03,-.30)+pa*A(.30,.30,.33)); C=ff*d**1.35
            # dirt that comes out of the rails, above and below, and speckles
            reach=(.27,.19) if j==0 else (.16,.27); sp_=spots[y0:y1,x0:x1]; du=dust[y0:y1,x0:x1]; bl=blot[y0:y1,x0:x1]; cl=cloud[y0:y1,x0:x1]; pi_=pits[y0:y1,x0:x1]; ne=nest[y0:y1,x0:x1]; dirt=np.zeros((h,wd),np.float32)
            for k,ed in ((0,tt),(1,1-tt)): z=ed/reach[k]*(.30+1.35*(1-cl)); dirt=np.maximum(dirt,sm(.18,.90,1.12-z)*(.56+.30*sm(.25,.70,cl)+.16*f))
            more=(.12,.10,.30)[i] if j==0 else (.58,.50,.90)[i]; patch=sm(.66-.22*more,.98-.18*more,cl*.72+ne*.28)*(.25+.65*more); pit=sm(.80-.10*more,.90-.08*more,pi_)*sm(.34-.20*more,.68,ne); dirt=1-(1-dirt)*(1-patch*.95)*(1-pit*(.62+.20*more)); tone=A(.215,.205,.190)*(.8+.5*f[...,None])+A(.05,.02,.0)*bl[...,None]; C=C*(1-dirt[...,None]*(1-tone*(.75+.5*d)))
            cr=cracks(h,wd,(4,4,3,3,4,4)[j*3+i],100+j*3+i,(1.35,1.7,1.1,1.1,1.25,1.2)[j*3+i]); halo=blur(cr,3.5); hal2=np.clip(blur(cr,9)*1.6,0,1); C=C*(1-cr[...,None]*A(.70,.76,.84)-np.clip(halo*1.1,0,1)[...,None]*A(.24,.30,.38)-hal2[...,None]*A(.10,.13,.17)).clip(.06,1)
            jx=np.minimum(np.arange(wd)+.5,wd-np.arange(wd)-.5); joint=np.clip(1.6-jx/2.6,0,1); jo=np.repeat(joint[None],h,0); C*=(1-.9*jo)[...,None]; C*=(1-.35*np.exp(-jx/16.))[None,:,None]
            O[y0:y1,x0:x1]=C; X[y0:y1,x0:x1]=n*(1-bs)*.8; Hh[y0:y1,x0:x1]=1-.55*cr-.9*jo-.10*dirt; n=n*np.clip((jx-6)/14,0,1)[None,:,None]; X[y0:y1,x0:x1]=n*(1-bs)*.8; S[y0:y1,x0:x1]=np.clip((jx-5)/16,0,1)[None]*np.clip(78*(1-dirt)*(1-.8*cr)*(1-vein),0,255)*(1-jo)
    # the rails
    def wear(a,b): z=w[a:b]; return np.clip(lum(z)[...,None]/np.maximum(lum(z).mean(1)[:,None,None],8),.7,1.35)**.8
    P=N/512; Y=lambda v:(v+.5)/512
    R=[(0,rows[0][0],[(Y(2),.0045,.46),(Y(9.5),.006,.22),(Y(15),.0075,.46),(Y(20),.005,.2),(Y(27.3),.0046,.80)],1),(rows[0][1],rows[1][0],[(Y(185),.0021,.62),(Y(191),.0028,.36),(Y(195.4),.0026,.98),(Y(199.6),.0026,.42),(Y(204.6),.0024,.80)],2),(rows[1][1],int(.7640*N),[(Y(361.8),.0024,.52),(Y(369.5),.0045,.40),(Y(374.7),.0038,.95),(Y(380.8),.0045,.52),(Y(387.5),.0022,1.05)],3),(int(.9290*N),N,[(Y(482),.0048,.50),(Y(488.5),.005,.18),(Y(495),.004,.15),(Y(508),.012,.05)],4)]
    met=np.zeros((N,N),np.float32); rs=np.zeros((N,N),np.float32)
    for a,b,l,s in R: z,q=rail(a,b,N,l,wear(a,b),s); O[a:b]=z; rs[a:b]=q; met[a:b]=1; Hh[a:b]=.6+.8*np.clip(q,0,1); X[a:b]=0
    # the shade the rails throw on the slabs
    for y0,y1 in rows: k=np.arange(y1-y0,dtype=np.float32); O[y0:y1]*=(1-.8*np.exp(-k/7)-.55*np.exp(-(k[-1]-k)/6))[:,None,None]
    y,x=np.mgrid[0:N,0:N].astype(np.float32); u=(x+.5)/N; v=(y+.5)/N
    patina=.50+.85*noise(N,22,9,6,.68)
    # five drops of rings hang from the uppermost rail
    top=.0665
    for c in (.02,.21,.40,.60,.79):
        dx=abs((u-c+.5)%1-.5); r=np.hypot(dx,np.maximum(v-top,0)*1.05)/.0275; k=(v>top)&(r<1.12); s=(.62*np.exp(-((r-.88)/.10)**2)+.46*np.exp(-((r-.55)/.10)**2)+.40*np.exp(-((r-.18)/.13)**2)+.10)*patina; al=np.clip((1.10-r)*18,0,1)*(v>top); O[:]=O*(1-al[...,None])+brass(s*(r<1.02))*al[...,None]; Hh[:]=Hh*(1-al)+(.7+s)*al; X*=(1-al)[...,None]; met=np.maximum(met,al); rs=np.where(al>.5,s,rs)
    # the fans fill the band: wide ones that open upward stand on pairs of arches, and stepped shells fill what is left between them. Only thin dark lines part them. Drawn for this mod
    f0,f1=.7640,.9290; k=(v>=f0)&(v<f1); s=np.full((N,N),.02,np.float32); hh=np.zeros((N,N),np.float32); t=np.clip((v-f0)/(f1-f0),0,1); px=1/N; wide=.1165-.120*t; tone=np.random.default_rng(77)
    def ridge(z,lo=.26,hi=.70): return np.where(abs(z)<1,(lo+hi*np.clip(1-abs(z),0,1)**.75),0)
    for c in (.125,.375,.625,.875):
        dx=u-c; q=dx/np.maximum(wide,.004); ins=(abs(q)<1)&(t<.80); rib=q*3.5; n=np.floor(rib+.5); z=(rib-n)*2; gap=np.clip((1-abs(z))*np.maximum(wide,.004)/3.5/2/(1.6*px),0,1); br=np.interp(n,range(-4,5),tone.uniform(.72,1.12,9)); g=ridge(z)*gap*br*(.58+.52*np.exp(-((t-.10)/.30)**2)); s=np.where(ins&k,g,s); hh=np.where(ins&k,.35+.6*np.sqrt(np.clip(1-z*z,0,1)),hh)
        for q_ in (-1,1):      # two arches, one in the other, with a bright heart
            R=.0243; ex=(dx-q_*(R+.0004))/R; top2=.8600; yy=np.where(v<top2+R*1.25,(v-top2-R*1.25)/(R*1.25),0); rr=np.hypot(ex,yy); kk=(rr<1.10)&(v>top2-.004)&k; b1,b2=tone.uniform(.8,1.1,2); g=np.where(rr<.40,(.62+.28*(1-rr/.4))*b1,np.where((rr>.50)&(rr<.70),.52*b2,np.where((rr>.78)&(rr<.985),.40*b2,.02))); s=np.where(kk,g,s); hh=np.where(kk,np.where(rr<.40,.9,np.where((rr>.50)&(rr<.70),.75,np.where((rr>.78)&(rr<.985),.55,.05))),hh)
    for c in (0.,.25,.5,.75):
        dx=(u-c+.5)%1-.5; open_=1.5-.5*t; room=np.where(t<.58,.125-wide-.0065,.125-.0495-.0045)
        for l in (3,2,1,0):      # from the outer leaves to the middle one, which lies on top
            for side in ((-1,1) if l else (1,)):
                xb=0 if l==0 else .0222+(l-1)*.0160; hw=(.0098 if l==0 else .0078)*open_; ax=xb*open_; z=(dx*side-ax)/hw; tt={0:.085,1:.255,2:.415,3:.565}[l]; lift=.085*np.clip(z,-1,1)**2 if l==0 else .055*np.clip(z+.35,-1.35,1.35)**2; in_=(abs(z)<1)&(t>tt+lift)&k; b=tone.uniform(.80,1.12); g=(ridge(z,.30,.62) if l else ridge(z,.42,.60))*b*(.70+.36*np.exp(-((t-tt-.16)/.30)**2))*np.clip((1-abs(z))*hw/(1.5*px),0,1); rim=np.exp(-((t-tt-lift)/.020)**2)
                if l==0:      # the middle leaf has a frame of its own
                    fr=(abs(dx)<hw*1.36)&(t>tt-.040+.075*(abs(dx)/hw/1.36)**2)&k; s=np.where(fr,.40*(1-.0*t)+.12*rim,s); hh=np.where(fr,.62,hh); ln=(abs(dx)<hw*1.10)&(t>tt-.010+.080*(abs(dx)/hw/1.1)**2)&k; s=np.where(ln,.02,s); hh=np.where(ln,.05,hh); hw2=hw*.94; z=dx/hw2; in_=(abs(z)<1)&(t>tt+.022+.085*np.clip(z,-1,1)**2)&k; g=ridge(z,.42,.60)*b*np.clip((1-abs(z))*hw2/(1.5*px),0,1)*(.72+.34*np.exp(-((t-.30)/.32)**2))
                s=np.where(in_,g+.10*rim*(l>0),s); hh=np.where(in_,.4+.6*np.sqrt(np.clip(1-z*z,0,1)),hh)
    s=blur(s,1.0)*patina*.95; hh=blur(hh,1.3); K=k[...,None]; O=np.where(K,brass(s)*np.clip(1-.6*np.exp(-np.clip(v-f0,0,1)*N/8)-.55*np.exp(-np.clip(f1-v,0,1)*N/6),0,1)[...,None],O); Hh=np.where(k,.3+hh,Hh); X=np.where(K,0,X); met=np.maximum(met,k*1.); rs=np.where(k,s,rs)
    O=np.where((met>.5)[...,None],O*(.30+.70*mt**1.3)[...,None],O)
    # the dirt of then on all of the metal: brown and green stains, grime that gathers in the grooves and runs down, dark specks where the gold is gone
    m1=noise(N,34,61,6,.70); m2=noise(N,11,62,6,.62); m3=noise(N,17,63,5,.62); run=cv2.resize(noise(N,120,64,4,.6)[:128],(N,N),interpolation=cv2.INTER_LINEAR); low_=np.clip(1-np.clip(rs,0,1)*1.3,0,1); hue=np.stack([np.interp(m3,[.25,.5,.75],c) for c in ((.95,1.,1.01),(1.,1.,.97),(.88,1.,.93))],2); wearing=np.clip(.50+1.05*m1,.50,1.20)*(.74+.52*noise(N,230,65,3,.8)); grit=noise(N,230,65,3,.8); fleck=sm(.62,.76,dust*.50+grit*.30+m1*.20); grime=np.clip(sm(.46,.80,m2*.60+run*.40+low_*.12)*.66+fleck*(.35+.45*sm(.35,.65,m2)),0,.88); band=((v>=f0)&(v<f1)); wearing=np.where(band,wearing*.90,wearing); grime=np.where(band,np.clip(grime*1.18,0,.9),grime); M=O*hue*wearing[...,None]; M=M*(1-grime[...,None])+A(24,18,9)*(.7+.6*m1[...,None])*grime[...,None]; O=np.where((met>.5)[...,None],M,O); rs=np.where(met>.5,np.where(band,rs*1.30,rs)*(.55+.45*wearing)*(1-.75*grime),rs)
    see('stone',O); pst('stone',O); hb=blur(Hh,1.2); pst('stone_norm',normal(hb,5.5*np.where(met>.5,np.where((v>=f0)&(v<f1),1.7,1.),.7),X))
    sp=S[...,None]*A(1,1,1); g=np.clip((rs-.20)*2.0,0,1)[...,None]*A(255,240,150); sp=np.where((met>.5)[...,None],g,sp); sp=cv2.resize(sp.astype(np.float32),(1024,1024),interpolation=cv2.INTER_AREA); pst('stone_shine',sp); return O
# ------------------------------------------------------------------ the wallpaper of Robertson's Tobaccoria: rows of drops that hook into each other, in the gray green and the light brown of then. Drawn for this mod; paper and stains are the Remaster's
def paper():
    N=2048; t=src('4-Recreation','Res_architecture.WallPaper_diffuse')[...,:3]
    # the Remaster's paper without its pattern: what the pattern explains is taken out
    g=lum(t); loc=wblur(g,46); m=(g>loc).astype(np.float32); m=(cv2.medianBlur((m*255).astype(np.uint8),9)/255).astype(np.float32); ms=wblur(m,2.2); A1=np.stack([wblur(t[...,c]*m,40)/np.maximum(wblur(m,40),.05) for c in range(3)],2); A0=np.stack([wblur(t[...,c]*(1-m),40)/np.maximum(wblur(1-m,40),.05) for c in range(3)],2); fit=A1*ms[...,None]+A0*(1-ms[...,None]); edge=wblur(np.clip(ms*(1-ms)*4,0,1),1.5); fib=np.clip(t/np.maximum(fit,8),.6,1.5); fib=1+(fib-1)*(1-.92*np.clip(edge*1.4,0,1)[...,None]); sta=lum(A0)/lum(A0).mean(); sta=np.clip(sta,.8,1.2)
    nx,ny=11,14; y,x=np.mgrid[0:N,0:N].astype(np.float32); U=(x+.5)/N*nx; Vv=(y+.5)/N*ny; j=np.floor(Vv); v=Vv-j; sh=(j%2)*.5; u=(U+sh)%1-.5; a=abs(u)
    # each row is a line of slim spires with hollow flanks and round bays between them, the next one stands half a step aside
    ex=lambda a: .97-.95*np.clip(1-a/.5,0,1)**2.3-.05*np.cos(np.clip(a/.5,0,1)*np.pi)
    d=np.full((N,N),9.,np.float32); lab=np.zeros((N,N),np.float32)
    for dj in (-2,-1,0,1):      # the row whose edge is the next one above
        jj=np.floor(Vv)+dj; uu=(U+(jj%2)*.5)%1-.5; e=Vv-jj-ex(abs(uu)); k=(e>=0)&(jj>=lab+0)|((e>=0)&(d>8)); lab=np.where(k,jj,lab); d=np.where(k,e,d)
    tone=((lab%2)==0).astype(np.float32); uu=(U+(lab%2)*.5)%1-.5; dv=Vv-lab
    # a drop in the foot of every spire, leaning a little
    q=dv-1.23; ul=uu-.035*np.sin(q*7); rad=.105*np.where(q<0,np.sqrt(np.clip(1-(q/.16)**2,0,1)),np.clip(1-q/.42,0,1)**.8); inside=((abs(ul)<rad)&(q>-.16)&(q<.42)).astype(np.float32); inside=blur(inside,1.8)
    tone=blur(tone,1.8); tone=tone*(1-inside)+(1-tone)*inside; g2=np.hypot((np.roll(lab*1.,1,1)-lab),0); slopex=np.clip(abs(uu)/.5,0,1); wd=.045+.075*slopex**1.5; line=(np.clip(1.25-d/wd,0,1)*(.55+.45*slopex)).astype(np.float32); line=blur(line,2.)
    big=noise(N,4,31,5,.62); mid=noise(N,14,32,5,.6); tan=A(184,157,103); sage=A(146,134,97); C=sage*(1-tone[...,None])+tan*tone[...,None]; C=C*(1+.10*(noise(N,3,33,3)-.5))[...,None]; C=C*(1-line[...,None]*.75)+A(188,184,150)*line[...,None]*.75
    damp=sm(.52,.80,big*.55+mid*.45); C=C*(1-damp[...,None]*.42)+A(106,107,83)*damp[...,None]*.42; O=C*fib**.85*sta[...,None]**.7; O*=A(157,145,108)/O.reshape(-1,3).mean(0); see('paper',O); pst('paper',O)
    n=slope(src('4-Recreation','Res_architecture.WallPaper_normal')); n=n-wblur(n,0.1)*0; keep=1-.85*edge[...,None]; pst('paper_norm',normal(blur(line+tone*.35,1.),1.6,n*keep*.6))
    pst('paper_shine',cv2.resize((np.clip(38+26*tone+30*line,0,255)[...,None]*A(1,.96,.8)*np.clip(fib,.8,1.2)*(1-.5*damp[...,None])).astype(np.float32),(1024,1024),interpolation=cv2.INTER_AREA)); return O
# ------------------------------------------------------------------ the rounded corners of the Fleet Hall: a fine herringbone between two rails
def corner():
    W,H_=1024,2048; r=src('4-Recreation','Rec_Architecture.rec_column__1') if False else None; t=src('4-Recreation','Rec_Theater.thea_arch_column')[...,:3]; m1=seam(t[1330:2000,30:410],40); g=grain(tile(m1,H_,W),12,.6,1.5); g=.35+.65*lum(g)
    y,x=np.mgrid[0:H_,0:W].astype(np.float32); u=(x+.5)/W; v=(y+.5)/H_; nx,ny=25,35.; z=abs((u*nx)%1-.5)*2; ph=(v/.33*17.5+z*1.5)%1; st=sm(.18,.34,ph)*(1-sm(.62,.78,ph)); big=np.resize(noise(1024,4,41,4),(1024,1024)); big=cv2.resize(big,(W,H_)); b2=cv2.resize(noise(1024,7,42,4),(W,H_)); C=A(77,64,57)*(1-st[...,None])+A(123,109,101)*st[...,None]; C=C*(.88+.24*big)[...,None]; C=C*(1+(b2-.5)[...,None]*A(.17,-.02,-.08)); C*=g[...,None]
    k=(v-.028)/.30; C*=(.80+.28*sm(0,.25,k))[...,None]*(1-.55*np.exp(-np.clip(.332-v,0,1)/.007))[...,None]*(1-.6*np.exp(-np.clip(v-.030,0,1)/.006))[...,None]; hgt=st*.8; sh=np.where(st>.5,1.,.55)*70
    def rl(y0,y1,l,s):
        nonlocal C,hgt,sh
        k=(v>=y0)&(v<y1); q=np.zeros_like(v)
        for c,w,a in l: q+=a*np.exp(-((v-c)/w)**2)
        q=q*(.7+.55*cv2.resize(noise(1024,30,s,5,.65),(W,H_))); z=A(24,17,11)+(A(206,202,194)-A(24,17,11))*np.clip(q,0,1.1)[...,None]; C=np.where(k[...,None],z*(.4+.6*g[...,None]),C); hgt=np.where(k,q,hgt); sh=np.where(k,40+170*q,sh)
    Y=lambda a:(a+.5)/512
    rl(0,.0295,[(Y(0),.0016,.85),(Y(6.3),.0040,.66),(Y(14.6),.0030,.58)],43); rl(.3335,.4015,[(Y(173),.0036,1.0),(Y(181.5),.006,.38),(Y(185.5),.003,.25),(Y(190.4),.0030,.8),(Y(193.5),.003,.36),(Y(200),.004,.10)],44)
    k=v>=.4015; rib=(np.cos((u-.625)*20*2*np.pi)*.5+.5)**.6; z=(A(70,66,58)*(1-rib[...,None])+A(186,204,192)*rib[...,None])*(.75+.5*big[...,None])*g[...,None]; C=np.where(k[...,None],z,C); hgt=np.where(k,rib*3,hgt); sh=np.where(k,150*rib,sh)
    see('corner',C); pst('corner',C); h=blur(hgt.astype(np.float32),1.0); pst('corner_norm',normal(h,2.2)); pst('corner_shine',cv2.resize((sh[...,None]*A(1,.96,.92)*g[...,None]).astype(np.float32),(W//2,H_//2),interpolation=cv2.INTER_AREA)); return C
# ------------------------------------------------------------------ the stands of the fossils in the Proving Grounds: the Remaster's own plates and its name plate, in the dark copper of then. The shape keeps its outlines; the strip they lie on is made as wide as the picture (Lays in src/materials.cpp)
def stand():
    W,H_=256,2048; f=src('7-Gauntlet','Gau_Decor.fossil_fish_diffuse')[...,:3]; fn=src('7-Gauntlet','Gau_Decor.fossil_fish_normalmap')[...,:3]; O=np.zeros((H_,W,3),np.float32); Nn=np.zeros((H_,W,3),np.float32)+A(127.5,127.5,255); X=lambda a:int(round(a/.15*W)); Y=lambda a:int(round(a*H_)); O[:]=A(110,72,58)
    cop,drk,brt=A(112,74,60),A(27,18,15),A(130,84,67); cu=lum(grain(tile(seam(f[1330:1900,1664:1788],30),H_,W),16,.6,1.4)); O[:]=brt*(cu**1.2)[...,None]
    def put(box,cut,col,k=1.25,top=2.):      # a piece of the Remaster's picture, in another color
        x0,y0,x1,y1=X(box[0]),Y(box[1]),X(box[2]),Y(box[3]); a,b,c,d=cut; p=cv2.resize(f[b:d,a:c],(x1-x0,y1-y0),interpolation=cv2.INTER_AREA); n=cv2.resize(fn[b:d,a:c],(x1-x0,y1-y0),interpolation=cv2.INTER_AREA); l=lum(p); l=np.clip(l/max(l.mean(),4),.35,top)**k; O[y0:y1,x0:x1]=col*l[...,None]*(.8+.2*p/np.maximum(l_:=lum(p)[...,None],6)); Nn[y0:y1,x0:x1]=n
    plate=(1660,1190,1790,1995); wide=(1850,1190,1990,1995); strip=(1995,1190,2036,1995); bar=(440,1190,830,1275); name=(42,942,126,1355)
    def worn():
        x0,x1,y0,y1=X(.070),X(.1245),Y(.0185),Y(.2915); h,w=y1-y0,x1-x0; t=np.linspace(0,1,w)[None]; st=cv2.resize(noise(512,3,52,7,.8)[:,:24],(w,h),interpolation=cv2.INTER_LINEAR); lo=cv2.resize(noise(256,2,53,4)[:,:4],(w,h)); a=np.clip((t-.60+.22*(lo-.5))/.26,0,1)*np.clip((st-.22)*2.6,0,1); O[y0:y1,x0:x1]=O[y0:y1,x0:x1]*(1-a[...,None])+A(134,98,80)*(.55+.75*st[...,None])*a[...,None]; Nn[y0:y1,x0:x1]+=0
    put((.004,.016,.066,.300),plate,cop,1.15); put((.070,.0185,.1245,.2915),wide,drk,1.1); worn(); put((.058,.094,.069,.215),(1800,1430,1828,1780),drk*.8)
    put((.004,.330,.069,.632),name,cop,1.0,1.12); put((.072,.337,.137,.626),wide,drk*1.05,1.1); put((.108,.337,.122,.626),(1700,1330,1740,1900),cop*.8)
    put((.026,.700,.090,.820),wide,A(47,31,25),1.1); put((.029,.842,.093,.958),wide,A(47,31,25),1.1)
    O[:]=O*(.86+.28*cv2.resize(noise(256,8,51,4),(W,H_)))[...,None]; see('stand',O); pst('stand',O); pst('stand_norm',Nn); pst('stand_shine',cv2.resize(np.clip(O*1.25+34,0,255).astype(np.float32),(128,1024),interpolation=cv2.INTER_AREA)); return O
# ------------------------------------------------------------------ the light behind the paper doors of the tea garden: the Remaster's own paper, lit warmly, brightest in the uppermost row as in 2007
def doors():
    n='3-Arcadia'; d=src(n,'hyd_architecture.Hyd_ShojiDoor_Diffuse')[...,:3]; e=src(n,'hyd_architecture.Hyd_ShojiDoor_Emissive')[...,:3]; m=(e.max(2)>30).astype(np.uint8); m[:,:1300]=0; m=cv2.morphologyEx(m,cv2.MORPH_OPEN,np.ones((25,25))); k,lab,st,_=cv2.connectedComponentsWithStats(m); O=np.zeros_like(d)
    for i in range(1,k):
        x,y,w,h,a=st[i]
        if w<150 or h<300: continue
        row=min(2,int((y+h/2)/683)); top,bot=(((156,138,98),(136,119,83)),((126,109,78),(100,85,64)),((80,66,50),(68,56,45)))[row]; t=np.linspace(0,1,h)[:,None,None]; c=A(*top)*(1-t)+A(*bot)*t; p=d[y:y+h,x:x+w]; l=lum(p); l=l/np.percentile(l,70); l=1+(np.clip(l,.4,1.15)-1)*.62; ex=np.minimum(np.arange(w)+.5,w-np.arange(w)-.5)[None]; ey=np.minimum(np.arange(h)+.5,h-np.arange(h)-.5)[:,None]; v=(1-.42*np.exp(-ex/26.))*(1-.36*np.exp(-ey/30.)); O[y:y+h,x:x+w]=c*l[...,None]*v[...,None]*np.array([1,1-.02,1-.05],np.float32)**(1-v[...,None])
        print('panel',x,y,w,h,row)
    O=cv2.resize(O,(1024,1024),interpolation=cv2.INTER_AREA); see('doors',O); pst('doors_glow',O); return O
if __name__=='__main__':
    for f in (sys.argv[1:] or ['parquet','stone','paper','corner','stand','doors']): globals()[f]()
