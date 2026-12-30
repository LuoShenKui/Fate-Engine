"""Explicit local geometry-only handoff panel for Fate authoring.
Reads selected clean Studio receipt and optional reviewed raw pigment draft.
Runs existing repository's bind subcommand ONLY on deliberate artist action.
No import of repository code into current Blender, no shell, no signing/Cook.
"""
import bpy, json, hashlib, os, shutil, tempfile, subprocess, signal, time, re, uuid, sys, ctypes
from pathlib import Path
from bpy.props import StringProperty,IntProperty,BoolProperty,PointerProperty
from bpy.types import Operator,Panel,PropertyGroup
from mathutils import Matrix
from . import fate_technical_art_studio as studio
KEY='fate_artist_handoff_status'
TOOL_DIR=Path('native/authoring/character')
REQUIRED_TOOLS=('fate_artist_head_workflow.py','bind_original_dcc_head.py','preflight_original_dcc_glb.py','bind_original_dcc_expressions.py')
OPTIONAL_TOOLS=('prove_original_dcc_uv0.py',)
# Constant launcher, paths remain separate argv entries (never interpolated).
# Use same Blender executable's bundled Python, not arbitrary system Python.
LAUNCHER="import sys,runpy,os; a=sys.argv[sys.argv.index('--')+1:]; sys.path.insert(0,os.path.dirname(a[0])); sys.argv=a; runpy.run_path(a[0],run_name='__main__')"
LIMIT_TEMPLATE=256*1024*1024;LIMIT_SOURCE=128*1024*1024;LIMIT_JSON=1024*1024;LIMIT_MAP=32*1024*1024;LIMIT_MAP_TOTAL=128*1024*1024
ROLES={'HeadSkin','EyeSurface','EyeInk','Brow','MouthInk','HairBase','HairDetail'}
MAP_TYPES={'base_color','face_threshold_draft','face_protection_draft','face_painted_shadow_draft','hair_band_draft','surface_ink_draft'}
JOBS=[]
def need(ok,why):
    if not ok:raise ValueError(why)
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
    return h.hexdigest()
def canonical(obj):return hashlib.sha256(json.dumps(obj,sort_keys=True,separators=(',',':'),ensure_ascii=False,allow_nan=False).encode()).hexdigest()
def is_digest(v):return isinstance(v,str) and bool(re.fullmatch(r'[0-9a-f]{64}',v))
def read_doc(p):
    regular(p,LIMIT_JSON)
    def unique(pairs):
        d={}
        for k,v in pairs:
            need(k not in d,'Duplicate JSON key in selected receipt: '+k)
            d[k]=v
        return d
    return json.loads(p.read_text(encoding='utf-8'),object_pairs_hook=unique)
def publish_no_replace(src,dest):
    # Never replace even an empty destination created in the brief interval
    # after the normal existence check. Same-parent temporary staging.
    need(not dest.exists() and not dest.is_symlink(),'Final output appeared during binding; will not overwrite')
    if sys.platform.startswith('linux'):
        libc=ctypes.CDLL(None,use_errno=True);fn=getattr(libc,'renameat2',None)
        need(fn is not None,'Atomic no-replace directory publish unsupported by this platform')
        fn.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint];fn.restype=ctypes.c_int
        rc=fn(-100,os.fsencode(src),-100,os.fsencode(dest),1)
    elif sys.platform=='darwin':
        libc=ctypes.CDLL(None,use_errno=True);fn=getattr(libc,'renamex_np',None)
        need(fn is not None,'Atomic no-replace directory publish unsupported by this platform')
        fn.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.c_uint];fn.restype=ctypes.c_int
        rc=fn(os.fsencode(src),os.fsencode(dest),4)
    elif os.name=='nt':
        os.rename(src,dest);return
    else:raise ValueError('Atomic no-replace directory publish unsupported by this platform')
    if rc:
        err=ctypes.get_errno();raise OSError(err,os.strerror(err),str(dest))

def regular(p,limit):
    need(p.is_file() and not p.is_symlink(),f'Expected regular selected file: {p.name}')
    need(0<p.stat().st_size<=limit,f'File outside local handoff size limit: {p.name}')
    return p
def chosen(value,kind):
    need(bool(value.strip()),f'Choose {kind}')
    p=Path(bpy.path.abspath(value)).expanduser()
    need(p.exists(),f'Chosen {kind} does not exist')
    return p.resolve()
def new_dest(value):
    need(bool(value.strip()),'Choose a new output directory')
    p=Path(bpy.path.abspath(value)).expanduser().absolute()
    need(not p.exists() and not p.is_symlink(),'Output already exists; select a fresh directory (no overwrite)')
    need(p.parent.is_dir(),'Output parent must exist')
    return p.parent.resolve()/p.name
def save_status(scene,value):scene[KEY]=json.dumps(value,ensure_ascii=False,allow_nan=False)
def status(scene):
    try:return json.loads(scene.get(KEY,'{}'))
    except (TypeError,ValueError):return {}
def digest_entry(p):return {'name':p.name,'sha256':sha(p),'bytes':p.stat().st_size}
def inspect_studio(template,studio_dir):
    need(studio_dir.is_dir(),'Choose the clean Studio export directory')
    source=regular(studio_dir/'source.blend',LIMIT_SOURCE);mapping=regular(studio_dir/'mapping.json',LIMIT_JSON);sidecar=regular(studio_dir/'studio-receipt.json',LIMIT_JSON)
    need(source!=template,'Original rig template and independent Studio source must be distinct')
    th=sha(template);meta=read_doc(sidecar);m=read_doc(mapping)
    need(isinstance(meta,dict) and meta.get('geometry_only') is True and meta.get('private_reference_in_export') is False and meta.get('runtime_bound') is False and meta.get('production_approved') is False and meta.get('target_template_sha256')==th,'Clean Studio receipt or exact chosen original template digest mismatch')
    need(isinstance(m,dict) and type(m.get('version')) is int and m['version']==1 and set(m)<= {'version','meshes','expressions'} and isinstance(m.get('meshes'),list) and 1<=len(m['meshes'])<=64,'Invalid or oversized Studio v1 mapping')
    nodes={};sources=set()
    for r in m['meshes']:
        need(isinstance(r,dict),'Invalid Studio mapping row')
        src=r.get('source_object');node=r.get('export_node');role=r.get('material_role')
        need(isinstance(src,str) and src and src not in sources and isinstance(node,str) and re.fullmatch(r'Fate_[A-Za-z0-9_.-]{1,58}',node) and node not in nodes and role in ROLES and type(r.get('replace_existing')) is bool,'Invalid/duplicate explicit source node or material role')
        v=r.get('source_to_head_rest')
        need(isinstance(v,list) and len(v)==4 and all(isinstance(x,list) and len(x)==4 for x in v),'Expected explicit row-major rest transform')
        need(studio.similarity(Matrix(v)),'Invalid positive uniform source-to-rest transform')
        nodes[node]={'source_object':src,'role':role};sources.add(src)
    need(set(meta.get('mesh_sources',[]))==sources,'Studio receipt source object list differs from mapping')
    # Inspect only library metadata (no object append, scripts or scene load).
    with bpy.data.libraries.load(str(source),link=False) as (src,dst):
        need(set(src.objects)==sources and not src.images and not src.armatures and not src.cameras,'Clean Studio library must contain only explicitly mapped independent sources, no images/rig/cameras')
    return source,mapping,sidecar,m,nodes
def inspect_pigment(path,nodes):
    if path is None:return None,[],None
    p=regular(path,LIMIT_JSON);doc=read_doc(p)
    need(isinstance(doc,dict) and doc.get('kind')=='artist_pigment_draft_bundle' and doc.get('version')==1 and doc.get('signed_runtime_materials') is False and doc.get('runtime_accepted') is False and doc.get('geometry_bridge_unchanged') is True,'Expected unsigned, artist-reviewed raw pigment draft manifest')
    maps=doc.get('maps');need(isinstance(maps,list) and 1<=len(maps)<=64,'Pigment map list missing or outside local handoff limit')
    records=[];seen=set();total=0
    for r in maps:
        need(isinstance(r,dict),'Invalid pigment map row')
        node=r.get('export_node');role=r.get('material_role');sem=r.get('map_semantic');uv=r.get('uv_layer')
        need(node in nodes and nodes[node]['role']==role and nodes[node]['source_object']==r.get('source_object'),'Pigment map does not match chosen Studio source/role/node')
        need(sem in MAP_TYPES and isinstance(uv,str) and uv and len(uv)<=128 and (node,sem) not in seen,'Unknown or duplicate pigment draft semantic')
        seen.add((node,sem))
        need(all(is_digest(r.get(k)) for k in ('sha256','reviewed_rgba_pixel_sha256','uv_topology_sha256','reviewed_neutral_geometry_sha256')),'Expected exact reviewed map/UV/geometry digests')
        need(r.get('colorspace')==('sRGB' if sem=='base_color' else 'linear'),'Draft semantic colorspace mismatch')
        rel=r.get('path');need(isinstance(rel,str) and re.fullmatch(r'maps/[A-Za-z0-9_.-]+\.png',rel) and rel==f'maps/{node}__{sem}.png','Unsafe/nonportable or aliased pigment map path')
        file=regular(p.parent/rel,LIMIT_MAP)
        need(file.resolve().parent==(p.parent/'maps').resolve() and not (p.parent/'maps').is_symlink(),'Pigment map directory escape')
        need(sha(file)==r['sha256'],'Pigment map SHA does not match reviewed draft')
        total+=file.stat().st_size;need(total<=LIMIT_MAP_TOTAL,'Pigment bundle exceeds local handoff size limit')
        records.append({'path':rel,'file':file,'sha256':r['sha256'],'bytes':file.stat().st_size,'node':node,'role':role,'semantic':sem,'uv_layer':uv,'uv_topology_sha256':r['uv_topology_sha256'],'reviewed_neutral_geometry_sha256':r['reviewed_neutral_geometry_sha256'],'reviewed_rgba_pixel_sha256':r['reviewed_rgba_pixel_sha256']})
    return p,records,sha(p)
class FATE_HandoffSettings(PropertyGroup):
    repo_root:StringProperty(name='Trusted Fate source checkout',subtype='DIR_PATH')
    template_blend:StringProperty(name='Original rig template .blend',subtype='FILE_PATH')
    studio_dir:StringProperty(name='Clean Studio export folder',subtype='DIR_PATH')
    pigment_manifest:StringProperty(name='Optional reviewed pigment manifest',subtype='FILE_PATH')
    output_dir:StringProperty(name='New local handoff output folder',subtype='DIR_PATH')
    threads:IntProperty(name='Bind worker threads',default=2,min=1,max=8)
    trust_tools:BoolProperty(name='I trust the selected local Fate code for bind only',default=False)
def collect_inputs(scene):
    st=scene.fate_handoff
    root=chosen(st.repo_root,'trusted Fate checkout')
    need(root.is_dir(),'Fate checkout must be a local directory')
    toolroot=root/TOOL_DIR
    need(toolroot.is_dir() and toolroot.resolve().is_relative_to(root),'Canonical Fate workflow directory missing or escaped')
    tools={}
    for n in REQUIRED_TOOLS+OPTIONAL_TOOLS:
        path=toolroot/n
        if n in OPTIONAL_TOOLS and not path.exists():continue
        tools[n]=regular(path,LIMIT_JSON)
    if 'prove_original_dcc_uv0' in tools['bind_original_dcc_head.py'].read_text(encoding='utf-8'):
        need('prove_original_dcc_uv0.py' in tools,'Chosen binder requires missing UV0 proof helper')
    template=regular(chosen(st.template_blend,'original rig template'),LIMIT_TEMPLATE)
    need(template.suffix.lower()=='.blend','Rig template must be original .blend')
    source,mapping,sidecar,m,nodes=inspect_studio(template,chosen(st.studio_dir,'clean Studio export directory'))
    pigment_path=chosen(st.pigment_manifest,'reviewed pigment manifest') if st.pigment_manifest.strip() else None
    pigment,records,pig_sha=inspect_pigment(pigment_path,nodes)
    dest=new_dest(st.output_dir)
    # Public-safe receipt values, no selected absolute paths.
    hashes={'template':digest_entry(template),'source':digest_entry(source),'mapping':digest_entry(mapping),'studio_receipt':digest_entry(sidecar)}
    tool_hashes={n:digest_entry(f) for n,f in tools.items()}
    pig_summary={'present':pigment is not None,'manifest_sha256':pig_sha,'maps':[{k:v for k,v in row.items() if k!='file'} for row in records],'used_for_geometry_binding':False,'semantic_assembly_performed':False,'bound_uv0_verified_for_pigment':False,'signed_runtime_materials':False}
    receipt={'schema':1,'scope':'bind geometry only; optional raw reviewed pigment draft copied unchanged; no sign/assembly/Cook/visual acceptance','input_files':hashes,'tool_files':tool_hashes,'mapped_nodes':nodes,'pigment_draft':pig_summary,'threads':st.threads,'output_folder_name':dest.name,'visual_accepted':False,'native_loader_verified':False,'native_cook_verified':False,'signed_project_created':False}
    local={'template':str(template),'source':str(source),'mapping':str(mapping),'studio_receipt':str(sidecar),'toolroot':str(toolroot.resolve()),'pigment_manifest':str(pigment) if pigment else None,'output':str(dest),'blender_executable':str(Path(bpy.app.binary_path).resolve())}
    fingerprint=canonical({'receipt':receipt,'local_paths':local})
    return {'receipt':receipt,'fingerprint':fingerprint,'template':template,'source':source,'mapping':mapping,'sidecar':sidecar,'tools':tools,'pigment':pigment,'maps':records,'dest':dest}
class FATE_OT_handoff_validate(Operator):
    bl_idname='fate_handoff.validate';bl_label='Validate selected exact staged inputs (no execution)'
    def execute(self,ctx):
        try:
            x=collect_inputs(ctx.scene)
            save_status(ctx.scene,{'state':'VALIDATED_INPUTS','fingerprint':x['fingerprint'],'staged_receipt':x['receipt'],'message':'Files/receipt digests and raw reviewed pigment stage checked. No tool executed.'})
            self.report({'INFO'},'Validated selected files. Explicitly trust checkout and run bind-only to continue.')
            return {'FINISHED'}
        except Exception as exc:
            save_status(ctx.scene,{'state':'BLOCKED','message':str(exc)[:500]});self.report({'ERROR'},str(exc)[:500]);return {'CANCELLED'}
def checked_copy(a,b,wanted):
    b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(a,b)
    need(sha(b)==wanted,f'Input changed while snapshotting: {a.name}')
    return b
def process_start(scene,x):
    dest=x['dest'];root=Path(tempfile.mkdtemp(prefix='.fate-artist-handoff-',dir=dest.parent));log=root/'geometry-bind.log'
    job={'scene':scene,'root':root,'dest':dest,'log':log,'x':x,'proc':None,'logfile':None,'started':time.monotonic()}
    try:
        snap=root/'inputs';tool=root/'workflow-tools';h=x['receipt']['input_files']
        template=checked_copy(x['template'],snap/'template.blend',h['template']['sha256'])
        studio_dir=snap/'studio'
        for key,name in [('source','source.blend'),('mapping','mapping.json'),('sidecar','studio-receipt.json')]:
            digest_key='studio_receipt' if key=='sidecar' else key
            checked_copy(x[key],studio_dir/name,h[digest_key]['sha256'])
        for n,p in x['tools'].items():checked_copy(p,tool/n,x['receipt']['tool_files'][n]['sha256'])
        # Optional draft snapshot is copied only from explicitly selected reviewed
        # raw manifest entries and not passed to geometry tool.
        if x['pigment']:
            raw=root/'reviewed-pigment-drafts'
            checked_copy(x['pigment'],raw/'pigment-manifest.json',x['receipt']['pigment_draft']['manifest_sha256'])
            for row in x['maps']:checked_copy(row['file'],raw/row['path'],row['sha256'])
        output=root/'bound'
        # Isolate child preference dirs; current Blender and machine prefs untouched.
        env=os.environ.copy()
        for var in ('PYTHONPATH','PYTHONHOME','BLENDER_USER_CONFIG','BLENDER_USER_SCRIPTS','BLENDER_USER_DATAFILES','BLENDER_USER_EXTENSIONS'):
            env.pop(var,None)
        env['BLENDER_USER_RESOURCES']=str(root/'blender-user');env['BLENDER_USER_EXTENSIONS']=str(root/'blender-user'/'extensions')
        blender=str(Path(bpy.app.binary_path).resolve());need(Path(blender).is_file(),'Blender executable unavailable')
        command=[blender,'-b','--factory-startup','--disable-autoexec','-t','1','--python-exit-code','2','--python-expr',LAUNCHER,'--',str(tool/REQUIRED_TOOLS[0]),'bind','--blender',blender,'--threads',str(x['receipt']['threads']),'--template-blend',str(template),'--studio-export',str(studio_dir),'--output',str(output)]
        job['command_contract']={'launcher':'separate Blender bundled Python with fixed runpy dispatch, no shell','subcommand':'bind','selected_tool_sha256':x['receipt']['tool_files'][REQUIRED_TOOLS[0]]['sha256'],'threads':x['receipt']['threads'],'arguments':['--template-blend','verified template snapshot','--studio-export','verified Studio snapshot','--output','new isolated bound directory'],'review_or_cook_invoked':False}
        f=log.open('wb');job['logfile']=f
        kwargs={'cwd':str(tool),'env':env,'stdout':f,'stderr':subprocess.STDOUT,'shell':False}
        if os.name=='posix':kwargs['start_new_session']=True
        elif os.name=='nt':kwargs['creationflags']=subprocess.CREATE_NEW_PROCESS_GROUP
        job['proc']=subprocess.Popen(command,**kwargs)
        JOBS.append(job)
        return job
    except Exception:
        if job['logfile']:job['logfile'].close()
        shutil.rmtree(root,ignore_errors=True);raise
def stop_job(job):
    p=job.get('proc')
    if p and p.poll() is None:
        try:
            if os.name=='posix':os.killpg(p.pid,signal.SIGTERM)
            else:p.terminate()
            p.wait(timeout=5)
        except Exception:
            try:
                if os.name=='posix':os.killpg(p.pid,signal.SIGKILL)
                else:p.kill()
                p.wait(timeout=3)
            except Exception:pass
def cleanup(job):
    if job['logfile'] and not job['logfile'].closed:job['logfile'].close()
    if job in JOBS:JOBS.remove(job)
    shutil.rmtree(job['root'],ignore_errors=True)
def fail_job(job,reason,state='FAILED'):
    stop_job(job)
    if job['logfile'] and not job['logfile'].closed:job['logfile'].close()
    # Preserve only the local failure log (not source/template/pigment copies).
    # Never publish or overwrite the requested output directory on failure.
    fail_log=job['dest'].parent/('.'+job['dest'].name+'.failed-'+uuid.uuid4().hex[:10]+'.log')
    try:shutil.copyfile(job['log'],fail_log)
    except OSError:fail_log=None
    save_status(job['scene'],{'state':state,'message':str(reason)[:500],'staged_receipt':job['x']['receipt'],'local_failure_log':str(fail_log) if fail_log else None,'output_published':False})
    cleanup(job)
def finish_job(job):
    p=job['proc'];rc=p.poll()
    need(rc is not None,'Geometry process not finished')
    job['logfile'].close()
    if rc!=0:
        fail_job(job,'Existing Fate bind workflow failed (exit '+str(rc)+'); inspect local failure log.');return False
    try:
        bound=job['root']/'bound';w=read_doc(bound/'workflow.json');r=read_doc(bound/'receipt.json')
        h=job['x']['receipt']['input_files'];want={'template_sha256':h['template']['sha256'],'source_sha256':h['source']['sha256'],'mapping_sha256':h['mapping']['sha256']}
        need(w.get('schema')==1 and w.get('stage')=='bound_geometry' and all(w.get(k)==v and r.get(k)==v for k,v in want.items()) and w.get('studio_receipt_sha256')==h['studio_receipt']['sha256'],'Actual geometry workflow receipt does not match staged revision')
        need(all(w.get(k) is False for k in ('native_loader_verified','native_cook_verified','visual_accepted','signed_project_created','redistribution')),'Unexpected runtime/sign/visual approval flag from bind-only tool')
        need(r.get('rig_rest_preserved') is True and r.get('preflight',{}).get('checks_pass') is True,'Binder structural receipt not verified')
        glb=regular(bound/'character.glb',LIMIT_SOURCE);blend=regular(bound/'character.blend',LIMIT_TEMPLATE)
        result={'workflow_sha256':sha(bound/'workflow.json'),'binder_receipt_sha256':sha(bound/'receipt.json'),'bound_glb_sha256':sha(glb),'bound_blend_sha256':sha(blend)}
        need(result['binder_receipt_sha256']==w.get('bridge_receipt_sha256') and result['bound_glb_sha256']==w.get('bound_glb_sha256')==r.get('glb_sha256') and result['bound_blend_sha256']==w.get('bound_blend_sha256')==r.get('blend_sha256'),'Bound output/receipt digest mismatch')
        if job['x']['pigment']:
            # Retain explicitly selected raw draft bundle byte-exact alongside
            # geometry. No channel assembly, UV0 matching or signed material.
            raw=job['root']/'reviewed-pigment-drafts';need(sha(raw/'pigment-manifest.json')==job['x']['receipt']['pigment_draft']['manifest_sha256'],'Draft manifest mismatch during local handoff')
            raw.rename(bound/'reviewed-pigment-drafts')
        result['pigment_drafts_copied']=len(job['x']['maps']);result['rig_rest_preserved']=True;result['binder_preflight_pass']=True
        # Present optional production UV proof ONLY as literal receipt data; do
        # not claim a raw pigment map is bound or UV0 verified from geometry.
        uv=r.get('uv0_correspondence')
        if isinstance(uv,dict):
            need(uv.get('glb_sha256')==result['bound_glb_sha256'],'Binder UV correspondence digest differs from bound GLB')
            uvrows=uv.get('meshes',[])
            result['binder_uv0_correspondence']={'receipt_field':'uv0_correspondence','verified_rows':sum(x.get('status')=='verified' for x in uvrows),'unverified_rows':sum(x.get('status')=='unverified' for x in uvrows),'no_source_uv_rows':sum(x.get('status')=='no-source-uv' for x in uvrows),'pigment_uv_binding_verified':False}
        handoff={'schema':1,'stage':'local_bound_geometry_handoff','staged_inputs':job['x']['receipt'],'invocation':job['command_contract'],'result':result,'native_loader_verified':False,'native_cook_verified':False,'signed_project_created':False,'signed_runtime_materials':False,'pigment_semantic_assembly_performed':False,'visual_accepted':False,'redistribution':False}
        (bound/'artist-handoff.json').write_text(json.dumps(handoff,indent=2,ensure_ascii=False)+'\n')
        shutil.copyfile(job['log'],bound/'geometry-bind.log')
        need(not job['dest'].exists() and not job['dest'].is_symlink(),'Final output appeared during binding; will not overwrite')
        publish_no_replace(bound,job['dest']);job['published']=True
        save_status(job['scene'],{'state':'BOUND_GEOMETRY','message':'Geometry bind and exact output receipts verified. Raw pigment draft only; no native Cook/signing/art approval.','staged_receipt':job['x']['receipt'],'bound_receipt':result,'output':str(job['dest']),'output_published':True})
        cleanup(job);return True
    except Exception as exc:
        if job.get('published'):
            # Published receipt remains authoritative even if the Blender scene
            # was closed/switched while updating its local status cache.
            cleanup(job);return True
        fail_job(job,str(exc));return False
class FATE_OT_handoff_bind(Operator):
    bl_idname='fate_handoff.bind_geometry';bl_label='Run existing Fate geometry bind ONLY'
    _job=None;_timer=None
    def invoke(self,ctx,event):
        return ctx.window_manager.invoke_confirm(self,event)
    def execute(self,ctx):
        scene=ctx.scene;st=scene.fate_handoff
        try:
            need(not JOBS,'A local bind is already running')
            prior=status(scene)
            need(prior.get('state')=='VALIDATED_INPUTS','Validate selected staged inputs first')
            need(st.trust_tools,'Explicitly trust selected local Fate repository tools for bind-only execution')
            x=collect_inputs(scene)
            need(x['fingerprint']==prior.get('fingerprint'),'Selected files/tool code/output changed since validation; revalidate')
            st.trust_tools=False;self._job=process_start(scene,x)
            save_status(scene,{'state':'RUNNING_LOCAL_BIND','message':'Running existing repository bind subcommand in isolated Blender process. No Cook/signing.','staged_receipt':x['receipt']})
            if bpy.app.background or ctx.window is None:
                try:self._job['proc'].wait(timeout=600)
                except subprocess.TimeoutExpired:
                    fail_job(self._job,'Local bind timed out after 600 seconds.');return {'CANCELLED'}
                return {'FINISHED'} if finish_job(self._job) else {'CANCELLED'}
            self._timer=ctx.window_manager.event_timer_add(.4,window=ctx.window)
            ctx.window_manager.modal_handler_add(self);return {'RUNNING_MODAL'}
        except Exception as exc:
            if self._job and self._job in JOBS:fail_job(self._job,str(exc))
            else:save_status(scene,{'state':'BLOCKED','message':str(exc)[:500],'output_published':False})
            self.report({'ERROR'},str(exc)[:500]);return {'CANCELLED'}
    def modal(self,ctx,event):
        if not self._job:return {'CANCELLED'}
        if event.type=='ESC':
            fail_job(self._job,'Artist cancelled local geometry bind.',state='CANCELLED');ctx.window_manager.event_timer_remove(self._timer);return {'CANCELLED'}
        if event.type=='TIMER':
            if time.monotonic()-self._job['started']>600:
                fail_job(self._job,'Local bind timed out.');ctx.window_manager.event_timer_remove(self._timer);return {'CANCELLED'}
            if self._job['proc'].poll() is not None:
                success=finish_job(self._job);ctx.window_manager.event_timer_remove(self._timer)
                self.report({'INFO'} if success else {'ERROR'},'Local geometry bind completed.' if success else 'Local bind failed; inspect handoff status/log.')
                return {'FINISHED'} if success else {'CANCELLED'}
        return {'PASS_THROUGH'}
    def cancel(self,ctx):
        if self._job and self._job in JOBS:fail_job(self._job,'Artist cancelled local bind.',state='CANCELLED')
        if self._timer:
            try:ctx.window_manager.event_timer_remove(self._timer)
            except Exception:pass
class FATE_OT_handoff_copy(Operator):
    bl_idname='fate_handoff.copy_status';bl_label='Copy exact handoff status JSON (local)'
    def execute(self,ctx):
        ctx.window_manager.clipboard=json.dumps(status(ctx.scene),indent=2,ensure_ascii=False)
        return {'FINISHED'}
class FATE_PT_handoff(Panel):
    bl_label='Fate Explicit Local Handoff';bl_idname='FATE_PT_handoff';bl_space_type='VIEW_3D';bl_region_type='UI';bl_category='Fate Handoff';bl_order=0
    def draw(self,ctx):
        l=self.layout;st=ctx.scene.fate_handoff
        l.label(text='Existing original rig + clean Studio export')
        l.prop(st,'repo_root');l.prop(st,'template_blend');l.prop(st,'studio_dir')
        l.label(text='Folder: source.blend / mapping.json / studio-receipt.json')
        l.prop(st,'pigment_manifest');l.label(text='Optional raw draft copy only (not assembly)')
        l.prop(st,'output_dir');l.prop(st,'threads')
        l.operator('fate_handoff.validate')
        l.prop(st,'trust_tools');l.operator('fate_handoff.bind_geometry')
        q=status(ctx.scene);b=l.box();b.label(text='State: '+q.get('state','NOT_VALIDATED'))
        if q.get('message'):b.label(text=q['message'][:70])
        if q.get('staged_receipt'):
            s=q['staged_receipt']
            for k,x in s['input_files'].items():b.label(text=k+': '+x['sha256'][:14]+'…')
            b.label(text='Tool: bind workflow '+s['tool_files'][REQUIRED_TOOLS[0]]['sha256'][:12]+'…')
            b.label(text=f"Geometry nodes {len(s['mapped_nodes'])} | raw drafts {len(s['pigment_draft']['maps'])}")
        if q.get('bound_receipt'):
            b.label(text='Bound GLB: '+q['bound_receipt']['bound_glb_sha256'][:14]+'…')
            b.label(text='Binder structural receipt: verified')
        if q.get('local_failure_log'):b.label(text='Failure log preserved locally.')
        b.operator('fate_handoff.copy_status')
        l.label(text='Runtime Cook / signing: NOT RUN',icon='INFO')
        l.label(text='Art approval: human review required')
classes=(FATE_HandoffSettings,FATE_OT_handoff_validate,FATE_OT_handoff_bind,FATE_OT_handoff_copy,FATE_PT_handoff)
def register():
    for c in classes:bpy.utils.register_class(c)
    bpy.types.Scene.fate_handoff=PointerProperty(type=FATE_HandoffSettings)
def unregister():
    for job in list(JOBS):fail_job(job,'Extension disabled during local bind.',state='CANCELLED')
    del bpy.types.Scene.fate_handoff
    for c in reversed(classes):bpy.utils.unregister_class(c)
