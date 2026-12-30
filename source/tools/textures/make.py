# Makes the pictures in BioShockReborn\textures out of the Remaster's own ones. See README.txt here.
import sys,struct,os; H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import numpy as np, cv2
from bake import *
OUT=os.environ.get('BSR_OUT',H+'/../../pkg/textures/')
# ---- packing: DXT1, or DXT5 with alpha, with all smaller sizes
def to565(c): q=np.clip(np.rint(c*np.array([31,63,31])/255),0,[31,63,31]).astype(np.uint32); return (q[:,0]<<11|q[:,1]<<5|q[:,2]).astype(np.uint32)
def un565(v): r,g,b=v>>11&31,v>>5&63,v&31; return np.stack([(r<<3|r>>2),(g<<2|g>>4),(b<<3|b>>2)],1).astype(np.float32)
def blocks(x): h,w=x.shape[:2]; return x.reshape(h//4,4,w//4,4,-1).swapaxes(1,2).reshape(-1,16,x.shape[2])
def dxt1(x):
    B=blocks(x[...,:3].astype(np.float32)); m=B.mean(1,keepdims=True); C=B-m; cov=np.einsum('nij,nik->njk',C,C); v=np.ones((len(B),3),np.float32)
    for _ in range(8): v=np.einsum('nij,nj->ni',cov,v)+1e-6; v/=np.linalg.norm(v,axis=1,keepdims=True)
    t=np.einsum('nij,nj->ni',C,v); lo,hi=t.min(1),t.max(1); d=(hi-lo)/16; a=m[:,0]+v*(hi-d)[:,None]; b=m[:,0]+v*(lo+d)[:,None]
    for turn in range(3):
        c0,c1=to565(a),to565(b); s=c0<c1; c0,c1=np.where(s,c1,c0),np.where(s,c0,c1); p0,p1=un565(c0),un565(c1); P=np.stack([p0,p1,(2*p0+p1)/3,(p0+2*p1)/3],1); i=((B[:,:,None]-P[:,None])**2).sum(3).argmin(2); i[c0==c1]=0
        if turn==2: break
        w=np.array([1,0,2/3,1/3],np.float32)[i]; A=(w*w).sum(1); D=((1-w)**2).sum(1); E=(w*(1-w)).sum(1); det=A*D-E*E; x0=(w[:,:,None]*B).sum(1); x1=((1-w)[:,:,None]*B).sum(1); ok=det>1e-3; dt=np.where(ok,det,1)[:,None]; a=np.where(ok[:,None],(x0*D[:,None]-x1*E[:,None])/dt,p0); b=np.where(ok[:,None],(x1*A[:,None]-x0*E[:,None])/dt,p1)
    o=np.zeros((len(B),2),np.uint32); o[:,0]=c0|c1<<16; o[:,1]=(i.astype(np.uint32)<<(2*np.arange(16,dtype=np.uint32))).sum(1); return o
def dxt5(x):
    a=blocks(x[...,3:4]).reshape(-1,16).astype(np.float32); hi,lo=a.max(1),a.min(1); f=np.stack([hi,lo]+[((7-k)*hi+k*lo)/7 for k in range(1,7)],1); i=np.abs(a[:,:,None]-f[:,None]).argmin(2).astype(np.uint64); i[hi==lo]=0; bits=(i<<(3*np.arange(16,dtype=np.uint64))).sum(1); q=hi.astype(np.uint64)|lo.astype(np.uint64)<<np.uint64(8)|bits<<np.uint64(16); c=dxt1(x); o=np.zeros((len(a),4),np.uint32); o[:,0]=(q&np.uint64(0xffffffff)).astype(np.uint32); o[:,1]=(q>>np.uint64(32)).astype(np.uint32); o[:,2:]=c; return o
def pst(name,x):      # x: 0..255, three colors or four
    x=np.clip(x,0,255).astype(np.float32); al=x.shape[2]==4; h,w=x.shape[:2]; n=0; d=b''
    while True:
        d+=(dxt5 if al else dxt1)(np.rint(x)).astype('<u4').tobytes(); n+=1
        if min(x.shape[:2])<=4: break
        x=cv2.resize(x,(x.shape[1]//2,x.shape[0]//2),interpolation=cv2.INTER_AREA)
    open(OUT+name+'.pst','wb').write(b'PST1'+struct.pack('<5I',w,h,n,int(al),len(d))+d); print(name,w,h,n,'alpha' if al else '',len(d))
# ---- helpers
def blur(x,s): return cv2.GaussianBlur(x.astype(np.float32),(0,0),s)
def lum(x): return x[...,0]*.3+x[...,1]*.59+x[...,2]*.11
def noise(n,first,seed,octs=6,gain=.55):
    r=np.random.default_rng(seed); o=np.zeros((n,n),np.float32); a=1.
    for i in range(octs):
        k=first*2**i
        if k>n//2: break
        g=np.pad(r.random((k,k)).astype(np.float32),2,mode='wrap'); X=((np.arange(n)+.5)/n*k+1.5).astype(np.float32); mx,my=np.meshgrid(X,X); o+=a*cv2.remap(g,mx,my,cv2.INTER_CUBIC); a*=gain
    return (o-o.min())/(o.max()-o.min())
def see(name,x): os.makedirs('/tmp/bk',exist_ok=True); cv2.imwrite('/tmp/bk/%s.png'%name,np.clip(x[...,:3],0,255).astype(np.uint8)[...,::-1])
# ---- the sign of the Fighting McDonagh's (Neptune's Bounty): the Remaster has a new shape for its board, but the picture is still laid out for the shape of 2007
def mcdonagh():
    n='2-Fisheries'; a,b=G(n,1),G(n,0); m='Fis_Decor.fightingmcdonoughs'; t=arr(b,'Fis_Decor.fightingmcdonoughs_2_diffuse')[...,:3]*255; bad=(t.min(2)>225); w=cv2.dilate(bad.astype(np.uint8),np.ones((5,5)))>0; j=ndimage.distance_transform_edt(w,return_distances=False,return_indices=True); t=t[j[0],j[1]]
    O,U,_=carry(b,m,0,a,m,[2],t/255,1024,n_=700000); O*=255; wood=np.clip((O[...,0]-O[...,2]-12)/26,0,1); wood=blur(cv2.medianBlur((wood*255).astype(np.uint8),7).astype(np.float32)/255,1.2)
    # the grain comes from the picture itself: a whole piece of its wood, and one of its plaster
    W=t[20:100,10:90]; W=t[4:60,4:1020]; W=np.vstack([W,W[::-1]]); W=np.tile(W,(1024//W.shape[0]+1,1,1))[:1024]; W=np.pad(W,((0,0),(0,1024-W.shape[1]),(0,0)),mode='reflect'); P=t[180:480,360:660]; P=np.vstack([np.hstack([P,P[:,::-1]]),np.hstack([P,P[:,::-1]])[::-1]]); P=np.tile(P,(2,2,1))[:1024,:1024]
    s=9; low=lambda x: blur(x,s); base=blur(O,2.2); det=np.where(wood[...,None]>.5,W/np.maximum(low(W),8),P/np.maximum(low(P),8)); D=W/np.maximum(low(W),8)*wood[...,None]+P/np.maximum(low(P),8)*(1-wood[...,None]); o=base*np.clip(D,.5,1.7)
    # the leaves are neon tubes: which points of the board they are, and how brightly they glow (a fifth, in the pale yellow of the game's own tubes)
    q=np.zeros((8,8,3)); _,U1,(P1,d1)=carry(b,m,0,a,m,[1],q,1024,n_=60000); _,U2,(P2,d2)=carry(b,m,0,a,m,[2],q,1024,n_=60000); y,x=np.nonzero(U1); L=np.zeros((1024,1024),np.float32); L[y,x]=d1<d2; j=ndimage.distance_transform_edt(~U1,return_distances=False,return_indices=True); L=L[j[0],j[1]]; L=cv2.medianBlur((L*255).astype(np.uint8),5).astype(np.float32)/255; soft=blur(L,.8)[...,None]
    n_=arr(b,'Gen_Lights.neonlight_Diffuse',512)[...,:3]*255; n_=np.tile(cv2.resize(n_.astype(np.float32),(512,512),interpolation=cv2.INTER_AREA),(2,2,1)); tube=n_*np.array([1,.98,.70]); o=o*(1-soft)+tube*soft; see('mcdonagh',o); pst('mcdonagh',o); pst('mcdonagh_glow',n_*np.array([1,.945,.576])*.2*soft); sp=arr(b,'Fis_Decor.fightingmcdonoughs_2_specular',512)[...,:3]*255; k=float(np.median(sp.mean(2))); pst('mcdonagh_shine',cv2.resize((np.clip(lum(o)*.28,0,90)[...,None]*(1-soft)+230*soft*np.ones(3)).astype(np.float32),(512,512),interpolation=cv2.INTER_AREA)); print('shine of the Remaster',k,'leaves',float(L.mean()))
    h=blur(lum(o)/255*(1-soft[...,0])*.6,1.); g=np.dstack([-(np.roll(h,-1,1)-np.roll(h,1,1))*2,-(np.roll(h,-1,0)-np.roll(h,1,0))*2]); l=np.sqrt((g**2).sum(2)+1); pst('mcdonagh_norm',np.dstack([g[...,0]/l,g[...,1]/l,1/l])*127.5+127.5)
# ---- the television in Ryan's office: it kept its outlines of 2007, and wears the picture of the new one of the other levels
def tv():
    a,b=G('5-Ryan',0),G('5-Ryan',0); t=arr(b,'Gen_Ambience.tv_wall_mounted_diffuse')[...,:3]; print(b.mats('Gen_Decor.tv_wall_mounted'),b.mats('Gen_Ambience.tv_wall_mounted'))
    O,U,_=carry(a,'Gen_Decor.tv_wall_mounted',0,b,'Gen_Ambience.tv_wall_mounted',0,t,1024,n_=700000); O*=255; see('tv',O); pst('tv',O)
if __name__=='__main__':
    for f in (sys.argv[1:] or ['mcdonagh','tv']): globals()[f]()
