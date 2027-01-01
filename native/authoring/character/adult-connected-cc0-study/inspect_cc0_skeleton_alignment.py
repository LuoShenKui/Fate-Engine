"""Read-only aggregate screen: actual CC0 anatomical geometry, not a rig fit.

Do not infer anatomical joint positions, create weights or modify/save files.
Only source-pinned official CC0 library and exact prior neutral Base allowed.
"""
import hashlib
import json
import math
from pathlib import Path
import sys
import bpy
from mathutils.bvhtree import BVHTree

OFFICIAL="3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137"
BASES={"ed8691a698ff36013a35dcd01ef8a6174b587f7129de3f5cc92d5c99207b97c7",
       "c7814e6fd877a920c9e9b08508896a6f0b5f4c84f6a847fe864c8960e6f0aa55"}
FEMALE="GEO-body_female_realistic"
MALE="GEO-body_male_realistic"
EYES=(FEMALE+".eye.L",FEMALE+".eye.R")
BASE_BODY="Fate_Artist_CC0_Adult_ConnectedBody_Draft"
BASE_EYES=("Fate_Artist_CC0_Eye_L_Draft","Fate_Artist_CC0_Eye_R_Draft")
PREFIX="GEO-skeletion."
BODY_HASH="993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc"
BODY_UV="dc30037c7833fa4976ce245f457f5a78ed933251b5034086c457f11aaec9b6f9"
MALE_HASH="cbd2dc4cf36ce5080cc76b2cddbc213e18b3aa035efc72b5a6760efe8e2745f8"
MALE_UV="52ee0352d48084c79d03d70419bed730c2ebe581788f283872622bbf97e7a99f"
EYE_HASHES=("2b4eccc6bde103ad5cfc936bd9c7af0547a4df5a22c2c87503813bbe2a57481e","4b252b0adc5aa65552aeb9b089c64d71a33f718cf3c7731b12d1c69017849cf6")
# The official inventory literally uses the anomalous "leg_tibula"
# name. Preserve the exact source object identity; do not infer aliases.
GROUPS={
    "pelvis":["hip","sacral"],
    "cervical_skull":["spine_cervical_c"+str(i) for i in range(1,8)]+["skull"],
    "shoulder":["shoulder_scapula","clavicle","arm_humerus"],
    "elbow":["arm_humerus","arm_ulna","arm_radius"],
    "wrist":["arm_radius","arm_ulna","hand_center"],
    "hip":["hip","leg_femur"],
    "knee":["leg_femur","leg_tibula","leg_fibula","leg_patella"],
    "ankle":["leg_tibula","leg_fibula","foot_talus","foot_calcaneus","foot_center"]
}
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def pin(arg,h):
    p=Path(arg);need(p.is_absolute() and p.resolve(strict=True)==p and p.is_file() and not p.is_symlink() and sha(p)==h,"Exact trusted local file pin required")
    return p
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def raw_hash(o):return digest({"vertices":[list(v.co) for v in o.data.vertices],"faces":[list(p.vertices) for p in o.data.polygons]})
def raw_uv(o):return {u.name:digest([list(v.uv) for v in u.data]) for u in o.data.uv_layers}
def finite(v):return all(math.isfinite(float(x)) for x in v)
def append(path,select):
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        names=list(src.objects);chosen=tuple(select(names))
        need(len(chosen)==len(set(chosen)) and set(chosen)<=set(names) and not src.armatures,"Exact selected source inventory/no rigs")
        # Blender mutates the assigned destination list into Object refs
        # on context exit. Preserve the independent requested source names.
        dst.objects=list(chosen)
    returned=tuple(dst.objects)
    need(len(returned)==len(chosen) and all(o is not None and o.name==n and bpy.data.objects.get(n)==o for n,o in zip(chosen,returned)),
         "Exact requested source name and returned Object identity after append")
    result=dict(zip(chosen,returned))
    need(len(result)==len(chosen) and len(set(result.values()))==len(chosen),"Exact distinct selected source objects")
    scene=bpy.context.scene
    for o in result.values():
        need(o.type=="MESH" and o.library is None and o.data.library is None and not o.animation_data and not o.data.animation_data and not o.constraints and not o.vertex_groups and
             not any(m.type=="ARMATURE" for m in o.modifiers),"Only original unweighted anatomical mesh sources allowed")
        need(o.parent is None or o.parent.name in result and result[o.parent.name]==o.parent,"Selected source parent closure")
        scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    return result
def world_points(o):
    out=[o.matrix_world@v.co for v in o.data.vertices]
    need(out and all(finite(v) for v in out),"Nonfinite or empty actual raw world geometry")
    return out
def bounds(v):return tuple(min(p[k] for p in v) for k in range(3)),tuple(max(p[k] for p in v) for k in range(3))
def extents(bb):return [bb[1][k]-bb[0][k] for k in range(3)]
def body_bvh(o,verts):
    o.data.calc_loop_triangles()
    tri=[tuple(t.vertices) for t in o.data.loop_triangles]
    need(0<len(tri)<=50000,"Raw body triangulation budget")
    return BVHTree.FromPolygons(verts,tri,all_triangles=True)
def quant(v,q):return v[min(len(v)-1,int(q*(len(v)-1)))]
def screen(points,body,tree):
    bb=bounds(body);height=bb[1][2]-bb[0][2];need(height>0,"Actual source body height positive")
    distances=[];inside=0
    for p in points:
        inside+=all(bb[0][k]<=p[k]<=bb[1][k] for k in range(3))
        _,_,idx,d=tree.find_nearest(p)
        need(idx is not None and d is not None and math.isfinite(d),"Actual unsigned raw nearest surface query")
        distances.append(d/height)
    distances.sort()
    return {"vertices":len(points),"in_body_AABB_fraction":inside/len(points),
            "nearest_raw_surface_distance_over_body_height":{"min":distances[0],"median":quant(distances,.5),"p95":quant(distances,.95),"max":distances[-1]}}
def transform_check(official,base):
    t=base[BASE_BODY].matrix_world@official[FEMALE].matrix_world.inverted()
    r=t.to_3x3();c=[r.col[i] for i in range(3)];lengths=[v.length for v in c]
    need(finite(lengths) and min(lengths)>0 and r.determinant()>0 and
         max(lengths)-min(lengths)<=1e-6*max(lengths) and all(abs(c[i].dot(c[j]))<=1e-6*lengths[i]*lengths[j] for i in range(3) for j in range(i)),
         "Female source-to-Base map not finite proper uniform similarity")
    error={}
    for n,b in zip((FEMALE,*EYES),(BASE_BODY,*BASE_EYES)):
        src=world_points(official[n]);dst=world_points(base[b]);need(len(src)==len(dst),"Source/Base indexed raw count differs")
        error["body" if n==FEMALE else "eye.L" if n==EYES[0] else "eye.R"]=max((t@p-q).length for p,q in zip(src,dst))
    need(max(error.values())<=2e-6,"Source-to-Base common transform does not preserve actual eyes/body indexed geometry")
    return {"proper_uniform_similarity":True,"uniform_scale":sum(lengths)/3,"max_indexed_position_difference_m":error}
def main(a):
    need(len(a)==3 and a[2] in BASES,"OFFICIAL.blend EXACT_BASE.blend BASE_SHA")
    off=pin(a[0],OFFICIAL);bp=pin(a[1],a[2])
    # Fresh factory process only. Temporary in-memory append, never open/
    # alter source files, save or evaluate rendering. Raw source is bounded.
    need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"},"Empty temporary factory scene refused")
    need(not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,"Temporary trusted no-autoexec scene required")
    def choose(names):
        skeleton=[n for n in names if n.startswith(PREFIX)]
        need(len(names)==407 and len(skeleton)==135,"Exact official 407-object/135-anatomical-piece inventory")
        return skeleton+[FEMALE,MALE,*EYES]
    official=append(off,choose)
    base=append(bp,lambda names:[BASE_BODY,*BASE_EYES])
    for src,dst,h in zip((FEMALE,*EYES),(BASE_BODY,*BASE_EYES),(BODY_HASH,*EYE_HASHES)):
        need(raw_hash(official[src])==raw_hash(base[dst])==h and raw_uv(official[src])==raw_uv(base[dst]),"Exact indexed upstream/Base raw mesh and actual UV map identity")
    need(len(official[FEMALE].data.vertices)==len(official[MALE].data.vertices)==10582 and
         len(official[FEMALE].data.polygons)==len(official[MALE].data.polygons)==10590 and
         raw_uv(official[FEMALE])==raw_uv(base[BASE_BODY])=={"UVMap":BODY_UV} and raw_hash(official[MALE])==MALE_HASH and raw_uv(official[MALE])=={"UVMap":MALE_UV},
         "Actual female/male exact source topology/UV identity mismatch")
    transform=transform_check(official,base)
    sk={n.removeprefix(PREFIX):o for n,o in official.items() if n.startswith(PREFIX)}
    need(len(sk)==135 and sk["hip"].parent is None and all(o.parent is not None and o.parent.name.startswith(PREFIX) for n,o in sk.items() if n!="hip"),"Actual separate skeleton hierarchy closure")
    parts={k:world_points(o) for k,o in sk.items()}
    all_points=[p for v in parts.values() for p in v]
    need(0<len(all_points)<=100000,"Raw skeleton vertex budget")
    female=world_points(official[FEMALE]);male=world_points(official[MALE])
    ft=body_bvh(official[FEMALE],female);mt=body_bvh(official[MALE],male)
    fb=bounds(female);mb=bounds(male);sb=bounds(all_points)
    fh=extents(fb)[2];mh=extents(mb)[2];need(min(fh,mh)>0,"Actual raw body height")
    groups={};central={"hip","sacral","skull",*("spine_cervical_c"+str(i) for i in range(1,8))}
    for key,stems in GROUPS.items():
        names=[n for stem in stems for n in ([stem] if stem in central else [stem+".L",stem+".R"])]
        need(len(names)==len(set(names)) and set(names)<=set(sk),"Missing exact named bilateral/central anatomical group geometry")
        points=[p for n in names for p in parts[n]]
        groups[key]={"parts":len(names),"female":screen(points,female,ft),"male_control":screen(points,male,mt)}
    # Exact original authored world only. No auto centering, root-local
    # assumed matching, ICP, transform registration or joint inference.
    report={"schema":"fate.cc0.raw_anatomical_alignment_screen.v1","official_sha256":OFFICIAL,"base_sha256":a[2],
        "raw_body_and_eye_uv_geometry_match":True,"actual_base_body_vertices":10582,"actual_skeleton_parts":len(sk),
        "actual_skeleton_raw_vertices":len(all_points),"skeleton_root_separate":True,
        "female_and_male_source_geometry_distinct":True,"actual_base_height_m":extents(bounds(world_points(base[BASE_BODY])))[2],"source_to_base_body_eye_transform":transform,
        "raw_skeleton_extent_over_female_height":[x/fh for x in extents(sb)],"raw_skeleton_extent_over_male_height":[x/mh for x in extents(sb)],
        "skeleton_root_to_female_root_distance_over_female_height":(sk["hip"].matrix_world.translation-official[FEMALE].matrix_world.translation).length/fh,
        "skeleton_root_to_male_root_distance_over_male_height":(sk["hip"].matrix_world.translation-official[MALE].matrix_world.translation).length/mh,
        "female_untouched_source_frame":screen(all_points,female,ft),"male_untouched_source_frame_control":screen(all_points,male,mt),
        "named_anatomical_raw_group_screens":groups,
        "skeleton_modifier_inventory":{k:sum(any(m.type==k for m in o.modifiers) for o in sk.values()) for k in ("MIRROR","SUBSURF")},
        "source_files_unchanged":sha(off)==OFFICIAL and sha(bp)==a[2],"saved":False,"rendered":False,
        "evaluated_skeleton_geometry":False,"anatomical_alignment_proved":False,"artist_semantics_confirmed":False,
        "joint_anchors_authored":False,"weights_transferred":False,"native_accepted":False,"art_accepted":False}
    need(report["source_files_unchanged"],"Source files changed during read-only screen")
    print(json.dumps(report,sort_keys=True,allow_nan=False))

if __name__=="__main__":
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"Fresh isolated Blender background required")
    f=sys.argv[1:sys.argv.index("--")]
    need(f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),"Exact isolated startup required")
    main(sys.argv[sys.argv.index("--")+1:])
