"""Actual synthetic source/save and separate cold-reopen, no graphics."""
import bpy,sys,math,json,hashlib
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:];canonical,own,mode,root=Path(args[0]),Path(args[1]),args[2],Path(args[3])
sys.path.insert(0,str(canonical));sys.path.insert(0,str(own))
import fate_hair_plate as hp
import fate_hair_volume_lock as vol
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
hp.register();vol.register()
def check(q):
    if not q:raise AssertionError("test condition failed")
def rejects(label,fn,expected,rows):
    try:fn()
    except ValueError as e:
        assert expected in str(e),f"{label}: expected {expected!r}, got {e!r}";rows.append({"case":label,"rejected":True,"reason":str(e)})
    else:raise AssertionError(f"{label}: unexpectedly accepted")
def mesh(name,verts,edges,faces):
    m=bpy.data.meshes.new(name);m.from_pydata(verts,edges,faces);m.update();o=bpy.data.objects.new(name,m);bpy.context.scene.collection.objects.link(o);return o
def select(o):
    for z in bpy.context.selected_objects:z.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
def setup():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    # factory reset keeps registration; all declared inputs are synthetic.
    sc=bpy.context.scene
    scalp=mesh("SyntheticRootPlane",[(-.10,-.10,0),(.10,-.10,0),(.10,.10,0),(-.10,.10,0)],[],[(0,1,2,3)])
    sc.fate_hair_scalp=scalp;sc.fate_hair_root_tolerance=.004
    vs=[];es=[];n=8;nr=4
    # Explicit authored test rings (not derived from a head or automatic hair).
    for i,(x,y,z,rx,ry,tilt) in enumerate(((0.,0.,.001,.009,.005,0.),(.002,.001,.018,.010,.006,.10),(.005,.003,.037,.008,.004,.17),(.009,.004,.052,.003,.002,.24))):
        for j in range(n):
            q=2*math.pi*j/n+tilt;vs.append((x+rx*math.cos(q),y+ry*math.sin(q),z))
            es.append((i*n+j,i*n+(j+1)%n))
    guide=mesh("SyntheticArtistWireLock",vs,es,[])
    for i in range(nr):guide.vertex_groups.new(name=f"{vol.SECTION}{i:03d}").add(list(range(i*n,(i+1)*n)),1.,"REPLACE")
    guide.vertex_groups.new(name=vol.SEAM).add([i*n for i in range(nr)],1.,"REPLACE")
    mat=bpy.data.materials.new("SyntheticArtistLockMaterial");mat["FateHairRole"]="HairBase";guide.data.materials.append(mat)
    bpy.context.view_layer.update()
    select(guide);check(bpy.ops.fate_hair_volume.tag_guide()=={"FINISHED"})
    geom=vol.geometry(sc,guide);check(geom[-1]["rings"]==nr and geom[-1]["ring_vertices"]==n and geom[-1]["signed_volume_m3"]>0)
    check(bpy.ops.fate_hair_volume.build_preview()=={"FINISHED"});preview=bpy.context.object
    check(bpy.ops.fate_hair_volume.review()=={"FINISHED"});return sc,scalp,guide,preview

if mode=="create":
    root.mkdir(exist_ok=False);sc,scalp,guide,p=setup();proof=vol.review(sc,p);rows=[]
    # Root seam count, section memberships, topology, spatial root and
    # material ownership are independently malformed then restored.
    sg=guide.vertex_groups[vol.SEAM];sg.add([1],1.,"REPLACE");rejects("ambiguous seam",lambda:vol.geometry(sc,guide),"exactly one declared UV seam",rows);sg.remove([1])
    group=guide.vertex_groups[vol.SECTION+"001"];group.add([1],1.,"REPLACE");rejects("ambiguous section membership",lambda:vol.geometry(sc,guide),"exactly one section",rows);group.remove([1])
    group.remove([8]);rejects("unowned ring vertex",lambda:vol.geometry(sc,guide),"exactly one section",rows);group.add([8],1.,"REPLACE")
    co=guide.data.vertices[1].co.copy();guide.data.vertices[1].co=guide.data.vertices[0].co;guide.data.update();rejects("collapsed ring",lambda:vol.geometry(sc,guide),"Collapsed ring edge",rows);guide.data.vertices[1].co=co;guide.data.update()
    co=guide.data.vertices[1].co.copy();guide.data.vertices[1].co.z+=.002;guide.data.update();rejects("nonplanar ring",lambda:vol.geometry(sc,guide),"not a planar cross-section",rows);guide.data.vertices[1].co=co;guide.data.update()
    # Change only one declared seam to force an inconsistent 180° section
    # correspondence, while leaving the artist ring geometry otherwise exact.
    sg.remove([8]);sg.add([12],1.,"REPLACE");rejects("twisted ring correspondence",lambda:vol.geometry(sc,guide),"Folded or inward-facing loft",rows);sg.remove([12]);sg.add([8],1.,"REPLACE")
    prior_location=guide.location.copy();guide.location.z+=.025;bpy.context.view_layer.update();rejects("detached root",lambda:vol.geometry(sc,guide),"not within the neutral scalp tolerance",rows);guide.location=prior_location;bpy.context.view_layer.update()
    # Two parallel disconnected scalp sheets equidistant from declared root.
    old=sc.fate_hair_scalp;amb=mesh("AmbiguousParallelScalps",[(-.1,-.1,0),(.1,-.1,0),(.1,.1,0),(-.1,.1,0),(-.1,-.1,.002),(.1,-.1,.002),(.1,.1,.002),(-.1,.1,.002)],[],[(0,1,2,3),(4,5,6,7)]);sc.fate_hair_scalp=amb;bpy.context.view_layer.update();rejects("ambiguous spatial root",lambda:vol.geometry(sc,guide),"competing disconnected scalp",rows);sc.fate_hair_scalp=old;bpy.data.objects.remove(amb,do_unlink=True)
    blocked=mesh("SyntheticNonrootCollisionScalp",[(-.1,-.1,0),(.1,-.1,0),(.1,.1,0),(-.1,.1,0),(-.05,-.05,.03),(.05,-.05,.03),(.05,.05,.03),(-.05,.05,.03)],[],[(0,1,2,3),(4,5,6,7)])
    sc.fate_hair_scalp=blocked;bpy.context.view_layer.update();rejects("non-root scalp contact",lambda:vol.geometry(sc,guide),"Non-root lock intersects",rows);sc.fate_hair_scalp=old;bpy.data.objects.remove(blocked,do_unlink=True)
    broken=mesh("BrokenWire",[tuple(x.co)for x in guide.data.vertices],[tuple(e.vertices)for e in list(guide.data.edges)[1:]],[])
    for g in guide.vertex_groups:broken.vertex_groups.new(name=g.name).add([v.index for v in guide.data.vertices if any(x.group==g.index for x in v.groups)],1.,"REPLACE")
    broken.data.materials.append(guide.data.materials[0]);broken[vol.SOURCE]=vol.VERSION;rejects("open section edge",lambda:vol.lock_source(broken),"two neighbors per vertex",rows);bpy.data.objects.remove(broken,do_unlink=True)
    mat=guide.data.materials[0];mat["FateHairRole"]="Eye";rejects("bad role",lambda:vol.geometry(sc,guide),"HairBase/HairDetail material",rows);mat["FateHairRole"]="HairBase"
    clone=guide.copy();clone.data=guide.data.copy();sc.collection.objects.link(clone);rejects("shared per-lock paint ownership",lambda:vol.geometry(sc,guide),"distinct stable material",rows);bpy.data.objects.remove(clone,do_unlink=True)
    # Stale real preview after an artist-compatible ring edit; then exact restoration.
    co=guide.data.vertices[-1].co.copy();guide.data.vertices[-1].co.z+=.00001;guide.data.update();rejects("stale source",lambda:vol.review(sc,p),"Stale ring",rows);guide.data.vertices[-1].co=co;guide.data.update();bpy.context.view_layer.update();check(vol.review(sc,p)==proof)
    uv=p.data.uv_layers.active.data[0].uv.copy();p.data.uv_layers.active.data[0].uv.x+=.01;rejects("edited preview UV",lambda:vol.review(sc,p),"Preview was edited",rows);p.data.uv_layers.active.data[0].uv=uv
    e=next(x for x in p.data.edges if x.use_seam);e.use_seam=False;rejects("edited preview seam",lambda:vol.review(sc,p),"Preview was edited",rows);e.use_seam=True
    check(vol.review(sc,p)==proof)
    # Independent module unregister does not remove or alter original HairPlate.
    vol.unregister();check(hasattr(bpy.types.Object,"fate_hair_plate"));vol.register()
    bpy.context.preferences.filepaths.save_version=0
    blend=root/"Fate-VolumeLock-synthetic.blend";bpy.ops.wm.save_as_mainfile(filepath=str(blend.resolve()),compress=True)
    report={"kind":"synthetic_actual_blender_closed_volume_lock_create","blend_sha256":sha(blend),"canonical_hair_plate_sha256":sha(canonical/"fate_hair_plate.py"),"review":proof,"negative_cases":rows,"actual_operators":True,"art_accepted":False,"runtime_accepted":False}
    (root/"create-receipt.json").write_text(json.dumps(report,indent=2,sort_keys=True)+"\n");print("Actual closed lock create",len(rows),"negative cases",sha(blend))
elif mode=="cold":
    blend=root/"Fate-VolumeLock-synthetic.blend";receipt=json.loads((root/"create-receipt.json").read_text());before=sha(blend);check(before==receipt["blend_sha256"])
    bpy.ops.wm.open_mainfile(filepath=str(blend.resolve()),use_scripts=False);sc=bpy.context.scene
    p=next(o for o in sc.objects if o.get(vol.PREVIEW)==vol.VERSION);check(vol.review(sc,p)==receipt["review"])
    select(p);check(bpy.ops.fate_hair_volume.review()=={"FINISHED"})
    check(sha(blend)==before)
    r={"kind":"synthetic_actual_blender_closed_volume_lock_cold_reopen","blend_sha256":before,"create_receipt_sha256":sha(root/"create-receipt.json"),"exact_review_replayed":True,"source_blend_unchanged":True,"art_accepted":False,"runtime_accepted":False}
    (root/"cold-receipt.json").write_text(json.dumps(r,indent=2,sort_keys=True)+"\n");print("Actual cold lock review passed",before)
else:raise ValueError(mode)
