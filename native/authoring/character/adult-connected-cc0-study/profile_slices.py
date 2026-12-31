import bpy,sys,json,math
from pathlib import Path
from mathutils import Vector
from collections import defaultdict
out=Path(sys.argv[sys.argv.index("--")+1])
result={}
# use exact source local geometry, normalized body median centre.
for name in ("GEO-body_female_realistic","GEO-body_female_stylized"):
 o=bpy.data.objects[name];m=o.data;v=[x.co.copy()for x in m.vertices];zmax=max(p.z for p in v);center=(o.matrix_world.translation.x,o.matrix_world.translation.y)
 zmin=min(p.z for p in v);rows=[]
 for z in [zmax-i*.005 for i in range(61)]:
  band=[p for p in v if abs(p.z-z)<.005]
  if not band:continue
  near=[p for p in band if abs(p.x)<.012]
  rows.append({"z":z,"width":max(p.x for p in band)-min(p.x for p in band),"near_front":min(p.y for p in near)if near else None,"near_back":max(p.y for p in near)if near else None,"band_count":len(band)})
 eyes={}
 for side in ("L","R"):
  eo=bpy.data.objects[name+".eye."+side];M=o.matrix_world.inverted()@eo.matrix_world;world=[M@p.co for p in eo.data.vertices]
  eyes[side]={"center":[(min(p[i]for p in world)+max(p[i]for p in world))*.5 for i in range(3)],"width":max(p.x for p in world)-min(p.x for p in world)}
 result[name]={"zmax":zmax,"zmin":zmin,"eyes":eyes,"rows":rows,"modifiers":[{k:getattr(x,k,None)for k in ("name","type","levels","render_levels","total_levels")}for x in o.modifiers]}
out.write_text(json.dumps(result,indent=2))
