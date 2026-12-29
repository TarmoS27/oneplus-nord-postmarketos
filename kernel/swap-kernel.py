import struct,sys,hashlib
def loe(p):
    d=open(p,'rb').read(); assert d[:8]==b'ANDROID!'
    ks,ka,rs,ra,ss,sa,ta,pg,ver,osv=struct.unpack_from('<10I',d,8); f=lambda n:(n+pg-1)//pg*pg
    rdt,=struct.unpack_from('<I',d,1632); dts,=struct.unpack_from('<I',d,1648)
    o=pg; k=d[o:o+ks]; o+=f(ks); r=d[o:o+rs]; o+=f(rs); s=d[o:o+ss]; o+=f(ss); o+=f(rdt); b=d[o:o+dts]
    return dict(h=bytearray(d[:pg]),pg=pg,ver=ver,k=k,r=r,s=s,rdt=rdt,dtb=b,cmd=(d[64:576]+d[608:1632]).replace(b'\0',b'').decode())
def tee(b,k,out):
    pg=b['pg']; h=b['h']; struct.pack_into('<I',h,8,len(k)); m=hashlib.sha1()
    for x in (k,b['r'],b['s'],b'',b['dtb']): m.update(x); m.update(struct.pack('<I',len(x)))
    h[576:608]=m.digest()+b'\0'*12; pad=lambda x:x+b'\0'*(-len(x)%pg)
    open(out,'wb').write(bytes(h)+pad(k)+pad(b['r'])+pad(b['s'])+pad(b['dtb']))
if __name__=='__main__':
    if len(sys.argv)==4: tee(loe(sys.argv[1]),open(sys.argv[2],'rb').read(),sys.argv[3])
    for p in ([sys.argv[3]] if len(sys.argv)==4 else sys.argv[1:]):
        b=loe(p); g=lambda x:hashlib.sha256(x).hexdigest()[:12]
        import re; v=re.search(rb'Linux version [^\n]*?(#\d+[^\n\0]*)',b['k']); print(p.split('/')[-1],'v',b['ver'],'kern',len(b['k']),g(b['k']),(v[1] if v else b'compressed')[:45],'rd',g(b['r']),'dtb',g(b['dtb']),'sec',len(b['s']),b['rdt']); print('   ',b['cmd'][:420])
