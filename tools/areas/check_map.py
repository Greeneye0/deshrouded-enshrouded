# Offline check of src/map_fog.h on the World Map's Shroud pictures; draws a tile before and after.
# usage: python check_map.py <tiles a,b or all> [picture.png root-id-hex tile]
import os,sys,ctypes,re,time,numpy as np
D=os.path.dirname(os.path.abspath(__file__)); dll=ctypes.CDLL(os.path.join(D,'../../build/area_check.dll')); sys.path.insert(0,'C:/mods/enshrouded/UnlockMapMarkers/tools/resources')
from kfclib import read_content
P=ctypes.c_void_p; dll.init(); dll.fog_init(); H=open(os.path.join(D,'../../src/area_data.h')).read()
ids=re.findall(r'\{0x([0-9A-F]{8}), \d+\}',re.search(r'kRoot\[\] = (.*);',H).group(1)); own=np.array([[dll.fog_owner(x,z) for x in range(640)] for z in range(640)],np.uint8)
T=[tuple(int(v,16) for v in q.split(', ')) if q else None for q in re.findall(r'\{([^{}]*)\}',re.search(r'kMapTile.*? = \{(.*)\};',H).group(1))]; assert len(T)==100
def bc4(h):
    h=h.reshape(-1,8); a=h[:,0].astype(int); b=h[:,1].astype(int); bits=np.zeros(len(h),np.uint64)
    for i in range(6): bits|=h[:,2+i].astype(np.uint64)<<np.uint64(8*i)
    ix=np.stack([(bits>>np.uint64(3*i))&np.uint64(7) for i in range(16)],1).astype(int); p=np.zeros((len(h),8)); p[:,0]=a; p[:,1]=b; big=a>b
    for i in range(1,7): p[:,i+1]=np.where(big,((7-i)*a+i*b)/7,((5-i)*a+i*b)/5 if i<5 else (0 if i==5 else 255))
    return np.take_along_axis(p,ix,1).reshape(256,256,4,4).transpose(0,2,1,3).reshape(1024,1024)
def both(raw): q=np.frombuffer(raw,np.uint8).reshape(-1,16); return bc4(q[:,:8].copy()),q[:,8:].copy()
def run(i,roots):
    raw=bytes(read_content((1<<20).to_bytes(4,'little')+b''.join(v.to_bytes(4,'little') for v in T[i]))); g=np.zeros(2,np.uint64)
    for r in roots: g[r>>6]|=np.uint64(1)<<np.uint64(r&63)
    b=ctypes.create_string_buffer(raw,len(raw)); t=time.perf_counter(); n=dll.map_cut(b,g.ctypes.data_as(P),i); return raw,b.raw[:len(raw)],n,(time.perf_counter()-t)*1e3
def mask(i,roots,grow): # metres whose 16 m square and neighbors all are (grow<0) / none is (grow>0) cleared
    m=np.isin(np.pad(own,2,constant_values=255),roots); z,x=i//10*64,i%10*64; k=np.ones((68,68),bool) if grow<0 else np.zeros((68,68),bool); q=m[z:z+68,x:x+68]; k=q.copy()
    for dz in(-1,0,1):
        for dx in(-1,0,1): s=np.roll(q,(dz,dx),(0,1)); k=k&s if grow<0 else k|s
    return np.repeat(np.repeat(k[2:66,2:66],16,0),16,1)[::-1]
if len(sys.argv)>2:
    from PIL import Image
    i=int(sys.argv[4]); a,b,n,t=run(i,[ids.index(sys.argv[3])]); A,B=both(a)[0],both(b)[0]; Image.fromarray(np.hstack([A,B]).round().astype(np.uint8)).save(sys.argv[2]); print('changed',n,'%.1f ms'%t); sys.exit()
todo=[i for i in range(100) if T[i]] if sys.argv[1]=='all' else [int(v) for v in sys.argv[1].split(',')]; worst=0; cut=0; slow=0; alone=0
for i in todo:
    t=np.zeros(2,np.uint64); dll.map_touched(i,t.ctypes.data_as(P)); R=[r for r in range(79) if int(t[r>>6])>>(r&63)&1]
    a,b,n,_=run(i,[]); assert a==b and n==0
    a,b,n,_=run(i,[r for r in range(79) if r not in R]); assert a==b,('a root not listed changes it',i)
    if not R: continue
    for roots in (R[len(R)//2:len(R)//2+1],R):
        a,b,n,t=run(i,roots); (A,Ga),(B,Gb)=both(a),both(b); assert np.array_equal(Ga,Gb); inn=mask(i,roots,-1); out=~mask(i,roots,1)
        assert (B[inn]==0).all(),i; assert (B<=A+4).all(),(i,(B-A).max()); far=out.copy()
        for s in (28,): # 28 m and more from a cleared square: as it was
            far[s:]&=out[:-s]; far[:-s]&=out[s:]; far[:,s:]&=out[:,:-s]; far[:,:-s]&=out[:,s:]
        worst=max(worst,float(abs(A-B)[far].max()) if far.any() else 0); cut+=int((A[inn]>0).sum()); slow=max(slow,t); alone+=1
print('tiles',len(todo),'cuts',alone,'metres of Shroud cleared',cut,'worst change far from a cut',worst,'slowest %.1f ms'%slow)
