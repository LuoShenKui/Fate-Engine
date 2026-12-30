"""Independent synthetic mesh, not production artwork. Run under Blender."""
import bpy
import json
import sys
from pathlib import Path

args=sys.argv[sys.argv.index("--")+1:]
if len(args) not in (1,2) or (len(args)==2 and args[1] not in ("--uv","--uv-seam")):
    raise ValueError("Expected output-dir and optional --uv or --uv-seam")
out=Path(args[0]).resolve()
out.mkdir(parents=True,exist_ok=False)
bpy.ops.wm.read_factory_settings(use_empty=True)
m=bpy.data.meshes.new("IndependentSyntheticHead")
# Two disjoint triangles. Six authored vertices unrelated to legacy head.
vertices=[(0,0,0),(.06,0,0),(0,.06,0),(.1,0,0),(.16,0,0),(.1,.06,0)]
faces=[(0,1,2),(3,4,5)]
seam=len(args)==2 and args[1]=="--uv-seam"
if seam:
    vertices.append((.06,.06,0));faces.append((1,6,2))
m.from_pydata(vertices,[],faces)
m.update()
if len(args)==2:
    uv=m.uv_layers.new(name="FateFaceFixtureUV")
    coords=[(.15,.15),(.4,.15),(.15,.4),(.55,.55),(.8,.55),(.55,.8)]
    for i,loop in enumerate(uv.data):
        loop.uv=[(.1,.6),(.35,.6),(.1,.85)][i-6] if seam and i>=6 else coords[m.loops[i].vertex_index]
o=bpy.data.objects.new("ArtistFace",m);bpy.context.scene.collection.objects.link(o)
mat=bpy.data.materials.new("IndependentArtistRoleSlot")
o.data.materials.append(mat)
o.shape_key_add(name="Basis")
for name,i,offset in (("FATE_ID_Test",1,(.002,0,0)),("Original_Blink",0,(0,.004,0)),("Original_Smile",3,(.004,0,0))):
    k=o.shape_key_add(name=name)
    for c in range(3):k.data[i].co[c]+=offset[c]
# Nonidentity source scene transform deliberately not used: recipe is
# defined in mesh-local space and determines the bind independently.
o.location=(2.,3.,4.)
bpy.ops.wm.save_as_mainfile(filepath=str(out/"source.blend"))
recipe={"version":1,"meshes":[{"source_object":"ArtistFace","export_node":"Fate_Head_Base_v01",
   "replace_existing":True,"material_role":"HeadSkin",
   "source_to_head_rest":[[0,-.5,0,.015],[.5,0,0,.08],[0,0,.5,.02],[0,0,0,1]]}],
   "expressions":{"blink":[{"node":"Fate_Head_Base_v01","authored_target":"Original_Blink"}],
                  "smile":[{"node":"Fate_Head_Base_v01","authored_target":"Original_Smile"}]}}
(out/"mapping.json").write_text(json.dumps(recipe,indent=2)+"\n")
