# colors on the surface of every shape as the levels wear it, both games
import sys,pickle,os; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from geo import *; from tex import *
def load(n,old):      # everything in a level: its class, and its settings by name
    k=lev(n,old); r={}; NO=('StaticMeshInstance','resolveInfoList','LightLeaves','PathList','TouchedByActors','ReachSpecs')
    for i,e in enumerate(k.exports):
        c=k.cls(e)
        if c in('ReachSpec','StaticMeshInstance','Polys','HkMeshProxy','Package','Class','Function','Struct','Enum','State','Const') or c.endswith('Property') or not e[5]: continue
        d={}
        for a,t,v in k.props(i+1)[0]:
            if a in NO: continue
            if t=='Array':
                x=k._arr(i+1,a); y=k._sets(i+1,a) if x is None or a in('Materials',) else None; v=tuple(y) if y is not None else tuple(k.path(y) for y in x) if x is not None else 'raw:'+v
            elif isinstance(v,dict): v=tuple(sorted((p,str(q)) for p,q in v.items()))
            d[a]=v
        q=k.path(i+1); r.setdefault(q if q not in r or r[q][0]==c else q+'|'+c,(c,d))
    return r
rng=np.random.default_rng(1)
class Lev:
    def __init__(s,n,old): s.k=lev(n,old); s.o=load(n,old); s.tc={}; s.gc={}; s.low={p.lower():p for p in s.o}
    def tex(s,path,size=64,full=False):
        if (path,size,full) in s.tc: return s.tc[path,size,full]
        r=None; f=s.k.find(path)
        for i in f:
            if s.k.cls(s.k.exports[i-1])=='Texture':
                r=pic(s.k,i,size,full or s.k.old)
                if r is not None and s.k.old and not full: r=r.resize((max(1,min(64,r.width)),max(1,min(64,r.height))),Image.BOX)
                break
        s.tc[path,size,full]=r; return r
    def diff(s,mat,depth=0):      # material -> (texture path, color, material class)
        if depth>8 or not mat or mat=='None': return None,None
        mat=s.low.get(mat.lower(),mat); c,d=s.o.get(mat,(None,{}))
        if c in (None,'StaticMesh','StaticMeshActor') or c.endswith('Actor'):
            for q in ('Shader','PlantShader','FacingShader','Texture','MaterialSwitch','MaterialSequence','TexturePanner'):
                if mat+'|'+q in s.o: c,d=s.o[mat+'|'+q]; break
            else: return None,None
        if c=='Texture': return mat,None
        col=d.get('DiffuseColor') or d.get('AliveDiffuseColor') or d.get('FacingDiffuseColor')
        for q in ('Diffuse','AliveDiffuse','FacingDiffuse','EdgeDiffuse','Material','Materials','Material1','FallbackMaterial'):
            v=d.get(q)
            if isinstance(v,tuple): v=v[0] if v else None
            if v and v!='None' and isinstance(v,str) and '.' in v or (v and v in s.o): t,c2=s.diff(v,depth+1); return t,(col or c2)
        return None,col
    def geo(s,path):
        if path not in s.gc:
            r=None
            for i in s.k.find(path):
                if s.k.cls(s.k.exports[i-1])=='StaticMesh': r=mesh(s.k,i); break
            s.gc[path]=r
        return s.gc[path]
    def mats(s,path,skins=()):
        if s.o[path][0]!='StaticMesh': path+='|StaticMesh'
        m=[dict(x).get('Material') if isinstance(x,tuple) else x for x in (s.o[path][1].get('Materials') or ()) ] if isinstance(s.o[path][1].get('Materials'),tuple) else []
        for j,x in enumerate(skins or ()):
            if x and x!='None':
                while len(m)<=j: m.append(None)
                m[j]=x
        return m
    def sample(s,path,skins=(),n=2000):
        g=s.geo(path)
        if g is None: return None
        pos,uv,ix,sec=g; m=s.mats(path,skins); P=[];C=[];S=[]
        T=[]
        for j,x in enumerate(sec): t=ix[x[1]:x[1]+x[4]*3]; t=t[:len(t)//3*3].reshape(-1,3); T.append((np.full(len(t),j),t))
        if not T: return None
        si=np.concatenate([a for a,b in T]); t=np.concatenate([b for a,b in T]); a,b,c=pos[t[:,0]],pos[t[:,1]],pos[t[:,2]]; w=np.linalg.norm(np.cross(b-a,c-a),axis=1)
        if w.sum()<=0: return None
        q=rng.choice(len(t),n,p=w/w.sum()); u=rng.random((n,2)); f=u.sum(1)>1; u[f]=1-u[f]; l=np.c_[1-u.sum(1),u]
        pt=(pos[t[q]]*l[:,:,None]).sum(1); tx=(uv[0][t[q]]*l[:,:,None]).sum(1); col=np.full((n,3),np.nan)
        for j in range(len(sec)):
            k=si[q]==j
            if not k.any(): continue
            tp,cc=s.diff(m[j]) if j<len(m) else (None,None); base=np.array([1.,1,1])
            if cc: base=np.array([int(cc[4:6],16),int(cc[2:4],16),int(cc[0:2],16)])/255.
            im=s.tex(tp) if tp else None
            if im is not None:
                A=np.asarray(im.convert('RGB')).astype(float)/255; h,ww=A.shape[:2]; y=(np.mod(tx[k,1],1)*h).astype(int)%h; x=(np.mod(tx[k,0],1)*ww).astype(int)%ww; col[k]=A[y,x]*base
            elif cc or (j<len(m) and m[j]): col[k]=base if cc else np.nan
        return pt,col
