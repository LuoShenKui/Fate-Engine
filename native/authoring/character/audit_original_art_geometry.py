import bpy,sys,hashlib,json,struct
from pathlib import Path
a,b,out=sys.argv[sys.argv.index('--')+1:]
def snapshot(src):
 bpy.ops.wm.open_mainfile(filepath=src);result={}
 for o in bpy.data.objects:
  if o.type!='MESH':continue
  h=hashlib.sha256()
  for v in o.data.vertices:h.update(struct.pack('<3f',*v.co))
  for p in o.data.polygons:h.update(struct.pack('<I',len(p.vertices)));h.update(struct.pack('<'+'I'*len(p.vertices),*p.vertices))
  if o.data.shape_keys:
   for k in o.data.shape_keys.key_blocks:
    h.update(k.name.encode())
    for v in k.data:h.update(struct.pack('<3f',*v.co))
  for v in o.data.vertices:
   for g in v.groups:h.update(o.vertex_groups[g.group].name.encode());h.update(struct.pack('<f',g.weight))
  result[o.name]=h.hexdigest()
 return result
x=snapshot(a);y=snapshot(b);different=[k for k in x if x[k]!=y.get(k)];new=sorted(set(y)-set(x));res={'unchanged_mesh_geometry_weights_shapes':len(x)-len(different),'changed_originals':different,'added_original_accessories':new};Path(out).write_text(json.dumps(res,indent=2));print(res);assert not different
