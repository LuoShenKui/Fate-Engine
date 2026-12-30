"""Standalone explicitly reviewed pigment staging; no signed runtime material generation.
Blender 4.3 + bundled NumPy. Installs a Fate Pigment sidebar for artist-owned
base color and semantic DRAFT mask work. Reference image empties are excluded.
"""
bl_info={"name":"Fate Artist Pigment","author":"Fate Engine technical art","version":(0,1,0),"blender":(4,3,0),"location":"3D View > Sidebar > Fate Pigment","category":"Paint"}
import bpy, math, json, hashlib, struct, zlib, uuid, datetime, os, tempfile, re
from pathlib import Path
from mathutils import Vector
import numpy as np
from bpy.props import StringProperty,EnumProperty,IntProperty,BoolProperty,PointerProperty,CollectionProperty
from bpy.types import Operator,Panel,PropertyGroup
SEMANTICS=[
 ('base_color','Base color (sRGB)','Original artist albedo, flat preview'),
 ('face_threshold_draft','Face threshold draft (linear)','Raw scalar authoring map; not signed directional face field'),
 ('face_protection_draft','Face protection draft (linear)','Raw scalar protection; not signed face field'),
 ('face_painted_shadow_draft','Face painted shadow draft (linear)','Raw scalar painted-shadow component'),
 ('hair_band_draft','Hair highlight band draft (linear)','Raw scalar authoring band; not runtime hair profile'),
 ('surface_ink_draft','Surface ink draft (linear)','Raw scalar ink paint; NOT runtime unsigned-distance field')]
ROLE_SET={'HeadSkin','EyeSurface','EyeInk','Brow','MouthInk','HairBase','HairDetail'}
SPECS={x[0] for x in SEMANTICS};PNG_MAGIC=b'\x89PNG\r\n\x1a\n'
def need(cond,msg):
 if not cond:raise ValueError(msg)
def hexsha(b):return hashlib.sha256(b).hexdigest()
def now():return datetime.datetime.now(datetime.timezone.utc).isoformat()
def colors(semantic):return 'sRGB' if semantic=='base_color' else 'Non-Color'
def allowed(role,semantic):
 return role in ROLE_SET and semantic in SPECS and (
 semantic in ('base_color','surface_ink_draft') or semantic.startswith('face_') and role=='HeadSkin' or semantic=='hair_band_draft' and role in ('HairBase','HairDetail'))
def safe_label(x):
 need(isinstance(x,str) and 1<=len(x.strip())<=96 and not any(ord(c)<32 for c in x),'Artist author label required (1–96 characters)')
 # This field is exported: avoid absolute paths/email-like identifiers by accident.
 need(not any(q in x.strip() for q in ('/','\\','@')),'Use a public-safe artist label, not a path or email')
 return x.strip()
def safe_note(x):
 x=x.strip();need(1<=len(x)<=240 and not any(ord(c)<32 for c in x),'Review/origin note required (1–240 characters)')
 need(not any(q in x for q in ('/','\\','@','http:','https:')),'Review/origin note must be public-safe, not private paths/links')
 return x
def sha_file(path):
 p=Path(path);need(p.is_file(),'Map file missing')
 need(p.stat().st_size<=32*1024*1024,'File larger than staging limit')
 return hexsha(p.read_bytes())
def validate_png(path,semantic):
 p=Path(path);need(p.is_file() and p.suffix.lower()=='.png','Choose a local 8-bit PNG file')
 need(p.stat().st_size<=32*1024*1024,'PNG file over 32 MiB limit')
 with p.open('rb') as f:hdr=f.read(33)
 need(len(hdr)==33 and hdr[:8]==PNG_MAGIC and hdr[12:16]==b'IHDR' and struct.unpack('>I',hdr[8:12])[0]==13,'Invalid PNG header')
 w,h,depth,typ,comp,flt,interlace=struct.unpack('>IIBBBBB',hdr[16:29])
 limit=2048 if semantic=='base_color' else 1024
 need(1<=w<=limit and 1<=h<=limit and depth==8 and typ in (0,2,4,6) and comp==0 and flt==0 and interlace==0,'PNG must be noninterlaced 8-bit RGB(A) or grayscale, within map size limit')
 return w,h
def rgba(im,limit=2048):
 need(im is not None and im.source in ('FILE','GENERATED') and not im.is_float,'Only 8-bit local file/generated images; no float, sequences, movie or UDIM')
 w,h=map(int,im.size);need(1<=w<=limit and 1<=h<=limit,'Image dimensions invalid or over limit')
 a=np.empty(w*h*4,np.float32);im.pixels.foreach_get(a)
 need(a.size==w*h*4 and np.isfinite(a).all(),'Image pixels missing or non-finite')
 # Blender byte images expose normalized stored channel bytes bottom-up.
 # Reverse rows and round to original encoded channel bytes; never save_render.
 return np.ascontiguousarray(np.rint(np.clip(a,0.,1.)*255.).astype(np.uint8).reshape(h,w,4)[::-1])
def digest_pixels(a):
 h,w,c=a.shape;return hexsha(struct.pack('>II',w,h)+a.tobytes())
def chunk(kind,data):
 return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
def png_bytes(a,semantic):
 h,w,c=a.shape
 need(c==4,'Internal image must have RGBA channels')
 if semantic!='base_color':
  # Scalar maps are linear grayscale and opaque; no ambiguous alpha/channel selection.
  need(np.array_equal(a[:,:,0],a[:,:,1]) and np.array_equal(a[:,:,0],a[:,:,2]) and np.all(a[:,:,3]==255),'Mask must be opaque scalar grayscale (R=G=B, A=255)')
  rows=a[:,:,0];typ=0;tag=b''
 else:
  rows=a;typ=6;tag=chunk(b'sRGB',b'\x00')
 # Deliberately reconstruct only pixels and required PNG chunks. No comments,
 # ICC profiles, EXIF, path data, reference metadata or scene view transforms.
 raw=b''.join(b'\0'+np.ascontiguousarray(r).tobytes() for r in rows)
 return PNG_MAGIC+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,typ,0,0,0))+tag+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')
def uv_fingerprint(obj,name):
 need(obj and obj.type=='MESH' and obj.data,'Select artist mesh')
 uv=obj.data.uv_layers.get(name);need(uv is not None,'Exact named UV layer missing: '+name)
 need(len(uv.data)==len(obj.data.loops)>0,'UV loop coverage missing')
 # Record exact source topology and loop UV mapping, not just image dimensions.
 # Finite 0..1 UV chart only in v1; seams/overlap intentionally allowed.
 h=hashlib.sha256();h.update(struct.pack('>III',len(obj.data.vertices),len(obj.data.loops),len(obj.data.polygons)))
 coords=np.empty((len(uv.data),2),np.float32)
 for i,l in enumerate(obj.data.loops):
  x,y=uv.data[i].uv;coords[i]=(x,y)
  h.update(struct.pack('>Iff',l.vertex_index,x,y))
 need(np.isfinite(coords).all() and float(coords.min())>=-1e-6 and float(coords.max())<=1.000001,'Use finite UVs in [0,1]; no tiled/UDIM maps in v1')
 for p in obj.data.polygons:h.update(struct.pack('>III',p.loop_start,p.loop_total,p.material_index))
 return h.hexdigest(),{'vertices':len(obj.data.vertices),'loops':len(obj.data.loops),'polygons':len(obj.data.polygons),'uv_min':coords.min(axis=0).tolist(),'uv_max':coords.max(axis=0).tolist(),'uv_layer_index':list(obj.data.uv_layers).index(uv),'active_render_uv':bool(uv.active_render)}
def neutral_geometry_sha(obj):
 h=hashlib.sha256();h.update(struct.pack('>I',len(obj.data.vertices)))
 for v in obj.data.vertices:
  xyz=tuple(v.co);need(all(math.isfinite(q) for q in xyz),'Non-finite source geometry')
  h.update(struct.pack('>fff',*xyz))
 # This digest intentionally tracks exact editable neutral mesh coordinates,
 # not future dynamic expression/skin/animation appearance.
 return h.hexdigest()
def image_file(im):
 if im is None or im.source!='FILE' or not im.filepath:return None
 try:
  p=Path(bpy.path.abspath(im.filepath,library=im.library)).expanduser()
  return p.resolve() if p.is_file() else None
 except Exception:return None
def guide_registry(scene):
 # Exact known local guide identities, raw bytes and decoded pixel bytes.
 # Use ALL image empties (including guides not created by studio).
 # Only digests live in private working .blend; none are exported.
 prior=json.loads(scene.get('fate_pigment_known_guide_hashes','{"file":[],"pixels":[]}'))
 filehash=set(prior.get('file',[]));pixelhash=set(prior.get('pixels',[]));ids=set()
 for o in bpy.data.objects:
  if o.type=='EMPTY' and o.empty_display_type=='IMAGE' and o.data:
   im=o.data;ids.add(im.as_pointer())
   im['fate_private_guide']=True
 for im in bpy.data.images:
  if not im.get('fate_private_guide'):continue
  ids.add(im.as_pointer())
  try:
   p=image_file(im)
   if p is not None:filehash.add(sha_file(p))
   if im.packed_file:filehash.add(hexsha(bytes(im.packed_file.data)))
  except (ValueError, OSError):pass
  try:pixelhash.add(digest_pixels(rgba(im,4096)))
  except (ValueError, RuntimeError):pass
 scene['fate_pigment_known_guide_hashes']=json.dumps({'file':sorted(filehash),'pixels':sorted(pixelhash)})
 return ids,filehash,pixelhash
def guide_reject(im,a,scene,origin_file_hash=''):
 ids,files,pixels=guide_registry(scene)
 need(im.as_pointer() not in ids and not im.get('fate_private_guide'),'Reference/guide image datablock is not an authored map')
 p=image_file(im)
 raw=sha_file(p) if p is not None else ''
 need(not any(x and x in files for x in (raw,origin_file_hash)),'Image bytes match a known local private guide')
 need(digest_pixels(a) not in pixels,'Decoded image pixels match a known local private guide')
def owner_info(obj,uv_name,semantic):
 need(obj is not None and obj.type=='MESH' and not obj.get('fate_pigment_preview') and obj.get('fate_art_staged'),'Select an artist source mesh with existing Fate stable role tag')
 role=obj.get('fate_art_material_role','');node=obj.get('fate_art_export_node','')
 need(isinstance(node,str) and re.fullmatch(r'Fate_[A-Za-z0-9_.-]{1,58}',node),'Use a portable exact Fate_ export node (ASCII letters/digits/._-)')
 need(allowed(role,semantic),'Map semantic is not allowed for this stable material role')
 digest,stats=uv_fingerprint(obj,uv_name)
 return node,role,digest,stats
def selection(st,scene):
 e=scene.fate_pigment_entries
 need(0<=st.entry_index<len(e),'Choose an explicit registered map index')
 return e[st.entry_index]
class FATE_PigmentEntry(PropertyGroup):
 image:PointerProperty(type=bpy.types.Image)
 owner:PointerProperty(type=bpy.types.Object)
 node:StringProperty()
 role:StringProperty()
 semantic:StringProperty()
 uv_layer:StringProperty()
 uv_sha:StringProperty()
 artist:StringProperty()
 origin:StringProperty()
 origin_note:StringProperty()
 origin_file_sha:StringProperty()
 origin_pixel_sha:StringProperty()
 created_utc:StringProperty()
 reviewed_sha:StringProperty()
 reviewed_geometry_sha:StringProperty()
 review_note:StringProperty()
 reviewed_utc:StringProperty()
class FATE_PigmentSettings(PropertyGroup):
 semantic:EnumProperty(name='Draft map semantic',items=SEMANTICS,default='base_color')
 uv_layer:StringProperty(name='Exact source UV layer',default='UVMap')
 artist:StringProperty(name='Public-safe artist label')
 origin_note:StringProperty(name='Original art provenance note')
 import_path:StringProperty(name='Local authored PNG',subtype='FILE_PATH')
 size:EnumProperty(name='New canvas size',items=[(str(x),str(x)+' × '+str(x),'') for x in (128,256,512,1024,2048)],default='512')
 attested:BoolProperty(name='I authored / have approved rights to these map pixels',default=False)
 entry_index:IntProperty(name='Explicit map index',default=0,min=0)
 review_note:StringProperty(name='Public-safe review note')
 review_confirm:BoolProperty(name='I reviewed current map pixels and UV alignment',default=False)
 destination:StringProperty(name='Fresh pigment output directory',subtype='DIR_PATH')
def append_entry(ctx,img,origin,origin_sha):
 sc=ctx.scene;st=sc.fate_pigment;obj=ctx.active_object
 need(st.attested,'Explicit original/approved-rights attestation required for this map')
 artist=safe_label(st.artist);note=safe_note(st.origin_note)
 node,role,uvsha,_=owner_info(obj,st.uv_layer,st.semantic)
 need(not any(e.node==node and e.semantic==st.semantic for e in sc.fate_pigment_entries),'This node/semantic is already registered; choose a different semantic or clear entry deliberately')
 limit=2048 if st.semantic=='base_color' else 1024
 need(img.colorspace_settings.name==colors(st.semantic),'Explicit image colorspace mismatches semantic')
 a=rgba(img,limit);guide_reject(img,a,sc,origin_sha)
 png_bytes(a,st.semantic) # validates masks without writing anything
 entry=sc.fate_pigment_entries.add();entry.image=img;entry.owner=obj;entry.node=node;entry.role=role;entry.semantic=st.semantic;entry.uv_layer=st.uv_layer
 entry.uv_sha=uvsha;entry.artist=artist;entry.origin=origin;entry.origin_note=note;entry.origin_file_sha=origin_sha
 entry.origin_pixel_sha=digest_pixels(a);entry.created_utc=now();st.entry_index=len(sc.fate_pigment_entries)-1
 # Require fresh explicit author attestation for each registration.
 st.attested=False;return entry
def validate_entry(sc,e,reviewed=True):
 need(e.image and e.owner,'Map or owning source missing')
 node,role,uvsha,stats=owner_info(e.owner,e.uv_layer,e.semantic)
 need(node==e.node and role==e.role and uvsha==e.uv_sha,'Source UV topology/role/node changed; re-register or restore approved mapping')
 img=e.image;need(img.colorspace_settings.name==colors(e.semantic),'Declared colorspace changed; current map invalid')
 a=rgba(img,2048 if e.semantic=='base_color' else 1024)
 guide_reject(img,a,sc,e.origin_file_sha)
 clean=png_bytes(a,e.semantic);ph=digest_pixels(a)
 if reviewed:
  need(e.reviewed_sha and e.reviewed_sha==ph,'Current pixels have not been explicitly reviewed, or changed since review')
  need(e.reviewed_geometry_sha==neutral_geometry_sha(e.owner),'Neutral source geometry changed after review; review current alignment again')
 return a,clean,ph,stats
class _Op:
 def fail(self,e):self.report({'ERROR'},str(e));return {'CANCELLED'}
class FATE_OT_pigment_canvas(_Op,Operator):
 bl_idname='fate_pigment.create_canvas';bl_label='Create original blank paint canvas';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  im=None
  try:
   st=ctx.scene.fate_pigment
   node,role,uvsha,_=owner_info(ctx.active_object,st.uv_layer,st.semantic)
   size=int(st.size);need(size<=(2048 if st.semantic=='base_color' else 1024),'Canvas over semantic size limit')
   im=bpy.data.images.new(node+'_'+st.semantic,width=size,height=size,alpha=True,float_buffer=False)
   im.colorspace_settings.name=colors(st.semantic)
   im.generated_color=(.5,.5,.5,1) if st.semantic=='base_color' else (0,0,0,1)
   append_entry(ctx,im,'original_blank_blender_canvas','')
   self.report({'INFO'},'Original blank image registered; create paint preview and author pixels, then review explicitly.')
   return {'FINISHED'}
  except Exception as e:
   if im is not None and im.users==0:bpy.data.images.remove(im)
   return self.fail(e)
class FATE_OT_pigment_import(_Op,Operator):
 bl_idname='fate_pigment.import_map';bl_label='Register original local PNG (explicit attestation)';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  im=None
  try:
   st=ctx.scene.fate_pigment;p=Path(bpy.path.abspath(st.import_path)).expanduser()
   validate_png(p,st.semantic);origin_sha=sha_file(p)
   _,files,_=guide_registry(ctx.scene)
   need(origin_sha not in files,'PNG bytes match a known private guide')
   # Load a distinct datablock; don't mutate guide/artist image colorspace.
   im=bpy.data.images.load(str(p.resolve()),check_existing=False);im.colorspace_settings.name=colors(st.semantic)
   append_entry(ctx,im,'artist_declared_original_local_png',origin_sha)
   return {'FINISHED'}
  except Exception as e:
   if im is not None and im.users==0:bpy.data.images.remove(im)
   return self.fail(e)
class FATE_OT_pigment_review(_Op,Operator):
 bl_idname='fate_pigment.review_current';bl_label='Approve current authored pixels and alignment';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   sc=ctx.scene;st=sc.fate_pigment;e=selection(st,sc)
   need(st.review_confirm,'Explicit current-map review confirmation required')
   note=safe_note(st.review_note);a,clean,ph,stats=validate_entry(sc,e,reviewed=False)
   e.reviewed_sha=ph;e.reviewed_geometry_sha=neutral_geometry_sha(e.owner);e.review_note=note;e.reviewed_utc=now();st.review_confirm=False
   self.report({'INFO'},'Current pixel digest approved for artist staging; edits require renewed review.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
def preview_copy(sc,e,offset=True):
 a,clean,ph,stats=validate_entry(sc,e,reviewed=False)
 src=e.owner;data=src.data.copy()
 o=bpy.data.objects.new(e.node+'_'+e.semantic+'_PaintPreview',data)
 col=bpy.data.collections.get('FATE_PIGMENT_PREVIEW')
 if col is None:
  col=bpy.data.collections.new('FATE_PIGMENT_PREVIEW');sc.collection.children.link(col)
 elif col.name not in sc.collection.children:sc.collection.children.link(col)
 col.objects.link(o);o.matrix_world=src.matrix_world.copy()
 if offset:
  pts=[src.matrix_world@Vector(p) for p in src.bound_box];span=max(p.x for p in pts)-min(p.x for p in pts);o.location.x+=max(.04,span+.03)
 o['fate_pigment_preview']=True;o['fate_art_staged']=False;o['fate_pigment_semantic']=e.semantic
 data.materials.clear();mat=bpy.data.materials.new(e.node+'_'+e.semantic+'_FlatPaint');mat.use_nodes=True;nt=mat.node_tree;nt.nodes.clear()
 uv=nt.nodes.new('ShaderNodeUVMap');uv.uv_map=e.uv_layer
 t=nt.nodes.new('ShaderNodeTexImage');t.image=e.image;t.interpolation='Linear';t.extension='CLIP';nt.links.new(uv.outputs[0],t.inputs[0])
 emit=nt.nodes.new('ShaderNodeEmission');nt.links.new(t.outputs['Color'],emit.inputs['Color'])
 out=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(emit.outputs[0],out.inputs['Surface']);nt.nodes.active=t
 for n in nt.nodes:n.select=(n==t)
 data.materials.append(mat)
 for p in data.polygons:p.material_index=0
 data.uv_layers.active=data.uv_layers.get(e.uv_layer)
 return o
class FATE_OT_pigment_preview(_Op,Operator):
 bl_idname='fate_pigment.preview';bl_label='Create side-by-side Texture Paint preview copy';bl_options={'REGISTER','UNDO'}
 def execute(self,ctx):
  try:
   e=selection(ctx.scene.fate_pigment,ctx.scene);o=preview_copy(ctx.scene,e)
   bpy.ops.object.select_all(action='DESELECT');o.select_set(True);ctx.view_layer.objects.active=o
   self.report({'INFO'},'Original source unchanged. Preview is not staged geometry. Use native Texture Paint on active image.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pigment_remove(_Op,Operator):
 bl_idname='fate_pigment.remove_entry';bl_label='Remove selected map registration (keep image)'
 def execute(self,ctx):
  try:
   sc=ctx.scene;st=sc.fate_pigment;selection(st,sc)
   sc.fate_pigment_entries.remove(st.entry_index);st.entry_index=max(0,min(st.entry_index,len(sc.fate_pigment_entries)-1))
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
def build_export(scene):
 entries=list(scene.fate_pigment_entries);need(entries,'No explicit reviewed maps registered')
 seen=set();records=[];blobs={}
 for e in sorted(entries,key=lambda x:(x.node,x.semantic)):
  key=(e.node,e.semantic);need(key not in seen,'Duplicate node/semantic registered');seen.add(key)
  a,clean,ph,stats=validate_entry(scene,e,reviewed=True)
  h,w,_=a.shape;filename='maps/'+e.node+'__'+e.semantic+'.png';blobs[filename]=clean
  records.append({'source_object':e.owner.name,'export_node':e.node,'material_role':e.role,'uv_layer':e.uv_layer,'uv_topology_sha256':e.uv_sha,'uv_stats':stats,'reviewed_neutral_geometry_sha256':e.reviewed_geometry_sha,'map_semantic':e.semantic,'colorspace':'sRGB' if e.semantic=='base_color' else 'linear','channels':'RGBA8' if e.semantic=='base_color' else 'scalar Gray8 opaque','width':w,'height':h,'path':filename,'sha256':hexsha(clean),'reviewed_rgba_pixel_sha256':ph,'origin':e.origin,'origin_file_sha256':e.origin_file_sha or None,'origin_rgba_pixel_sha256':e.origin_pixel_sha,'artist_label':e.artist,'origin_note':e.origin_note,'created_utc':e.created_utc,'review_note':e.review_note,'reviewed_utc':e.reviewed_utc})
 manifest={'version':1,'kind':'artist_pigment_draft_bundle','signed_runtime_materials':False,'runtime_accepted':False,'artist_attestation_scope':'Artist explicitly attested original/approved rights; tool blocks known guide identity, exact byte file and decoded pixel matches, not a copyright detector or transformed-derivative detector. Review confirms current map pixels/UV alignment, not overall character appearance.','geometry_bridge_unchanged':True,'uv_contract':'Named finite source UV layer [0,1]; fingerprint exact source vertex/loop/polygon indices and float UVs. Future verified binder must translate to UV0 and signed material semantics; no implicit UV0 conversion.','semantic_contract':'Base color is sRGB RGBA. Raw scalar masks are linear draft author maps. Face threshold/protection/painted-shadow require separate signed channel assembly. Hair band needs signed profile mapping. Surface ink raw mask is not a signed distance field.','maps':records}
 return manifest,blobs
class FATE_OT_pigment_export(_Op,Operator):
 bl_idname='fate_pigment.export_bundle';bl_label='Export only explicitly reviewed pigment draft bundle'
 def execute(self,ctx):
  try:
   st=ctx.scene.fate_pigment;need(st.destination.strip(),'Choose a fresh output directory')
   dest=Path(bpy.path.abspath(st.destination)).expanduser();need(not dest.exists(),'Output directory exists; choose a new one (no overwrite)')
   manifest,blobs=build_export(ctx.scene)
   dest.parent.mkdir(parents=True,exist_ok=True)
   # Publish directory atomically only after all human review/privacy/map/UV
   # checks pass. No partial output ever marked complete.
   with tempfile.TemporaryDirectory(dir=str(dest.parent),prefix='.fate-pigment-') as temp:
    stage=Path(temp)/'ready';stage.mkdir()
    for name,data in blobs.items():
     p=stage/name;p.parent.mkdir(exist_ok=True);p.write_bytes(data)
    (stage/'pigment-manifest.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n')
    need(not dest.exists(),'Output appeared while staging; choose new destination')
    os.rename(stage,dest)
   self.report({'INFO'},'Artist pigment draft exported. No private guide/shader graph or signed runtime material included.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_PT_pigment(Panel):
 bl_label='Fate Artist Pigment Drafts';bl_idname='FATE_PT_pigment';bl_space_type='VIEW_3D';bl_region_type='UI';bl_category='Fate Pigment'
 def draw(self,ctx):
  l=self.layout;sc=ctx.scene;st=sc.fate_pigment
  b=l.box();b.label(text='1. Explicit original artist map')
  b.label(text='Select role-tagged artist mesh, not guide.')
  b.prop(st,'semantic');b.prop(st,'uv_layer');b.prop(st,'artist');b.prop(st,'origin_note');b.prop(st,'attested')
  b.prop(st,'size');b.operator('fate_pigment.create_canvas');b.prop(st,'import_path');b.operator('fate_pigment.import_map')
  b=l.box();b.label(text='2. Paint and inspect one registered map')
  for i,e in enumerate(sc.fate_pigment_entries):
   b.label(text=f'{i}: {e.node} / {e.semantic}')
  b.prop(st,'entry_index');b.operator('fate_pigment.preview');b.operator('fate_pigment.remove_entry')
  b=l.box();b.label(text='3. Review current pixels and alignment')
  b.prop(st,'review_note');b.prop(st,'review_confirm');b.operator('fate_pigment.review_current')
  b=l.box();b.label(text='4. Geometry-only binder stays separate')
  b.prop(st,'destination');b.operator('fate_pigment.export_bundle')
  b.label(text='Linear raw masks are DRAFTS, not signed fields.')
classes=(FATE_PigmentEntry,FATE_PigmentSettings,FATE_OT_pigment_canvas,FATE_OT_pigment_import,FATE_OT_pigment_review,FATE_OT_pigment_preview,FATE_OT_pigment_remove,FATE_OT_pigment_export,FATE_PT_pigment)
def register():
 for c in classes:bpy.utils.register_class(c)
 bpy.types.Scene.fate_pigment=PointerProperty(type=FATE_PigmentSettings)
 bpy.types.Scene.fate_pigment_entries=CollectionProperty(type=FATE_PigmentEntry)
def unregister():
 del bpy.types.Scene.fate_pigment_entries;del bpy.types.Scene.fate_pigment
 for c in reversed(classes):bpy.utils.unregister_class(c)
if __name__=='__main__':register()
