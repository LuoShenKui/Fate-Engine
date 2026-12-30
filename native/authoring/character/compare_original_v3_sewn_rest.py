"""Independent actual Blender sewn source rest geometry/index/UV exact comparison."""
import bpy,sys,pathlib,hashlib,struct,json
files=[pathlib.Path(x)for x in sys.argv[sys.argv.index('--')+1:]];dig=[]
for p in files:
 r=json.load(open(p/'sewn-study-receipt.json'));bpy.ops.wm.open_mainfile(filepath=str(p/'artist-sewn-continuous.blend'),use_scripts=False);o=bpy.data.objects[r['continuous_node']];m=o.data;m.calc_loop_triangles();h=hashlib.sha256();h.update(struct.pack('<II',len(m.vertices),len(m.loop_triangles)))
 for v in m.vertices:h.update(struct.pack('<3f',*v.co))
 for t in m.loop_triangles:h.update(struct.pack('<3I',*t.vertices))
 for q in m.uv_layers.active.data:h.update(struct.pack('<2f',*q.uv))
 dig.append(h.hexdigest());print(str(p),dig[-1])
assert len(set(dig))==1,'Actual A04 and A05 source rest geometry/index/UV differs';print('Actual both sewn DCC rest geometry/index/UV byte-canonical equal')
