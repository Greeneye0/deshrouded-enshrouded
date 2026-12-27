# the placed object behind each clearable Shroud patch: every placement with a FogRemovalIdComponent -> removers.pkl
import sys,os,struct,pickle,collections
S='build/areas/'
os.chdir('C:/mods/enshrouded/UnlockMapMarkers/tools/resources'); sys.path.insert(0,'.')
from kfclib import *
NAMES=pickle.load(open('names.pkl','rb')); byI={}
for t in pickle.load(open('types.pkl','rb')): byI.setdefault(t['ihash'],t['qual']); byI.setdefault(t['qhash'],t['qual'])
MAIN=bytes.fromhex('dbea9f50604c5f429c7cdeeefd9b6920'); out=[]; T=[h for h,n in byI.items() if n.endswith('::FogRemovalIdComponent')]; pat=[struct.pack('<I',h) for h in T]
for r in bundles.get(0x6d579599,[]):
    if kfc[resource_keys_off+r*32:resource_keys_off+r*32+16]!=MAIN: continue
    b=bytes(get_res_guid_and_blob(r)[1])
    if not any(p in b for p in pat): continue
    def sarr(o): rel,n=struct.unpack_from('<iI',b,o); return o+rel,n
    ta,tc=sarr(0); ea,ec=sarr(0x18); na,nn=sarr(0x34); ia,ic=sarr(0x84); ca,cn=sarr(0x3c)
    for j in range(min(ec,nn)):
        w=struct.unpack_from('<10H',b,ea+j*20)
        if w[0]>=tc: continue
        m,st=struct.unpack_from('<HH',b,na+j*4)
        if st+1>=ic: continue
        comps=[]; ids=[]
        for k in range(b[ia+st]):
            first=struct.unpack_from('<H',b,ia+st+1+2*k)[0]
            if first>=cn: break
            o=ca+first*12; th,a,sz=struct.unpack_from('<IIi',b,o); comps.append(byI.get(th,hex(th)).split('::')[-1])
            if th in T: ids.append(struct.unpack_from('<I',b,o+4+a)[0])
        if ids: tg=b[ta+w[0]*16:ta+w[0]*16+16]; out.append((ids[0],NAMES.get(tg,tg.hex()),w[2]+w[1]/65536,w[4]+w[3]/65536,w[6]+w[5]/65536,comps))
pickle.dump(out,open(S+'removers.pkl','wb'))
fm=dict(pickle.load(open(S+'fogmap.pkl','rb')))[MAIN.hex()]; d=pickle.load(open(S+'areas3.pkl','rb')); rk={q['kind']:q for q in d['R']}
by=collections.defaultdict(list); [by[o[0]].append(o) for o in out]
print(len(out),'placements'); print(collections.Counter((o[1],any(e[2]==o[0] for e in fm)) for o in out))
print('ids on more than one placement',{hex(k):[(o[1],[round(v) for v in o[2:5]]) for o in v] for k,v in by.items() if len(v)>1})
for i,e in enumerate(fm):
    if e[2] and i+1 not in rk:
        x=e[3]
        for o in by[e[2]]: print(i+1,'level',e[1],o[1],[round(v) for v in o[2:5]],'box',[round(x[q]) for q in (0,1,2,4,5,6)],o[5])
        if not by[e[2]]: print(i+1,'nothing')
far=[(k,round(max(abs(o[2]-q['pos'][0]),abs(o[4]-q['pos'][2])))) for k,q in rk.items() for o in by[q['id']]]; print('map label to object, m',sorted(v for _,v in far))
