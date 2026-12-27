import sys,os,struct,pickle,time
sys.path.insert(0,'.')
from kfclib import *
types=pickle.load(open('types.pkl','rb')); byq={struct.pack('<I',t['qhash']):t['qual'] for t in types}
from collections import Counter
rows=[]
for r in range(resource_keys_cnt):
    k=kfc[resource_keys_off+r*32:resource_keys_off+r*32+32]; q=byq.get(bytes(k[16:20]),'')
    if 'Fog' in q: rows.append((q,r,bytes(k)))
print(Counter(q for q,_,_ in rows))
out=[]
for q,r,k in rows:
    if q!='keen::FogVoxelMappingResource': continue
    _,b=get_res_guid_and_blob(r); b=bytes(b); rel,n=struct.unpack_from('<iI',b,0)
    print(k[:16].hex(),struct.unpack_from('<I',k,20)[0],'entries',n,'blob',len(b))
    e=[]
    for i in range(n):
        o=rel+48*i; e.append((b[o],b[o+1],struct.unpack_from('<I',b,o+4)[0],struct.unpack_from('<8f',b,o+16),struct.unpack_from('<8I',b,o+16)))
    out.append((k[:16].hex(),e))
    for i,x in enumerate(e[:24]): print(i+1,x[0],x[1],hex(x[2]),[round(v,1) for v in x[3]])
pickle.dump(out,open(os.path.join(sys.argv[1],'fogmap.pkl'),'wb'))
for w,e in out:
    ids=[x[2] for x in e if x[2]]; print(w,'with id',len(ids),'distinct',len(set(ids)),'levels',Counter(x[1] for x in e if x[2]))
names=pickle.load(open('names.pkl','rb')); import re
for g,n in names.items():
    if re.search(r'shroud.?root|elixir|FogRemov|RemoveFog|fog_?core|Shroud_?(Core|Heart|Source)',n,re.I): print(g.hex(),n)
s=pickle.load(open('spawns.pkl','rb')); print(type(s),len(s)); 
print(repr(s[0] if isinstance(s,list) else next(iter(s.items())))[:600])
