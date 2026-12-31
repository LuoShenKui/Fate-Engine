"""Actual neutral clay camera matched H01 only vs H01+H02 DCC diagnostic."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
from mathutils import Vector
src,proof,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(proof.read_text());before=sha(src);assert before==r['blend_sha256']
assert all('preview'in x for x in r['locks'].values())
bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False);s=bpy.context.scene
body=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];lock={k:s.objects[x['preview']]for k,x in r['locks'].items()}
# Render-only neutral clay (no saved changes). Skin not recolored as anime.
def diffuse(name,rgb):
 mat=bpy.data.materials.new(name);mat.use_nodes=True;n=mat.node_tree.nodes;n.clear();d=n.new('ShaderNodeBsdfDiffuse');d.inputs['Color'].default_value=(*rgb,1);o=n.new('ShaderNodeOutputMaterial');mat.node_tree.links.new(d.outputs[0],o.inputs['Surface']);return mat
body.data.materials.clear();body.data.materials.append(diffuse('SkinClayDiagnostic',(.47,.42,.38)))
for o in lock.values():o.data.materials.clear();o.data.materials.append(diffuse('HairClayDiagnostic',(.12,.095,.075)))
s.render.engine='CYCLES';s.cycles.device='CPU';s.cycles.samples=8;s.cycles.use_denoising=False;s.cycles.max_bounces=4
s.render.threads_mode='FIXED';s.render.threads=1;s.render.resolution_x=s.render.resolution_y=420;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG';s.render.film_transparent=False
s.view_settings.view_transform='Standard';s.view_settings.look='None';s.view_settings.exposure=0.;s.view_settings.gamma=1.
s.world=bpy.data.worlds.new('NeutralClayWorld');s.world.use_nodes=True;s.world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.24,.24,.24,1);s.world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.55
for name,loc,energy,size in [('soft-key',(-.55,-.80,2.0),42,.7),('rim',(.35,.40,1.90),35,.45)]:
 data=bpy.data.lights.new(name,'AREA');data.energy=energy;data.shape='DISK';data.size=size
 ob=bpy.data.objects.new(name,data);s.collection.objects.link(ob);ob.location=loc;ob.rotation_euler=(Vector((0,-.03,1.53))-ob.location).to_track_quat('-Z','Y').to_euler()
frames=[]
for view in ('front','quarter','profile'):
 cam=s.objects['Fate_Adult_Anatomy_'+view];s.camera=cam
 for variant,visible in (('H01-only',False),('H01-H02',True)):
  lock['H02'].hide_render=not visible;lock['H01'].hide_render=False
  p=out/f'{variant}-{view}.png';s.render.filepath=str(p);bpy.ops.render.render(write_still=True)
  with open(p,'rb')as f:h=f.read(24)
  assert h[:8]==b'\x89PNG\r\n\x1a\n'and struct.unpack('>II',h[16:24])==(420,420)
  frames.append(dict(view=view,variant=variant,sha256=sha(p),camera_matrix=[list(x)for x in cam.matrix_world],ortho_scale=cam.data.ortho_scale))
assert sha(src)==before
assert all(frames[i]['camera_matrix']==frames[i+1]['camera_matrix']and frames[i]['ortho_scale']==frames[i+1]['ortho_scale']for i in range(0,len(frames),2))
(out/'receipt.json').write_text(json.dumps(dict(source_sha256=before,source_unchanged=True,strict_source_gate_pass=r['strict_two_volume_source_pass'],actual_engine='Blender Cycles CPU, 8spp',actual_frames=frames,same_camera_per_pair=True,art_accepted=False,runtime_accepted=False),indent=2)+'\n')
