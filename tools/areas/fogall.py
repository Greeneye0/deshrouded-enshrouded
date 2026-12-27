# all levels: per 8-cell column, voxels per kind; saved as (level -> array[z,x,kind] uint32 sparse list)
import sys,os,struct,collections,pickle,time
exec(open('build/areas/fogcols2.py').read().split("for r in (43292")[0])
_,b=get_res_guid_and_blob(54775); W=bytes(b); t0=time.time(); res={}
for L in (5,4,3,2,1,0):
    o=0x1040+L*24; cx,cz,cols,rows=struct.unpack_from('<4I',W,o); rel,cnt=struct.unpack_from('<iI',W,o+16); base=o+16+rel; out=[]
    buf=np.zeros(1500000,dt)
    for i in range(cnt):
        d=bytes(read_content(W[base+i*32:base+i*32+16]) or b'')
        if len(d)<2: continue
        n=dll.scan_tile(d,len(d),want,buf.ctypes.data_as(ctypes.c_void_p),len(buf))
        assert 0<=n<len(buf),(L,i,n)
        if not n: continue
        q=buf[:n]; x=(i%cols)*(cx//8)+q['gx'].astype(np.int64); z=(i//cols)*(cz//8)+q['gz'].astype(np.int64)
        key=(z*2048+x)*256+q['mat']; u,inv=np.unique(key,return_inverse=True)
        c=np.bincount(inv,q['count']); lo=np.full(len(u),65535); hi=np.zeros(len(u),int); np.minimum.at(lo,inv,q['y']); np.maximum.at(hi,inv,q['y'])
        out.append(np.stack([u,c.astype(np.int64),lo,hi],1))
    a=np.concatenate(out); res[L]=a; print(L,cols,rows,'column-kinds',len(a),round(time.time()-t0),'s',flush=True)
pickle.dump(res,open(S+'fogcols.pkl','wb'))
a=res[5]; k=a[:,0]&255
for m in np.unique(k): s=a[k==m]; print(int(m),'columns',len(s),'voxels',int(s[:,1].sum()),'y',int(s[:,2].min()*8),int(s[:,3].max()*8+8))
