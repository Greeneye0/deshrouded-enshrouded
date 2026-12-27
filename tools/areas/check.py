import os,sys,struct,collections,time,ctypes
import numpy as np
D=os.path.dirname(os.path.abspath(__file__)); dll=ctypes.CDLL(os.path.join(D,'../../build/area_check.dll'))
os.chdir('C:/mods/enshrouded/UnlockMapMarkers/tools/resources'); sys.path.insert(0,'.')
from kfclib import *
_,b=get_res_guid_and_blob(54775); W=bytes(b); dll.init(); P=ctypes.c_void_p
new={}; [new.__setitem__(dll.newkind(r,k),(r,k)) for r in range(79) for k in range(17) if dll.newkind(r,k)]; back=np.arange(256); 
for n,(r,k) in new.items(): back[n]=k
print('new kinds',len(new),min(new),max(new)); dens0=np.zeros(8,np.uint64); dens1=np.zeros(8,np.uint64); T=0; tmax=0; hit={}; seen=collections.defaultdict(list); left=collections.Counter(); 
for L in (int(q) for q in sys.argv[1].split(',')):
    o=0x1040+L*24; cx,cz,cols,rows=struct.unpack_from('<4I',W,o); rel,cnt=struct.unpack_from('<iI',W,o+16); base=o+16+rel; ch=0; empty=0
    for i in range(cnt):
        h=W[base+i*32:base+i*32+16]; d=bytes(read_content(h) or b''); seen[h].append((L,i))
        if len(d)<2: empty+=1; continue
        X,Z=(i%cols)*(cx//8),(i//cols)*(cz//8); ng=d[0]*d[1]; buf=ctypes.create_string_buffer(d,len(d))
        c0=np.zeros((ng,256),np.uint32); assert dll.decode(buf,ctypes.c_size_t(len(d)),c0.ctypes.data_as(P),dens0.ctypes.data_as(P))==ng
        t=time.perf_counter(); r=dll.patch(buf,ctypes.c_size_t(len(d)),L,X,Z); t=time.perf_counter()-t; T+=t; tmax=max(tmax,t); assert r>=0,(L,i,r); ch+=r; hit.setdefault(h,[]).append(r)
        if not r: assert buf.raw==d; continue
        c1=np.zeros((ng,256),np.uint32); assert dll.decode(buf,ctypes.c_size_t(len(d)),c1.ctypes.data_as(P),dens1.ctypes.data_as(P))==ng
        own=np.array([dll.owner(L,X+j%d[0],Z+j//d[0]) for j in range(ng)])
        for j in np.flatnonzero(c1.any(1)):
            for k in np.flatnonzero(c1[j]):
                if k in new: assert dll.newkind(int(own[j]),int(back[k]))==k
                elif own[j]!=255 and 1<=k<=16: left[(L,int(k))]+=int(c1[j,k])
        q=np.zeros_like(c1); np.add.at(q.T,back,c1.T); assert (q==c0).all(),(L,i)
        two=buf.raw; dll.patch(buf,ctypes.c_size_t(len(d)),L,X,Z); assert buf.raw==two
    print('level',L,'tiles',cnt,'empty',empty,'columns relabeled',ch,flush=True)
dup=[(h.hex()[:12],v[:4],len(v)) for h,v in seen.items() if len(v)>1]; print('of the repeated tiles, with a column in an area:',sum(1 for h,v in seen.items() if len(v)>1 and any(hit.get(h,[0]))))
print('tiles used in more than one place',len(dup),dup[:6])
print('time to relabel: all %.2f s, worst tile %.1f ms'%(T,tmax*1000)); print('kept their old kind though in an area',left)
N=('literals','bad','zero','full','other','coded chunks','uniform with density','length mismatch'); print('density before',dict(zip(N,dens0.tolist()))); print('density after (changed tiles)',dict(zip(N,dens1.tolist())))
