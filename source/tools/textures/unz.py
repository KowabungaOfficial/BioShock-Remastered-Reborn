# the 2007 game's packages are pressed in pieces; writes them out whole
import struct,sys,zlib,os
def unz(f,out):
    d=open(f,'rb').read(); p=12+24+16; g=struct.unpack_from('<i',d,p)[0]; p+=4+8*g; n=struct.unpack_from('<i',d,p)[0]
    off=struct.unpack_from('<%di'%n,d,p+4); o=bytearray(); 
    for i,a in enumerate(off):
        sz=struct.unpack_from('<i',d,a)[0]; o+=zlib.decompress(d[a+4:a+4+sz])
    # first piece starts after the summary at its place in the whole file: header kept
    return d[:p],bytes(o),n
if __name__=='__main__':
    h,o,n=unz(sys.argv[1],None); print(len(h),n,len(o)); print([hex(x) for x in struct.unpack('<12I',h[:48])]); print(o[:64].hex())
