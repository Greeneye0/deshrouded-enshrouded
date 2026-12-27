# the drawn fog: VoxelWorldFog3Resource lists one VolumetricFog3ModelResource per Shroud level (16 m voxels, BC5 tiles of 16^3) and per clearable patch
import sys,os,struct,pickle,collections
S='build/areas/'
os.chdir('C:/mods/enshrouded/UnlockMapMarkers/tools/resources'); sys.path.insert(0,'.')
from kfclib import *
T={t['qual']:t for t in pickle.load(open('types.pkl','rb'))}
def of(n):
    t=T[n]; return bundles.get(t['qhash']) or bundles.get(t['ihash']) or []
W=of('keen::VoxelWorldFog3Resource'); M=of('keen::VolumetricFog3ModelResource'); print(len(W),'world lists',len(M),'models')
models={}
for r in M:
    k=resource_keys_off+r*32; g=kfc[k:k+16]; part=struct.unpack_from('<I',kfc,k+20)[0]
    models.setdefault(g,[]).append((kfc[k+16:k+32].hex(),r))
print(list(models.items())[:2])
def arr(b,o): rel,n=struct.unpack_from('<iI',b,o); return o+rel,n
def model(r):
    b=bytes(get_res_guid_and_blob(r)[1]); tc=struct.unpack_from('<I',b,0)[0]
    return dict(tiles=tc,content=b[8:40],bounds=arr(b,40),size=struct.unpack_from('<3I',b,48),ind=arr(b,60),lo=struct.unpack_from('<3I',b,68),hi=struct.unpack_from('<3I',b,80),org=struct.unpack_from('<3i',b,92),blob=b)
if __name__=='__main__':
  for r in W:
    g,b=get_res_guid_and_blob(r); b=bytes(b); o,n=arr(b,16); print('list',g.hex(),'mapping',b[:16].hex(),n,'instances')
    if n<20: continue
    for i in range(n):
        e=b[o+i*36:o+i*36+36]; part,y,ty,lv,rid=struct.unpack_from('<IiB3xII',e,16)
        q=[x for x in models.get(e[:16],[])]
        rr=[x for x in q if int.from_bytes(bytes.fromhex(x[0])[4:8],'little')==part] or q
        m=model(rr[0][1]) if rr else None
        if i<24 or not rid: print(i,e[:16].hex()[:8],'part',part,'y',y,'type',ty,'level',lv,'id %08X'%rid,len(q),m and (m['tiles'],m['size'],m['lo'],m['hi'],m['org'],m['bounds'][1],m['ind'][1],len(m['blob']),struct.unpack_from('<I',m['content'],0)[0]))
