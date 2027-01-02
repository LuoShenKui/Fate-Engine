"""Independent cold measurement of a saved explicitly selected sculpt revision."""
import bpy,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import canonical,sha,need,pin,label,schema,regular,reserve_output,exclusive,ROLES
from static_inspection_sculpt_request import SCHEMA,validate
from static_inspection_sculpt_child import shape_key
from static_inspection_child import static_inventory,measure_request
import math,struct

def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==4,"explicit saved source/spec/fresh output/spec pin")
    source,spec,out=map(Path,args[:3]);sp=args[3]
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
    raw=regular(spec,8*1024*1024);need(pin(sp) and sha(raw)==sp,"exact explicit selection spec")
    r=json.loads(raw);schema(r,("schema","source_sha256","roles","skin_raw_faces","editable_raw_faces","relative_key"))
    need(raw==canonical(r) and r["schema"]=="fate.static-inspection.relative-key-selection.v1" and pin(r["source_sha256"]) and sha(regular(source,256*1024*1024))==r["source_sha256"],"exact saved chosen source")
    roles=r["roles"];need(type(roles)is list and len(roles)==3,"three explicit roles")
    names=[]
    for role,row in zip(ROLES,roles,strict=True):
        schema(row,("role","object","material"));need(row["role"]==role and label(row["object"]) and label(row["material"]),"exact source role");names.extend((row["object"],row["material"]))
    need(len(set(names))==6,"distinct source roles")
    q=r["relative_key"];schema(q,("name","weight"))
    v=q["weight"];need(label(q["name"]) and q["name"]!="Basis" and type(v) in (int,float) and math.isfinite(v) and 0<v<=1 and struct.unpack("<f",struct.pack("<f",v))[0]==v,"explicit bounded saved weight")
    for k in ("skin_raw_faces","editable_raw_faces"):
        f=r[k];need(type(f)is list and 0<len(f)<=500000 and all(type(i)is int and 0<=i<500000 for i in f) and f==sorted(set(f)),"explicit unique raw face IDs")
    need(set(r["editable_raw_faces"])<=set(r["skin_raw_faces"]),"editable subset of selected raw faces")
    reserve_output(source,spec,out)
    need(bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual pinned cold open")
    scene=static_inventory(roles);skin=scene.objects[roles[0]["object"]]
    need(len(skin.modifiers)==1 and skin.modifiers[0].type=="MULTIRES" and skin.modifiers[0].levels==2,"saved supported L2")
    need(max(r["skin_raw_faces"])<len(skin.data.polygons) and len(r["editable_raw_faces"])<len(skin.data.polygons),"actual selected and protected face inventory")
    k,key,kp=shape_key(skin,q,r["editable_raw_faces"]);posed,*_=measure_request(roles,r["skin_raw_faces"],False,_validated_shape_keys=k)
    try:
        key.value=0;bpy.context.view_layer.update();neutral,*_=measure_request(roles,r["skin_raw_faces"],False,_validated_shape_keys=k)
    finally:
        key.value=q["weight"];bpy.context.view_layer.update()
    shape_key(skin,dict(q,coordinates_sha256=kp),r["editable_raw_faces"])
    restored,*_=measure_request(roles,r["skin_raw_faces"],False,_validated_shape_keys=k)
    need(restored==posed and regular(spec,8*1024*1024)==raw and sha(regular(source,256*1024*1024))==r["source_sha256"],"actual restored source/role pins and disk unchanged")
    result=validate({"schema":SCHEMA,"source_sha256":r["source_sha256"],"neutral_roles":neutral,"posed_roles":posed,"skin_raw_faces":r["skin_raw_faces"],"editable_raw_faces":r["editable_raw_faces"],"relative_key":dict(q,coordinates_sha256=kp)})
    exclusive(out/"sculpt-request.json",canonical(result))
if __name__=="__main__":main()
