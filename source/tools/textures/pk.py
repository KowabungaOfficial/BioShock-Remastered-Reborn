# a level or script package of BioShock (2007, unpacked with unz, or the Remaster's): names, imports, exports, and tagged properties
import struct,sys,os,re
sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from unz import unz
T={1:'Byte',2:'Int',3:'Bool',4:'Float',5:'Object',6:'Name',7:'String',8:'Class',9:'Array',10:'Struct',11:'Vector',12:'Rotator',13:'Str',14:'Map',15:'FixedArray'}
NAT={'Vector','Rotator','Color','Plane','Quat','Matrix','Coords','Guid','Box'}
class Pk:
    def __init__(k,f):
        d=open(f,'rb').read(); v=struct.unpack_from('<H',d,4)[0]
        if v==0x8d: h,o,n=unz(f,None); d=h+o
        k.d=d; k.old=v==0x8d; k.f=f; h=struct.unpack_from('<IHHIiiiiii',d,0); k.names=[]; p=h[5]
        for i in range(h[4]):
            L,p=k.ci(p); L=abs(L); k.names.append(d[p:p+L*2].decode('utf-16le','replace').rstrip('\0')); p+=L*2+8
        k.imports=[]; p=h[9]
        for i in range(h[8]):
            a,p=k.ci(p); a2=k.I(p); p+=4; b,p=k.ci(p); b2=k.I(p); p+=4; pk=k.I(p); p+=4; n,p=k.ci(p); n2=k.I(p); p+=4; k.imports.append((k.nm(a,a2),k.nm(b,b2),pk,k.nm(n,n2)))
        k.exports=[]; p=h[7]
        for i in range(h[6]):
            c,p=k.ci(p); s,p=k.ci(p); g=k.I(p); arch=k.I(p+4); p+=8; n,p=k.ci(p); num=k.I(p); fl=struct.unpack_from('<Q',d,p+4)[0]; p+=12; size,p=k.ci(p); off=0
            if size: off,p=k.ci(p)
            x=k.I(p); p+=4; k.exports.append((c,s,g,k.nm(n,num),fl,size,off))
        k.end=p; k._path={}; k._by=None; k._where={}
    def nm(k,a,n): return (k.names[a] if 0<=a<len(k.names) else '?%d'%a)+('_%d'%(n-1) if n else '')
    def I(k,p): return struct.unpack_from('<i',k.d,p)[0]
    def ci(k,p):
        d=k.d; b=d[p]; p+=1; neg=b&0x80; v=b&0x3f
        if b&0x40:
            s=6
            while True:
                c=d[p]; p+=1; v|=(c&0x7f)<<s; s+=7
                if not c&0x80: break
        return (-v if neg else v),p
    def path(k,i):
        if i==0: return ''
        if i in k._path: return k._path[i]
        if i>0: e=k.exports[i-1]; g=e[2]; n=e[3]
        else: e=k.imports[-i-1]; g=e[2]; n=e[3]
        r=(k.path(g)+'.' if g else '')+n; k._path[i]=r; return r
    def cls(k,e): return k.path(e[0]).split('.')[-1] if e[0] else 'Class'
    def find(k,path):
        if k._by is None: k._by={}; [k._by.setdefault(k.path(i+1).lower(),[]).append(i+1) for i in range(len(k.exports))]
        return k._by.get(path.lower(),[])
    def raw(k,i): e=k.exports[i-1]; return k.d[e[6]:e[6]+e[5]]
    def props(k,i,p=None,end=None):
        e=k.exports[i-1]; end=end or e[6]+e[5]
        if p is None:
            p=e[6]+8
            if e[4]&0x02000000: p=k._stack(p)
        k._cur=e[6]; return k._props(p,end)
    def _ends(k,p,s,end):      # where an array may end: as it says, or by counting objects, names, numbers, sets of settings
        d=k.d; c,q=k.ci(p)
        if not 0<=c<100000: yield p+s,None; return
        def objs():
            z=q
            for j in range(c):
                v,z=k.ci(z)
                if z>end or v>len(k.exports) or -v>len(k.imports): return None
            return z
        def names():
            z=q
            for j in range(c):
                v,z=k.ci(z); z+=4
                if z>end or not 0<=v<len(k.names): return None
            return z
        def sets():
            z=q
            for j in range(c):
                try: r,z=k._props(z,end)
                except Exception: return None
                if z>end or any(x[0].startswith('??') for x in r): return None
            return z
        def strs():
            z=q
            for j in range(c):
                v,z=k.ci(z); z+=abs(v)*2
                if z>end: return None
            return z
        w=sets() if c and s>c*5 else None      # (the length is from before the names got their places: sets of settings are often a little longer)
        if w is not None and abs(w-p-s)<=4+8*c: yield w,'sets'
        yield p+s,None
        for f in (objs,names,sets,strs):
            z=f()
            if z is not None and z!=p+s: yield z,f.__name__
        for w in (4,1,12,16):
            if q+c*w<=end: yield q+c*w,w
    def _props(k,p,end,deep=0):
        d=k.d; out=[]
        while p<end:
            n,p=k.ci(p); 
            if n==0 and k.I(p)==0: p+=4; return out,p
            num=k.I(p); p+=4
            if n<0 or n>=len(k.names) or not 0<=num<100000: out.append(('??%d'%n,'','')); break
            nm=k.names[n]+('_%d'%(num-1) if num else '')
            info=d[p]; p+=1; ty=info&15; sz=(info>>4)&7; arr=info>>7; st=None
            if ty==0: out.append(('??t','','')); break
            if ty==10:
                sn,p=k.ci(p); sm=k.I(p); p+=4; st=k.names[sn] if 0<=sn<len(k.names) else '??'
                if st=='??' or sm: out.append(('??s','','')); break
            s=(1,2,4,12,16)[sz] if sz<5 else 0
            if sz==5: s=d[p]; p+=1
            elif sz==6: s=struct.unpack_from('<H',d,p)[0]; p+=2
            elif sz==7: s=k.I(p); p+=4
            idx=0
            if arr and ty!=3:
                b=d[p]
                if b&0x80==0: idx=b; p+=1
                elif b&0x40==0: idx=(b&0x7f)<<8|d[p+1]; p+=2
                else: idx=struct.unpack('>I',d[p:p+4])[0]&0x3fffffff; p+=4
            if s<0 or p+s>end+64: out.append(('??z','','')); break
            nm+='[%d]'%idx if idx else ''
            if ty==10 and st not in NAT:      # (the size is not always right: from before the names got their places)
                r,q=k._props(p,min(end,p+s+64),deep); out.append((nm,st,{x[0]:x[2] for x in r})); p=q
                if any(x[0].startswith('??') for x in r): out.append(('??n','','')); break
                continue
            if ty==9:
                best=None
                for z,how in k._ends(p,s,end):
                    if z>end: continue
                    try: r,q=k._props(z,end,deep+1)
                    except Exception: continue
                    if not any(x[0].startswith('??') for x in r) and q<=end: best=(z,r,q); break
                if best is None: out.append((nm,'Array','%d:%s'%(s,d[p:p+min(s,60)].hex()))); out.append(('??a','','')); break
                z,r,q=best; k._where[(k._cur,nm)]=(p,z-p); out.append((nm,'Array','%d:%s'%(z-p,d[p:min(z,p+4000)].hex()))); return out+r,q
            if ty in (5,8): v,q=k.ci(p); out.append((nm,T[ty],k.path(v) if -len(k.imports)<=v<=len(k.exports) and v else 'None')); p=q; continue
            if ty==6: v,q=k.ci(p); out.append((nm,'Name',k.nm(v,k.I(q)))); p=q+4; continue
            out.append((nm,st or T.get(ty,ty),k._val(ty,st,p,s,arr)))
            if ty!=3: p+=s
        return out,p
    def _stack(k,p):      # the state's frame, in front of the settings of things in a level
        q=p+33; a,q=k.ci(q); b,q=k.ci(q); c,q=k.ci(q); q+=5; e,q=k.ci(q); return q+4
    def _arr(k,i,name):      # an array of objects (None if it does not read as one)
        e=k.exports[i-1]; s=k._where.get((e[6],name)); d=k.d
        if s is None: return None
        p,n=s; end=p+n; c,p=k.ci(p); r=[]
        if c<0 or c>n: return None
        for j in range(c):
            if p>=end: return None
            v,p=k.ci(p); r.append(v)
        if p!=end or any(v>len(k.exports) or -v>len(k.imports) for v in r): return None
        return r
    def _sets(k,i,name):      # an array of sets of settings
        e=k.exports[i-1]; s=k._where.get((e[6],name))
        if s is None: return None
        p,n=s; end=p+n; c,p=k.ci(p); r=[]
        for j in range(c):
            try: q,p=k._props(p,end)
            except Exception: return None
            if any(x[0].startswith('??') for x in q) or p>end: return None
            r.append(tuple(sorted((a,str(v)) for a,t,v in q)))
        return r if p==end else None
    def _val(k,ty,st,p,s,arr):
        d=k.d
        try:
            if ty==1: return d[p] if s==1 else k.nm(k.ci(p)[0],0)
            if ty==2: return k.I(p)
            if ty==3: return bool(arr)
            if ty==4: return round(struct.unpack_from('<f',d,p)[0],4)
            if ty in (5,8): v=k.ci(p)[0]; return k.path(v) or 'None'
            if ty==6: n,q=k.ci(p); return k.nm(n,k.I(q))
            if ty in (7,13): L,q=k.ci(p); return d[q:q+abs(L)*2].decode('utf-16le','replace').rstrip('\0') if s>1 else ''
            if ty==10:
                if st in ('Vector',) and s==12: return tuple(round(x,3) for x in struct.unpack_from('<3f',d,p))
                if st=='Rotator' and s==12: return struct.unpack_from('<3i',d,p)
                if st=='Color': return d[p:p+4].hex()
                r,q=k._props(p,p+s)
                if q==p+s and not any(x[0].startswith('??') for x in r): return {x[0]:x[2] for x in r}
            return '%d:%s'%(s,d[p:p+min(s,120)].hex())
        except Exception as x: return 'ERR %s %d'%(x,s)
O=os.environ.get('BSR_2007','bioshock/'); N=os.environ.get('BSR_GAME','BioShock Remastered/')      # the folders of both games, with a / at the end
def lev(n,old=False): return Pk((O+'Content/Maps/' if old else N+'ContentBaked/pc/Maps/')+n+'.bsm')
def scr(n,old=False): return Pk((O+'Builds/Release/' if old else N+'Build/Final/BakedScripts/pc/')+n+'.U')
