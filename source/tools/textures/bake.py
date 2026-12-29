# carries a picture from one shape to another of the same thing: for every point of the new outline, the nearest point of the other shape is looked up in space
import sys; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
import numpy as np
from surf import *
from scipy.spatial import cKDTree
from scipy import ndimage
_l={}
def G(n,o):
    if (n,o) not in _l: _l[n,o]=Lev(n,o)
    return _l[n,o]
def tri(s,mesh,part):
    pos,uv,ix,sec=s.geo(mesh); out=[]
    for j,x in enumerate(sec):
        if part is not None and j not in (part if isinstance(part,(list,tuple)) else (part,)): continue
        t=ix[x[1]:x[1]+x[4]*3]; out.append(t[:len(t)//3*3].reshape(-1,3))
    return pos,uv[0],np.concatenate(out)
def texel(s,mesh,part,N):      # for each texel: is it used, where in space, which way it faces
    pos,uv,T=tri(s,mesh,part); P=np.zeros((N,N,3)); Q=np.zeros((N,N,3)); U=np.zeros((N,N),bool)
    for t in T:
        u=uv[t].astype(float); u=u-np.floor(u.mean(0)); xs,ys=u[:,0]*N,u[:,1]*N; p=pos[t]; nn=np.cross(p[1]-p[0],p[2]-p[0]); nn=nn/(np.linalg.norm(nn)+1e-9)
        x0,x1=int(np.floor(xs.min()))-1,int(np.ceil(xs.max()))+1; y0,y1=int(np.floor(ys.min()))-1,int(np.ceil(ys.max()))+1; den=(ys[1]-ys[2])*(xs[0]-xs[2])+(xs[2]-xs[1])*(ys[0]-ys[2])
        if abs(den)<1e-9 or x1-x0>3*N or y1-y0>3*N: continue
        gx,gy=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); a=((ys[1]-ys[2])*(gx-xs[2])+(xs[2]-xs[1])*(gy-ys[2]))/den; b=((ys[2]-ys[0])*(gx-xs[2])+(xs[0]-xs[2])*(gy-ys[2]))/den; c=1-a-b; e=1.0/max(1,min(abs(xs.max()-xs.min()),abs(ys.max()-ys.min())))
        k=(a>=-e*.6)&(b>=-e*.6)&(c>=-e*.6)
        if not k.any(): continue
        yy=np.mod(np.floor(gy[k]).astype(int),N); xx=np.mod(np.floor(gx[k]).astype(int),N); P[yy,xx]=a[k][:,None]*p[0]+b[k][:,None]*p[1]+c[k][:,None]*p[2]; Q[yy,xx]=nn; U[yy,xx]=True
    return U,P,Q
def cloud(s,mesh,part,n=400000):
    pos,uv,T=tri(s,mesh,part); a,b,c=pos[T[:,0]],pos[T[:,1]],pos[T[:,2]]; cr=np.cross(b-a,c-a); w=np.linalg.norm(cr,axis=1); rng=np.random.default_rng(1); w2=w+w.sum()*1e-5; q=rng.choice(len(T),n,p=w2/w2.sum()); u=rng.random((n,2)); f=u.sum(1)>1; u[f]=1-u[f]; l=np.c_[1-u.sum(1),u]
    return (pos[T[q]]*l[:,:,None]).sum(1),(uv[T[q]]*l[:,:,None]).sum(1),(cr/(w[:,None]+1e-9))[q]
def carry(new,mnew,pnew,old,mold,pold,img,N,face=.35,n_=400000):      # img: HxWxC (0..1) laid out as the shape "old"
    U,P,Q=texel(new,mnew,pnew,N); X,V,W=cloud(old,mold,pold,n_); ext=np.ptp(X,0).max(); y,x=np.nonzero(U); d,i=cKDTree(np.c_[X/ext,W*face],leafsize=24).query(np.c_[P[y,x]/ext,Q[y,x]*face],eps=.02,workers=2); h,w,c=img.shape; v=V[i]
    fx=np.mod(v[:,0],1)*w-.5; fy=np.mod(v[:,1],1)*h-.5; x0=np.floor(fx).astype(int); y0=np.floor(fy).astype(int); tx=(fx-x0)[:,None]; ty=(fy-y0)[:,None]; g=lambda yy,xx: img[np.mod(yy,h),np.mod(xx,w)]
    col=(g(y0,x0)*(1-tx)+g(y0,x0+1)*tx)*(1-ty)+(g(y0+1,x0)*(1-tx)+g(y0+1,x0+1)*tx)*ty; O=np.zeros((N,N,c)); O[y,x]=col
    j=ndimage.distance_transform_edt(~U,return_distances=False,return_indices=True); return O[j[0],j[1]],U,(P,d)      # (the space between the pieces takes the color of the nearest piece)
def arr(s,path,N=1024):
    import tex as TX; TX.FULLMAX=N
    for i in s.k.find(path):
        if s.k.cls(s.k.exports[i-1])=='Texture': im=TX.pic(s.k,i,N,True) or TX.pic(s.k,i,N); return np.asarray(im.convert('RGBA')).astype(float)/255
def save(a,f): Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8)).save(f)
