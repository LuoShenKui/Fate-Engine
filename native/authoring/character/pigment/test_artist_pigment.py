"""Blender integration test. Synthetic image pixels and geometry only. No real artist/reference art."""
import bpy,sys,importlib.util,json,struct,zlib,hashlib
from pathlib import Path
from mathutils import Vector
import numpy as np
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
if len(args)!=3:raise ValueError('Usage: blender -b --python test_artist_pigment.py -- STUDIO_ADDON.py TEMPLATE.blend FRESH_OUTPUT_DIR')
studio_path,template,out=Path(args[0]).resolve(),Path(args[1]).resolve(),Path(args[2]).resolve()
out.mkdir(parents=True,exist_ok=False);root=Path(__file__).resolve().parent
def load(n,p):
 spec=importlib.util.spec_from_file_location(n,p);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register();return m
studio=load('fate_studio',studio_path);pig=load('fate_pigment',root/'fate_artist_pigment.py')
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
sc=bpy.context.scene;st=sc.fate_pigment;ast=sc.fate_art_studio
# Real tagged artist-source fixtures; mock plane geometry, never art quality.
ast.template_path=str(template);assert bpy.ops.fate_art.setup()=={'FINISHED'};assert bpy.ops.fate_art.load_head_frame()=={'FINISHED'}
def obj(name,node,role,x):
 bpy.ops.mesh.primitive_plane_add(size=.10,location=(x,0,1.52),rotation=(np.pi/2,0,0))
 o=bpy.context.object;o.name=name
 mat=bpy.data.materials.new(name+'_neutral');o.data.materials.append(mat)
 ast.node_name=node;ast.role=role;ast.replace_existing=False;assert bpy.ops.fate_art.tag_mesh()=={'FINISHED'}
 return o
head=obj('MockPigmentHead','Fate_PigmentMockHead','HeadSkin',-.07)
hair=obj('MockPigmentHair','Fate_PigmentMockHair','HairBase',.07)
def activate(o):
 bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o
def reject(op,*args,expected=None):
 try:
  r=op(*args)
  assert r=={'CANCELLED'},r
 except RuntimeError as e:
  if expected:assert expected.lower() in str(e).lower(),str(e)
# Synthetic 16x16 known guide deliberately not original approved pigment.
guide=np.full((128,128,4),255,np.uint8);guide[:,:,:3]=(17,91,173)
guide_path=out/'PRIVATE_GUIDE_SYNTHETIC.png';guide_path.write_bytes(pig.png_bytes(guide,'base_color'))
ast.reference_path=str(guide_path);ast.active_view='front';assert bpy.ops.fate_art.reference()=={'FINISHED'}
# Re-encoded guide with different raw bytes and same decoded pixels.
b=guide_path.read_bytes();dup=out/'renamed-guide.png';dup.write_bytes(b[:-12]+pig.chunk(b'tEXt',b'comment\0not identical file bytes')+b[-12:])
assert hashlib.sha256(b).hexdigest()!=pig.sha_file(dup)
def prep(owner,semantic):
 activate(owner);st.semantic=semantic;st.uv_layer='UVMap';st.artist='Synthetic QA Artist';st.origin_note='Original synthetic fixture pixels';st.attested=True
prep(head,'base_color');st.import_path=str(guide_path)
reject(bpy.ops.fate_pigment.import_map,expected='guide')
prep(head,'base_color');st.import_path=str(dup)
reject(bpy.ops.fate_pigment.import_map,expected='pixels')
assert not sc.fate_pigment_entries
# Removing a known guide object does not erase its remembered private hashes.
guide_obj=bpy.data.objects['FATE_ART_REF_FRONT'];guide_im=guide_obj.data
bpy.data.objects.remove(guide_obj,do_unlink=True)
if guide_im.users==0:bpy.data.images.remove(guide_im)
prep(head,'base_color');st.import_path=str(dup);reject(bpy.ops.fate_pigment.import_map,expected='pixels')
# Attestation required even for blank canvas registration.
prep(head,'base_color');st.attested=False
reject(bpy.ops.fate_pigment.create_canvas,expected='attestation')
# Wrong semantic role cannot register hair map on head.
prep(head,'hair_band_draft');reject(bpy.ops.fate_pigment.create_canvas,expected='role')
# Base original blank canvas; simulate authored neutral input pixels without
# claiming any brush gesture, human art, external reference or generated art.
prep(head,'base_color');st.size='128';assert bpy.ops.fate_pigment.create_canvas()=={'FINISHED'}
assert not st.attested
base=sc.fate_pigment_entries[0]
def setpix(im,a):
 im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).astype(np.float32).ravel()/255.);im.update()
u,v=np.meshgrid(np.arange(128),np.arange(128))
basepix=np.empty((128,128,4),np.uint8);basepix[:,:,0]=u*2;basepix[:,:,1]=v*2;basepix[:,:,2]=np.where((u//16+v//16)%2,190,50);basepix[:,:,3]=255
# Copy known guide pixels into a registered paint canvas: explicit review
# still refuses it even after the local guide object and image are removed.
setpix(base.image,guide);st.entry_index=0;st.review_note='Synthetic attempted guide exclusion';st.review_confirm=True
reject(bpy.ops.fate_pigment.review_current,expected='pixels')
setpix(base.image,basepix);assert np.array_equal(pig.rgba(base.image),basepix)
# Review then deliberately change pixel; stale review must fail.
st.entry_index=0;st.review_note='Synthetic positive byte and UV review';st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
mut=basepix.copy();mut[1,2,1]=0;setpix(base.image,mut)
try:pig.build_export(sc);raise AssertionError('stale review should reject')
except ValueError as e:assert 'reviewed' in str(e)
setpix(base.image,basepix);st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
# External original scalar face threshold mask; no implicit channel assembly.
scalar=((u+v)//2).astype(np.uint8);mask=np.zeros((128,128,4),np.uint8);mask[:,:,:3]=scalar[:,:,None];mask[:,:,3]=255
local=out/'original-face-threshold.png';local.write_bytes(pig.png_bytes(mask,'face_threshold_draft'))
prep(head,'face_threshold_draft');st.import_path=str(local);assert bpy.ops.fate_pigment.import_map()=={'FINISHED'}
face=sc.fate_pigment_entries[1];assert np.array_equal(pig.rgba(face.image),mask)
st.entry_index=1;st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
# Raw authored ink draft. Invalid colored mask must be rejected.
bad=out/'invalid-colored-mask.png';bad.write_bytes(pig.png_bytes(basepix,'base_color'))
prep(head,'surface_ink_draft');st.import_path=str(bad)
reject(bpy.ops.fate_pigment.import_map,expected='grayscale')
ink=np.zeros((128,128,4),np.uint8);ink[:,:,3]=255
lines=(abs(v-(64+18*np.sin(u/18)))<4)|(abs(v-(25+10*np.cos(u/17)))<2)
ink[:,:,:3]=np.where(lines,255,0)[:,:,None]
inkpath=out/'original-ink-mask.png';inkpath.write_bytes(pig.png_bytes(ink,'surface_ink_draft'))
prep(head,'surface_ink_draft');st.import_path=str(inkpath);assert bpy.ops.fate_pigment.import_map()=={'FINISHED'}
st.entry_index=2;st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
# Hair band draft on proper HairBase role.
prep(hair,'hair_band_draft');st.size='128';assert bpy.ops.fate_pigment.create_canvas()=={'FINISHED'}
band=np.zeros((128,128,4),np.uint8);band[:,:,3]=255
s=np.clip(1-abs(v-(45+17*np.sin(u/24)))/9,0,1);band[:,:,:3]=np.uint8(s*255)[:,:,None];setpix(sc.fate_pigment_entries[3].image,band)
st.entry_index=3;st.review_confirm=True;assert bpy.ops.fate_pigment.review_current()=={'FINISHED'}
# Paint preview uses exact UV layer and selected map, source retains material,
# UV and vertices. No preview tags into geometry binder.
srcmat=head.data.materials[0];sourceverts=tuple(tuple(v.co) for v in head.data.vertices);uvsha,_=pig.uv_fingerprint(head,'UVMap')
st.entry_index=0;assert bpy.ops.fate_pigment.preview()=={'FINISHED'}
preview=bpy.context.active_object;assert preview.get('fate_pigment_preview') and not preview.get('fate_art_staged')
assert head.data.materials[0]==srcmat and tuple(tuple(v.co) for v in head.data.vertices)==sourceverts
assert pig.uv_fingerprint(head,'UVMap')[0]==uvsha
nodes=preview.data.materials[0].node_tree.nodes
assert nodes.active.type=='TEX_IMAGE' and nodes.active.image==base.image and next(n for n in nodes if n.type=='UVMAP').uv_map=='UVMap'
# Actual Blender Texture Paint mode entry (no synthetic brush gesture claims).
bpy.ops.object.mode_set(mode='TEXTURE_PAINT');assert preview.mode=='TEXTURE_PAINT';bpy.ops.object.mode_set(mode='OBJECT')
# Neutral geometry edit with UV intact still requires renewed visual map review.
co=head.data.vertices[0].co.copy();head.data.vertices[0].co.z+=.001
try:pig.build_export(sc);raise AssertionError('geometry change must invalidate review')
except ValueError as e:assert 'geometry changed' in str(e)
head.data.vertices[0].co=co
# UV change invalidates registered map binding even if pixels unchanged.

old=head.data.uv_layers['UVMap'].data[0].uv.copy();head.data.uv_layers['UVMap'].data[0].uv.x=.12
try:pig.build_export(sc);raise AssertionError('UV mutation must reject')
except ValueError as e:assert 'UV topology' in str(e)
head.data.uv_layers['UVMap'].data[0].uv=old
# Actual studio clean geometry export remains image-free after pigment paint.
ast.destination=str(out/'geometry-clean')
assert bpy.ops.fate_art.export_geometry()=={'FINISHED'}
with bpy.data.libraries.load(str(out/'geometry-clean/source.blend'),link=False) as (src,dst):
 assert set(src.objects)=={'MockPigmentHead','MockPigmentHair'} and not src.images,src.images
# Actual clean pigment stage, no private reference, metadata, scene or shader graph.
st.destination=str(out/'bundle');assert bpy.ops.fate_pigment.export_bundle()=={'FINISHED'}
manifest=json.loads((out/'bundle/pigment-manifest.json').read_text());assert len(manifest['maps'])==4
expected={'base_color':basepix,'face_threshold_draft':mask,'surface_ink_draft':ink,'hair_band_draft':band}
expected_files={'pigment-manifest.json'}
for r in manifest['maps']:
 p=out/'bundle'/r['path'];expected_files.add(r['path']);data=p.read_bytes();assert pig.hexsha(data)==r['sha256'];assert r['reviewed_rgba_pixel_sha256']==pig.digest_pixels(expected[r['map_semantic']])
 # Clean format: only required chunks + sRGB for base; decode unfiltered rows exactly.
 i=8;parts=[];chunks=[];w=h=typ=0
 while i<len(data):
  n=struct.unpack('>I',data[i:i+4])[0];k=data[i+4:i+8];b=data[i+8:i+8+n];chunks.append(k)
  if k==b'IHDR':w,h,bits,typ,*_=struct.unpack('>IIBBBBB',b)
  if k==b'IDAT':parts.append(b)
  i+=n+12
 assert chunks==([b'IHDR',b'sRGB',b'IDAT',b'IEND'] if typ==6 else [b'IHDR',b'IDAT',b'IEND'])
 raw=zlib.decompress(b''.join(parts));stride=w*(4 if typ==6 else 1)
 payload=np.frombuffer(b''.join(raw[j*(stride+1)+1:(j+1)*(stride+1)] for j in range(h)),np.uint8)
 wanted=expected[r['map_semantic']] if typ==6 else expected[r['map_semantic']][:,:,0]
 assert np.array_equal(payload.reshape(wanted.shape),wanted)
 assert pig.sha_file(guide_path) not in json.dumps(r) and pig.digest_pixels(guide) not in json.dumps(r)
assert expected_files=={str(x.relative_to(out/'bundle')) for x in (out/'bundle').rglob('*') if x.is_file()}
assert 'PRIVATE_GUIDE_SYNTHETIC' not in json.dumps(manifest) and str(out) not in json.dumps(manifest)
reject(bpy.ops.fate_pigment.export_bundle,expected='exists')
# Save standalone mock review scene containing only explicit reviewed maps,
# freshly loaded from clean bundle (not any source guide/graph).
# The working artist scene is never modified by production exporter; this
# factory reset is only in the isolated test process.
bpy.ops.wm.read_factory_settings(use_empty=True);sc=bpy.context.scene
sc.render.engine='CYCLES';sc.cycles.device='CPU';sc.cycles.samples=8;sc.cycles.use_denoising=False;sc.view_settings.view_transform='Standard';sc.view_settings.look='None';sc.render.dither_intensity=0
sc.world=bpy.data.worlds.new('Neutral pigment proof');sc.world.use_nodes=True;sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.025,.025,.025,1)
sc.render.resolution_x=sc.render.resolution_y=800
pos=[(-.057,0,.057),(.057,0,.057),(-.057,0,-.057),(.057,0,-.057)]
for idx,r in enumerate(manifest['maps']):
 bpy.ops.mesh.primitive_plane_add(size=.108,location=pos[idx],rotation=(np.pi/2,0,0))
 o=bpy.context.object;o.name=r['map_semantic']+'_SYNTHETIC_PROOF'
 im=bpy.data.images.load(str(out/'bundle'/r['path']));im.colorspace_settings.name='sRGB' if r['map_semantic']=='base_color' else 'Non-Color'
 # Explicitly pack only authorized synthetic output maps into portable proof.
 im.pack();im.filepath='//'+r['path']
 mat=bpy.data.materials.new(o.name);mat.use_nodes=True;nt=mat.node_tree;nt.nodes.clear()
 uv=nt.nodes.new('ShaderNodeUVMap');uv.uv_map='UVMap';t=nt.nodes.new('ShaderNodeTexImage');t.image=im;nt.links.new(uv.outputs[0],t.inputs[0]);e=nt.nodes.new('ShaderNodeEmission');nt.links.new(t.outputs['Color'],e.inputs[0]);x=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(e.outputs[0],x.inputs[0]);o.data.materials.append(mat)
camdata=bpy.data.cameras.new('Pigment reviewed mock');cam=bpy.data.objects.new('Pigment reviewed mock',camdata);sc.collection.objects.link(cam);cam.location=(0,-1,0);cam.rotation_euler=(Vector((0,0,0))-cam.location).to_track_quat('-Z','Y').to_euler();camdata.type='ORTHO';camdata.ortho_scale=.24;sc.camera=cam
assert len([i for i in bpy.data.images if i.packed_file])==4
sc.render.filepath=str(out/'actual-pigment-review.png');bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-artist-pigment-portable-proof.blend'),compress=True)
receipt={'synthetic_mock_only':True,'runtime_accepted':False,'maps':4,'tests':['direct known guide bytes rejection','renamed/re-encoded exact pixel guide rejection incl removed guide hash retention and copied guide pixels in registered canvas','explicit author attestation required','wrong role rejected','non-grayscale mask rejected','stale pixel review rejected','UV topology change invalidates registration and neutral geometry edit invalidates review','actual Texture Paint mode and active exact UV/image on independent copy','geometry staging remains exactly two original source meshes with no images','clean bundle only approved map PNGs+manifest, normalized pixel bytes exact','overwrite rejected','portable proof packs only four clean synthetic authored output maps']}
(out/'test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
