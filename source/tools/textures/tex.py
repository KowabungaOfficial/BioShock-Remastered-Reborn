# pictures: from the level file (small ones) and from the bulk files (large ones)
import sys,struct,io,os; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from pk import *
from PIL import Image
def dds(w,h,f,data):
    cc={3:b'DXT1',7:b'DXT3',8:b'DXT5'}.get(f)
    if cc: hd=struct.pack('<4s7I44x2I4s5I5I',b'DDS ',124,0x1007,h,w,len(data),0,1,32,4,cc,0,0,0,0,0,0x1000,0,0,0,0); return Image.open(io.BytesIO(hd+data)).convert('RGBA')
    if f==5: return Image.frombuffer('RGBA',(w,h),data,'raw','BGRA',0,1).copy()
    if f==9 or f==1: return Image.frombuffer('L',(w,h),data[:w*h],'raw','L',0,1).convert('RGBA')
    return None
_cat={}
def catalog(old):
    if old in _cat: return _cat[old]
    d=open((O+'Content/' if old else N+'ContentBaked/pc/')+'BulkContent/Catalog.bdc','rb').read(); k=type('x',(),{'d':d})(); ci=lambda p: Pk.ci(k,p); r={}; p=13
    def s(p): L,p=ci(p); L=abs(L); return d[p:p+L*2].decode('utf-16le','replace').rstrip('\0'),p+L*2
    n,p=ci(p)
    for _ in range(n):
        p+=8; f,p=s(p); c,p=ci(p)
        for j in range(c):
            nm,p=s(p); g,p=s(p); x=struct.unpack_from('<5I',d,p); p+=20; r[(g+'.'+nm).lower()]=(f,)+x
    _cat[old]=r; return r
def mips(k,i):
    e=k.exports[i-1]; r,z=k.props(i); d=k.d; q={a:v for a,t,v in r}; p=z+16; n,p=k.ci(p); out=[]
    if not 0<n<16: return q,out
    for j in range(n):
        end=k.I(p+8); p+=16; at=p; c,p=k.ci(p); data=None
        if c and end-at>=c: data=d[end-c:end]
        if not at<end<=at+c+8: break
        p=end
        u,v=k.I(p),k.I(p+4); p+=10; out.append((u,v,c,data))
        if not 0<u<=16384: break
    return q,out
FULLMAX=1024
def pic(k,i,size=64,full=False):
    q,m=mips(k,i); f=q.get('Format',0)
    if full:
        e=catalog(k.old).get(k.path(i).lower())
        if e:
            fn=(O+'Content/' if k.old else N+'ContentBaked/pc/')+'BulkContent/'+e[0]
            if os.path.exists(fn):
                h=open(fn,'rb'); o=e[2]; j=0
                while j+1<len(m) and max(m[j][0],m[j][1])>FULLMAX and o+m[j][2]<e[2]+e[3]: o+=m[j][2]; j+=1
                h.seek(o); data=h.read(m[j][2]); return dds(m[j][0],m[j][1],f,data)
    best=None
    for u,v,c,data in m:
        if data and (best is None or max(u,v)>=size): best=(u,v,c,data)
    if not best: return None
    try: return dds(best[0],best[1],f,best[3])
    except Exception: return None
if __name__=='__main__':
    import collections
    for old in (0,1):
        c=catalog(old); print(old,len(c),list(c.items())[1500:1502])
        k=lev('4-Recreation',old); F=collections.Counter(); g=b=0
        for i,e in enumerate(k.exports):
            if k.cls(e)=='Texture' and e[5]:
                q,m=mips(k,i+1); im=pic(k,i+1); F[(q.get('Format'),im is not None)]+=1
        print(F.most_common(12))
