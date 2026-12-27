# every 8 m column of Shroud -> a root. Through the Shroud itself where it is connected, else the nearest root.
import pickle,numpy as np,collections,heapq
from scipy import ndimage as nd
S='build/areas/'
a=pickle.load(open(S+'fogcols.pkl','rb'))[5]; key=a[:,0]; k=(key&255).astype(int); x=(key>>8)%2048; z=(key>>8)//2048; N=1280
fm=dict(pickle.load(open(S+'fogmap.pkl','rb')))['dbea9f50604c5f429c7cdeeefd9b6920']
# every clearable patch has one Shroud Root (removers.py: the object with the patch's id), the Elixir Wells' at their bottom
rem=[o for o in pickle.load(open(S+'removers.pkl','rb')) if 'SkillPointPlant' in o[1] or 'VorgothFight' in o[1]]
fm=dict(pickle.load(open(S+'fogmap.pkl','rb')))['dbea9f50604c5f429c7cdeeefd9b6920']; labels=[tuple(p) for (ok,n),ps in pickle.load(open('../tools/patchcheck/cache-1376/spawns.pkl','rb')).items() if ok and ('FogWellPlant' in n or n.endswith('wellplant_Grassland')) for p in ps]
R=[]
for i,e in enumerate(fm):
    if not e[2]: continue
    o=[q for q in rem if q[0]==e[2]]; assert len(o)==1,(i+1,o); o=o[0]
    R.append(dict(kind=i+1,level=e[1],id=e[2],pos=o[2:5],well=not any(abs(o[2]-p[0])<15 and abs(o[4]-p[2])<15 for p in labels)))
print('roots',len(R),'in Elixir Wells',sum(q['well'] for q in R))
F=np.zeros((N,N),bool); m=(k>=1)&(k<=15)|(k>=18); F[z[m],x[m]]=True
# multi-source shortest path over 8-neighbours
D=np.full((N,N),1e9); O=np.full((N,N),-1,int); h=[]
for r,q in enumerate(R):
    mm=k==q['kind']; own=list(zip(z[mm],x[mm]))
    if not own: # the game's table gives this root a patch, but no Shroud was ever stored for it (2 of 79): the Shroud in the patch's box
        b=fm[q['kind']-1][3]; x0,z0,x1,z1=(int(v//8) for v in (b[0],b[2],b[4],b[6])); own=[(Z,X) for Z in range(z0,z1+1) for X in range(x0,x1+1) if F[Z,X]]
        print('no patch of its own: root at',[round(v) for v in q['pos']],'takes',len(own),'columns in its box')
    for Z,X in own: D[Z,X]=0; O[Z,X]=r; h.append((0.,int(Z),int(X)))
heapq.heapify(h); W=[(dz,dx,(dz*dz+dx*dx)**.5) for dz in(-1,0,1) for dx in(-1,0,1) if dz or dx]
while h:
    d,Z,X=heapq.heappop(h)
    if d>D[Z,X]: continue
    for dz,dx,w in W:
        A,B=Z+dz,X+dx
        if 0<=A<N and 0<=B<N and F[A,B] and d+w<D[A,B]-1e-9: D[A,B]=d+w; O[A,B]=O[Z,X]; heapq.heappush(h,(d+w,A,B))
print('reached through the Shroud',int((O>=0).sum()),'of',int(F.sum()))
lab,n=nd.label(F,np.ones((3,3))); rp=np.array([[q['pos'][2]/8,q['pos'][0]/8] for q in R]); far=[]
for i in range(1,n+1):
    c=lab==i
    if (O[c]>=0).any(): continue
    pts=np.argwhere(c); d=((pts[:,None,:]-rp[None])**2).sum(2)**.5; j=np.unravel_index(d.argmin(),d.shape); O[c]=j[1]; far.append((len(pts),round(d.min()*8),(pts.mean(0)[::-1]*8).round().tolist(),int(j[1])))
far.sort(reverse=True); print('pieces without a root of their own',len(far),far[:16])
size=np.bincount(O[F],minlength=len(R)); print('km2 per root',sorted((size*64/1e6).round(2).tolist()))
combo=collections.defaultdict(int)
for K,Z,X,v in zip(k,z,x,a[:,1]):
    if F[Z,X] and 1<=K<=17: combo[(int(O[Z,X]),int(K))]+=int(v)
print('new kinds needed',len(combo),'without 17',sum(1 for c in combo if c[1]!=17),'without 16/17',sum(1 for c in combo if c[1]<16),'room',255-96)
print('kinds per root',collections.Counter(collections.Counter(c[0] for c in combo).values()))
sm=[(c,v) for c,v in combo.items() if v<40000]; print('tiny',len(sm))
pickle.dump((R,O,F,D,dict(combo)),open(S+'areas.pkl','wb'))
