import pickle,numpy as np,collections,heapq,cv2
from scipy import ndimage as nd
from PIL import Image,ImageDraw,ImageFont
S='build/areas/'
a=pickle.load(open(S+'fogcols.pkl','rb'))[5]; key=a[:,0]; k=(key&255).astype(int); x=(key>>8)%2048; z=(key>>8)//2048; N=1280
R,O,F,D,_=pickle.load(open(S+'areas.pkl','rb'))
rp=np.array([[q['pos'][2]/8,q['pos'][0]/8] for q in R])
lab,n=nd.label(F,np.ones((3,3)))
O=O.copy(); far=0
for i in range(1,n+1):        # rootless pieces out in the sea, over 1.5 km from any root, stay as they are
    c=lab==i
    if (D[c]<1e8).any(): continue
    p=np.argwhere(c); d=((p[:,None]-rp[None])**2).sum(2).min()**.5*8
    if d>1500: O[c]=-1; far+=len(p)
m=k==16; E=np.zeros((N,N),bool); E[z[m],x[m]]=1; only=E&~F
disk=cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(41,41)); pad=cv2.copyMakeBorder(only.astype(np.uint8),60,60,60,60,cv2.BORDER_CONSTANT,value=1)
sea=cv2.morphologyEx(pad,cv2.MORPH_OPEN,disk)[60:-60,60:-60]>0; inner=only&~sea
h=[]; d2=np.full((N,N),1e9); 
for Z,X in np.argwhere(O>=0): d2[Z,X]=0; h.append((0.,int(Z),int(X)))
heapq.heapify(h)
while h:
    d,Z,X=heapq.heappop(h)
    if d>d2[Z,X]: continue
    for dz in(-1,0,1):
        for dx in(-1,0,1):
            A,B=Z+dz,X+dx; w=(dz*dz+dx*dx)**.5
            if (dz or dx) and 0<=A<N and 0<=B<N and inner[A,B] and d+w<d2[A,B]-1e-9: d2[A,B]=d+w; O[A,B]=O[Z,X]; heapq.heappush(h,(d+w,A,B))
got=inner&(O>=0); print('canyon columns',int(inner.sum()),'given to a root',int(got.sum()),'far pieces left alone',far)
# several roots at the bottom of one Elixir Well (the Coldest Elixir Well has three): one area, cleared when all are destroyed (the user, 2026-12-26). So do the two in the ancient capital, 115 m apart (roots 36 and 40; the user, the same day)
order=sorted(range(len(R)),key=lambda r:(-R[r]['pos'][2],R[r]['pos'][0])); num={r:i+1 for i,r in enumerate(order)}
area={r:r for r in range(len(R))}
for r in order:
    for q in order:
        if num[q]<num[r] and (R[r]['well'] and R[q]['well'] or {num[r]-1,num[q]-1}=={36,40}) and sum((a-b)**2 for a,b in zip(R[r]['pos'],R[q]['pos']))**.5<300: area[r]=area[q]; break
for r in area:
    if area[r]!=r: O[O==r]=area[r]; print('root',num[r]-1,'shares the area of root',num[area[r]]-1)
combo=collections.defaultdict(int)
for K,Z,X,v in zip(k,z,x,a[:,1]):
    if O[Z,X]>=0 and 1<=K<=16: combo[(int(O[Z,X]),int(K))]+=int(v)
print('new kinds',len(combo),'room',159)
pickle.dump(dict(R=R,O=O,combo=dict(combo),num=num,area=area),open(S+'areas3.pkl','wb'))
# picture
adj=collections.defaultdict(set)
g=nd.grey_dilation(np.where(O>=0,O,-1),size=(9,9)); g2=-nd.grey_dilation(np.where(O>=0,-O,-10**6),size=(9,9))
for r in range(len(R)):
    w=nd.binary_dilation(O==r,iterations=6)
    for q in np.unique(O[w]): 
        if q>=0 and q!=r: adj[r].add(int(q)); adj[int(q)].add(r)
pal=[(255,214,64),(70,200,255),(255,120,60),(120,235,120),(230,120,255),(60,110,255),(255,255,255),(255,80,140)]
colr={}
for r in sorted(range(len(R)),key=lambda r:-len(adj[r])):
    use=collections.Counter(colr[q] for q in adj[r] if q in colr); tot=collections.Counter(colr.values()); colr[r]=min(range(len(pal)),key=lambda c:(use[c],tot[c]))
bg=np.asarray(Image.open('../evidence/hd-world-map/world_preview_even.jpg').convert('L')).astype(float)
Q=3; img=cv2.resize(np.repeat((bg*0.55)[...,None],3,2).astype(np.uint8),(N*Q,N*Q),interpolation=cv2.INTER_CUBIC).astype(float)
OO=np.repeat(np.repeat(O[::-1],Q,0),Q,1)
for r in range(len(R)):
    w=OO==r; e=w&~cv2.erode(w.astype(np.uint8),np.ones((5,5),np.uint8)).astype(bool); c=np.array(pal[colr[r]],float)
    img[w]=img[w]*0.45+c*0.5; img[e]=c
im=Image.fromarray(np.clip(img,0,255).astype(np.uint8)); dr=ImageDraw.Draw(im); f=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',34); f2=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',64); f3=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',38)
for r in range(len(R)):
    X=R[r]['pos'][0]/8*Q; Y=(N-R[r]['pos'][2]/8)*Q; (dr.rounded_rectangle if R[r]['well'] else dr.ellipse)((X-27,Y-27,X+27,Y+27),**(dict(radius=6) if R[r]['well'] else {}),fill=(20,20,24),outline=pal[colr[r]],width=5); dr.text((X,Y-2),str(num[r]),fill='white',font=f,anchor='mm')
dr.rounded_rectangle((40,1000,1000,1474),24,fill=(16,18,24),outline=(120,120,130),width=3)
dr.text((80,1020),'What each Shroud Root clears',fill='white',font=f2,font_size=None) if False else dr.text((80,1025),'What each Shroud Root clears',fill='white',font=ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf',56))
for i,t in enumerate(('79 roots: 56 outside (circles) and','23 in Elixir Wells (squares).','Destroy root 12 and all of patch 12 clears.','Big areas shared by several roots clear','piece by piece, nearest root first.','The red sea around the map stays.')): dr.text((80,1115+i*54),t,fill=(225,225,230),font=f3)
im=im.crop((0,0,N*Q,N*Q)); im.save(S+'root-areas.png'); im.resize((1280,1280),Image.LANCZOS).save(S+'root-areas-small.png')
