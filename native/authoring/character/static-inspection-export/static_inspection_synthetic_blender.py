"""Explicit abstract source fixture for the local cold export foundation."""
import bpy,sys,struct,zlib,json,stat
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,exclusive,validate
from static_inspection_child import measure_request
def png(color):
    def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",4,4,8,6,0,0,0))+chunk(b"sRGB",b"\0")+chunk(b"IDAT",zlib.compress((b"\0"+bytes(color)*4)*4))+chunk(b"IEND",b"")
def cube(name,origin,size):
    half=size/2
    vs=[(-half,-half,-half),(half,-half,-half),(half,half,-half),(-half,half,-half),(-half,-half,half),(half,-half,half),(half,half,half),(-half,half,half)]
    fs=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    m=bpy.data.meshes.new(name+".mesh");m.from_pydata(vs,[],fs);m.update()
    o=bpy.data.objects.new(name,m);bpy.context.scene.collection.objects.link(o);o.location=origin
    u=m.uv_layers.new(name="UV0")
    for p in m.polygons:
        p.use_smooth=True
        for k,l in enumerate(p.loop_indices):u.data[l].uv=[(.2,.2),(.8,.2),(.8,.8),(.2,.8)][k]
    u.active_render=True;return o
def mat(o,name,color,out):
    p=out/(name+".png");exclusive(p,png(color))
    im=bpy.data.images.load(str(p),check_existing=False);im.colorspace_settings.name="sRGB";im.pack()
    m=bpy.data.materials.new(name);m.use_nodes=True
    n=m.node_tree.nodes;b=next(q for q in n if q.type=="BSDF_PRINCIPLED");t=n.new("ShaderNodeTexImage");t.image=im;t.projection="FLAT";t.extension="REPEAT";t.interpolation="Linear"
    m.node_tree.links.new(t.outputs["Color"],b.inputs["Base Color"]);o.data.materials.append(m)
    return t
def refusal(f,label):
    try:f()
    except ValueError:print("EXPECTED ABSTRACT SOURCE REFUSAL",label,flush=True)
    else:raise RuntimeError("missing actual abstract source refusal: "+label)
def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==1,"explicit fresh fixture directory")
    out=Path(args[0]);need(out.is_absolute() and out.resolve()==out and not out.exists(),"fresh canonical synthetic directory")
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory background noautoexec")
    # This is the explicit isolated synthetic process, not an open artist document.
    need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.context.scene.objects,"empty actual factory scene")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private synthetic directory")
    body=cube("AbstractSkin",(0,0,0),1.0);left=cube("AbstractLeft",(0.32,-0.55,0.2),.2);right=cube("AbstractRight",(-.32,-.55,.2),.2)
    # Exactly intentional static eye-to-Skin parent; assigned local transform retained.
    left.parent=body;right.parent=body
    t=mat(body,"AbstractSkinPigment",(21,32,43,255),out);mat(left,"AbstractLeftPigment",(72,83,94,255),out);mat(right,"AbstractRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=body;body.select_set(True)
    mod=body.modifiers.new("Abstract authored L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=mod.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual abstract multires L2")
    mod.levels=2;mod.render_levels=2
    bpy.context.view_layer.update()
    specs=[{"role":r,"object":o.name,"material":o.data.materials[0].name} for r,o in zip(("Skin","LeftEye","RightEye"),(body,left,right))]
    # Actual explicit abstract raw selected faces; not inferred from geometry.
    face_ids=[1,2]
    # Negative actual sampler and unsupported parent/rig dependency. No source save yet.
    for prop,bad in (("projection","BOX"),("extension","CLIP"),("interpolation","Closest")):
        prior=getattr(t,prop);setattr(t,prop,bad)
        try:refusal(lambda:measure_request(specs,face_ids,False),prop)
        finally:setattr(t,prop,prior)
    right.parent=left
    try:refusal(lambda:measure_request(specs,face_ids,False),"foreign eye parent")
    finally:right.parent=body
    arm=bpy.data.armatures.new("AbstractForbiddenRig");o=bpy.data.objects.new("AbstractForbiddenRig",arm);bpy.context.scene.collection.objects.link(o)
    try:refusal(lambda:measure_request(specs,face_ids,False),"actual rig dependency")
    finally:bpy.data.objects.remove(o,do_unlink=True);bpy.data.armatures.remove(arm)
    bpy.context.view_layer.update()
    # Actual saved L2 source precedes exact live capture; no resave or dirty source mutation.
    source=out/"abstract.blend";bpy.context.preferences.filepaths.save_version=0
    need(not source.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)=={"FINISHED"},"actual fresh abstract source save")
    source_sha=sha(source.read_bytes());rows,_,_,_=measure_request(specs,face_ids,False)
    r=validate({"schema":SCHEMA,"source_sha256":source_sha,"roles":rows,"skin_raw_faces":face_ids})
    need(sha(source.read_bytes())==source_sha and mod.levels==2,"actual saved source unchanged after live capture")
    exclusive(out/"request.json",canonical(r));exclusive(out/"source-receipt.json",canonical({"kind":"abstract actual source and live witness; no native admission","source_sha256":source_sha,"request_sha256":sha(canonical(r)),"selected_raw_face_count":len(face_ids),"source_unchanged":True,"negative_sampler_parent_rig_actual":True,"art_accepted":False,"stageable":False}))
    print("ACTUAL ABSTRACT SOURCE LIVE WITNESS PASS",source_sha,sha(canonical(r)),flush=True)
if __name__=="__main__":main()
