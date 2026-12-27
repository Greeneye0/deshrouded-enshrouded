# Offline check of src/area_fog.h on the game's fog models: one root's area, all but one, all of them.
import os,sys,ctypes,time,re
import numpy as np
D=os.path.dirname(os.path.abspath(__file__)); dll=ctypes.CDLL(os.path.join(D,'../../build/area_check.dll')); sys.path.insert(0,D); H=open(os.path.join(D,'../../src/area_data.h')).read()
import fogmodels as F
from kfclib import read_content
P=ctypes.c_void_p; dll.init(); dll.fog_init()
own=np.array([[dll.fog_owner(x,z) for x in range(640)] for z in range(640)],np.uint8)
def bc4(h):
    h=h.reshape(-1,8); a=h[:,0].astype(int); b=h[:,1].astype(int); bits=np.zeros(len(h),np.uint64)
    for i in range(6): bits|=h[:,2+i].astype(np.uint64)<<np.uint64(8*i)
    ix=np.stack([(bits>>np.uint64(3*i))&np.uint64(7) for i in range(16)],1).astype(int); p=np.zeros((len(h),8)); p[:,0]=a; p[:,1]=b; big=a>b
    for i in range(1,7): p[:,i+1]=np.where(big,((7-i)*a+i*b)/7,((5-i)*a+i*b)/5 if i<5 else (0 if i==5 else 255))
    return np.take_along_axis(p,ix,1)
def den(d): return bc4(np.frombuffer(d,np.uint8).reshape(-1,16)[:,:8]).reshape(-1,16,4,4,4,4).transpose(0,1,2,4,3,5).reshape(-1,16,16,16)
G=bytes.fromhex('dbea9f50604c5f429c7cdeeefd9b6920'); only=[int(q) for q in sys.argv[1].split(',')]
for kind,tiles,c in re.findall(r'\{(\d+), (\d+), \{([^}]*)\}\}',re.search(r'kFog\[\] = \{(.*)\};',H).group(1)):
    kind=int(kind)
    if kind not in only: continue
    content=b''.join(int(v,16).to_bytes(4,'little') for v in c.split(',')); m=next(m for m in (F.model(q[1]) for q in F.models[G]) if m['content'][:16]==content)
    raw=bytes(read_content(content)); assert len(raw)==int(tiles)*4096==m['tiles']*4096
    b=m['blob']; o,n=m['ind']; nx,ny,nz=m['size']; I=np.frombuffer(b,'<u2',n,o).reshape(nz,ny,nx); before=den(raw); many=np.bincount(I[I>=0x8000]&0x7fff,minlength=int(tiles))
    x=np.arange(nx)[:,None]*15+np.arange(16)+m['org'][0]; z=np.arange(nz)[:,None]*15+np.arange(16)+m['org'][2]
    kinds={r:dll.newkind(r,kind) for r in range(79)}
    for name,roots in (('id 0D7DBE6B',None),('all',list(range(79)))):
        if roots is None: roots=[i for i,q in enumerate(re.findall(r'\{0x([0-9A-F]{8}), \d+\}',re.search(r'kRoot\[\] = (.*);',H).group(1))) if q=='0D7DBE6B']
        bits=np.zeros(4,np.uint64)
        for r in roots:
            for k in range(1,17):
                q=dll.newkind(r,k)
                if q: bits[q>>6]|=np.uint64(1)<<np.uint64(q&63)
        gone=np.zeros(2,np.uint64); dll.fog_cleared(bits.ctypes.data_as(P),kind,gone.ctypes.data_as(P)); G2=np.array([int(gone[i>>6])>>(i&63)&1 for i in range(128)]+[0]*128,bool)
        buf=ctypes.create_string_buffer(raw,len(raw)); t=time.perf_counter(); ch=dll.fog_cut(buf,b,gone.ctypes.data_as(P)); t=time.perf_counter()-t
        after=den(buf.raw[:len(raw)]); assert np.array_equal(np.frombuffer(buf.raw[:len(raw)],np.uint8).reshape(-1,16)[:,8:],np.frombuffer(raw,np.uint8).reshape(-1,16)[:,8:])
        shared=0; worst=0; inside=0; leftIn=0.; kept=0
        for a,b_,c_ in np.argwhere(I>=0x8000):
            i=I[a,b_,c_]&0x7fff; X,Z=x[c_],z[a]; ok=(X>=0)&(X<640); okz=(Z>=0)&(Z<640); w=np.zeros((16,16),bool); w[np.ix_(okz,ok)]=G2[own[np.ix_(Z[okz],X[ok])]]
            w3=np.broadcast_to(w[:,None,:],(16,16,16)); A,B=before[i],after[i]
            if many[i]>1 and not (B[w3]==0).all(): shared+=int((B[w3]>0).sum()); assert np.array_equal(A,B); continue
            assert (B[w3]==0).all(),(kind,i); inside+=int((A[w3]>0).sum()); kept+=int((B[~w3]>0).sum())
            if (~w3).any(): worst=max(worst,float(abs(A-B)[~w3].max()))
        print('level',kind-1,name,'roots',int(G2.sum()),'tiles changed',ch,'of',tiles,'%.1f ms'%(t*1e3),'texels cleared',inside,'fog left',kept,'left in shared tiles',shared,'worst change outside %.0f of 255'%worst,flush=True)
