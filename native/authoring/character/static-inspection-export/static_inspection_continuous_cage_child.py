"""Cold direct-cage structural comparison only; source is never saved."""
import bpy,sys,json,collections
from pathlib import Path
import numpy as np
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/"generic-multisurface-probe"))
from generic_multisurface_handoff_v2 import read as owner_read,fresh,private_dir
from verify_generic_multisurface_glb import strict
from static_inspection_request import canonical,sha,need,exclusive,pin
from static_inspection_continuous_cage_request import validate,domain
from static_inspection_child import static_inventory,snapshot
from static_inspection_sculpt_child import compare

LIMIT=1500000 # actual original adult L3 ~1.35m triangles; explicit bounded endpoint
def inputs(neutral,candidate,request,h):
    a=owner_read(request,8*1024*1024);need(pin(h) and sha(a)==h,"exact request pin")
    r=validate(strict(a,8*1024*1024));need(canonical(r)==a,"exact canonical private request")
    need(neutral!=candidate and neutral.suffix==candidate.suffix==".blend","separate saved BLEND inputs")
    for p,k in ((neutral,"neutral_sha256"),(candidate,"candidate_sha256")):
        need(sha(owner_read(p,256*1024*1024))==r[k],"exact saved source pin")
    return r

def open_source(p,r):
    with bpy.data.libraries.load(str(p),link=False) as (src,dst):
        need(set(src.images)<={"Render Result"} and not src.materials and not src.armatures and not src.actions and not src.texts,"only untextured local static source, no embedded/external dependencies")
    need(bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False)=={"FINISHED"} and Path(bpy.data.filepath).resolve()==p and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,"exact disposable cold open")
    s=static_inventory(r["roles"]);need(s.rigidbody_world is None,"no scene physics dependency");objs=[s.objects[x["object"]] for x in r["roles"]]
    need(set(bpy.data.meshes)=={x.data for x in objs} and set(bpy.data.cameras)=={x.data for x in s.objects if x.type=="CAMERA"} and not bpy.data.materials and not bpy.data.texts and not bpy.data.node_groups and not bpy.data.shape_keys and not bpy.data.curves and not bpy.data.lights and not bpy.data.volumes and not bpy.data.movieclips and not bpy.data.sounds and not bpy.data.grease_pencils and not bpy.data.particles,"exact untextured static scene datablock inventory")
    for im in bpy.data.images:
        need(im.name=="Render Result" and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),"only empty built-in Render Result")
    for x in objs:
        m=x.data
        need(m.users==1 and x.rigid_body is None and x.rigid_body_constraint is None and not x.particle_systems and not x.vertex_groups and not m.shape_keys and not m.has_custom_normals and not m.materials and len(m.uv_layers)==1 and m.uv_layers[0].active_render and all(p.material_index==0 for p in m.polygons),"exact ordinary indexed untextured source")
        # Reject any external multires file, unknown generic attribute or
        # dynamic dependency rather than interpret a different source profile.
        need(not getattr(m,"is_editmode",False) and not any(a.name not in {"position",".edge_verts",".corner_vert",".corner_edge","material_index","sharp_face","sharp_edge",".select_vert",".select_edge",".select_poly",m.uv_layers[0].name} for a in m.attributes),"only explicitly supported ordinary mesh attributes")
    skin=objs[0];need(len(skin.modifiers)==1 and not objs[1].modifiers and not objs[2].modifiers,"one ordinary Skin Multires, complete independent eyes")
    mod=skin.modifiers[0];need(mod.type=="MULTIRES" and mod.total_levels==3 and mod.levels==3 and mod.render_levels==3 and mod.show_viewport and mod.show_render and not mod.is_external,"exact supported internal L3 Multires")
    bpy.context.view_layer.update();return s,objs

def state(s,objs):
    # Comparison includes local matrices/parent and camera parameters;
    # no material graph is admitted by this initial profile.
    def matrix(x):
        a=np.asarray(x,dtype=np.float64)
        need(a.shape==(4,4) and np.isfinite(a).all() and np.array_equal(a[3],np.array([0.,0.,0.,1.])),"finite affine actual transform")
        return a.tolist()
    def metric(x):
        a=np.asarray(matrix(x),dtype=np.float64)[:3,:3]
        g=a.T@a;scale2=float(np.trace(g)/3.)
        need(1e-12<=scale2<=1e12 and np.linalg.det(a)>0 and np.allclose(g,np.eye(3)*scale2,rtol=1e-6,atol=scale2*1e-6),"positive nonsingular rigid or uniform world metric")
        return matrix(x)
    def obj(x):
        return {"name":x.name,"data":x.data.name,"parent":x.parent.name if x.parent else None,"world":metric(x.matrix_world),"basis":matrix(x.matrix_basis),"parent_inverse":matrix(x.matrix_parent_inverse),"hide_render":x.hide_render,"hide_viewport":x.hide_viewport}
    cams=[]
    for x in sorted((o for o in s.objects if o.type=="CAMERA"),key=lambda o:o.name):
        d=x.data;need(not d.dof.use_dof,"no unsupported dynamic camera focus")
        nums=[d.lens,d.ortho_scale,d.shift_x,d.shift_y,d.clip_start,d.clip_end,d.sensor_width,d.sensor_height]
        need(np.isfinite(nums).all() and d.lens>0 and d.ortho_scale>0 and 0<d.clip_start<d.clip_end and d.sensor_width>0 and d.sensor_height>0,"finite positive camera optics/range")
        cams.append([obj(x),d.type,*nums,d.sensor_fit])
    mod=objs[0].modifiers[0]
    settings={}
    for prop in mod.bl_rna.properties:
        k=prop.identifier
        if k in {"rna_type","execution_time","is_active"}:continue
        need(prop.type in {"BOOLEAN","INT","FLOAT","ENUM","STRING"},"no unknown pointer/collection modifier dependency")
        value=getattr(mod,k)
        if getattr(prop,"is_array",False):value=list(value)
        need(type(value) in (bool,int,float,str,list),"ordinary serializable modifier state")
        settings[k]=value
    return {"objects":[obj(x) for x in objs],"cameras":cams,"mod":settings}

def raw_mesh(o):
    m=o.data;need(0<len(m.vertices)<=40000 and 0<len(m.polygons)<=20000,"bounded raw cage")
    m.calc_loop_triangles();v=np.empty(len(m.vertices)*3,np.float32);m.vertices.foreach_get("co",v)
    uv=np.empty(len(m.loops)*2,np.float32);m.uv_layers[0].data.foreach_get("uv",uv)
    n=np.empty(len(m.corner_normals)*3,np.float32);m.corner_normals.foreach_get("vector",n)
    faces=[list(p.vertices) for p in m.polygons]
    edges=[list(e.vertices) for e in m.edges]
    tt=np.array([tuple(t.vertices) for t in m.loop_triangles],np.int32)
    tl=np.array([tuple(t.loops) for t in m.loop_triangles],np.int32)
    tp=np.array([t.polygon_index for t in m.loop_triangles],np.int32)
    need(np.isfinite(v).all() and np.isfinite(uv).all() and np.isfinite(n).all(),"finite raw cage attributes")
    structural={"faces":faces,"edges":edges,"smooth":[p.use_smooth for p in m.polygons],"sharp":[e.use_edge_sharp for e in m.edges],"uv_name":m.uv_layers[0].name,"uv":sha(uv.tobytes()),"triangles":sha(tt.tobytes()),"triangle_loops":sha(tl.tobytes()),"triangle_parents":sha(tp.tobytes())}
    # Adapter uses exact same snapshot layout as existing static oracle.
    a=(v,np.array([x.vertex_index for x in m.loops],np.int32),uv,n,tt,tl,tp,np.array([len(f) for f in faces],np.int32))
    return structural,(a,o.matrix_world.copy(),None)

def same(a,b):
    return a[1]==b[1] and all(np.array_equal(x,y) for x,y in zip(a[0],b[0],strict=True))

def capture_level(objs,level,faces,edges,protected):
    skin=objs[0];skin.modifiers[0].levels=level;bpy.context.view_layer.update()
    snapshots=[snapshot(x,triangle_limit=LIMIT) for x in objs]
    need(all(x[1]==o.matrix_world for x,o in zip(snapshots,objs,strict=True)),"exact evaluated world transform matches positive measured world metric")
    need(sum(len(x[0][4]) for x in snapshots)<=LIMIT and all(np.isfinite(v).all() for x in snapshots for v in x[0]),"finite bounded complete actual level")
    a,W,_=snapshots[0];m=skin.data;name="FATE_Cage_Transient_Parent"
    need(name not in m.attributes,"temporary parent tag must be fresh")
    at=m.attributes.new(name,"INT","FACE")
    try:
        at.data.foreach_set("value",np.arange(1,len(faces)+1,dtype=np.int32));bpy.context.view_layer.update()
        tagged=snapshot(skin,name,triangle_limit=LIMIT);z,Z,ids=tagged
        need(same(snapshots[0],tagged),"exact actual geometry/UV/normals/index with parent tag")
        factor=4**(level-1)
        need(ids is not None and len(ids)==len(z[7]) and ids.min()==0 and ids.max()==len(faces)-1 and np.array_equal(np.bincount(ids,minlength=len(faces)),np.array([len(f)*factor for f in faces])) and np.all(z[7]==4),"actual exact level raw-parent quad child counts")
        ff=z[1].reshape(-1,4);ee=np.stack([ff,np.roll(ff,-1,axis=1)],axis=-1).reshape(-1,2);ee.sort(axis=1)
        owners=np.repeat(ids,4);order=np.lexsort((ee[:,1],ee[:,0]));ee=ee[order];owners=owners[order]
        need(len(ee)%2==0 and np.array_equal(ee[::2],ee[1::2]),"actual evaluated closed edge incidence")
        cross=owners[::2]!=owners[1::2];q=np.sort(np.stack((owners[::2][cross],owners[1::2][cross]),axis=1),axis=1)
        pairs,counts=np.unique(q,axis=0,return_counts=True)
        actual={tuple(map(int,k)):int(v) for k,v in zip(pairs,counts,strict=True)}
        expected=collections.Counter(tuple(sorted((x[0][0],x[1][0]))) for x in edges.values())
        need(actual=={k:v*2**level for k,v in expected.items()},"actual exact level cross-parent edge correspondence")
        mask=np.flatnonzero(np.isin(ids[z[6]],protected))
        need(len(mask)==sum(len(faces[i])*2*factor for i in protected),"actual complete protected parent footprint")
        lineage=sha(ids.astype("<i4",copy=False).tobytes())
    finally:
        m.attributes.remove(at);bpy.context.view_layer.update()
    need(same(snapshots[0],snapshot(skin,triangle_limit=LIMIT)),"actual untagged state restored")
    return snapshots,mask,lineage

def capture(p,r):
    s,objs=open_source(p,r)
    st=state(s,objs);rows=[raw_mesh(o) for o in objs];faces=rows[0][0]["faces"]
    protected,boundary,edges=domain(faces,r["editable_raw_faces"])
    need(len(rows[0][0]["edges"])==len(edges) and {tuple(sorted(e)) for e in rows[0][0]["edges"]}==set(edges),"no loose or duplicate explicit raw body edges")
    need(set(range(len(rows[0][1][0][0])//3))=={v for f in faces for v in f},"no unreferenced raw vertices")
    outside=sorted(set(range(len(faces)))-set(r["editable_raw_faces"]))
    levels={level:capture_level(objs,level,faces,edges,outside) for level in (2,3)}
    return st,rows,protected,boundary,outside,levels

def geometry_proof(a,b,mask):
    result=compare(a,b,mask,triangle_limit=LIMIT)
    x=a[0][0][0].reshape(-1,3)[a[0][0][4]].astype(np.float64)
    y=b[0][0][0].reshape(-1,3)[b[0][0][4]].astype(np.float64)
    p=np.linalg.norm(np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0]),axis=1)
    q=np.linalg.norm(np.cross(y[:,1]-y[:,0],y[:,2]-y[:,0]),axis=1)
    need(np.all(p>0) and np.isfinite(q/p).all() and np.all(q/p>=.1),"actual minimum relative triangle area >= .1")
    result["actual_minimum_relative_triangle_area"]=float(np.min(q/p))
    return result

def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==5,"neutral candidate request request-pin fresh-output")
    f=sys.argv[1:sys.argv.index("--")]
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1 and f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and Path(f[-1]).resolve()==Path(__file__).resolve(),"exact disposable CLI")
    neutral,candidate,request,out=map(Path,(args[0],args[1],args[2],args[4]));h=args[3]
    r=inputs(neutral,candidate,request,h);a=capture(neutral,r);b=capture(candidate,r)
    need(a[0]==b[0] and all(x[0]==y[0] for x,y in zip(a[1],b[1],strict=True)) and a[2:5]==b[2:5],"exact object/camera/UV/index topology and parent domain")
    raw=[x[1] for x in a[1]];posed=[x[1] for x in b[1]]
    x=raw[0][0][0].reshape(-1,3);y=posed[0][0][0].reshape(-1,3)
    protected=sorted(a[2]);need(np.array_equal(x[protected],y[protected]),"exact raw complement including shared boundary")
    mask=np.flatnonzero(np.isin(raw[0][0][6],a[4]))
    proofs={"raw":geometry_proof(raw,posed,mask)}
    for level in (2,3):
        n,m,lin=a[5][level];c,q,lin2=b[5][level]
        need(lin==lin2 and np.array_equal(m,q),"exact evaluated full parent lineage")
        proofs[str(level)]=geometry_proof(n,c,m)
    landmarks=[]
    for z in r["landmarks"]:
        i=z["triangle"];t=raw[0][0][4];need(i<len(t) and list(t[i])==z["vertices"],"exact actual ordered raw landmark triangle")
        w=np.array(z["barycentric"],np.float64)
        p=raw[0][1]@Vector(w@x[t[i]]);q=posed[0][1]@Vector(w@y[t[i]])
        landmarks.append({"id":z["id"],"neutral_world_m":list(p),"candidate_world_m":list(q),"delta_world_m":list(q-p)})
    # Replay only actual artist-supplied indexed raw positions onto a
    # disposable neutral copy. Never synthesize positions or save a mesh.
    s,objs=open_source(neutral,r);m=objs[0].data;m.vertices.foreach_set("co",y.reshape(-1));m.update();bpy.context.view_layer.update()
    for level in (2,3):
        objs[0].modifiers[0].levels=level;bpy.context.view_layer.update()
        need(all(same(n,snapshot(o,triangle_limit=LIMIT)) for n,o in zip(b[5][level][0],objs,strict=True)),"candidate actual evaluated state equals raw-only replay on neutral; no additional evaluated displacement")
    need(inputs(neutral,candidate,request,h)==r,"all actual input pins unchanged")
    fresh(out,neutral,candidate,request);private_dir(out)
    exclusive(out/"continuous-cage-structural-receipt.json",canonical({"schema":"fate.artist.continuous-cage-structural-receipt.v1","request_sha256":h,"neutral_sha256":r["neutral_sha256"],"candidate_sha256":r["candidate_sha256"],"raw_protected_vertices":len(protected),"raw_shared_boundary_vertices":len(a[3]),"actual_structural_proofs":proofs,"private_landmarks":landmarks,"raw_only_replay_L2_L3_exact":True,"source_unchanged":True,"unsigned":True,"stageable":False,"native_verified":False,"art_accepted":False}))
if __name__=="__main__":main()
