#!/usr/bin/env python3
"""Review-only generic semantic closure tested against actual Blender witnesses."""
import copy
from contextlib import nullcontext
import importlib.util
import json
import math
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_project_v2_precision_fixture import sha, dump, inventory, call
from native_project_v2_control_bake_fixture import verify_source, native_compare, GLB_SHA, NEUTRAL_PLAN, CLIPS


def main(repo,exe,owner_check=False,ui_exe=None,capture_dir=None,scale_exe=None,scale_controller_exe=None,scale_ui=False,scale_review_ui=False):
    if capture_dir is not None:
        from native_generic_creator_capture import validate_destination
        validate_destination(capture_dir,repo)
    asset,rig,mapping,sources=verify_source(repo)
    source,clip,bake,prior,tracks,_=sources['wing-a']
    plan_path=asset.with_name('plan.json');assert sha(plan_path)==NEUTRAL_PLAN
    plan=json.loads(plan_path.read_bytes())
    spec=importlib.util.spec_from_file_location('native_stage',repo/'native/stage_native_project.py')
    stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
    # The scale-layer stale test retains its disposable local fixture even
    # on an abnormal subprocess outcome; no automatic cleanup of live inputs.
    scope=(nullcontext(tempfile.mkdtemp(prefix='fate-v2-generic-semantic-'))
           if scale_exe is not None or scale_review_ui else tempfile.TemporaryDirectory(prefix='fate-v2-generic-semantic-'))
    with scope as tmp:
        base=Path(tmp).resolve()
        if scale_exe is not None or scale_review_ui:print(f"Owned scale fixture retained for explicit cleanup: {base}",flush=True)
        root=base/'source';root.mkdir()
        (root/'semantics').mkdir()
        shutil.copyfile(asset,root/'character.glb');shutil.copyfile(source,root/'motion.json')
        shutil.copyfile(plan_path,root/'semantics/rig-plan.json')
        for name in ('navigation.asset.json','navigation_ring.glb'):shutil.copyfile(repo/'native/fixtures'/name,root/name)
        dump(root/'recipe.json',{'version':1,'id':'generic-creator-technical-room','steps':[]})
        dump(root/'lock.json',{'version':1,'packages':[]})
        dump(root/'material.json',{'version':1,'materials':{'GenericTechnical':{'semantic':'Generic'}}})
        dump(root/'actor.asset.json',{'asset':{'id':'fate.technical.generic-creator.wing','type':'CharacterAsset','version':'0.1.0'},
            'runtime':{'format':'glb','entry':'character.glb','sha256':GLB_SHA},
            'compatibility':{'engine':'>=0.1.0','fate_asset_protocol':'>=0.1 <0.2'},'dependencies':[],
            'license':{'id':'MIT','redistribution':True},'provenance':{'author':'Fate Engine','source':'actual original Blender technical rig and constrained-to-deform witness'}})
        wrapper={'version':1,'asset_sha256':GLB_SHA,'plan':{'path':'rig-plan.json','sha256':NEUTRAL_PLAN}}
        w=root/'semantics/rig-semantics.json';p=root/'semantics/rig-plan.json';motion=root/'motion.json'
        dump(w,wrapper)
        names=['character.glb','navigation.asset.json','navigation_ring.glb','recipe.json','lock.json','actor.asset.json','material.json','motion.json',
               'semantics/rig-semantics.json','semantics/rig-plan.json']
        deps={n:sha(root/n) for n in names}
        doc={'version':2,'profile':'generic-rig-creator-preview','recipe':'recipe.json','brick_lockfile':'lock.json',
            'asset_manifest':'navigation.asset.json','dependency_sha256':deps,'character':{'asset_manifest':'actor.asset.json',
            'asset_manifest_sha256':deps['actor.asset.json'],'position_meters':[2,0,0],'binding':'scene',
            'material_profile':{'path':'material.json','sha256':deps['material.json']},
            'motion':{'path':'motion.json','sha256':deps['motion.json']},'presentation_pose_hz':12,
            'rig_semantics':{'path':'semantics/rig-semantics.json','sha256':deps['semantics/rig-semantics.json']}}}
        project=root/'project.json';dump(project,doc);reviewed=sha(project);baseline=inventory(root)
        originals={n:(root/n).read_bytes() for n in ('project.json','motion.json','semantics/rig-semantics.json','semantics/rig-plan.json')}
        receipt=call(exe,project,reviewed)
        assert receipt['profile']==doc['profile'] and receipt['sampler']=='authored-precision'
        assert all(receipt[k] is False for k in ('creator_admitted','production_admitted','branch_scale_editing','render_executed'))
        assert receipt['project_sha256']==reviewed and receipt['dependency_sha256']==deps and len(deps)==10
        assert receipt['manifest_sha256']==deps['actor.asset.json'] and receipt['glb_sha256']==GLB_SHA
        assert receipt['motion_sha256']==deps['motion.json']==CLIPS['wing-a'][0]
        assert receipt['material_sha256']==deps['material.json'] and receipt['scene_sha256']==deps['navigation_ring.glb']
        assert receipt['recipe_sha256']==deps['recipe.json']
        measurements=native_compare(receipt,rig,clip,bake,tracks,mapping)
        # Independent actual GLB parent and plan stable-ID inventory, not derived
        # from the returned semantic receipt. Protect both nondeform nodes.
        semantic=receipt['rig_semantics']
        assert semantic['wrapper_sha256']==sha(w) and semantic['plan_sha256']==NEUTRAL_PLAN
        ids={b['bone']:b['id'] for b in plan['bone_ids']}
        def row(n):return dict(node=n,name=rig.names[n],bone_id=ids.get(rig.names[n]))
        assert semantic['rig_node']==row(rig.names.index(plan['rig_object']))
        assert semantic['mesh_node']==row(rig.names.index(plan['mesh_object']))
        assert len(semantic['bones'])==18
        for got,b in zip(semantic['bones'],plan['bone_ids'],strict=True):
            n=rig.names.index(b['bone']);parent=rig.parents[n]
            assert got==dict(row(n),parent_bone_id=ids.get(rig.names[parent]))
        assert len(semantic['groups'])==7
        for got,g in zip(semantic['groups'],plan['semantic_groups'],strict=True):
            r=rig.names.index(next(name for name,bid in ids.items() if bid==g['root']))
            def descendant(n):return n==r or (n in rig.parents and descendant(rig.parents[n]))
            members=[n for n in range(20) if descendant(n)]
            assert {ids[rig.names[n]] for n in members}==set(g['bones'])
            assert got==dict(id=g['id'],kind=g['kind'],root=row(r),members=[row(n) for n in members],
                protected_nodes=[row(n) for n in range(20) if n not in members])
        assert semantic['neutral_shape_targets']==plan['shape_targets']==['TailAccent']
        assert set(semantic['motion_track_bone_ids'])=={ids[t] for t in tracks}
        assert call(exe,project,reviewed)==receipt
        relocated=base/'relocated';shutil.copytree(root,relocated)
        assert call(exe,relocated/'project.json',reviewed)==receipt and inventory(relocated)==baseline
        if scale_controller_exe is not None:
            out=base/'editor.fate-display-scale.json'
            created=subprocess.run([str(scale_controller_exe),'create',str(project),reviewed,str(out)],capture_output=True,text=True,timeout=35)
            assert created.returncode==0,(created.stdout,created.stderr)
            digest=created.stdout.strip()
            assert digest==sha(out)
            cold=subprocess.run([str(scale_controller_exe),'cold',str(relocated/'project.json'),reviewed,str(out),digest],capture_output=True,text=True,timeout=35)
            assert cold.returncode==0 and cold.stdout.strip()==digest,(cold.stdout,cold.stderr)
            assert inventory(root)==inventory(relocated)==baseline
            layer_doc=json.loads(out.read_bytes())
            assert sha(out)==digest and layer_doc['unsigned'] and not layer_doc['production_admitted']
            print("Actual local scale editor CPU controller Save As/cold/Undo/Redo/invalid input; reviewed sources unchanged; no viewport or GUI execution.")
        if scale_exe is not None:
            from native_generic_display_scale_layer_fixture import check_scale_layer
            check_scale_layer(repo,scale_exe,project,reviewed,receipt,rig,mapping,relocated,baseline)
        if owner_check:
            from native_project_v2_generic_owner_fixture import check_owner
            check_owner(exe,project,reviewed,receipt,rig,clip,bake,tracks,mapping,relocated,baseline)
        if ui_exe is not None:
            # Isolated ordinary v1 Project with exact repo-owned five
            # fixture files, original relative Brick/ramp references intact.
            # The real SDL shortcut test must never target source files.
            ordinary_root=base/'ordinary-repo'
            files=('native/fixtures/navigation.project.json','native/fixtures/navigation.recipe.json',
                'native/fixtures/navigation.brick.lock.json','native/fixtures/navigation.asset.json',
                'native/fixtures/navigation_ring.glb','systems/brick/packages/door/manifest.json',
                'style/profiles/anime/programmable-cel-v1.json')
            for name in files:
                dest=ordinary_root/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(repo/name,dest)
            ordinary=ordinary_root/files[0]
            ordinary_before=inventory(ordinary_root)
            foreign=base/'foreign-reviewed';shutil.copytree(root,foreign)
            foreign_plan=copy.deepcopy(plan);foreign_plan['semantic_groups'][0]['root']='b:Unmapped'
            fp=foreign/'semantics/rig-plan.json';fw=foreign/'semantics/rig-semantics.json';fd=foreign/'project.json'
            dump(fp,foreign_plan)
            foreign_wrapper=copy.deepcopy(wrapper);foreign_wrapper['plan']['sha256']=sha(fp);dump(fw,foreign_wrapper)
            foreign_doc=copy.deepcopy(doc);foreign_doc['dependency_sha256']['semantics/rig-plan.json']=sha(fp)
            foreign_doc['dependency_sha256']['semantics/rig-semantics.json']=sha(fw);foreign_doc['character']['rig_semantics']['sha256']=sha(fw);dump(fd,foreign_doc)
            foreign_before=inventory(foreign)
            command=[str(ui_exe),str(ordinary),str(project),reviewed,str(relocated/'project.json'),str(fd),sha(fd)]
            staged_capture=base/'accepted-capture'
            if capture_dir is not None:command.append(str(staged_capture))
            if scale_ui or scale_review_ui:
                sentinel=base/'scale-ui-disposable.txt'
                with sentinel.open('x') as owned:owned.write('Fate generic scale UI disposable fixture v1')
                scale_wrapper_stamp=w.stat().st_mtime_ns
                command.append('--scale-review-panel' if scale_review_ui else '--scale-panel')
            try:
                ui_run=subprocess.run(command,capture_output=True,timeout=120)
            except subprocess.TimeoutExpired as exc:
                if scale_review_ui:
                    (base/'scale-review.stdout').write_bytes(exc.stdout or b'')
                    (base/'scale-review.stderr').write_bytes(exc.stderr or b'')
                raise
            if scale_review_ui:
                (base/'scale-review.stdout').write_bytes(ui_run.stdout)
                (base/'scale-review.stderr').write_bytes(ui_run.stderr)
                (base/'scale-review.exit').write_text(str(ui_run.returncode)+'\n')
            # Preserve actual native UI stdout bytes before later legacy
            # probes. Do not hash a later subprocess (or normalized text).
            ui_stdout=ui_run.stdout
            assert inventory(foreign)==foreign_before
            print(ui_stdout.decode('utf-8'))
            assert ui_run.returncode==0,(ui_run.returncode,ui_stdout,ui_run.stderr)
            assert inventory(root)==inventory(relocated)==baseline and inventory(ordinary_root)==ordinary_before
            if scale_review_ui:
                assert b'ACTUAL_GENERIC_SCALE_REVIEW_UI' in ui_stdout
                pixels=[line.split(',') for line in ui_stdout.decode('utf-8').splitlines() if line.startswith('GenericScaleReviewPixels,')]
                assert len(pixels)==2 and [int(row[1]) for row in pixels]==[2,0] and int(pixels[0][2])>=16 and int(pixels[1][2])==0
                assert not (base/'scale-ui.fate-display-scale.json').exists() and not (base/'stale-ui.fate-display-scale.json').exists()
                assert w.stat().st_mtime_ns==scale_wrapper_stamp and sentinel.read_text()=='Fate generic scale UI disposable fixture v1'
                proof={'actual_generic_branch_scale_ab':True,'branch':'wing-a','native_key_indices':[2,0],
                       'changed_rgba_pixels':[int(row[2]) for row in pixels],'protected_vertices':45,
                       'source_and_ordinary_unchanged':True,'no_save_as':True,'production_admitted':False,'art_accepted':False,
                       'reviewed_project_sha256':reviewed,'raw_stdout_sha256':sha(base/'scale-review.stdout'),
                       'raw_stderr_sha256':sha(base/'scale-review.stderr'),'raw_exit_sha256':sha(base/'scale-review.exit')}
                dump(base/'scale-review-receipt.json',proof);print(json.dumps(proof,sort_keys=True))
                return
            if scale_ui:
                output=base/'scale-ui.fate-display-scale.json'
                rows=[line.split() for line in ui_stdout.decode('utf-8').splitlines() if line.startswith('SCALE_UI_UNSIGNED ')]
                assert rows==[['SCALE_UI_UNSIGNED',sha(output)]]
                local=json.loads(output.read_bytes())
                assert local['unsigned'] and not local['production_admitted'] and local['group_id']=='wing-a'
                assert local['source']['project_sha256']==reviewed and local['source']['dependency_sha256']==deps
                assert len(local['keys'])==5 and all(abs(x-y)<1e-6 for x,y in zip(local['keys'][2]['scale_xyz'],[1.1,.9,1.05],strict=True))
                assert not (base/'stale-ui.fate-display-scale.json').exists()
                assert w.stat().st_mtime_ns==scale_wrapper_stamp and sentinel.read_text()=='Fate generic scale UI disposable fixture v1'

        negatives=[]
        def restore():
            for n,data in originals.items():
                f=root/n
                if f.is_symlink():f.unlink()
                f.write_bytes(data)
        def stated(d):
            dump(project,d);return sha(project)
        def refresh(d,ww):
            ww['plan']['sha256']=sha(p);dump(w,ww)
            d['dependency_sha256']['semantics/rig-plan.json']=sha(p)
            d['dependency_sha256']['semantics/rig-semantics.json']=sha(w)
            d['character']['rig_semantics']['sha256']=sha(w)
        def invalid(label,edit,want,stale=False):
            d=copy.deepcopy(doc);ww=copy.deepcopy(wrapper);pp=copy.deepcopy(plan)
            try:
                edit(d,ww,pp);current=stated(d)
                call(exe,project,reviewed if stale else current,want)
                negatives.append(label)
            finally:restore()
        def planedit(edit):
            def f(d,ww,pp):edit(pp);dump(p,pp);refresh(d,ww)
            return f
        def wrapped(edit):
            def f(d,ww,pp):
                edit(ww);dump(w,ww)
                d['dependency_sha256']['semantics/rig-semantics.json']=sha(w)
                d['character']['rig_semantics']['sha256']=sha(w)
            return f
        def actor(edit):return lambda d,w,p:edit(d['character'])
        invalid('old reviewed digest with fully rehashed legitimate semantic kind',planedit(lambda p:p['semantic_groups'][4].update(kind='tentacle')),'reviewed Project digest mismatch',True)
        invalid('omitted sidecar link',actor(lambda a:a.pop('rig_semantics')),'missing required member')
        invalid('old precise profile cannot consume new sidecar',lambda d,w,p:d.update(profile='authored-precision-scene-clip'),'unsupported member: rig_semantics')
        invalid('wrong direct wrapper sha',actor(lambda a:a['rig_semantics'].update(sha256='0'*64)),'V2 generic rig wrapper checksum mismatch')
        invalid('wrapper unconsumed from closure',lambda d,w,p:d['dependency_sha256'].pop('semantics/rig-semantics.json'),'undeclared dependency')
        invalid('plan unconsumed from closure',lambda d,w,p:d['dependency_sha256'].pop('semantics/rig-plan.json'),'undeclared dependency')
        invalid('extra closure member',lambda d,w,p:d['dependency_sha256'].update({'unknown.json':'0'*64}),'unconsumed dependencies')
        invalid('wrong wrapper asset digest',wrapped(lambda w:w.update(asset_sha256='0'*64)),'wrapper asset digest mismatch')
        invalid('wrong wrapper asset type',wrapped(lambda w:w.update(asset_sha256=[])),'wrapper asset digest mismatch')
        invalid('wrong wrapper version',wrapped(lambda w:w.update(version=1.0)),'wrapper version unsupported')
        invalid('extra wrapper member',wrapped(lambda w:w.update(approved=True)),'unsupported member')
        invalid('bad plan direct sha',wrapped(lambda w:w['plan'].update(sha256='0'*64)),'V2 generic rig plan checksum mismatch')
        invalid('bad nested link type',wrapped(lambda w:w.update(plan=[])),'expected object')
        invalid('traversal path',wrapped(lambda w:w['plan'].update(path='../motion.json')),'invalid signed file reference')
        invalid('absolute path',actor(lambda a:a['rig_semantics'].update(path='/outside.json')),'invalid signed file reference')
        invalid('alias existing consumed wrapper',actor(lambda a:a['rig_semantics'].update(path='motion.json',sha256=deps['motion.json'])),'wrapper aliases')
        invalid('alias wrapper as plan',wrapped(lambda w:w['plan'].update(path='rig-semantics.json')),'plan aliases')
        invalid('foreign stable group root',planedit(lambda p:p['semantic_groups'][0].update(root='b:Foreign')),'unknown stable ID')
        invalid('duplicate bone id',planedit(lambda p:p['bone_ids'][1].update(id=p['bone_ids'][0]['id'])),'duplicate or non-bone stable ID')
        invalid('nondeform bone',planedit(lambda p:p['bone_ids'][1].update(bone=p['mesh_object'])),'duplicate or non-bone stable ID')
        invalid('incomplete branch',planedit(lambda p:p['semantic_groups'][0]['bones'].pop()),'not a complete actual subtree')
        invalid('overlapping branch',planedit(lambda p:p['semantic_groups'].append(dict(p['semantic_groups'][0],id='overlap'))),'overlapping groups')
        invalid('missing deform bone',planedit(lambda p:p['bone_ids'].pop()),'declared and actual deform counts differ')
        invalid('leaked runtime control',planedit(lambda p:p['excluded_control_objects'].append(p['rig_object'])),'excluded control')
        invalid('neutral morph mismatch',planedit(lambda p:p.update(shape_targets=['Foreign'])),'neutral position-only morph ownership')
        def duplicate(d,ww,pp):
            raw=w.read_text();w.write_text(raw.replace('"version": 1','"version": 1, "version": 1'))
            d['dependency_sha256']['semantics/rig-semantics.json']=sha(w);d['character']['rig_semantics']['sha256']=sha(w)
        invalid('duplicate wrapper member',duplicate,'duplicate JSON member')
        def nonbone(d,ww,pp):
            alternate=copy.deepcopy(clip);alternate['tracks'][0]['node']=plan['mesh_object'];dump(motion,alternate)
            d['dependency_sha256']['motion.json']=sha(motion);d['character']['motion']['sha256']=sha(motion)
        # Prove same named object track actually decodes via ordinary v1,
        # rather than treating a malformed motion as semantic refusal.
        d=copy.deepcopy(doc);nonbone(d,copy.deepcopy(wrapper),copy.deepcopy(plan))
        legacy=copy.deepcopy(d);legacy['version']=1
        legacy.pop('profile');legacy.pop('dependency_sha256')
        legacy['character'].pop('asset_manifest_sha256');legacy['character'].pop('rig_semantics')
        try:
            stated(legacy)
            run=subprocess.run([str(exe),'legacy',str(project),'unused'],capture_output=True,text=True,timeout=30)
            assert run.returncode==0,(run.returncode,run.stderr)
        finally:restore()
        invalid('actual valid named clip nondeform object track',nonbone,'clip targets non-deform node')
        # Old explicit profile with the original motion and original eight
        # dependencies still exercises the original precision receipt.
        d=copy.deepcopy(doc);d['profile']='authored-precision-scene-clip'
        d['character'].pop('rig_semantics')
        for k in ('semantics/rig-plan.json','semantics/rig-semantics.json'):d['dependency_sha256'].pop(k)
        try:
            old=call(exe,project,stated(d))
            assert old['profile']==d['profile'] and 'rig_semantics' not in old
            assert old['dependency_sha256']==d['dependency_sha256'] and old['samples']==receipt['samples']
        finally:restore()
        def oversized_wrapper(d,ww,pp):
            w.write_bytes(w.read_bytes()+b' '*(64*1024))
            d['dependency_sha256']['semantics/rig-semantics.json']=sha(w)
            d['character']['rig_semantics']['sha256']=sha(w)
        def oversized_plan(d,ww,pp):
            p.write_bytes(p.read_bytes()+b' '*(1024*1024));refresh(d,ww)
        invalid('wrapper signed but exceeds byte cap',oversized_wrapper,'over import budget')
        invalid('plan signed but exceeds byte cap',oversized_plan,'over import budget')
        for path,label in ((p,'plan'),(w,'wrapper')):
            path.write_bytes(path.read_bytes()+b' ')
            try:call(exe,project,reviewed,'checksum mismatch');negatives.append('actual '+label+' bytes tampered')
            finally:restore()
            path.unlink()
            try:call(exe,project,reviewed,'not regular Project-local file');negatives.append('missing '+label)
            finally:restore()
        external=base/'foreign-plan.json';external.write_bytes(p.read_bytes());p.unlink();p.symlink_to(external)
        try:call(exe,project,reviewed,'not regular Project-local file');negatives.append('exact same-byte symlink refused')
        finally:restore()
        # The same source with a changed opaque kind is valid only under its own newly reviewed SHA.
        d=copy.deepcopy(doc);ww=copy.deepcopy(wrapper);pp=copy.deepcopy(plan)
        planedit(lambda p:p['semantic_groups'][4].update(kind='tentacle'))(d,ww,pp)
        try:
            other=call(exe,project,stated(d))
            assert other['rig_semantics']['groups'][4]['kind']=='tentacle'
            assert other['pose_skin_sha256']==receipt['pose_skin_sha256']
        finally:restore()
        r=subprocess.run([str(exe),'physical-owner',str(project),reviewed],capture_output=True,text=True,timeout=30)
        assert r.returncode==1 and 'requires humanoid-routed-physical profile' in r.stderr
        negatives.append('physical owner refuses generic profile')
        output=root/'forbidden-bundle'
        try:stage.stage(root,project,exe,root/'missing-kernel',output,verify=False)
        except ValueError as err:assert 'Project v2 is review-only' in str(err)
        else:raise AssertionError('V2 generic project staged')
        assert not output.exists();negatives.append('ordinary stage refusal before output')
        assert inventory(root)==baseline and call(exe,project,reviewed)==receipt
        if capture_dir is not None:
            from native_generic_creator_capture import publish_capture
            publish_capture(staged_capture,capture_dir,receipt,rig,ui_stdout)
        print(json.dumps({'test':'actual generic rig semantic sidecar and authored precision review-only',
            'project_sha256':reviewed,'dependencies':deps,'negative_cases':negatives,'semantic_counts':{'nodes':20,'bones':18,'groups':7},
            'measurement':measurements,'native_key_samples':5,'native_midpoint_samples':0,'base_skin_only':True,
            'cold_and_relocated_exact':True,'inputs_unchanged':True,'creator_admitted':False,'production_admitted':False},sort_keys=True))


if __name__=='__main__':
    args=sys.argv[3:]
    assert args in ([],['--owner']) or (len(args)==2 and args[0] in ('--scale-layer','--scale-editor-controller')) or (len(args)==2 and args[0] in ('--scale-ui','--scale-review-ui')) or (len(args) in (2,4) and args[0]=='--ui' and (len(args)==2 or args[2]=='--capture'))
    main(*(Path(p).resolve() for p in sys.argv[1:3]),owner_check=args==['--owner'],
        ui_exe=Path(args[1]).resolve() if len(args)>=2 and args[0] in ('--ui','--scale-ui','--scale-review-ui') else None,
        capture_dir=Path(args[3]) if len(args)==4 else None,
        scale_exe=Path(args[1]).resolve() if len(args)==2 and args[0]=='--scale-layer' else None,
        scale_controller_exe=Path(args[1]).resolve() if len(args)==2 and args[0]=='--scale-editor-controller' else None,
        scale_ui=len(args)==2 and args[0]=='--scale-ui',scale_review_ui=len(args)==2 and args[0]=='--scale-review-ui')
