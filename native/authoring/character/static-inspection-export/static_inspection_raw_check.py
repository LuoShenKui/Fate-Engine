"""Independent disk GLB decoder for the measured inspection subset."""
import json,struct
from static_inspection_request import need
def raw_check(raw,w,images,*,skin_atlas=False):
    # Independent direct GLB accessor decoder; no serializer transform/lookup.
    magic,version,length,jlen,jtype=struct.unpack_from('<5I',raw,0)
    need((magic,version,length,jtype)==(0x46546c67,2,len(raw),0x4e4f534a),"raw GLB header")
    blen,btype=struct.unpack_from('<2I',raw,20+jlen)
    need(btype==0x004e4942 and 28+jlen+blen==len(raw),"raw BIN exact length")
    d=json.loads(raw[20:20+jlen]);binary=memoryview(raw)[28+jlen:]
    need(d['scenes']==[{'nodes':[0,1,2]}] and d['scene']==0 and len(d['nodes'])==len(d['meshes'])==len(d['materials'])==len(d['textures'])==len(d['images'])==3,"three exact raw roles")
    need(len(d['accessors'])==12 and len(d['bufferViews'])==15 and len(d['buffers'])==1,"exact dense closure")
    used_length=d['buffers'][0]['byteLength'];need(0<=blen-used_length<=3 and not any(binary[used_length:]),"exact BIN padding")
    used_views=set();used_accessors=set()
    def view(i,target=None):
        need(i not in used_views,"distinct actual buffer view");used_views.add(i)
        v=d['bufferViews'][i];need(v['buffer']==0 and v.get('target')==target and v['byteOffset']%4==0 and 0<=v['byteOffset']<=v['byteOffset']+v['byteLength']<=used_length,"actual buffer view")
        return binary[v['byteOffset']:v['byteOffset']+v['byteLength']]
    def values(i,typ,component,fmt,target):
        need(i not in used_accessors,"distinct actual accessor");used_accessors.add(i)
        a=d['accessors'][i];need(a['type']==typ and a['componentType']==component and 'byteOffset' not in a,"exact dense accessor")
        v=view(a['bufferView'],target);need(len(v)==a['count']*struct.calcsize(fmt),"exact accessor length")
        return list(struct.iter_unpack(fmt,v))
    if skin_atlas:need(d.get("samplers")==[{"magFilter":9729,"minFilter":9729,"wrapS":33071,"wrapT":33071}],"exact clamp/linear derived Skin sampler")
    proof={}
    for i,s in enumerate(w['surfaces']):
        role=s['role'];need(d['nodes'][i]=={'name':s['node'],'mesh':i},"exact named identity node")
        mesh=d['meshes'][i];need(mesh['name']==s['node']+'.mesh' and len(mesh['primitives'])==1,"exact named mesh")
        p=mesh['primitives'][0];need(p['material']==i and set(p['attributes'])=={'POSITION','NORMAL','TEXCOORD_0'},"exact owner/material/attributes")
        mat=d['materials'][i];need(mat['name']==s['material'] and mat['alphaMode']=='OPAQUE' and mat['pbrMetallicRoughness']['baseColorTexture']=={'index':i} and d['textures'][i]==({'source':i,'sampler':0} if skin_atlas and i==0 else {'source':i}),"exact embedded opaque source role")
        im=d['images'][i];need(im['mimeType']=='image/png' and bytes(view(im['bufferView']))==images[role],"exact actual packed image bytes")
        pa,na,ua=(p['attributes'][k] for k in ('POSITION','NORMAL','TEXCOORD_0'))
        pos=values(pa,'VEC3',5126,'<3f',34962);nor=values(na,'VEC3',5126,'<3f',34962);uv=values(ua,'VEC2',5126,'<2f',34962);indices=values(p['indices'],'SCALAR',5125,'<I',34963)
        need(len(pos)==len(nor)==len(uv) and len(indices)==3*len(s['triangles']),"raw actual indexed size")
        index_by_source={};source_by_index={};used=set();offset=0
        def round32(x):return struct.unpack('<f',struct.pack('<f',x))[0]
        for t in s['triangles']:
            c=t['corners']
            for k in ((0,2,1) if s['mirrored'] else (0,1,2)):
                a=c[k];j=indices[offset][0];offset+=1
                need(j<len(pos),"actual index bound")
                x,y,z=map(round32,a['position']);nx,ny,nz=map(round32,a['normal']);u,v=map(round32,a['uv'])
                expected=((x,z,-y),(nx,nz,-ny),(u,round32(1.0-v)))
                need((pos[j],nor[j],uv[j])==expected,"independently decoded oriented source corner mismatch")
                key=(a['vertex'],*expected)
                need(index_by_source.setdefault(key,j)==j and source_by_index.setdefault(j,key)==key,"source indexed seam identity mismatch")
                used.add(j)
        need(len(used)==len(pos) and offset==len(indices),"all indexed vertices and corners consumed")
        proof[role]={"actual_oriented_corners":offset,"actual_unique_vertices":len(used),"indices_exact":True,"position_normal_uv_exact":True,"packed_png_exact":True}
    need(used_views==set(range(15)) and used_accessors==set(range(12)),"all exact accessors and views consumed")
    return proof

def raw_check_pinned(raw,w,images,expected_sha256):
    """Callers with an independently retained expected file digest fail closed."""
    from static_inspection_request import sha,pin
    need(type(raw)is bytes and 28<=len(raw)<=128*1024*1024 and pin(expected_sha256) and sha(raw)==expected_sha256,"exact bounded emitted GLB pin")
    return raw_check(raw,w,images)
