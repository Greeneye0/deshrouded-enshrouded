import sys,os,struct,collections
import numpy as np, ctypes
S='build/areas/'
R='C:/mods/enshrouded/UnlockMapMarkers/tools/resources'; os.chdir(R); sys.path.insert(0,'.')
from kfclib import *
dll=ctypes.CDLL(os.path.abspath('voxscan.dll'))
class Rec(ctypes.Structure): _fields_=[('gx',ctypes.c_uint8),('gz',ctypes.c_uint8),('mat',ctypes.c_uint8),('pad',ctypes.c_uint8),('y',ctypes.c_uint16),('count',ctypes.c_uint16),('sx',ctypes.c_uint16),('sy',ctypes.c_uint16),('sz',ctypes.c_uint16),('p2',ctypes.c_uint16),('mask',ctypes.c_uint64)]
dt=np.dtype([('gx','u1'),('gz','u1'),('mat','u1'),('pad','u1'),('y','<u2'),('count','<u2'),('s','<u2',3),('p2','<u2'),('mask','<u8')]); print(ctypes.sizeof(Rec),dt.itemsize)
want=(ctypes.c_uint8*256)(*([0]+[1]*255))
for r in (43292,54775):
    _,b=get_res_guid_and_blob(r); W=bytes(b); print(r,W[:4].hex(),[struct.unpack_from('<4I',W,0x1040+L*24) for L in range(7)])
    if len(sys.argv)<2:
        o=0x1040+5*24; rel,cnt=struct.unpack_from('<iI',W,o+16); base=o+16+rel; c=collections.Counter()
        for i in (820,861,700,555,1000):
            d=bytes(read_content(W[base+i*32:base+i*32+16]) or b'')
            if len(d)<2: continue
            buf=np.zeros(400000,dt); n=dll.scan_tile(d,len(d),want,buf.ctypes.data_as(ctypes.c_void_p),len(buf)); 
            for m,k in zip(*np.unique(buf['mat'][:max(n,0)],return_counts=True)): c[int(m)]+=int(k)
            print(i,len(d),d[:2].hex(),n)
        print(c.most_common(30))
