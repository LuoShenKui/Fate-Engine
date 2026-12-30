"""One real composition: existing navigation geometry, native editor authoring/save,
ordinary transform+collision, static NPC, Trigger->Door, relocated shipping game.
Optional owner-only original assets remain non-redistributable; no public art claim.
"""
import argparse,hashlib,json,math,os,shutil,subprocess,sys,tempfile
from pathlib import Path,PurePosixPath
from native_editor_bind_character_test import renderable_rig,add_character
from native_character_revision_test import glb_variant

def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def tree(root):
    d={}
    for p in root.rglob('*'):
        assert not p.is_symlink() and (p.is_file() or p.is_dir()),p
        d[p.relative_to(root).as_posix()] = sha(p) if p.is_file() else None
    return d

def local(root,rel):
    p=PurePosixPath(rel);assert p.parts and not p.is_absolute() and '..' not in p.parts and '\\' not in rel and ':' not in rel
    q=root/Path(*p.parts);assert q.is_file() and q.resolve()==q
    return q

def invoke(*args,env=None,timeout=180,expected=0):
    r=subprocess.run(args,capture_output=True,text=True,env=env,timeout=timeout)
    assert r.returncode==expected,(r.returncode,args,r.stdout[-6000:],r.stderr[-6000:])
    return r.stdout+r.stderr

def original_asset(src,project,name):
    binding=json.loads(src.read_bytes())['character'];manifest=local(src.parent,binding['asset_manifest']);m=json.loads(manifest.read_bytes());payload=local(manifest.parent,m['runtime']['entry'])
    assert m['license']['redistribution'] is False and m['license']['id']=='Fate-Internal-Original' and sha(payload)==m['runtime']['sha256']
    folder=project.parent/'characters'/name;folder.mkdir(parents=True);dest=folder/'character.asset.json';shutil.copyfile(manifest,dest)
    target=folder/Path(*PurePosixPath(m['runtime']['entry']).parts);target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(payload,target)
    return dest.relative_to(project.parent).as_posix(),m['runtime']['sha256']

def staged(root,source,originals):
    fixtures=root/'native/fixtures';shutil.copytree(source/'native/fixtures',fixtures)
    ramp=root/'style/profiles/anime';ramp.mkdir(parents=True);shutil.copyfile(source/'style/profiles/anime/programmable-cel-v1.json',ramp/'programmable-cel-v1.json')
    door=root/'systems/brick/packages/door';door.mkdir(parents=True);shutil.copyfile(source/'systems/brick/packages/door/manifest.json',door/'manifest.json')
    # Existing actual accepted navigation trigger geometry; the second unlocked
    # Door is a fixture prerequisite. All other composition is actual editor API.
    project=fixtures/'navigation.project.json';recipe=fixtures/'navigation.recipe.json';r=json.loads(recipe.read_bytes());r['steps'].append({'brick':'door','position_meters':[3.6,0,1.35],'params':{'locked':False}});recipe.write_text(json.dumps(r))
    props=fixtures/'props';props.mkdir();
    for n in ('navigation.asset.json','navigation_ring.glb'):shutil.copyfile(fixtures/n,props/n)
    if originals:return project,[original_asset(p,project,n) for p,n in zip(originals,('primary','peer'))]
    rig=renderable_rig((fixtures/'skinned_triangle.glb').read_bytes())
    peer=glb_variant(rig,lambda d:d.update(extras={'fate_fixture_role':'independently_bound_scene_npc'}))
    return project,[(add_character(project,n,b,n+'.glb'),hashlib.sha256(b).hexdigest()) for n,b in [('primary',rig),('peer',peer)]]

def actions(log):
    z=[x.split(',')[1:3]for x in log.splitlines()if x.startswith('NativeTriggerZone,')]
    a=[x.split(',')[1:]for x in log.splitlines()if x.startswith('NativeTriggerDoorAction,')]
    actors=[x.split(',')[1]for x in log.splitlines()if x.startswith('AdditionalActorBinding,')]
    assert z==[['zone_ui','enter'],['zone_ui','leave']] and a==[['zone_ui','OnEnter','side_door','OnUsed'],['zone_ui','OnLeave','side_door','OnUsed']] and actors==['composition_npc'],(z,a,actors)
    assert 'GPU smoke test submitted' in log and 'Jolt collision probe settled on the floor.' in log
    return {'zones':z,'door_actions':a,'actors':actors}

def run(args,path):
    source,driver,runtime,player=(x.resolve(strict=True)for x in (args.source,args.driver,args.runtime,args.player));kernel=player.with_name('fate_world_kernel'+player.suffix)
    originals=[x.resolve(strict=True)for x in args.original_projects];assert len(originals) in (0,2)
    orig_before={p:tree(p.parent) for p in originals};src=path/'source';src.mkdir();project,assets=staged(src,source,originals);before=tree(src);out=path/'game';mode='author-only' if args.author_only else ('owner-only' if originals else 'public')
    assert assets[0][1]!=assets[1][1]
    log=invoke(driver,project,src,out,assets[0][0],assets[1][0],assets[0][1],assets[1][1],mode,timeout=300);print(log,end='')
    after=tree(src);changed={k for k in before if before[k]!=after.get(k,'missing')};added=set(after)-set(before)
    p_rel=project.relative_to(src).as_posix();doc=json.loads(project.read_bytes());recipe=project.parent/doc['recipe'];r_rel=recipe.relative_to(src).as_posix();lock=project.parent/doc['brick_lockfile'];lock_rel=lock.relative_to(src).as_posix()
    saved_recipe=json.loads(recipe.read_bytes());offset=doc['character']['position_meters'];spawn=saved_recipe['player_spawn_meters'];peer=doc['additional_actors'][0]['character']['position_meters']
    assert doc['character']['binding']=='player' and offset==[0.,0.,0.] and spawn==[5.25,.05,.45] and doc['additional_actors'][0]['character']['binding']=='scene'
    player_start=[a+b for a,b in zip(spawn,offset)];separation=math.dist(player_start,peer);assert separation>3.,(player_start,peer,separation)
    placement={'player_start_m':player_start,'npc_start_m':peer,'spawn_separation_m':separation,'scope':'saved start placement only; not actual physics separation or collision acceptance'}
    # Independently require actual indexed loaded geometry bound witness from
    # the real cold NativeProject, in addition to exact authored transform.
    rows=[list(map(float,line.split(',')[1:])) for line in log.splitlines()if line.startswith('CompositionPropBounds,')]
    expected=[0.,0.,0.,9.,0.,9.,.25,.15,7.4,1.6,.15,8.75]
    assert rows and all(len(r)==len(expected) and all(abs(a-b)<1.e-4 for a,b in zip(r,expected)) for r in rows),rows
    placement.update({'environment_bounds_xyzxyz_m':rows[0][:6],'transformed_prop_bounds_xyzxyz_m':rows[0][6:],
        'player_lane_x_clearance_from_prop_m':player_start[0]-rows[0][9],
        'prop_bounds_scope':'actual cold indexed mesh bounds, not runtime collider intersection acceptance'})
    lock_doc=json.loads(lock.read_bytes());package=next(x for x in lock_doc['packages'] if x['package']=='fate.trigger_zone.basic');digest=package['checksum'].split(':')[1];folder=lock.parent/('fate-trigger-zone-'+digest);f_rel=folder.relative_to(src).as_posix();manifest=folder/'manifest.json';assert sha(manifest)==digest
    assert changed=={p_rel,r_rel} and added=={lock_rel,f_rel,f_rel+'/manifest.json'},(changed,added)
    cold=invoke(runtime,'--check-project',project);assert 'Additional actor composition_npc' in cold
    snap=path/'world-source.json';world=invoke(runtime,'--check-save',project,snap);assert 'restored a disk snapshot in a new process' in world
    assert all(tree(p.parent)==t for p,t in orig_before.items())
    asset_digests={'primary_sha256':assets[0][1],'npc_sha256':assets[1][1],'owner_only':bool(originals),'project_sha256':sha(project),'recipe_sha256':sha(recipe)}
    if args.author_only:return {'author_only':True,'asset_identity':asset_digests,'source_changes':sorted(changed),'source_additions':sorted(added),'world_layout_sha256':json.loads(snap.read_bytes())['layout_sha256'],'static_npc':True,'loaded_placement':placement}
    if originals:
        assert not out.exists() and 'disallows redistribution' in log
        invoke(sys.executable,'-I',source/'native/stage_native_project.py','--root',src,'--project',project,'--runtime',player,'--kernel',kernel,'--output',out,'--verify','--owner-internal-original',timeout=300)
    metadata=json.loads((out/'bundle.json').read_bytes())
    # Manifest name in current native staging schema is checked independently.
    bundles={x['path']:x['sha256']for x in metadata['files']};assert all(sha(out/k)==v for k,v in bundles.items())
    assert metadata.get('purpose')==('private-owner-validation-not-for-redistribution' if originals else None)
    assert tree(src)==after and all(tree(p.parent)==t for p,t in orig_before.items())
    env={k:v for k,v in os.environ.items()if not k.startswith(('FATE_NATIVE_SMOKE_','FATE_NATIVE_QA_'))};env.pop('DISPLAY',None);env.pop('WAYLAND_DISPLAY',None);xdg=path/'xdg';xdg.mkdir(mode=0o700);env.update(FATE_NATIVE_RENDERER='vulkan',LP_NUM_THREADS='1',XDG_RUNTIME_DIR=str(xdg))
    direct=invoke(runtime,'--smoke-project-headless',project,env=env,timeout=300);direct_edges=actions(direct)
    hidden=src.rename(path/'source-hidden');relocated=out.rename(path/'relocated game');assert not src.exists();packaged=relocated/'bin'/('fate_native_room'+player.suffix);assert sha(packaged)==sha(player)
    invoke(packaged,'--check-bundle');packed=invoke(packaged,'--smoke-bundle-headless',env=env,timeout=300);assert actions(packed)==direct_edges
    cold_project=relocated/metadata['project'];assert cold_project.read_bytes()==(hidden/p_rel).read_bytes();assert (cold_project.parent/doc['recipe']).read_bytes()==(hidden/r_rel).read_bytes()
    snap2=path/'world-relocated.json';world=invoke(runtime,'--check-save',cold_project,snap2);assert 'restored a disk snapshot in a new process' in world
    assert json.loads(snap2.read_bytes())['layout_sha256']==json.loads(snap.read_bytes())['layout_sha256']
    assert tree(hidden)==after and all(sha(relocated/k)==v for k,v in bundles.items()) and all(tree(p.parent)==t for p,t in orig_before.items())
    (path/'direct-runtime.log').write_text(direct);(path/'relocated-runtime.log').write_text(packed)
    return {'static_npc':True,'asset_identity':asset_digests,'loaded_placement':placement,'source_hidden':True,'owner_only':bool(originals),'source_changes':sorted(changed),'source_additions':sorted(added),'project_sha256':sha(cold_project),'runtime_sha256':sha(packaged),'kernel_sha256':sha(kernel),'package_file_count':len(bundles),'world_layout_sha256':json.loads(snap.read_bytes())['layout_sha256'],'actual_direct_relocated_actions':direct_edges,'direct_log_sha256':sha(path/'direct-runtime.log'),'relocated_log_sha256':sha(path/'relocated-runtime.log'),'artist_approved':False}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('driver','runtime','player','source'):p.add_argument(n,type=Path)
    p.add_argument('--original-projects',nargs=2,type=Path,default=[]);p.add_argument('--author-only',action='store_true');p.add_argument('--output',type=Path)
    a=p.parse_args();
    if a.output:
        o=a.output.resolve();assert not o.exists();o.mkdir();r=run(a,o);(o/'receipt.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
    else:
        with tempfile.TemporaryDirectory(prefix='fate-composed-editor-game-') as t:print(json.dumps(run(a,Path(t)),indent=2))
if __name__=='__main__':main()
