# the game's labels are bytes: 158 are used (255 stays free). The smallest (root, level) pairs clear with the nearest other root that has that level.
import pickle,numpy as np,collections
S='build/areas/'
d=pickle.load(open(S+'areas3.pkl','rb')); R,O=d['R'],d['O']
a=pickle.load(open(S+'fogcols.pkl','rb'))[5]; key=a[:,0]; k=(key&255).astype(int); x=(key>>8)%2048; z=(key>>8)//2048; w=O[z,x]
C={}
for c in d['combo']:
    m=(w==c[0])&(k==c[1]); C[c]=(np.c_[z[m],x[m]].astype(float),int(a[m,1].sum()))
to={}; ROOM=158
total=sum(v for _,v in C.values()); lost=0
from scipy.spatial import cKDTree
T={c:cKDTree(P) for c,(P,v) in C.items()}
def near(c): # the nearest pair of the same level, and what it costs: columns that clear with another root, times how far that one's are
    b=min(((T[q].query(C[c][0])[0].min()*8,q) for q in C if q!=c and q[1]==c[1]),default=(1e9,None)); return len(C[c][0])*(b[0]+8),b[0],b[1]
N={c:near(c) for c in C}
while len(C)>ROOM:
    left=collections.Counter(r for r,_ in C) # (every area keeps a kind of its own: with only shared ones its root would clear nothing)
    c=min((c for c in N if left[c[0]]>1),key=lambda c:N[c][0]); _,gap,q=N.pop(c); P,v=C.pop(c); T.pop(c); to[c]=q; lost+=v
    print('root',d['num'][c[0]],'kind',c[1],'columns',len(P),'%.4f km2'%(len(P)*64/1e6),'-> root',d['num'][q[0]],'gap',round(gap),'m')
    C[q]=(np.r_[C[q][0],P],C[q][1]+v); T[q]=cKDTree(C[q][0])
    for e in N:
        if e[1]==c[1]: N[e]=near(e)
for c in list(to):
    while to[c] in to: to[c]=to[to[c]]
print('shared',len(to),'voxels %.2f%%'%(100*lost/total)); d['share']=to; pickle.dump(d,open(S+'areas3.pkl','wb'))
