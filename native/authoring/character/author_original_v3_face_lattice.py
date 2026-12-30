"""Bake an editable artist Blender lattice on exact existing v3 face geometry.
Preserve all original topology, UV/material/rig and real v3 expressions.
Reference pixels never enter this source. Not final art or signed asset.
"""
import bpy,sys,json,math,hashlib,struct,copy
from pathlib import Path
from mathutils import Vector,Matrix
from mathutils.kdtree import KDTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB,report
source,definition,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
d=json.loads(definition.read_text());raw=source.read_bytes();g=GLB(raw)
need(d['schema']==1 and d['kind']=='original_v3_artist_anatomy_lattice' and d['source_glb_sha256']==sha(source),'Exact original v3 source and explicit artist controls required')
need(report(raw)['checks_pass'] and g.doc['extensions']['FATE_npr_expression']['version']==3,'Existing verified v3 expression binding required')
need(not out.exists() and out.parent.is_dir() and not out.resolve().is_relative_to(source.resolve().parent),'Choose separate immutable study output')
coordinated=d.get('coordinated_head_neck') is True
face={'Fate_Head_Base_v01','Fate_MouthLine','Fate_NoseInterior'}
if coordinated:
    face|={'Fate_Neck_Interface_v01','Fate_BaseBody_v01'}
else:
    for side in ('L','R'):
        face|={f'Fate_{p}_{side}'for p in ('Brow','Eye_Surface','UpperLid','LowerLid','EyelidSkin_Upper','EyelidSkin_Lower')}
ns={n['name']:n for n in g.doc['nodes']};need(len(ns)==len(g.doc['nodes'])and face<=set(ns),'Original named face region inventory changed')
for name in face:
    n=ns[name];need(not any(k in n for k in ('matrix','translation','rotation','scale')) and 'skin'in n and len(g.doc['meshes'][n['mesh']]['primitives'])==1,'Expected exact original single-face primitive identity transform: '+name)

def xyz_b(v):return Vector((v[0],-v[2],v[1]))
def xyz_g(v):return (v[0],v[2],-v[1])
def access(i):
    a=g.doc['accessors'][i];_,_,r=g.accessor(i,a['type'],[a['componentType']],morph='sparse'in a);return list(r)
def f32(v):return tuple(struct.unpack('<3f',struct.pack('<3f',*v)))
def data_rows(name):
    m=g.doc['meshes'][ns[name]['mesh']];p=m['primitives'][0];return m,p,[xyz_b(v)for v in access(p['attributes']['POSITION'])]

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False)
objects={name:bpy.data.objects.get(name)for name in face};need(all(o and o.type=='MESH'for o in objects.values()),'Actual importer did not retain all original face objects')
# Artist control cages are actual Blender Lattice objects in world rig-rest
# space. Explicit lattice control points are applied; no face is constructed.
lattices=[];expected_names=['NeckJawSupport','JawLipContour']if coordinated else ['LeftOrbit','RightOrbit','LowerFaceAnatomy'];need([x['name']for x in d['lattices']]==expected_names,'Exact named separate artist anatomical cages required')
for spec in d['lattices']:
    lo=Vector(spec['bbox_min']);hi=Vector(spec['bbox_max']);dims=spec['points'];need(len(lo)==3 and len(hi)==3 and all(math.isfinite(x)for x in(*lo,*hi))and all(0<hi[i]-lo[i]<.5 for i in range(3)) and all(type(k)is int and 3<=k<=16 for k in dims)and spec['interpolation']=='LINEAR','Invalid artist cage extent')
    ld=bpy.data.lattices.new('ART_'+spec['name']);ld.points_u,ld.points_v,ld.points_w=dims;ld.interpolation_type_u=ld.interpolation_type_v=ld.interpolation_type_w='KEY_LINEAR'
    o=bpy.data.objects.new(ld.name,ld);bpy.context.scene.collection.objects.link(o);o.location=(lo+hi)/2
    coords=[sorted(set(round(p.co[i],8)for p in ld.points))for i in range(3)];need([len(x)for x in coords]==dims,'Unexpected Blender lattice control coordinate inventory')
    o.scale=tuple((hi[i]-lo[i])/(coords[i][-1]-coords[i][0])for i in range(3));need(all(abs(coords[i][0]+coords[i][-1])<1e-6 for i in range(3)),'Lattice rest coordinates not centered')
    lookup={tuple(coords[i].index(round(p.co[i],8))for i in range(3)):p for p in ld.points};done=set()
    for i,j,k,dx,dy,dz in spec['controls']:
        ix=(i,j,k);need(ix in lookup and ix not in done and all(0<q<dims[s]-1 for s,q in enumerate(ix)) and all(math.isfinite(v)for v in(dx,dy,dz)) and Vector((dx,dy,dz)).length<=(.018 if coordinated else .012),'Invalid explicit interior artist control point')
        done.add(ix);q=lookup[ix];q.co_deform=q.co+Vector((dx/o.scale.x,dy/o.scale.y,dz/o.scale.z))
    o['FateArtIntent']=spec['artist_intent'];o['FateArtStudy']='Original actual face lattice, NOT artist accepted';o.show_in_front=True;lattices.append(o)

def attach(o):
    for i,l in enumerate(lattices):
        md=o.modifiers.new('ART_'+l.name,'LATTICE');md.object=l;o.modifiers.move(len(o.modifiers)-1,i)

def evaluated_pos(o):
    bpy.context.view_layer.update();ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();v=[ev.matrix_world@q.co for q in m.vertices];ev.to_mesh_clear();return v

def nearest_bijective(expected,actual,tol,label):
    # Preserve exact mesh positions; duplicate UV positions are permitted but
    # both directional multisets must match at a tight float export tolerance.
    need(len(expected)==len(actual),label+' vertex count differs')
    # Quantized matching is unsuitable near bins. Match nearest unused
    # actual point in small radius (all coincident duplicates equivalent).
    tree=KDTree(len(actual))
    for i,p in enumerate(actual):tree.insert(p,i)
    tree.balance();used=set();maxerr=0.
    for p in expected:
        candidates=sorted(tree.find_range(p,tol),key=lambda x:(x[2],x[1]));match=next((q for q in candidates if q[1]not in used),None)
        need(match is not None,label+' actual Blender correspondence mismatch');used.add(match[1]);maxerr=max(maxerr,match[2])
    return maxerr

# Verify actual source imported before any modifier, then attach same cages
# before existing armature and keep this scene as editable authoring asset.
source_errors={}
for name,o in objects.items():
    m,p,positions=data_rows(name);keys=o.data.shape_keys
    if keys:
        for k in keys.key_blocks:k.value=0
    source_errors[name]=nearest_bijective(positions,[o.matrix_world@x.co for x in o.data.vertices],2e-6,'Original source '+name)
    attach(o)

# Canonical output preserves exact original GLB source indexes, skin and UV.
# Evaluate actual Blender lattice on each exact source vertex and each genuine
# authored morph endpoint. This is a lattice bake, not vertex index transfer
# from a foreign mesh. The same actual editable scene is independently checked.
def deform(points):
    # A temporary sample mesh uses the original source points, and the actual
    # same Blender modifier stack. No generated replacement head geometry.
    m=bpy.data.meshes.new('ART_TemporaryExactSourceSamples');m.from_pydata(points,[],[]);o=bpy.data.objects.new(m.name,m);bpy.context.scene.collection.objects.link(o);attach(o);v=evaluated_pos(o);bpy.data.objects.remove(o,do_unlink=True);bpy.data.meshes.remove(m);return v

nd=copy.deepcopy(g.doc);data=bytearray(g.buf[:g.length]);receipts={};old_accessors=len(nd['accessors'])
def append(rows,minmax=False):
    while len(data)%4:data.append(0)
    offset=len(data)
    for row in rows:data.extend(struct.pack('<3f',*row))
    view=len(nd['bufferViews']);nd['bufferViews'].append({'buffer':0,'byteOffset':offset,'byteLength':len(data)-offset,'target':34962});a={'bufferView':view,'componentType':5126,'count':len(rows),'type':'VEC3'}
    if minmax:a.update({'min':[min(q[i]for q in rows)for i in range(3)],'max':[max(q[i]for q in rows)for i in range(3)]})
    idx=len(nd['accessors']);nd['accessors'].append(a);return idx

for name in sorted(face):
    m,p,positions=data_rows(name);o=objects[name];n=len(positions);eps=.0002;offsets=[Vector((eps,0,0)),Vector((0,eps,0)),Vector((0,0,eps))]
    samples=deform(positions+[v+x for x in offsets for v in positions]);new=samples[:n]
    normals=[];min_det=1e9
    for i,row in enumerate(access(p['attributes']['NORMAL'])):
        grad=Matrix(tuple(tuple((samples[n*(axis+1)+i][component]-new[i][component])/eps for axis in range(3))for component in range(3)))
        det=grad.determinant();need(math.isfinite(det)and det>.15,'Artist lattice invalid Jacobian on '+name);min_det=min(min_det,det)
        normal=grad.inverted().transposed()@xyz_b(row);need(normal.length>.01,'Degenerate transported original normal');normals.append(f32(xyz_g(normal.normalized())))
    protected=set();cap=d.get('protected_head_cap_z_max_m')if name=='Fate_Head_Base_v01'else(d.get('protected_neck_support_z_max_m')if name=='Fate_Neck_Interface_v01'and coordinated else(d.get('protected_body_below_seam_z_max_m')if name=='Fate_BaseBody_v01'and coordinated else None))
    if cap is not None:
        if name=='Fate_Head_Base_v01':need(type(cap)in (float,int) and 1.452<=cap<=1.465 and all(l['bbox_min'][2]>=cap for l in d['lattices']), 'Explicit protected original neck cap boundary required')
        elif name=='Fate_Neck_Interface_v01':need(type(cap)in (float,int)and 1.36<=cap<=1.415,'Explicit exact original lower neck support boundary required')
        else:need(cap==1.414,'Explicit exact original body below upper neck seam boundary required')
        protected={i for i,v in enumerate(positions)if v.z<=cap}
        old_shapes=[[xyz_b(v)for v in access(t['POSITION'])]for t in p.get('targets',[])]
        need(protected and all(positions[i].z+sum(max(0.,shape[i].z)for shape in old_shapes)<=cap for i in protected),'Original identity/expression endpoints cross protected lower cap')
        need(all((new[i]-positions[i]).length<=1e-6 for i in protected),'Actual editable lattice moves protected original cap')
        old_normals=access(p['attributes']['NORMAL'])
        for i in protected:normals[i]=old_normals[i]
    cp=nd['meshes'][ns[name]['mesh']]['primitives'][0];pos_rows=[f32(xyz_g(v))for v in new];old_pos=access(p['attributes']['POSITION'])
    for i in protected:pos_rows[i]=old_pos[i]
    cp['attributes']['POSITION']=append(pos_rows,True);cp['attributes']['NORMAL']=append(normals)
    basis_error=nearest_bijective(new,evaluated_pos(o),2e-5,'Actual artist editable Basis '+name);shape_errors={}
    for index,target in enumerate(p.get('targets',[])):
        need(set(target)=={'POSITION'},'Expected existing position-only native v3 morph');label=m['extras']['targetNames'][index];old_delta=[xyz_b(v)for v in access(target['POSITION'])];end=deform([q+r for q,r in zip(positions,old_delta)]);delta=[f32(xyz_g(v-q))for v,q in zip(end,new)];old_rows=access(target['POSITION'])
        need(all((end[i]-positions[i]-old_delta[i]).length<=1e-6 for i in protected),'Actual original protected cap morph endpoint moves')
        for i in protected:delta[i]=old_rows[i]
        need(max(Vector(q).length for q in delta)>1e-6,'Genuine morph disappeared: '+name+' '+label);cp['targets'][index]['POSITION']=append(delta,True)
        key=o.data.shape_keys.key_blocks.get(label) if o.data.shape_keys else None;need(key is not None,'Original Blender genuine morph name lost: '+name+' '+label);key.value=1.;shape_errors[label]=nearest_bijective(end,evaluated_pos(o),2e-5,'Actual artist editable morph '+name+' '+label);key.value=0.
    receipts[name]={'vertices':n,'max_displacement_m':max((v-q).length for v,q in zip(new,positions)),'minimum_lattice_jacobian_determinant':min_det,'source_import_error_m':source_errors[name],'editable_basis_error_m':basis_error,'editable_shape_endpoint_errors_m':shape_errors,'protected_exact_cap_vertices':len(protected)}

# Preserve exact preexisting bytes, unchanged mesh roles and semantic bindings.
need(bytes(data[:g.length])==bytes(g.buf[:g.length]) and nd['nodes']==g.doc['nodes']and nd['skins']==g.doc['skins']and nd['extensions']==g.doc['extensions']and nd['materials']==g.doc['materials']and nd['images']==g.doc['images']and nd['accessors'][:old_accessors]==g.doc['accessors'],'Original source metadata changed')
nd['buffers'][0]['byteLength']=len(data);j=json.dumps(nd,separators=(',',':'),allow_nan=False).encode();j+=b' '*((-len(j))%4);data.extend(b'\0'*((-len(data))%4));result=struct.pack('<4s4I',b'glTF',2,28+len(j)+len(data),len(j),0x4E4F534A)+j+struct.pack('<2I',len(data),0x004E4942)+data
need(report(result)['checks_pass'],'Actual candidate native v3 structural preflight failed');need(sha(source)==d['source_glb_sha256'],'Original input changed')
out.mkdir();bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(out/'editable-lattice.blend'));(out/'candidate.glb').write_bytes(result)
(out/'study-receipt.json').write_text(json.dumps({'schema':1,'kind':'unsigned_unaccepted_original_v3_face_lattice_study','source_glb_sha256':sha(source),'candidate_glb_sha256':sha(out/'candidate.glb'),'editable_blend_sha256':sha(out/'editable-lattice.blend'),'artist_control_sha256':sha(definition),'exact_original_binary_prefix':True,'exact_v3_expression_binding':True,'protected_head_cap_z_max_m':d.get('protected_head_cap_z_max_m'),'coordinated_head_neck':coordinated,'protected_neck_support_z_max_m':d.get('protected_neck_support_z_max_m'),'protected_body_below_seam_z_max_m':d.get('protected_body_below_seam_z_max_m'),'artist_lattice_count':len(lattices),'original_named_face_regions':receipts,'strict_contact_verified':False,'signed_runtime':False,'visual_accepted':False},indent=2)+'\n')
print('Actual original face lattice baked:',len(receipts),'named regions; exact original genuine authored morph bindings retained; independent strict contact required')
