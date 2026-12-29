# shapes: points, places in the picture, triangles by part
import sys,struct,re; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from pk import *
import numpy as np
def mesh(k,i):
    e=k.exports[i-1]; r,z=k.props(i); d=k.d; end=e[6]+e[5]; p=z+25+16+8; n,p=k.ci(p); sec=[]
    if not 0<n<64: return None
    for j in range(n): sec.append(struct.unpack_from('<I5H',d,p)); p+=14
    p+=25; v,p=k.ci(p); s=24 if k.old else 48
    if v<=0 or p+v*s>end: return None
    pos=np.frombuffer(d,dtype=np.uint8,count=v*s,offset=p).reshape(v,s)[:,:12].copy().view(np.float32); nr=None if k.old else np.frombuffer(d,dtype=np.uint8,count=v*s,offset=p).reshape(v,s)[:,12:].copy().view(np.float32); p+=v*s
    st,p=k.ci(p); uv=[]
    for j in range(st):
        c,p=k.ci(p)
        if c!=v or p+8*c>end: return None
        uv.append(np.frombuffer(d,dtype=np.float32,count=2*c,offset=p).reshape(c,2)); p+=8*c+FIX[0]
    m=sum(x[4] for x in sec)*3; best=None
    for q in range(p,min(p+400,end-3)):
        try: c,w=k.ci(q)
        except IndexError: break
        if c and c>=m and c<=m*2+300 and w+c*2<=end:
            ix=np.frombuffer(d,dtype=np.uint16,count=c,offset=w)
            if ix.max()<v and ix.max()>=max(x[3] for x in sec): best=ix; k._gap=q-p; break
    if best is None: return None
    return pos,uv,best,sec
FIX=[4]
if __name__=='__main__':
    import collections
    for old in (0,1):
        k=lev('4-Recreation',old); ok=bad=0; G=collections.Counter(); S=collections.Counter()
        for f in (0,4,8):
            FIX[0]=f; ok=bad=0
            for i,e in enumerate(k.exports):
                if k.cls(e)=='StaticMesh' and e[5]:
                    r=mesh(k,i+1)
                    if r: ok+=1; G[k._gap]+=1; S[len(r[1])]+=1
                    else: bad+=1
            print(old,f,ok,bad,G.most_common(4),S.most_common(5))
