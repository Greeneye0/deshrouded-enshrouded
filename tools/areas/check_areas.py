# Offline check: with one area's id cleared, exactly that area counts as cleared (some of its kinds may be shared with a neighbor).
import os,re,ctypes
import numpy as np
D=os.path.dirname(os.path.abspath(__file__)); dll=ctypes.CDLL(os.path.join(D,'../../build/area_check.dll')); P=ctypes.c_void_p; dll.init()
H=open(os.path.join(D,'../../src/area_data.h')).read(); i=H.index('constexpr Kind k'); K=[int(r) for r in re.findall(r'\{(\d+), \d+, \{',H[i:H.index('};',i)])]
T=open(os.path.join(D,'../../src/root_places.h')).read(); area=[int(v) for v in re.search(r'kArea\[\] = \{([^}]*)\}',T).group(1).split(',')]
bad=0
for r in sorted(set(area)-{255}):
    bits=np.zeros(4,np.uint64); out=np.zeros(2,np.uint64)
    for n,o in enumerate(K):
        if o==r: q=97+n; bits[q>>6]|=np.uint64(1)<<np.uint64(q&63)
    dll.fog_areas(bits.ctypes.data_as(P),out.ctypes.data_as(P)); got=[i for i in range(79) if int(out[i>>6])>>(i&63)&1]
    if got!=[r]: bad+=1; print('area',r,'clears',got)
print('areas',len(set(area)-{255}),'kinds',len(K),'wrong',bad)
