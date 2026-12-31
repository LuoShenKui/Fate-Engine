"""Bounded original Fate generic neutral deform-rig handoff, Blender 4.3.
Not a generator, retargeter, control baker, animation exporter or signer.
"""
import bpy,hashlib,json,math,struct,sys,os
from pathlib import Path
from collections import Counter
from mathutils import Matrix,Quaternion,Vector
try:
    from .preflight_original_dcc_glb import GLB,expect,array_item
except ImportError:
    from preflight_original_dcc_glb import GLB,expect,array_item
SCHEMA="fate.artist.generic-deform-rig.v1"
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
I=Matrix.Identity(4)
EPS_REST=2e-5
EPS_WEIGHT=2e-6
EPS_DELTA=2e-6
MAX_NODES=1024
MAX_VERTS=65536
MAX_TRIANGLES=131072

def sha(raw):return hashlib.sha256(raw).hexdigest()
def canonical(doc):return (json.dumps(doc,sort_keys=True,separators=(",",":"),allow_nan=False)+"\n").encode()
def digest(doc):return sha(canonical(doc))
def read(path,limit):
    p=Path(path);expect(p.is_file() and not p.is_symlink(),"Choose regular local file")
    expect(0<p.stat().st_size<=limit,"Input size outside review budget")
    return p.read_bytes()
def exact(raw,d):expect(type(d)is str and len(d)==64 and sha(raw)==d,"Exact source hash mismatch")
def document(raw):
    def pairs(rows):
        out={}
        for k,v in rows:expect(k not in out,"Duplicate JSON field");out[k]=v
        return out
    def bad(_):raise ValueError("Nonfinite JSON")
    return json.loads(raw,object_pairs_hook=pairs,parse_constant=bad)
def clean_id(x):return type(x)is str and 0<len(x)<=128 and all(c.isascii()and(c.isalnum()or c in "_-.:")for c in x)
def name(x):return type(x)is str and 0<len(x.encode("utf-8"))<=128 and not any(ord(c)<32 for c in x)
def rows(mat):return [[float(x)for x in r]for r in mat]
def finite(seq):return all(math.isfinite(float(x))for x in seq)
def matrix_close(a,b,e=EPS_REST):return all(math.isfinite(float(a[r][c]))and math.isfinite(float(b[r][c]))and abs(a[r][c]-b[r][c])<=e for r in range(4)for c in range(4))
def rigid(m):
    A=m.to_3x3()
    return finite(x for r in m for x in r)and matrix_close(m,Matrix((m[0],m[1],m[2],(0,0,0,1))))and A.determinant()>0 and all(abs(A.col[i].length-1)<=EPS_REST for i in range(3))and all(abs(A.col[i].dot(A.col[j]))<=EPS_REST for i in range(3)for j in range(i))
def f32(x):return struct.unpack("<f",struct.pack("<f",float(x)))[0]
def vec3(v):return tuple(0. if x==0. else f32(x)for x in (v[0],v[2],-v[1]))
def cycle(t):t=tuple(t);return min(t[i:]+t[:i]for i in range(len(t)))
def uv2(u):return (f32(u[0]),f32(1.-u[1]))
def near(a,b,e):return len(a)==len(b)and all(math.isfinite(float(x))and math.isfinite(float(y))and abs(x-y)<=e for x,y in zip(a,b))
def write_new(p,doc):
    with Path(p).open("xb")as f:f.write(canonical(doc))

def plan_validate(plan):
    expect(type(plan)is dict and set(plan)=={"schema","rig_object","mesh_object","bone_ids","semantic_groups","shape_targets","excluded_control_objects"} and plan["schema"]==SCHEMA,"Explicit generic rig authoring plan required")
    expect(name(plan["rig_object"])and name(plan["mesh_object"])and plan["rig_object"]!=plan["mesh_object"],"Distinct named rig and mesh")
    ids=plan["bone_ids"];expect(type(ids)is list and 0<len(ids)<MAX_NODES and all(type(x)is dict and set(x)=={"id","bone"} and clean_id(x["id"])and name(x["bone"])for x in ids),"Explicit bounded stable bone IDs and names")
    expect(len({x["id"]for x in ids})==len(ids)==len({x["bone"]for x in ids}),"Duplicate bone ID/name")
    expect(not {plan["rig_object"],plan["mesh_object"]}&{x["bone"]for x in ids},"Object/bone export names collide")
    gs=plan["semantic_groups"];expect(type(gs)is list and len(gs)<=128,"Bounded optional semantic groups")
    expect(all(type(g)is dict and set(g)=={"id","kind","root","bones"} and clean_id(g["id"])and clean_id(g["kind"])and clean_id(g["root"])and type(g["bones"])is list and 0<len(g["bones"])<=len(ids)and all(clean_id(x)for x in g["bones"])and len(set(g["bones"]))==len(g["bones"])and g["root"]in g["bones"]for g in gs),"Explicit group root/member IDs")
    expect(len({g["id"]for g in gs})==len(gs),"Duplicate group IDs")
    targets=plan["shape_targets"];expect(type(targets)is list and len(targets)<=64 and all(name(x)and x!="Basis" and not x.startswith("FATE_EXP_")for x in targets)and len(set(targets))==len(targets),"Explicit neutral generic morph names, not original expression binding")
    controls=plan["excluded_control_objects"];expect(type(controls)is list and len(controls)<=64 and all(name(x)for x in controls)and len(set(controls))==len(controls)and not set(controls)&({plan["rig_object"],plan["mesh_object"]}|{x["bone"]for x in ids}),"Explicit excluded separate control object names")
    return {x["bone"]:x["id"]for x in ids}

def capture(plan):
    by_name=plan_validate(plan)
    rig=bpy.data.objects.get(plan["rig_object"]);obj=bpy.data.objects.get(plan["mesh_object"])
    expect(rig and obj and rig.type=="ARMATURE"and obj.type=="MESH"and rig.mode==obj.mode=="OBJECT","Explicit local Object Mode deform rig and skin")
    expect(all(not x.library and not x.data.library and x.data.users==1 for x in (rig,obj)),"Independent local editable rig/mesh data required")
    expect(not rig.parent and obj.parent==rig and obj.parent_type=="OBJECT"and matrix_close(rig.matrix_world,I,1e-7)and matrix_close(obj.matrix_world,I,1e-7),"Stage1 identity transform rig-space mesh; separate reviewed source copy if different")
    expect(not rig.constraints and not obj.constraints and not rig.animation_data and not rig.data.animation_data and not obj.animation_data and not obj.data.animation_data,"Unbaked object/rig animation or constraints")
    expect(not rig.modifiers and len(obj.modifiers)==1 and obj.modifiers[0].type=="ARMATURE","Only actual one armature LBS modifier")
    mod=obj.modifiers[0]
    expect(mod.object==rig and mod.use_vertex_groups and not mod.use_bone_envelopes and not mod.use_deform_preserve_volume and not mod.vertex_group and mod.show_viewport and mod.show_render,"Explicit ordinary LBS skin; envelopes/DQ/masks not supported")
    expect(set(by_name)=={b.name for b in rig.data.bones},"Actual deform graph must exactly equal explicit bone IDs; no undisclosed bones")
    bones={};parent_ids={}
    for b in rig.data.bones:
        q=rig.pose.bones[b.name];k=by_name[b.name]
        expect(b.use_deform and b.bbone_segments==1 and not q.constraints and matrix_close(q.matrix_basis,I,1e-7),"Unbaked control, constraint, B-bone or nonneutral pose")
        expect(rigid(b.matrix_local)and finite(b.head_local)and finite(b.tail_local)and (b.tail_local-b.head_local).length>1e-6,"Finite positive rigid rest bone required")
        parent_ids[k]=by_name[b.parent.name]if b.parent else None
        w=C@b.matrix_local
        bones[k]={"bone":b.name,"parent_id":parent_ids[k],"native_rest_world":rows(w),"native_inverse_bind":rows(w.inverted())}
    claimed=set()
    for g in plan["semantic_groups"]:
        members=set(g["bones"])
        expect(members<=set(bones)and not claimed&members,"Unknown or overlapping stage1 semantic group")
        expect(parent_ids[g["root"]]not in members,"Group root cannot have in-group parent")
        for v in members-{g["root"]}:
            seen=set()
            while v!=g["root"]:
                expect(v in members and v not in seen,"Semantic group disconnected/cyclic from its explicit root")
                seen.add(v);v=parent_ids[v]
        claimed|=members
    for n in plan["excluded_control_objects"]:
        o=bpy.data.objects.get(n);expect(o and o.type=="ARMATURE"and o not in (rig,obj)and not o.library and o.data!=rig.data,"Declared controls are distinct editable armatures, not selected runtime deform rig")
    m=obj.data
    expect(3<=len(m.vertices)<=MAX_VERTS and m.polygons and len(obj.data.materials)==1 and obj.data.materials[0]and all(p.material_index==0 for p in m.polygons),"One bounded mesh and explicit neutral material required")
    mat=m.materials[0];expect(not mat.library and (not mat.use_nodes or all(n.type in ("BSDF_PRINCIPLED","OUTPUT_MATERIAL")for n in mat.node_tree.nodes)),"No private image/texture/group dependency in geometry-only handoff")
    expect(all(g.name in by_name for g in obj.vertex_groups),"Unresolved/control/nonbone vertex group")
    keys=m.shape_keys
    if keys:
        expect(keys.use_relative and not keys.animation_data and keys.reference_key.name=="Basis","Neutral independent Basis morphs only")
        expect([k.name for k in keys.key_blocks if k!=keys.reference_key]==plan["shape_targets"],"Exact ordered generic morph targets required")
        expect(all(k.relative_key==keys.reference_key and not k.vertex_group and not k.mute and k.value==0 and len(k.data)==len(m.vertices)for k in keys.key_blocks),"Unbaked/chained/masked/nonneutral morph")
    else:expect(not plan["shape_targets"],"Missing explicit shape targets")
    expect(len(m.uv_layers)<=1,"Stage1 supports zero or one explicit UV0")
    uv=m.uv_layers.active;expect(not uv or uv.active_render,"Source UV0 must be actual rendered layer")
    expect(len(m.vertices)*max(1,len(plan["shape_targets"]))<=2000000,"Bounded source morph row budget")
    verts=[]
    for i,v in enumerate(m.vertices):
        co=v.co;expect(finite(co),"Nonfinite source mesh position")
        if keys:expect(tuple(keys.reference_key.data[i].co)==tuple(co),"Actual mesh basis differs from shape key Basis")
        w={by_name[obj.vertex_groups[g.group].name]:float(g.weight)for g in v.groups if g.weight>0}
        expect(all(math.isfinite(g.weight)and 0<=g.weight<=1 for g in v.groups)and 1<=len(w)<=4 and abs(sum(w.values())-1)<=EPS_WEIGHT,"Expected bounded actual four-slot normalized LBS weights")
        delta={k:vec3(keys.key_blocks[k].data[i].co-co)for k in plan["shape_targets"]}
        expect(all(finite(x)for x in delta.values()),"Nonfinite source morph delta")
        verts.append({"pos":vec3(co),"weights":w,"deltas":delta})
    m.calc_loop_triangles();expect(0<len(m.loop_triangles)<=MAX_TRIANGLES,"Bounded actual indexed triangle mesh")
    tris={};used=set()
    for t in m.loop_triangles:
        expect(t.area>1e-12,"Degenerate source triangle")
        ids=tuple(t.vertices);uvs=tuple(uv2(uv.data[l].uv)for l in t.loops)if uv else ((),(),())
        expect(all(finite(x)for x in uvs),"Nonfinite source UV")
        corners=[verts[i]["pos"]+u for i,u in zip(ids,uvs)]
        key=cycle(corners);expect(len(set(corners))==3 and key not in tris,"Ambiguous duplicated/degenerate source triangle corner positions")
        used.update(ids);tris[key]=(ids,corners)
    expect(len(used)==len(verts),"Loose source vertices unsupported")
    witness={"schema":SCHEMA,"rig":rig.name,"mesh":obj.name,"bones":bones,"semantic_groups":plan["semantic_groups"],"excluded_control_objects":plan["excluded_control_objects"],"shape_targets":plan["shape_targets"],"source_vertex_rows":verts,"source_triangles":[{"indices":list(ids),"corners":corners}for ids,corners in tris.values()],"source_material":mat.name,"uv0":uv.name if uv else None}
    return rig,obj,witness,tris

def local(n):
    if "matrix"in n:
        expect(not set(n)&{"translation","rotation","scale"} and len(n["matrix"])==16 and finite(n["matrix"]),"Ambiguous or invalid GLB node matrix")
        a=n["matrix"];return Matrix(tuple(tuple(a[c*4+r]for c in range(4))for r in range(4)))
    t=n.get("translation",[0,0,0]);q=n.get("rotation",[0,0,0,1]);s=n.get("scale",[1,1,1])
    expect(len(t)==len(s)==3 and len(q)==4 and finite(t+q+s)and abs(sum(x*x for x in q)-1)<=EPS_REST and min(s)>0,"Invalid GLB node TRS")
    return Matrix.LocRotScale(Vector(t),Quaternion((q[3],q[0],q[1],q[2])),Vector(s))
def verify_export(raw,witness,tris):
    # Existing GLB reader plus independent duplicate-key refusal. No external
    # buffers or files; all proof against exact actual exported bytes.
    expect(len(raw)>=20,"Truncated GLB");jsize=struct.unpack_from("<I",raw,12)[0];document(raw[20:20+jsize])
    glb=GLB(raw);d=glb.doc
    expect(not d.get("animations")and not d.get("images")and not d.get("textures")and not d.get("extensionsRequired"),"Unexpected animations, external art or required extensions")
    nodes=d["nodes"];expect(0<len(nodes)<=MAX_NODES and all(name(n.get("name"))for n in nodes),"Actual bounded uniquely named exported nodes required")
    lookup={n["name"]:i for i,n in enumerate(nodes)}
    B=witness["bones"];by_name={b["bone"]:k for k,b in B.items()}
    expect(len(lookup)==len(nodes)and set(lookup)==set(by_name)|{witness["rig"],witness["mesh"]},"Unexpected/duplicate exported bone, helper, control or mesh")
    parents={}
    for i,n in enumerate(nodes):
        for j in n.get("children",[]):
            expect(type(j)is int and 0<=j<len(nodes)and j!=i and j not in parents,"Invalid/multiple GLB parents")
            parents[j]=i
    worlds={}
    for i in range(len(nodes)):
        path=[];seen=set();j=i
        while j not in worlds:
            expect(j not in seen,"Cyclic GLB node graph");seen.add(j);path.append(j)
            if j not in parents:break
            j=parents[j]
        for j in reversed(path):
            m=local(nodes[j]);worlds[j]=worlds[parents[j]]@m if j in parents else m
            expect(finite(x for r in worlds[j] for x in r),"Nonfinite GLB world transform")
    si=d.get("scene",0);scene=array_item(d["scenes"],si,"scene")
    expect(len(d["scenes"])==1 and set(scene["nodes"])==set(range(len(nodes)))-set(parents)and len(scene["nodes"])==len(set(scene["nodes"])),"Exported scene graph closure mismatch")
    ri,mi=lookup[witness["rig"]],lookup[witness["mesh"]]
    expect(matrix_close(worlds[ri],I)and matrix_close(worlds[mi],I)and ri not in parents and parents.get(mi)in (None,ri),"Expected identity rig/skin mesh frame")
    expect(not any("mesh"in n or "skin"in n for i,n in enumerate(nodes)if i!=mi),"Unexpected additional mesh or skin owners")
    for k,b in B.items():
        i=lookup[b["bone"]];parent=b["parent_id"]
        expect(parents.get(i)==(lookup[B[parent]["bone"]]if parent else ri),"Actual exported bone parent mismatch: "+b["bone"])
        expect(matrix_close(worlds[i],Matrix(b["native_rest_world"])),"Actual exported rest world differs: "+b["bone"])
    mn=nodes[mi];expect(len(d["skins"])==len(d["meshes"])==1 and mn.get("skin")==mn.get("mesh")==0,"Exactly one actual skin/mesh owner")
    sk=d["skins"][0];expect(not sk.get("extensions")and not any(n.get("extensions")for n in nodes),"Unreviewed node/skin extension");js=sk["joints"];expect(type(js)is list and len(js)==len(B)and len(set(js))==len(js)and set(js)=={lookup[n]for n in by_name},"Exported joint palette differs from explicit deform graph")
    if "skeleton"in sk:
        a=sk["skeleton"]
        for j in js:
            v=j
            while v!=a and v in parents:v=parents[v]
            expect(v==a,"Skin skeleton is not common ancestor")
    def unpack(index,kind,allowed,limit,**kw):
        count,_,it=glb.accessor(index,kind,allowed,**kw);expect(0<count<=limit,"Actual accessor count outside generic handoff budget")
        data=list(it);expect(len(data)==count,"Actual accessor incomplete");return count,data
    _,ibm=unpack(sk["inverseBindMatrices"],"MAT4",[5126],MAX_NODES);expect(len(ibm)==len(js),"Inverse bind count")
    palette=[]
    for j,rawmat in zip(js,ibm):
        k=by_name[nodes[j]["name"]];palette.append(k)
        mat=Matrix(tuple(tuple(rawmat[c*4+r]for c in range(4))for r in range(4)))
        expect(matrix_close(mat,Matrix(B[k]["native_inverse_bind"]))and matrix_close(worlds[j]@mat,I),"Actual exporter inverse-bind != source: "+k)
    mesh=d["meshes"][0];expect(len(mesh["primitives"])==1,"One neutral material primitive")
    p=mesh["primitives"][0];expect(not p.get("extensions")and not mesh.get("extensions"),"Unreviewed primitive/mesh extension");a=p["attributes"]
    expect(p.get("mode",4)==4,"Expected indexed triangles")
    expect({k for k in a if k.startswith("JOINTS_")}=={"JOINTS_0"}and {k for k in a if k.startswith("WEIGHTS_")}=={"WEIGHTS_0"},"Only exact JOINTS_0/WEIGHTS_0 four-slot streams allowed")
    expect({k for k in a if k.startswith("TEXCOORD_")}==({"TEXCOORD_0"}if witness["uv0"]else set()),"Only explicit exact TEXCOORD_0 (or none) allowed")
    expect(len(d.get("materials",[]))==1 and p.get("material")==0 and d["materials"][0].get("name")==witness["source_material"],"Source material owner changed")
    n,pos=unpack(a["POSITION"],"VEC3",[5126],MAX_VERTS*3);_,ji=unpack(a["JOINTS_0"],"VEC4",[5121,5123],MAX_VERTS*3);_,we=unpack(a["WEIGHTS_0"],"VEC4",[5126],MAX_VERTS*3)
    expect(n<=MAX_VERTS*3 and len(ji)==len(we)==n,"Actual vertex/weight stream mismatch")
    has_uv="TEXCOORD_0"in a
    expect(has_uv==bool(witness["uv0"]),"Actual UV0 presence differs")
    uvs=unpack(a["TEXCOORD_0"],"VEC2",[5126],MAX_VERTS*3)[1]if has_uv else [()]*n
    expect(len(uvs)==n,"UV0 count mismatch")
    targets=witness["shape_targets"];ps=p.get("targets",[])
    expect(mesh.get("extras",{}).get("targetNames",[])==targets and len(ps)==len(targets)and mesh.get("weights",[0]*len(targets))==[0]*len(targets)and mn.get("weights",[0]*len(targets))==[0]*len(targets),"Actual morph name/count/default mismatch")
    expect(n*max(1,len(targets))<=2000000,"Bounded exported morph row budget")
    delta={}
    for k,t in zip(targets,ps):
        expect(set(t)=={"POSITION"},"Only exact position morph in this review")
        _,v=unpack(t["POSITION"],"VEC3",[5126],MAX_VERTS*3,morph=True);expect(len(v)==n,"Actual morph stream count mismatch");delta[k]=v
    ws=[]
    for ids,ww in zip(ji,we):
        expect(all(type(j)is int and 0<=j<len(palette)for j in ids)and finite(ww)and all(0<=x<=1 for x in ww)and abs(sum(ww)-1)<=EPS_WEIGHT,"Actual GLB four slots/weights invalid")
        q=[(palette[j],x)for j,x in zip(ids,ww)if x>0];expect(len(q)==len(dict(q))and 1<=len(q)<=4,"Duplicate positive palette influence");ws.append(dict(q))
    count,ind=unpack(p["indices"],"SCALAR",[5121,5123,5125],MAX_TRIANGLES*3);ii=[q[0]for q in ind]
    expect(0<count<=MAX_TRIANGLES*3 and count%3==0 and set(ii)==set(range(n)),"Actual GLB indexed triangle coverage mismatch")
    seen=set();pairs=[];source=witness["source_vertex_rows"]
    for z in range(0,count,3):
        ids=ii[z:z+3];corners=[tuple(pos[i])+tuple(uvs[i])for i in ids];key=cycle(corners)
        expect(len(set(corners))==3 and key in tris and key not in seen,"Actual triangle winding/position/UV corner correspondence mismatch")
        seen.add(key);srcids,src_corners=tris[key]
        for i,c in zip(ids,corners):
            j=srcids[src_corners.index(c)];v=source[j];w=ws[i]
            expect(set(w)==set(v["weights"])and all(abs(w[k]-v["weights"][k])<=EPS_WEIGHT for k in w),"Actual source/GLB named weight correspondence mismatch")
            expect(all(near(delta[k][i],v["deltas"][k],EPS_DELTA)for k in targets),"Actual source/GLB morph delta mismatch")
            pairs.append([j,i])
    expect(len(seen)==len(tris),"Actual export omitted source triangles")
    return {"kind":"actual_generic_neutral_deform_glb_review","glb_sha256":sha(raw),"source_witness_sha256":digest(witness),"export_nodes":len(nodes),"deform_joints":len(B),"export_vertices":n,"triangles":count//3,"exact_bone_parent_rest_inverse_bind":True,"all_four_export_weight_slots_reviewed":True,"source_named_weights_correspondence":True,"source_triangle_corner_correspondence_sha256":digest(sorted(pairs)),"neutral_position_morph_targets":targets,"uv0_verified":has_uv,"excluded_controls_absent":True,"native_load_verified":False,"runtime_pose_verified":False,"signed":False,"art_accepted":False}

def inputs(blend,bs,manifest,ms):
    exact(read(blend,512*1024*1024),bs);raw=read(manifest,1024*1024);exact(raw,ms)
    plan=document(raw);plan_validate(plan)
    bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False)
    bpy.context.view_layer.update()
    return plan

def stage(blend,bs,manifest,ms,out):
    expect(bpy.app.background,"Stage in isolated Blender background")
    plan=inputs(blend,bs,manifest,ms);rig,obj,w,tris=capture(plan)
    out=Path(out);expect(out.parent.is_dir()and not out.exists()and not out.is_symlink(),"Fresh isolated output directory required")
    out.mkdir();p=out/"character.glb"
    bpy.ops.object.select_all(action="DESELECT");rig.select_set(True);obj.select_set(True);bpy.context.view_layer.objects.active=rig
    result=bpy.ops.export_scene.gltf(filepath=str(p),export_format="GLB",use_selection=True,export_yup=True,export_apply=False,export_animations=False,export_def_bones=True,export_leaf_bone=False,export_armature_object_remove=False,export_rest_position_armature=True,export_skins=True,export_all_influences=False,export_influence_nb=4,export_morph=True,export_morph_normal=False,export_morph_tangent=False,export_morph_animation=False,export_extras=False,export_cameras=False,export_lights=False)
    expect(result=={"FINISHED"},"Actual Blender selected neutral GLB export failed")
    _,_,after,_=capture(plan);expect(after==w,"Actual source snapshot changed during export")
    proof=verify_export(read(p,64*1024*1024),w,tris)
    exact(read(blend,512*1024*1024),bs);exact(read(manifest,1024*1024),ms);exact(read(p,64*1024*1024),proof["glb_sha256"])
    receipt={"schema":SCHEMA,"source_blend_sha256":bs,"plan_sha256":ms,"source_unchanged":True,"proof":proof,"control_bake_performed":False}
    write_new(out/"receipt.json",receipt)
    return receipt

def cold(blend,bs,manifest,ms,stage_dir,receipt_sha,out):
    plan=inputs(blend,bs,manifest,ms);_,_,w,tris=capture(plan)
    raw=read(Path(stage_dir)/"receipt.json",1024*1024);exact(raw,receipt_sha);r=document(raw)
    expect(r["source_blend_sha256"]==bs and r["plan_sha256"]==ms,"Stale review receipt owners")
    proof=verify_export(read(Path(stage_dir)/"character.glb",64*1024*1024),w,tris)
    expected={"schema":SCHEMA,"source_blend_sha256":bs,"plan_sha256":ms,"source_unchanged":True,"proof":proof,"control_bake_performed":False}
    expect(r==expected,"Independent cold actual source/export receipt differs")
    exact(read(blend,512*1024*1024),bs);exact(read(manifest,1024*1024),ms)
    exact(read(Path(stage_dir)/"character.glb",64*1024*1024),proof["glb_sha256"])
    exact(read(Path(stage_dir)/"receipt.json",1024*1024),receipt_sha)
    write_new(out,{"exact_cold_review":True,"source_blend_sha256":bs,"plan_sha256":ms,"stage_receipt_sha256":receipt_sha,"source_unchanged":True,"proof":proof})
    return proof

def main():
    a=sys.argv[sys.argv.index("--")+1:]
    expect(a and a[0]in ("stage","cold"),"Choose stage or cold with exact file digests")
    if a[0]=="stage":expect(len(a)==6,"stage BLEND SHA PLAN SHA NEW_DIR");stage(*a[1:])
    else:expect(len(a)==8,"cold BLEND SHA PLAN SHA STAGE_DIR RECEIPT_SHA NEW_JSON");cold(*a[1:])
if __name__=="__main__":main()
