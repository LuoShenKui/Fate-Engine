"""Blender background: capture actual one-piece connected skin source witness.
No exporter, rig transfer, authoring edit, product signing or Cook.
Use Blender --background --disable-autoexec --python ... -- BLEND SHA MAPPING SHA OUT.
"""
import bpy,sys,json,math,struct
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from verify_connected_skin_split import verify_source,expect,read,exact,document,sha,APERTURES
from fate_face_retopology_workbench import ordered_cycle

def native(v):return [f32(v[0]),f32(v[2]),f32(-v[1])]
def f32(v):return struct.unpack('<f',struct.pack('<f',float(v)))[0]
def identity(m):return all(abs(m[i][j]-float(i==j))<=1e-7 for i in range(4)for j in range(4))
def main():
    expect(bpy.app.background,'Use a separate background Blender source review')
    args=sys.argv[sys.argv.index('--')+1:];expect(len(args)==5,'Supply explicit source Blend, SHA, mapping JSON, SHA, fresh witness output')
    blend,blend_sha,mapping,map_sha,out=Path(args[0]),args[1],Path(args[2]),args[3],Path(args[4]);b=read(blend,512*1024*1024);m=read(mapping,1024*1024);exact(b,blend_sha);exact(m,map_sha);del b
    expect(out.parent.is_dir()and not out.exists()and not out.is_symlink(),'Choose a fresh witness file')
    plan=document(m);expect(set(plan)=={'schema','source_object','rig_object','uv_layer','roles','apertures'}and plan['schema']==1,'Explicit connected skin source mapping schema required')
    bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False);obj=bpy.data.objects.get(plan['source_object']);rig=bpy.data.objects.get(plan['rig_object'])
    expect(obj and obj.type=='MESH' and rig and rig.type=='ARMATURE' and not obj.library and not obj.data.library and not rig.library and obj.parent==rig and identity(obj.matrix_world)and identity(rig.matrix_world),'Expected one local connected skin in explicit identity rig-space authoring')
    expect(len(obj.modifiers)==1 and obj.modifiers[0].type=='ARMATURE' and obj.modifiers[0].object==rig,'Apply/review all non-armature source modifiers first')
    mesh=obj.data;expect(len(mesh.uv_layers)==1 and mesh.uv_layers.active.name==plan['uv_layer'] and mesh.uv_layers.active.active_render,'One explicit active render UV0 source layer required')
    expect(len(obj.material_slots)==3 and all(x.material for x in obj.material_slots),'Exactly three explicitly authored skin render material roles required')
    role_map=plan['roles'];material_roles={v['material']:k for k,v in role_map.items()};expect(set(material_roles)=={s.material.name for s in obj.material_slots},'Actual source materials differ from explicit roles')
    keys=mesh.shape_keys;names=[];basis=None
    if keys:
        expect(keys.use_relative and keys.key_blocks[0].name=='Basis','Explicit Basis-relative source shape keys required');basis=keys.key_blocks[0]
        for key in keys.key_blocks[1:]:
            expect(key.relative_key==basis and not key.vertex_group and key.value==0,'Review source shape as neutral, unmasked Basis-relative delta');names.append(key.name)
    verts=[];bone_names=sorted(x.name for x in rig.data.bones)
    for i,v in enumerate(mesh.vertices):
        co=basis.data[i].co if basis else v.co;expect(tuple(co)==tuple(v.co),'Nonneutral source mesh basis')
        weights={obj.vertex_groups[g.group].name:float(g.weight)for g in v.groups if g.weight>0}
        verts.append({'position':native(co),'weights':weights,'targets':{name:native(keys.key_blocks[name].data[i].co-co)for name in names}})
    mesh.calc_loop_triangles();triangles=[]
    for t in mesh.loop_triangles:
        mat=obj.material_slots[t.material_index].material.name;corners=[]
        for vi,li in zip(t.vertices,t.loops):
            uv=mesh.uv_layers.active.data[li].uv;corners.append({'vertex':vi,'uv':[f32(uv[0]),f32(1.-uv[1])],'normal':native(mesh.corner_normals[li].vector)})
        triangles.append({'role':material_roles[mat],'corners':corners})
    apertures={};expect(set(plan['apertures'])==set(APERTURES),'Explicit aperture topology plan required')
    for name,entry in plan['apertures'].items():
        expect(set(entry)=={'topology','reason'}and entry['topology']in ('open','closed'),'Explicit aperture decision required');attr=mesh.attributes.get('FATE_RETOPO_'+name);edges=[]
        if attr:
            expect(attr.domain=='EDGE'and attr.data_type=='INT','Expected existing retopology semantic EDGE/INT tag');values=[int(x.value)for x in attr.data];expect(all(x in (0,1)for x in values),'Invalid aperture edge tag');edges=[tuple(e.vertices)for e,v in zip(mesh.edges,values)if v]
        if entry['topology']=='closed':expect(not edges,'Closed aperture plan contradicts authored edge tag');cycle=[]
        else:expect(bool(edges),'Open aperture requires explicit artist edge tag');cycle=ordered_cycle(edges)
        apertures[name]={**entry,'vertex_cycle':cycle}
    witness={'schema':1,'kind':'fate.connected_skin_source_witness.v1','source_mode':'actual_blender_connected_skin','source_blend_sha256':blend_sha,'mapping_sha256':map_sha,'source_object':obj.name,'rig_object':rig.name,'coordinate_space':'gltf_y_up_x_z_minus_y','role_map':role_map,'bone_names':bone_names,'target_names':names,'vertices':verts,'triangles':triangles,'apertures':apertures,'native_bound':False,'signed_runtime':False,'visual_accepted':False}
    verify_source(witness);exact(read(blend,512*1024*1024),blend_sha);exact(read(mapping,1024*1024),map_sha)
    with out.open('x')as f:json.dump(witness,f,separators=(',',':'),allow_nan=False);f.write('\n')
    print('Actual connected source-only skin witness',len(verts),len(triangles),sha(out.read_bytes()))
if __name__=='__main__':main()
