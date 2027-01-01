"""Read-only companion to the connected-skin split review; no Cook/sign/transfer.
Run in a fresh Blender background process with --disable-autoexec.
"""
import argparse,json,math,sys,struct
from pathlib import Path
import bpy
from mathutils import Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fate_artist_generic_rig_handoff import C,I,EPS_REST,matrix_close,rigid,local
from verify_connected_skin_split import verify,document,read,exact,sha,expect

# Match the existing generic DCC review tolerance; it is not the native Cook's
# exact float equality. Blender source world is X,Z,-Y, bone local axes retained.
def check(a,b,label,errors,eps=EPS_REST):
    expect(matrix_close(a,b,eps),label)
    errors.append(max(abs(a[r][c]-b[r][c])for r in range(4)for c in range(4)))

def source_rig(w):
    obj=bpy.data.objects.get(w['source_object']);rig=bpy.data.objects.get(w['rig_object'])
    expect(obj and obj.type=='MESH' and rig and rig.type=='ARMATURE' and not obj.library and not rig.library and not obj.data.library and not rig.data.library,'Expected local explicit source skin and rig')
    expect(obj.name in bpy.context.scene.objects and rig.name in bpy.context.scene.objects,'Source mesh/rig not in opened scene')
    expect(not rig.parent and obj.parent==rig and obj.parent_type=='OBJECT'and not obj.constraints and not rig.constraints and matrix_close(obj.matrix_world,I,1e-7)and matrix_close(rig.matrix_world,I,1e-7),'Source mesh/rig frame not neutral identity')
    expect(obj.mode=='OBJECT' and rig.mode=='OBJECT' and rig.data.pose_position=='POSE' and not rig.modifiers and len(obj.modifiers)==1 and obj.modifiers[0].type=='ARMATURE','Expected Object Mode neutral armature deformation only')
    mod=obj.modifiers[0]
    expect(mod.object==rig and mod.use_vertex_groups and not mod.use_bone_envelopes and not mod.use_deform_preserve_volume and not mod.vertex_group and not mod.use_multi_modifier and mod.show_viewport and mod.show_render,'Ordinary vertex LBS only; no envelopes/DQ/group masks/multiple modifiers')
    expect(not rig.animation_data and not rig.data.animation_data and not obj.animation_data and not obj.data.animation_data and not (obj.data.shape_keys and obj.data.shape_keys.animation_data),'Unreviewed source animation/driver state')
    bones=rig.data.bones
    expect(0<len(bones)<=1024 and set(w['bone_names'])==set(b.name for b in bones),'Source palette mismatch')
    expect(all(g.name in bones for g in obj.vertex_groups),'Unresolved or nonbone source vertex group')
    actual={}
    for b in bones:
        p=rig.pose.bones[b.name]
        expect(b.use_deform and b.bbone_segments==1 and not p.constraints and rigid(b.matrix_local) and matrix_close(p.matrix_basis,I,1e-7)and matrix_close(p.matrix,b.matrix_local,EPS_REST),'Source bone is not neutral rigid deform: '+b.name)
        world=C@b.matrix_local
        parent=b.parent.name if b.parent else rig.name
        relative=(b.parent.matrix_local.inverted()@b.matrix_local)if b.parent else world
        actual[b.name]=(parent,relative,world,world.inverted())
    return actual

def graph(raw,rig_name,expected,role_nodes=None):
    expect(len(raw)>=20,'Truncated GLB');jsize=struct.unpack_from('<I',raw,12)[0]
    document(raw[20:20+jsize])
    from preflight_original_dcc_glb import GLB
    g=GLB(raw);d=g.doc;nodes=d['nodes']
    expect(0<len(nodes)<=1024 and all(isinstance(n.get('name'),str)and n['name'] for n in nodes),'Expected bounded named graph')
    lookup={n['name']:i for i,n in enumerate(nodes)}
    expect(len(lookup)==len(nodes)and rig_name in lookup,'Duplicate node names or missing rig object')
    parents={}
    for i,n in enumerate(nodes):
        expect(not n.get('extensions'),'Unreviewed node extension')
        for j in n.get('children',[]):
            expect(type(j)is int and 0<=j<len(nodes)and i!=j and j not in parents,'Invalid/multiple node parents')
            parents[j]=i
    roots=set(range(len(nodes)))-set(parents);scenes=d['scenes']
    expect(len(scenes)==1 and d.get('scene',0)==0 and len(scenes[0]['nodes'])==len(roots) and set(scenes[0]['nodes'])==roots,'Scene graph closure mismatch')
    loc={i:local(n)for i,n in enumerate(nodes)}
    worlds={}
    for i in range(len(nodes)):
        j=i;path=[];seen=set()
        while j not in worlds:
            expect(j not in seen,'Cyclic node graph');seen.add(j);path.append(j)
            if j not in parents:break
            j=parents[j]
        for j in reversed(path):
            worlds[j]=worlds[parents[j]]@loc[j]if j in parents else loc[j]
            expect(all(math.isfinite(x)for row in worlds[j]for x in row),'Nonfinite world matrix')
    ri=lookup[rig_name]
    expect(ri in roots and 'mesh'not in nodes[ri]and 'skin'not in nodes[ri] and matrix_close(worlds[ri],I),'Non-neutral or non-root exported armature')
    expect(len(d['skins'])==1,'Exactly one common skin')
    sk=d['skins'][0];js=sk['joints']
    expect(not sk.get('extensions')and isinstance(js,list) and 0<len(js)<=1024 and all(type(j)is int and 0<=j<len(nodes)for j in js)and len(set(js))==len(js),'Invalid or duplicate joint palette')
    palette=[nodes[i]['name']for i in js]
    expect(set(palette)==set(expected),'Exported named palette differs from source')
    if 'skeleton'in sk:
        a=sk['skeleton']
        for j in js:
            v=j
            while v!=a and v in parents:v=parents[v]
            expect(v==a,'Skin skeleton is not common ancestor')
    count,_,rows=g.accessor(sk['inverseBindMatrices'],'MAT4',[5126]);expect(count==len(js),'Inverse bind count mismatch')
    result={};errors=[]
    for j,mat in zip(js,rows):
        name=nodes[j]['name'];par=nodes[parents[j]]['name']if j in parents else None
        expect(par==expected[name][0]and 'mesh'not in nodes[j]and 'skin'not in nodes[j],'Joint direct parent/role differs: '+name)
        ibm=Matrix(tuple(tuple(mat[c*4+r]for c in range(4))for r in range(4)))
        expect(rigid(loc[j])and rigid(worlds[j])and rigid(ibm),'Nonrigid joint bind transform: '+name)
        for a,b,label in zip((loc[j],worlds[j],ibm),expected[name][1:],('local','world','inverse bind')):
            check(a,b,'Rest '+label+' differs from source: '+name,errors)
        check(worlds[j]@ibm,I,'Joint world/inverse-bind inconsistency: '+name,errors)
        result[name]=(par,loc[j],worlds[j],ibm)
    # Template and candidate both use actual neutral mesh frames. A correct
    # named IBM alone does not justify compatibility with a transformed mesh.
    mesh_ids=set();skinned_names=set()
    for i,n in enumerate(nodes):
        if 'skin' not in n:continue
        name=n['name']
        expect(i not in js and parents.get(i) in (None,ri)and type(n['skin'])is int and n['skin']==0 and type(n.get('mesh'))is int and 0<=n['mesh']<len(d['meshes'])and matrix_close(loc[i],I)and matrix_close(worlds[i],I),'Skinned mesh/skin frame mismatch: '+name)
        expect(n['mesh']not in mesh_ids and sum(x.get('mesh')==n['mesh']for x in nodes)==1,'Duplicate skinned mesh owner')
        mesh_ids.add(n['mesh']);skinned_names.add(name)
    expect(bool(mesh_ids),'No actual skinned mesh owner')
    if role_nodes is not None:
        expect(len(set(role_nodes))==3 and set(role_nodes)<=skinned_names,'Missing/duplicate skinned role node')
    # This is a skin-frame gate, not other authored role geometry approval.
    return palette,result,max(errors)

def review(template,candidate,w,actual,split_receipt,wsha):
    computed=verify(w,candidate);computed['source_witness_sha256']=wsha
    expect(split_receipt==computed,'Split receipt does not match rederived verification')
    tp,tr,terr=graph(template,w['rig_object'],actual)
    cp,cr,cerr=graph(candidate,w['rig_object'],actual,[r['node']for r in w['role_map'].values()])
    expect(tp==cp,'Candidate palette order differs from template')
    errors=[]
    for name in tp:
        expect(tr[name][0]==cr[name][0],'Template/candidate joint parent differs')
        for a,b in zip(tr[name][1:],cr[name][1:]):check(a,b,'Template/candidate bind differs: '+name,errors)
    return {'schema':1,'kind':'unsigned_connected_skin_same_rig_review','source_mode':w['source_mode'],'source_blend_sha256':w['source_blend_sha256'],'source_witness_sha256':wsha,'template_glb_sha256':sha(template),'candidate_glb_sha256':sha(candidate),'joint_count':len(tp),'role_nodes':3,'coordinate_space':'gltf_y_up_x_z_minus_y','component_tolerance':EPS_REST,'max_template_source_component_error':terr,'max_candidate_source_component_error':cerr,'max_template_candidate_component_error':max(errors),'same_order_named_rest_bind_reviewed':True,'native_exact_cook_compatibility_verified':False,'native_runtime_verified':False,'signed':False,'visual_accepted':False}

def fresh_background(entry,with_args):
    # Exactly one known script from a pristine background factory startup.
    fixed=['--factory-startup','-b','--disable-autoexec','-t','1','--python-exit-code','2','--python']
    expect(bpy.app.background and sys.argv[1:9]==fixed and len(sys.argv)>=10 and Path(sys.argv[9]).resolve(strict=True)==Path(entry).resolve(strict=True),'Use the documented single-script factory background invocation')
    expect((with_args and len(sys.argv)>=11 and sys.argv[10]=='--'and sys.argv.count('--')==1)or(not with_args and len(sys.argv)==10),'Unexpected script/Blender command arguments')
    expect(not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,'Fresh unloaded background with autoexec/autopack disabled required')
    inventory={'Cube':'MESH','Camera':'CAMERA','Light':'LIGHT'}
    scene=bpy.context.scene
    expect(len(bpy.data.scenes)==1 and scene.name=='Scene'and {o.name:o.type for o in bpy.data.objects}==inventory and {o.name for o in scene.objects}==set(inventory),'Pristine factory scene/object inventory required')

def main():
    fresh_background(__file__,True)
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('blend','witness','template','candidate','split-receipt'):
        p.add_argument('--'+key,type=Path,required=True);p.add_argument('--'+key+'-sha256',required=True)
    a=p.parse_args(sys.argv[sys.argv.index('--')+1:]);data={};inputs=[]
    for key,cap in (('blend',512*1024*1024),('witness',128*1024*1024),('template',64*1024*1024),('candidate',64*1024*1024),('split_receipt',1024*1024)):
        path=getattr(a,key);digest=getattr(a,key+'_sha256');b=read(path,cap);exact(b,digest);inputs.append((path,cap,digest))
        if key!='blend':data[key]=b
    del b
    w=document(data['witness']);expect(w['source_mode']=='actual_blender_connected_skin'and w['source_blend_sha256']==a.blend_sha256,'Actual pinned connected-source witness required')
    expect(a.template_sha256!=a.candidate_sha256,'Independent reviewed template and candidate required')
    preliminary=verify(w,data['candidate']);preliminary['source_witness_sha256']=a.witness_sha256
    expect(preliminary==document(data['split_receipt']),'Split receipt does not match rederived verification')
    source_path=a.blend.resolve(strict=True)
    expect(bpy.ops.wm.open_mainfile(filepath=str(source_path),use_scripts=False)=={'FINISHED'} and Path(bpy.data.filepath).resolve(strict=True)==source_path,'Pinned source did not open exactly')
    expect(not bpy.context.preferences.filepaths.use_scripts_auto_execute,'Source opened with scripts enabled')
    bpy.context.view_layer.update();actual=source_rig(w)
    result=review(data['template'],data['candidate'],w,actual,document(data['split_receipt']),a.witness_sha256)
    for path,cap,digest in inputs:exact(read(path,cap),digest)
    result['split_receipt_sha256']=a.split_receipt_sha256
    print(json.dumps(result,sort_keys=True,allow_nan=False))

if __name__=='__main__':main()
