import bpy,sys,json,pathlib,math
from mathutils import Vector
p=pathlib.Path(sys.argv[sys.argv.index('--')+1]);r=json.load(open(p/'sewn-study-receipt.json'));bpy.ops.wm.open_mainfile(filepath=str(p/'artist-sewn-continuous.blend'),use_scripts=False);o=bpy.data.objects[r['continuous_node']];rig=bpy.data.objects['Fate_HeadRig_v01']
def geo():
 bpy.context.view_layer.update();ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[ev.matrix_world@q.co for q in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];ev.to_mesh_clear();return v,t
def setstate(chin,pose):
 for k in o.data.shape_keys.key_blocks:k.value=chin if k.name=='FATE_ID_ChinLength'else 0.
 for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(x)for x in ((-12,0,-18)if pose and b.name=='Fate_Head'else(0,0,0)))
setstate(0,False);v,t=geo();setstate(1,False);m,_=geo();setstate(0,True);u,_=geo();setstate(1,True);q,_=geo()
def area(v,t):a,b,c=t;return(v[b]-v[a]).cross(v[c]-v[a]).length
bridge={i for i,x in enumerate(r['source_provenance'])if x['role']=='artist_bridge'}
for i,tri in enumerate(t):
 if not any(j in bridge for j in tri):continue
 a=area(v,tri);ratio=area(q,tri)/a
 if ratio>=.15:continue
 print('FAIL',i,tri,'area ratio shape only',round(area(m,tri)/a,6),'pose only',round(area(u,tri)/a,6),'combined',round(ratio,6))
 for j in tri:
  ch=o.data.shape_keys.key_blocks['FATE_ID_ChinLength'].data[j].co-o.data.shape_keys.key_blocks[0].data[j].co
  print('v',j,r['source_provenance'][j],'rest',tuple(round(x,6)for x in v[j]),'shape delta',tuple(round(x,6)for x in ch),'posed',tuple(round(x,6)for x in q[j]),'weight',[(o.vertex_groups[w.group].name,round(w.weight,6))for w in o.data.vertices[j].groups])
