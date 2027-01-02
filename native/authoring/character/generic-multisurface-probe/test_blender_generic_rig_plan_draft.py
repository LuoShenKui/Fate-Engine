"""Actual existing four-owner source → selection operators → exact plan."""
import bpy,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from blender_generic_multisurface_handoff_v2 import startup
from blender_generic_multisurface_probe import actual_open
from generic_multisurface_handoff_v2 import pin,read_plan,read,canonical,private_dir,MiB,MAX_PLAN
from verify_generic_multisurface_glb import need
import blender_generic_rig_plan_draft as D

def selected(name):
    ctx=bpy.context;need(ctx.mode=="OBJECT","Actual Object Mode selection")
    for o in ctx.view_layer.objects:o.select_set(False)
    o=ctx.scene.objects[name];o.select_set(True);ctx.view_layer.objects.active=o
    return o
def bone(rig_name,name):
    rig=selected(rig_name)
    for b in rig.data.bones:b.select=False
    b=rig.data.bones[name];b.select=True;rig.data.bones.active=b
    return rig
def op(f,**kw):need(f(**kw)=={"FINISHED"},"Actual plan operator finished")
def refuses(f,reason,**kw):
    try:
        r=f(**kw)
    except RuntimeError as e:
        need(reason in str(e),"Actual expected operator refusal: "+str(e));return
    raise ValueError("Expected actual operator ERROR diagnostic, got "+str(r))
def packed(v):return json.dumps(v,separators=(",",":"))

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
    need(len(a)==6 and a[0] in ("positive","foreign"),"Explicit test fixture invocation")
    mode,blend,bs,expected,ps,out=a;blend,expected,out=map(Path,(blend,expected,out))
    private_dir(blend.parent);raw=pin(blend,bs,256*MiB);p=read_plan(expected,ps)
    need(blend.name==("artist-source.blend" if mode=="positive" else "foreign-weight-source.blend") and
         expected==blend.parent/"plan.json" and p["rig"]=={"id":"rig","object":"ArtistRig"},
         "Exact independently created abstract fixture selection")
    need(not out.exists(),"Fresh actual draft output")
    actual_open(blend);D.register();ops=bpy.ops.fate_generic_plan
    try:
        rig=p["rig"]["object"];selected(rig);op(ops.begin,rig_id=p["rig"]["id"])
        if mode=="positive":
            bone(rig,p["bones"][0]["bone"])
            refuses(ops.add_group,"Assign explicit stable IDs",root=p["bones"][0]["bone"],group_id="bad",kind="wing",member_json="[]",confirm=True)
        for b in p["bones"]:
            bone(rig,b["bone"]);op(ops.assign_bone,bone=b["bone"],stable_id=b["id"])
        by_id={v["id"]:v["bone"] for v in p["bones"]}
        if mode=="positive":
            g=p["semantic_groups"][0];root=by_id[g["root"]];bone(rig,root)
            refuses(ops.add_group,"incomplete",root=root,group_id=g["id"],kind=g["kind"],member_json=packed([g["root"]]),confirm=True)
            refuses(ops.add_surface,"Select an actual mesh",obj=rig,material="x",allowed_json="[]",owner_id="x",node_id="y",role="z",confirm=True)
        for g in p["semantic_groups"]:
            root=by_id[g["root"]];bone(rig,root)
            op(ops.add_group,root=root,group_id=g["id"],kind=g["kind"],member_json=packed(g["bones"]),confirm=True)
        for s in p["surfaces"]:
            selected(s["object"])
            args=dict(obj=s["object"],material=s["material"],allowed_json=packed(s["allowed_bones"]),owner_id=s["id"],
                      node_id=s["node_id"],role=s["role"],exclusive=s["exclusive_bone"] or "",confirm=True)
            if mode=="foreign" and s["role"]=="Skin":
                refuses(ops.add_surface,"Actual owner/material/allowed domain preview changed",**args)
                need(not out.exists(),"Foreign weight source produced no plan")
                print("ACTUAL GENERIC PLAN FOREIGN WEIGHT REFUSED");break
            op(ops.add_surface,**args)
        else:
            need(mode=="positive","Expected actual foreign surface rejection")
            op(ops.save_draft,destination=str(out),confirm=True)
            need(read(out/"plan.json",MAX_PLAN)==canonical(p),"Actual selected plan bytes equal independent expected plan")
            print("ACTUAL GENERIC RIG SELECTION PLAN IDENTICAL")
        need(pin(blend,bs,256*MiB)==raw,"Exact original editable source unchanged")
    finally:D.unregister()
if __name__=="__main__":main()
