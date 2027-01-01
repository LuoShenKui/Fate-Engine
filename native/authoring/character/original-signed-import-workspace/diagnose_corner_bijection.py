"""Read-only source DCC import referenced oriented triangle corner proof."""
import bpy,sys,json,hashlib,struct,math,collections
from pathlib import Path
from mathutils import Vector
from itertools import product
EPS=1e-6
ORIGINAL_SHA='f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1'
def regular(path):
 p=Path(path)
 need(p.is_absolute() and p.is_file() and not p.is_symlink() and p.resolve(strict=True)==p,
      'Input must be an absolute, regular non-symlink file under a canonical parent')
 return p
def sha(path):
 with regular(path).open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def pinned_source(path,pin):
 need(pin==ORIGINAL_SHA,'Only the exact recovered original Fate GLB digest is allowed')
 p=regular(path)
 need(sha(p)==ORIGINAL_SHA,'Original source bytes mismatch')
 return p
def fresh_background():
 # Factory startup in Blender 4.3.2 may set is_dirty even when no
 # file/script has run. Accept only the single documented invocation and
 # independently corroborated pristine factory objects, not a general
 # dirty-scene exception. No arbitrary CLI action precedes this script.
 need(bpy.app.background,'This tool only runs in a fresh background Blender process')
 need(sys.argv.count('--')==1,'Explicit single tool argument delimiter required')
 flags=sys.argv[1:sys.argv.index('--')]
 fixed=['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python']
 need(len(flags)==len(fixed)+1 and flags[:-1]==fixed,
      'Only the documented factory/background/disable-autoexec single-script invocation is allowed')
 own=Path(__file__).resolve(strict=True).parent
 entry=Path(flags[-1]).resolve(strict=True)
 need(entry in (own/'diagnose_corner_bijection.py',own/'prepare_original_art_workspace.py'),
      'Only the exact workspace tool entry point is allowed')
 need(not bpy.context.preferences.filepaths.use_scripts_auto_execute,
      'Actual runtime automatic script execution must be disabled')
 need(not bpy.data.filepath,'Loaded file refused')
 need(not bpy.data.use_autopack,'Auto Pack must be off')
 s=bpy.context.scene
 need(len(bpy.data.scenes)==1 and s.name=='Scene' and len(bpy.data.objects)==3 and
      {o.name:o.type for o in bpy.data.objects}=={'Cube':'MESH','Camera':'CAMERA','Light':'LIGHT'} and
      {o.name for o in s.objects}=={'Cube','Camera','Light'},
      'Pristine factory scene/object inventory required')
 cube=bpy.data.objects['Cube'];cam=bpy.data.objects['Camera'];light=bpy.data.objects['Light']
 need(len(bpy.data.meshes)==len(bpy.data.cameras)==len(bpy.data.lights)==1 and
      cube.data.name=='Cube' and cam.data.name=='Camera' and light.data.name=='Light' and
      len(cube.data.vertices)==8 and len(cube.data.edges)==12 and len(cube.data.polygons)==6 and
      tuple(cube.location)==(0.,0.,0.) and tuple(cube.rotation_euler)==(0.,0.,0.) and
      tuple(cube.scale)==(1.,1.,1.) and s.camera==cam and
      len(s.collection.children)==1 and s.collection.children[0].name=='Collection' and
      {o.name for o in s.collection.children[0].objects}=={'Cube','Camera','Light'} and
      len(s.collection.objects)==0 and len(s.collection.children[0].children)==0 and
      len(bpy.data.libraries)==len(bpy.data.texts)==len(bpy.data.actions)==0 and
      all(o.parent is None and len(o.modifiers)==len(o.constraints)==0 and
          o.animation_data is None and len(o.keys())==0 for o in bpy.data.objects),
      'Pristine factory geometry/collection/session identity required')
 # Only now is the factory dirty bit tolerated: a loaded file, any prior CLI
 # action, any other factory inventory or actual autoexec enabled is refused.
def reset_fresh_background():
 fresh_background()
 # This is an explicit background factory reset, not a general importer
 # that selects and deletes objects from the caller's active scene.
 bpy.ops.wm.read_factory_settings(use_empty=True)
 need(bpy.app.background and not bpy.data.filepath and not bpy.data.use_autopack and
      not bpy.context.scene.objects,'Did not obtain an empty factory scene')

def f32(x):return struct.unpack('<f',struct.pack('<f',x))[0]
def cv(x):return (x[0],-x[2],x[1])
def cycle(x):return min(x[i:]+x[:i] for i in range(3))
def need(c,m):
 if not c:raise ValueError(m)
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def gltf_read(src):
 src=regular(src);raw=src.read_bytes()
 need(hashlib.sha256(raw).hexdigest()==ORIGINAL_SHA,'Unexpected original GLB bytes')
 n=struct.unpack_from('<I',raw,12)[0];d=json.loads(raw[20:20+n]);b=raw[28+n:]
 def acc(i):
  a=d['accessors'][i];v=d['bufferViews'][a['bufferView']];c={5121:'B',5123:'H',5125:'I',5126:'f'}[a['componentType']];w={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']];size=struct.calcsize('<'+c*w);step=v.get('byteStride',size);o=v.get('byteOffset',0)+a.get('byteOffset',0)
  need(not a.get('sparse') and not a.get('normalized'),'Unsupported raw accessor format')
  return [struct.unpack_from('<'+c*w,b,o+j*step) for j in range(a['count'])]
 return d,acc
def verify(src,scene):
 d,acc=gltf_read(src); owners={n['name']:n for n in d['nodes'] if 'mesh' in n};objs={o.name:o for o in scene.objects if o.type=='MESH'}
 need(set(objs)==set(owners),'Actual mesh owner set mismatch')
 out={}
 for name,node in owners.items():
  o=objs[name];m=o.data;srcm=d['meshes'][node['mesh']];need(len(srcm['primitives'])==1,'Expected one primitive')
  q=srcm['primitives'][0];a=q['attributes'];rawpos=acc(a['POSITION']);rawuv=acc(a['TEXCOORD_0']) if 'TEXCOORD_0' in a else [()]*len(rawpos);j=acc(a['JOINTS_0']);w=acc(a['WEIGHTS_0']);indices=[x[0] for x in acc(q['indices'])];palette=[d['nodes'][n]['name'] for n in d['skins'][node['skin']]['joints']]
  need(all(len(x)==len(rawpos) for x in [rawuv,j,w]),'Raw attribute count')
  names=srcm.get('extras',{}).get('targetNames',[]);targets=[acc(t['POSITION']) for t in q.get('targets',[])]
  need(len(names)==len(targets),'Raw target names mismatch')
  actual_names=[k.name for k in m.shape_keys.key_blocks][1:] if m.shape_keys else []
  need(actual_names==names,'Actual target names mismatch for '+name)
  source_mat=d['materials'][q['material']]['name'];need([x.name for x in m.materials]==[source_mat],'Material identity mismatch')
  uv=m.uv_layers.active;need(bool(uv)==('TEXCOORD_0' in a),'UV presence mismatch')
  def rawrow(i):
   pos=cv(rawpos[i]);uvrow=(rawuv[i][0],f32(1-rawuv[i][1])) if rawuv[i] else ()
   weights=tuple(sorted((palette[k],v) for k,v in zip(j[i],w[i]) if v>0))
   need(len(weights)==len(dict(weights)) and 1<=len(weights)<=4,'Invalid source positive weights')
   morph=tuple(cv(t[i]) for t in targets)
   return pos,uvrow,weights,morph
  srcrows=[rawrow(i) for i in range(len(rawpos))]
  def actualrow(i,l):
   pos=tuple(o.matrix_world@m.vertices[i].co);uvrow=tuple(uv.data[l].uv) if uv else ()
   weights=tuple(sorted((o.vertex_groups[g.group].name,float(g.weight)) for g in m.vertices[i].groups if g.weight>0))
   base=m.shape_keys.key_blocks[0].data[i].co if names else None
   morph=tuple(tuple(o.matrix_world.to_3x3()@(m.shape_keys.key_blocks[k].data[i].co-base)) for k in names)
   return pos,uvrow,weights,morph
  raw_tris=[tuple(srcrows[i] for i in indices[k:k+3]) for k in range(0,len(indices),3)]
  m.calc_loop_triangles();actual_tris=[tuple(actualrow(i,l) for i,l in zip(t.vertices,t.loops)) for t in m.loop_triangles]
  def cell(pos):return tuple(math.floor(x/EPS) for x in pos)
  index=collections.defaultdict(list)
  for triid,tri in enumerate(actual_tris):
   for rotation in range(3):index[cell(tri[rotation][0])].append((triid,rotation))
  def near(a,b):
   ap,au,aw,am=a;bp,bu,bw,bm=b
   if len(au)!=len(bu) or tuple(k for k,v in aw)!=tuple(k for k,v in bw) or len(am)!=len(bm):return None
   e=(math.dist(ap,bp),math.dist(au,bu),max((abs(x[1]-y[1]) for x,y in zip(aw,bw)),default=0),max((math.dist(x,y) for x,y in zip(am,bm)),default=0))
   if any(not math.isfinite(x) or x>EPS for x in e):return None
   return e
  matched=set(); missing=ambiguous=0;mx=[0.,0.,0.,0.];first_problem=None;match_rows=[]
  for srcid,tri in enumerate(raw_tris):
   c=cell(tri[0][0]);candidate=[]
   for dx,dy,dz in product((-1,0,1),repeat=3):
    for aid,rot in index.get((c[0]+dx,c[1]+dy,c[2]+dz),[]):
     errs=[near(a,actual_tris[aid][(i+rot)%3]) for i,a in enumerate(tri)]
     if all(e is not None for e in errs):candidate.append((aid,rot,errs))
   # Even if identical duplicate candidates exist, refuse ambiguous ownership instead of greedy assignment.
   if len(candidate)!=1:
    if not candidate:missing+=1
    else:ambiguous+=1
    if first_problem is None:first_problem={'raw_triangle_ordinal':srcid,'candidate_count':len(candidate),'candidate_ordinals':[a for a,_,_ in candidate]}
    continue
   aid,rot,errs=candidate[0]
   if aid in matched:
    ambiguous+=1
    if first_problem is None:first_problem={'raw_triangle_ordinal':srcid,'duplicate_actual_ordinal':aid}
    continue
   matched.add(aid);match_rows.append((srcid,aid,rot))
   for e in errs:mx=[max(a,b) for a,b in zip(mx,e)]
  # The proof is a one-to-one correspondence between actual referenced triangle
  # occurrences, with oriented cyclic ordering (never reversal), exact named
  # material/UV presence/weights/morph identity and bounded coordinate rounding.
  r={'raw_accessor_vertices':len(rawpos),'raw_referenced_vertices':len(set(indices)),'raw_unused_vertices':len(rawpos)-len(set(indices)),'raw_triangles':len(raw_tris),'actual_vertices':len(m.vertices),'actual_triangles':len(actual_tris),'oriented_corner_bijection':missing==ambiguous==0 and len(matched)==len(raw_tris)==len(actual_tris),'matched_triangles':len(matched),'missing_raw_triangles':missing,'ambiguous_raw_triangles':ambiguous,'unmatched_actual_triangles':len(actual_tris)-len(matched),'max_position_m':mx[0],'max_uv':mx[1],'max_named_weight':mx[2],'max_morph_delta_m':mx[3],'roundoff_limit':EPS,'first_problem':first_problem,'correspondence_sha256':digest(match_rows),'actual_morph_names':names,'material':source_mat}
  out[name]=r
 print(json.dumps(out,allow_nan=False,indent=2))
 need(all(x['oriented_corner_bijection'] for x in out.values()),'Actual oriented referenced corner identity FAILED')
 return out
def diagnostic(src,pin):
 fresh_background()
 src=pinned_source(src,pin)
 reset_fresh_background()
 bpy.ops.import_scene.gltf(filepath=str(src),disable_bone_shape=True)
 bpy.context.view_layer.update();verify(src,bpy.context.scene)
 need(sha(src)==ORIGINAL_SHA,'Source changed')
if __name__=='__main__':
 fresh_background()
 args=sys.argv[sys.argv.index('--')+1:]
 need(len(args)==3 and args[0]=='verify-import','Explicit verify-import SOURCE PIN required')
 diagnostic(Path(args[1]),args[2])
