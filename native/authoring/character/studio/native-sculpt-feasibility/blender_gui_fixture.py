"""Actual native GUI stroke feasibility, not character modeling.
Only creates one neutral sphere; no scripted coordinate deformation.
Actual pointer events and Ctrl-Z/redo originate outside Blender via XTest.
"""
import bpy,sys,json,hashlib,math,traceback
from pathlib import Path
from mathutils import Quaternion,Vector
from bpy_extras.view3d_utils import location_3d_to_region_2d
D=Path(sys.argv[sys.argv.index("--")+1]);NAME="NativeStrokeSyntheticSphere"
def write(name,value):
    (D/(name+".tmp")).write_text(json.dumps(value,indent=2))
    (D/(name+".tmp")).replace(D/(name+".json"))
def rows(o):
    return [[float(x) for x in v.co] for v in o.data.vertices]
def topo(o):
    return [list(p.vertices) for p in o.data.polygons]
def digest(x):
    return hashlib.sha256(json.dumps(x,separators=(",",":")).encode()).hexdigest()
def state(stage):
    o=bpy.data.objects.get(NAME)
    if not o:raise RuntimeError("Actual synthetic mesh missing")
    pts=rows(o);base=json.loads((D/"baseline-rows.json").read_text())
    assert len(pts)==len(base)
    dist=[(Vector(a)-Vector(b)).length for a,b in zip(pts,base)]
    s={"stage":stage,"mode":o.mode,"vertices":len(pts),"polygons":len(o.data.polygons),"point_sha256":digest(pts),"topology_sha256":digest(topo(o)),"changed_vertices":sum(v>1e-7 for v in dist),"max_displacement":max(dist),"actual_active_brush":bpy.context.tool_settings.sculpt.brush.name if bpy.context.tool_settings.sculpt.brush else None}
    write(stage,s);return s
def region():
    w=bpy.context.window_manager.windows[0]
    a=max((a for a in w.screen.areas if a.type=="VIEW_3D"),key=lambda a:a.width*a.height)
    r=next(r for r in a.regions if r.type=="WINDOW")
    return w,a,r
def setup():
    try:
        w,a,r=region()
        with bpy.context.temp_override(window=w,area=a,region=r):
            # Only the neutral fixture sphere is generated. No art or face source.
            bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
            bpy.ops.mesh.primitive_uv_sphere_add(segments=96,ring_count=64,radius=1)
            o=bpy.context.object;o.name=NAME
            for p in o.data.polygons:p.use_smooth=True
            o.data.use_mirror_x=False
            v=a.spaces.active;v.region_3d.view_rotation=Quaternion((1,0,0),math.pi/2)
            v.region_3d.view_location=(0,0,0);v.region_3d.view_distance=4.7;v.region_3d.view_perspective="ORTHO"
            v.shading.type="SOLID";v.shading.light="STUDIO";v.overlay.show_overlays=False
            # Blender 4.3 stock Debian may not ship Essentials assets. Actual
            # local Brush datablock and native Brush activation are allowed;
            # no fallback mesh deformation if unavailable.
            bpy.ops.object.mode_set(mode="SCULPT")
            sc=bpy.context.tool_settings.sculpt
            if sc.brush is None:
                b=bpy.data.brushes.new("Fate Synthetic Draw Brush",mode="SCULPT")
                b.sculpt_tool="DRAW";b.asset_mark()
                try:sc.brush=b
                except (AttributeError,RuntimeError):
                    bpy.ops.brush.asset_activate(asset_library_type="LOCAL",relative_asset_identifier="Brush/"+b.name)
            b=sc.brush
            if b is None:raise RuntimeError("No actual active native sculpt brush")
            b.sculpt_tool="DRAW";b.strength=.65;b.size=48
            # Do not set any vertex coordinate: only shape from physical stroke.
            write("baseline-rows",rows(o))
            write("before",state("before"))
            # Let the actual GUI redraw projection matrices before requesting
            # root-relative pointer coordinates.
        bpy.app.timers.register(prepare_ready,first_interval=1.0)
    except BaseException:
        write("failure",{"phase":"setup","error":traceback.format_exc()})
    return None
def prepare_ready():
    try:
        w,a,r=region();v=a.spaces.active;o=bpy.data.objects[NAME]
        b=bpy.context.tool_settings.sculpt.brush
        coords=[]
        for x in (-.36,-.18,0,.18,.36):
            q=location_3d_to_region_2d(r,v.region_3d,Vector((x,-math.sqrt(1-x*x),0)))
            if q is None or not (0<q.x<r.width and 0<q.y<r.height):raise RuntimeError("No visible projected native brush stroke path")
            coords.append([int(r.x+q.x),int(w.height-1-r.y-q.y)])
        write("ready",{"window_width":w.width,"window_height":w.height,"region":[r.x,r.y,r.width,r.height],"actual_mode":o.mode,"actual_brush":b.name,"actual_brush_type":b.sculpt_tool,"vertices":len(o.data.vertices),"local_top_left_path":coords})
        bpy.app.timers.register(poll,first_interval=.25)
    except BaseException:
        write("failure",{"phase":"projection","error":traceback.format_exc()})
    return None
def poll():
    try:
        p=D/"request.json"
        if not p.exists():return .25
        stage=json.loads(p.read_text())["stage"];p.unlink()
        if stage in ("after","undo","redo"):
            state(stage)
        elif stage=="save":
            w,a,r=region()
            with bpy.context.temp_override(window=w,area=a,region=r):
                bpy.ops.object.mode_set(mode="OBJECT")
                s=state("saved")
                bpy.context.preferences.filepaths.save_version=0
                bpy.ops.wm.save_as_mainfile(filepath=str(D/"Fate-Native-Sculpt-Stroke-Synthetic.blend"))
                write("save-complete",s)
        elif stage=="quit":
            bpy.ops.wm.quit_blender();return None
        else:raise RuntimeError("Unexpected request")
    except BaseException:
        write("failure",{"phase":"poll","error":traceback.format_exc()});return None
    return .25
bpy.app.timers.register(setup,first_interval=2.0)
