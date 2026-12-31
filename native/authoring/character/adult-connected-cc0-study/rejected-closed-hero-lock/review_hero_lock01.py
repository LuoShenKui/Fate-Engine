"""Actual neutral same source 4-angle DCC review, single lock not hairstyle."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,proof,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(proof.read_text());before=sha(source);assert before==r['blend_sha256'] and r.get('preview')
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
preview=s.objects[r['preview']];preview.hide_render=False
s.render.engine='BLENDER_WORKBENCH';s.render.resolution_x=s.render.resolution_y=600;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG'
sh=s.display.shading;sh.light='STUDIO';sh.color_type='TEXTURE';sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False
s.display.render_aa='8';sh.background_type='WORLD'
if not s.world:s.world=bpy.data.worlds.new('NeutralWorld')
s.world.color=(.18,.18,.18);s.view_settings.view_transform='Standard';s.view_settings.look='None';s.view_settings.exposure=0.;s.view_settings.gamma=1.
frames=[]
for v in ('front','quarter','profile','rear'):
 c=s.objects['Fate_Adult_Anatomy_'+v];s.camera=c;path=out/f'{v}.png';s.render.filepath=str(path);bpy.ops.render.render(write_still=True)
 with path.open('rb')as f:h=f.read(24)
 assert h[:8]==b'\x89PNG\r\n\x1a\n'and struct.unpack('>II',h[16:24])==(600,600)
 frames.append(dict(view=v,sha256=sha(path),camera_matrix=[list(x)for x in c.matrix_world],ortho_scale=c.data.ortho_scale))
assert before==sha(source)
(out/'receipt.json').write_text(json.dumps(dict(source_sha256=before,source_unchanged=True,actual_workbench_texture_mode='TEXTURE',actual_frames=frames,strict_source_gate_pass=r['strict_source_gate_pass'],single_lock_only=True,art_accepted=False,runtime_accepted=False),indent=2)+'\n')
