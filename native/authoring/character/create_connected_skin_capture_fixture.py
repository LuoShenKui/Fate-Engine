"""Synthetic Blender-only fixture, not artist source and not production exporter."""
import bpy,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from test_connected_skin_split import source,ROLES

args=sys.argv[sys.argv.index('--')+1:];root=Path(args[0]);assert len(args)==1 and root.is_dir()and not list(root.iterdir())
w=source(True);bpy.ops.wm.read_factory_settings(use_empty=True)
arm=bpy.data.armatures.new('SyntheticRigData');rig=bpy.data.objects.new('SyntheticRig',arm);bpy.context.collection.objects.link(rig);bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
a=arm.edit_bones.new('Root');a.head=(0,0,0);a.tail=(0,0,.1);b=arm.edit_bones.new('Child');b.head=(0,0,.1);b.tail=(0,0,.2);b.parent=a;bpy.ops.object.mode_set(mode='OBJECT')
materials={k:bpy.data.materials.new(v['material'])for k,v in ROLES.items()}
def blender(v):return (v[0],-v[2],v[1])

def mesh(name,verts,triangles,role_names,split):
    # source uses true shared canonical vertex IDs; split fixture duplicates
    # all triangle corners to exercise exact material/UV ownership.
    if split:
        local=[];faces=[]
        for t in triangles:
            ids=[]
            for c in t['corners']:ids.append(len(local));local.append(verts[c['vertex']])
            faces.append(ids)
    else:local=verts;faces=[[c['vertex']for c in t['corners']]for t in triangles]
    data=bpy.data.meshes.new(name+'Mesh');data.from_pydata([blender(v['position'])for v in local],[],faces);data.update();obj=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(obj);obj.parent=rig
    for role in role_names:data.materials.append(materials[role])
    uv=data.uv_layers.new(name='SkinUV');uv.active_render=True;norm=[]
    for p,t in zip(data.polygons,triangles):
        p.material_index=role_names.index(t['role']);p.use_smooth=True
        for li,c in zip(p.loop_indices,t['corners']):uv.data[li].uv=(c['uv'][0],1.-c['uv'][1]);norm.append(blender(c['normal']))
    data.normals_split_custom_set(norm)
    for bone in w['bone_names']:
        vg=obj.vertex_groups.new(name=bone)
        for i,v in enumerate(local):vg.add([i],v['weights'][bone],'REPLACE')
    mod=obj.modifiers.new('ExplicitSyntheticDeform','ARMATURE');mod.object=rig
    basis=obj.shape_key_add(name='Basis')
    for target in w['target_names']:
        key=obj.shape_key_add(name=target)
        for i,v in enumerate(local):key.data[i].co=tuple(a+b for a,b in zip(basis.data[i].co,blender(v['targets'][target])))
    return obj
connected=mesh('SyntheticConnectedSkin',w['vertices'],w['triangles'],list(ROLES),False)
for name,p in w['apertures'].items():
    from verify_connected_skin_split import cycle_edges
    edges=cycle_edges(p['vertex_cycle']);attr=connected.data.attributes.new(name='FATE_RETOPO_'+name,type='INT',domain='EDGE')
    for e,v in zip(connected.data.edges,attr.data):v.value=int(tuple(sorted(e.vertices))in edges)
bpy.context.view_layer.update();bpy.ops.wm.save_as_mainfile(filepath=str(root/'source.blend'),compress=True)
plan={'schema':1,'source_object':connected.name,'rig_object':rig.name,'uv_layer':'SkinUV','roles':ROLES,'apertures':{k:{'topology':v['topology'],'reason':v['reason']}for k,v in w['apertures'].items()}};(root/'mapping.json').write_text(json.dumps(plan,sort_keys=True)+'\n')
# Actual Blender GLB export of an explicit synthetic role split; source file
# saved before this temporary in-memory scene is changed.
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True)
for role in ROLES:
    obj=mesh(ROLES[role]['node'],w['vertices'],[x for x in w['triangles']if x['role']==role],[role],True);obj.select_set(True)
bpy.context.view_layer.objects.active=rig;bpy.context.view_layer.update();bpy.ops.export_scene.gltf(filepath=str(root/'split.glb'),export_format='GLB',use_selection=True,export_animations=False,export_morph=True,export_morph_normal=False,export_morph_tangent=False,export_skins=True,export_yup=True)
print('Actual synthetic connected source Blend and independent Blender GLB role split exported')
