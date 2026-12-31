#!/usr/bin/env python3
"""Real constrained-source and independently baked Blender witnesses to explicit
signed V2 precision audit. Test-only; no runtime controller or product sign.
"""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

from native_project_v2_precision_fixture import sha, dump, inventory, call
from native_project_v2_dcc_precision_fixture import ActualRig, GLB_SHA, TIMES, EPS, digest, flat, diff

REPORT_SHA='3ce8cf9b92110c98afc9310a5a7e96b3451563cfb1b4f4f2863262fd5ee63d62'
SOURCE_ARCHIVE_SHA='cac4636983cff9977553ebf7ed77f5430bb301e399b6277b2462cc4530b45040'
NEUTRAL_BLEND='34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997'
NEUTRAL_PLAN='18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513'
NEUTRAL_STAGE='b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b'
CLIPS={
    'grasp-a':('5e71e0759b40df67cc52662035092e91f1a87299992666f41e42eed6d1f5ebe9',['GraspA','GraspA_End']),
    'tail':('015f2c2125d27a18020c7da653d77750faca70f34986aed2fec3437b1456e5b5',['TailPivot','TailLink','TailEnd']),
    'wing-a':('c1d0b98ff48d9c98ec5f16aa01608b59984b36a09fa08643677d1841c62249f3',['WingA','WingA_Ray1','WingA_Ray2'])}

def read(p):return json.loads(p.read_bytes())
def unique_map(rig,rows):
    assert len(rows)==54
    result=[]
    for p in rig.positions:
        matches=[i for i,q in enumerate(rows) if diff(p,q)<=1e-5]
        assert len(matches)==1,'ambiguous/missing neutral GLB to actual DCC vertex'
        result.append(matches[0])
    assert sorted(result)==list(range(54)),'neutral correspondence not bijective'
    return result

def world_rows(rig,clip,sample,key):
    bones=sample[key];assert set(bones)==set(rig.names[:18])
    # These raw controller receipts witness 18 deform bones only. The two
    # non-bone object nodes have no authored track; use exact static GLB TRS.
    default=rig.world(clip,0)
    for i in (18,19):assert rig.names[i] not in bones and rig.parents.get(i) not in range(18)
    return [bones[name] for name in rig.names[:18]]+default[18:]

def source_numeric(rig,clip,samples,prior,expected_mapping=None):
    assert len(samples)==len(prior['actual_pose_samples'])==9
    mapping=unique_map(rig,samples[0]['source_skin_rows'])
    assert unique_map(rig,samples[0]['baked_skin_rows'])==mapping
    if expected_mapping is not None:assert mapping==expected_mapping
    maxima={'source_baked_matrix':0.,'source_baked_skin_m':0.,'source_LBS_m':0.,'baked_LBS_m':0.,
        'source_vs_key_FK':0.,'baked_vs_key_FK':0.}
    for i,(sample,old) in enumerate(zip(samples,prior['actual_pose_samples'],strict=True)):
        t=i/8;assert sample['seconds']==old['seconds']==t and sample['frame']==old['frame']==1+12*t
        assert digest(sample['baked_world_rows'])==old['actual_native_world_rows_sha256'],'baked actual rows differ from prior handoff receipt'
        sw=world_rows(rig,clip,sample,'source_world_rows');bw=world_rows(rig,clip,sample,'baked_world_rows')
        ss=sample['source_skin_rows'];bs=sample['baked_skin_rows'];assert len(ss)==len(bs)==54
        a=max(diff(flat(x),flat(y)) for x,y in zip(sw,bw,strict=True));b=max(diff(x,y) for x,y in zip(ss,bs,strict=True))
        assert abs(a-sample['matrix_delta'])<=1e-12 and abs(b-sample['skin_delta'])<=1e-12
        maxima['source_baked_matrix']=max(maxima['source_baked_matrix'],a);maxima['source_baked_skin_m']=max(maxima['source_baked_skin_m'],b)
        for rows,skin,label in ((sw,ss,'source'),(bw,bs,'baked')):
            lbs=rig.skin(rows);err=max(diff(p,skin[mapping[j]]) for j,p in enumerate(lbs))
            maxima[label+'_LBS_m']=max(maxima[label+'_LBS_m'],err)
            if t in TIMES:
                fk=rig.world(clip,t);e=max(diff(flat(x),flat(y)) for x,y in zip(rows,fk,strict=True))
                maxima[label+'_vs_key_FK']=max(maxima[label+'_vs_key_FK'],e)
    assert max(maxima.values())<=EPS,maxima
    return mapping,maxima

def verify_source(repo):
    base=repo/'native/authoring/character';neutral=base/'generic-rig-handoff-import-proof/actual3'
    asset=neutral/'actual-technical-neutral.glb';rig=ActualRig(asset)
    stage=read(neutral/'stage-receipt.json');assert sha(neutral/'stage-receipt.json')==NEUTRAL_STAGE and sha(neutral/'plan.json')==NEUTRAL_PLAN
    assert stage['source_blend_sha256']==NEUTRAL_BLEND and stage['proof']['glb_sha256']==GLB_SHA
    proof=base/'generic-control-bake-proof/actual1';report_path=proof/'actual-path-free-report.json'
    assert sha(report_path)==REPORT_SHA;report=read(report_path)
    assert report['source_archive_sha256']==SOURCE_ARCHIVE_SHA and report['create_exit']==report['cold_exit']==0
    assert report['native_runtime_tested'] is report['runtime_signed'] is report['art_accepted'] is False
    paths=report['public_raw_receipts'];expected={'actual-cold.json','actual-control-test.json'}|{f'{g}/{name}' for g in CLIPS for name in ('control-plan.json','cold.json','bake/motion-plan.json','bake/receipt.json','bake/unsigned/motion.json','bake/unsigned/receipt.json')}
    assert set(paths)==expected and all(sha(proof/n)==h for n,h in paths.items())
    cold=read(proof/'actual-cold.json');test=read(proof/'actual-control-test.json')
    assert set(cold['exact_cold_clips'])==set(CLIPS) and len(test['actual_negatives'])==report['actual_negative_count']==25
    old_clips={row['group']:row for row in report['actual_clips']};assert set(old_clips)==set(CLIPS)
    out={};shared_map=None
    for name,(pin,tracks) in CLIPS.items():
        folder=proof/name;source=folder/'bake/unsigned/motion.json';clip=read(source)
        bake=read(folder/'bake/receipt.json');prior=read(folder/'bake/unsigned/receipt.json')
        control=read(folder/'control-plan.json');plan=read(folder/'bake/motion-plan.json');c=read(folder/'cold.json')
        assert sha(source)==pin==bake['unsigned_motion_json_sha256']==prior['motion_json_sha256']
        assert bake['unsigned_motion_receipt_sha256']==sha(folder/'bake/unsigned/receipt.json')
        assert bake['control_plan_sha256']==sha(folder/'control-plan.json') and bake['baked_motion_plan_sha256']==prior['motion_plan_sha256']==sha(folder/'bake/motion-plan.json')
        assert c['exact_cold_review'] and c['source_files_unchanged'] and c['receipt_sha256']==sha(folder/'bake/receipt.json')
        assert bake['control_source_sha256']==old_clips[name]['control_blend_sha256'] and bake['baked_source_sha256']==prior['action_blend_sha256']==old_clips[name]['baked_blend_sha256']
        assert bake['neutral_glb_sha256']==prior['neutral_glb_sha256']==GLB_SHA and bake['neutral_source_sha256']==prior['neutral_blend_sha256']==NEUTRAL_BLEND
        assert bake['neutral_plan_sha256']==prior['neutral_plan_sha256']==NEUTRAL_PLAN and bake['neutral_stage_receipt_sha256']==prior['neutral_stage_receipt_sha256']==NEUTRAL_STAGE
        assert bake['source_files_unchanged'] and prior['source_files_unchanged'] and bake['runtime_signed'] is prior['runtime_signed'] is False
        assert plan==control['motion'] and plan['group_id']==prior['semantic_group']==name and prior['selected_track_names']==tracks
        assert [r['deform'] for r in control['pairs']]==tracks and plan['track_ids']==prior['selected_track_ids']==['b:'+n for n in tracks]
        assert clip['version']==1 and clip['duration_seconds']==1 and set(tracks)=={x['node'] for x in clip['tracks']}
        assert all([k[0] for k in x['rotation_xyzw']]==TIMES and x['rotation_xyzw'][0][1:]==x['rotation_xyzw'][-1][1:] for x in clip['tracks'])
        mapping,metrics=source_numeric(rig,clip,bake['samples'],prior,shared_map);shared_map=mapping
        out[name]=(source,clip,bake,prior,tracks,metrics)
    return asset,rig,shared_map,out

def native_compare(receipt,rig,clip,bake,tracks,mapping):
    assert receipt['node_names']==rig.names and set(receipt['resolved_track_nodes'])==set(tracks) and receipt['sample_vertex_count']==54
    related_nodes,related_vertices=rig.related(tracks);neutral=None;neutral_skin=None;moved=0
    maxima={k:0. for k in ('native_vs_source_bone','native_vs_baked_bone','native_vs_GLB_FK','native_vs_source_skin_m','native_vs_baked_skin_m','native_vs_GLB_LBS_m','raw_unrelated_m')}
    def check(key,a,b,eps=EPS):
        e=diff(a,b);maxima[key]=max(maxima[key],e);assert e<=eps,(key,e,eps)
    for row,sample,t in zip(receipt['samples'],bake['samples'][::2],TIMES,strict=True):
        assert row['seconds']==sample['seconds']==t and len(row['pose'])==20 and len(row['skin'])==1
        body=row['skin'][0];assert body['stream']==body['skin']==0 and len(body['positions'])==54
        pose=row['pose'];skin=body['positions'];fk=rig.world(clip,t);lbs=rig.skin(fk)
        if neutral is None:neutral=pose;neutral_skin=skin
        for i,p in enumerate(pose):
            if i<18:
                check('native_vs_source_bone',p,flat(sample['source_world_rows'][rig.names[i]]))
                check('native_vs_baked_bone',p,flat(sample['baked_world_rows'][rig.names[i]]))
            check('native_vs_GLB_FK',p,flat(fk[i]))
            if i not in related_nodes or t==1:assert p==neutral[i]
        count=0
        for i,p in enumerate(skin):
            check('native_vs_source_skin_m',p,sample['source_skin_rows'][mapping[i]])
            check('native_vs_baked_skin_m',p,sample['baked_skin_rows'][mapping[i]])
            check('native_vs_GLB_LBS_m',p,lbs[i])
            if i not in related_vertices:
                assert p==neutral_skin[i];check('raw_unrelated_m',p,rig.positions[i],1e-5)
            if t==1:assert p==neutral_skin[i]
            if i in related_vertices and diff(p,neutral_skin[i])>1e-5:count+=1
        assert count==0 if t in (0,1) else count>0
        moved+=count
    return dict(maxima,moved_vertex_samples=moved,source_bone_samples=90,baked_bone_samples=90,
                glb_node_samples=100,source_skin_vertex_samples=270,baked_skin_vertex_samples=270,
                exact_unrelated_and_loop_return=True,strict_oracle_pass=True)

def main(repo,exe):
    asset,rig,mapping,sources=verify_source(repo)
    # Independent in-memory negative witnesses: exact prior rows and a
    # bijection cannot be bypassed by reordering or declaring new deltas.
    _,clip,bake,prior,_,_=sources["grasp-a"]
    source_negatives=[]
    for label in ("ambiguous neutral vertex", "altered baked matrix", "self-reported changed source skin"):
        bad=copy.deepcopy(bake["samples"])
        if label=="ambiguous neutral vertex":bad[0]["source_skin_rows"][1]=bad[0]["source_skin_rows"][0]
        elif label=="altered baked matrix":bad[2]["baked_world_rows"]["GraspA"][0][3]+=.1
        else:
            bad[2]["source_skin_rows"][0][0]+=.1
            bad[2]["skin_delta"]=max(diff(a,b) for a,b in zip(bad[2]["source_skin_rows"],bad[2]["baked_skin_rows"],strict=True))
        try:source_numeric(rig,clip,bad,prior,mapping)
        except AssertionError:source_negatives.append(label)
        else:raise AssertionError("accepted altered DCC witness: "+label)
    spec=importlib.util.spec_from_file_location('native_stage',repo/'native/stage_native_project.py')
    stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
    results={}
    with tempfile.TemporaryDirectory(prefix='fate-v2-control-bake-') as tmp:
        base=Path(tmp).resolve()
        for group,(source,clip,bake,prior,tracks,source_metrics) in sources.items():
            root=base/group;root.mkdir()
            shutil.copyfile(asset,root/'character.glb');shutil.copyfile(source,root/'motion.json')
            for name in ('navigation.asset.json','navigation_ring.glb'):shutil.copyfile(repo/'native/fixtures'/name,root/name)
            dump(root/'recipe.json',{'version':1,'id':'generic-control-bake-technical-room','steps':[]})
            dump(root/'lock.json',{'version':1,'packages':[]})
            dump(root/'material.json',{'version':1,'materials':{'GenericTechnical':{'semantic':'Generic'}}})
            manifest=root/'actor.asset.json';dump(manifest,{'asset':{'id':'fate.technical.control-bake.'+group,'type':'CharacterAsset','version':'0.1.0'},
                'runtime':{'format':'glb','entry':'character.glb','sha256':GLB_SHA},
                'compatibility':{'engine':'>=0.1.0','fate_asset_protocol':'>=0.1 <0.2'},'dependencies':[],
                'license':{'id':'MIT','redistribution':True},'provenance':{'author':'Fate Engine','source':'actual original Blender constrained-to-deform technical bake'}})
            names=['character.glb','navigation.asset.json','navigation_ring.glb','recipe.json','lock.json','actor.asset.json','material.json','motion.json']
            deps={name:sha(root/name) for name in names}
            doc={'version':2,'profile':'authored-precision-scene-clip','recipe':'recipe.json','brick_lockfile':'lock.json',
                 'asset_manifest':'navigation.asset.json','dependency_sha256':deps,'character':{'asset_manifest':'actor.asset.json',
                 'asset_manifest_sha256':deps['actor.asset.json'],'position_meters':[2,0,0],'binding':'scene',
                 'material_profile':{'path':'material.json','sha256':deps['material.json']},
                 'motion':{'path':'motion.json','sha256':deps['motion.json']},'presentation_pose_hz':12}}
            project=root/'project.json';dump(project,doc);reviewed=sha(project);baseline=inventory(root)
            receipt=call(exe,project,reviewed)
            assert receipt['profile']==doc['profile'] and receipt['sampler']=='authored-precision' and receipt['production_admitted'] is False
            assert receipt['project_sha256']==reviewed and receipt['dependency_sha256']==deps
            assert receipt['manifest_sha256']==deps['actor.asset.json'] and receipt['glb_sha256']==GLB_SHA
            assert receipt['motion_sha256']==deps['motion.json']==CLIPS[group][0] and receipt['material_sha256']==deps['material.json']
            assert receipt['scene_sha256']==deps['navigation_ring.glb'] and receipt['recipe_sha256']==deps['recipe.json']
            report=native_compare(receipt,rig,clip,bake,tracks,mapping)
            assert call(exe,project,reviewed)==receipt
            # A fresh relocation of the read-only audit input, not a shipping NativeBundle.
            relocated=base/(group+'-relocated');shutil.copytree(root,relocated)
            assert call(exe,relocated/'project.json',reviewed)==receipt and inventory(relocated)==baseline
            negatives=[]
            def invalid(label,edit,want,original_digest=False):
                bad=copy.deepcopy(doc);edit(bad);dump(project,bad)
                try:call(exe,project,reviewed if original_digest else sha(project),want)
                finally:dump(project,doc)
                negatives.append(label)
            invalid('outer unreviewed',lambda x:x['character'].update(position_meters=[3,0,0]),'reviewed Project digest mismatch',True)
            invalid('omitted consumed motion',lambda x:x['dependency_sha256'].pop('motion.json'),'undeclared dependency')
            invalid('wrong manifest link',lambda x:x['character'].update(asset_manifest_sha256='0'*64),'V2 Character manifest checksum mismatch')
            for filename,want in [('motion.json','Character motion checksum mismatch'),('character.glb','checksum mismatch')]:
                p=root/filename;raw=p.read_bytes();p.write_bytes(raw+b' ')
                try:call(exe,project,reviewed,want)
                finally:p.write_bytes(raw)
                negatives.append('actual byte tamper '+filename)
            # Same valid signed clip format, different legitimate Action: a different reviewed
            # descriptor may audit independently, but cannot impersonate the exact pinned Action.
            alternate=next(k for k in CLIPS if k!=group);p=root/'motion.json';raw=p.read_bytes()
            shutil.copyfile(sources[alternate][0],p)
            try:call(exe,project,reviewed,'Character motion checksum mismatch')
            finally:p.write_bytes(raw)
            negatives.append('substituted genuine other baked Action')
            direct=repo/'native/authoring/character/generic-motion-handoff-proof/actual1'/group/'unsigned/motion.json'
            assert sha(direct)!=deps['motion.json']
            shutil.copyfile(direct,p)
            try:call(exe,project,reviewed,'Character motion checksum mismatch')
            finally:p.write_bytes(raw)
            negatives.append('substituted prior direct Action, distinct from control bake')
            output=root/'forbidden-bundle'
            try:stage.stage(root,project,exe,root/'missing-kernel',output,verify=False)
            except ValueError as err:assert 'Project v2 is review-only' in str(err)
            else:raise AssertionError('V2 DCC audit input was staged')
            assert not output.exists();negatives.append('ordinary stage refusal before output')
            assert inventory(root)==baseline and call(exe,project,reviewed)==receipt
            results[group]={'project_sha256':reviewed,'dependencies':deps,'pose_skin_sha256':receipt['pose_skin_sha256'],
                'native_measurements':report,'dcc_source_measurements':source_metrics,'negative_cases':negatives,'cold_and_relocated_exact':True,'audit_inputs_unchanged':True}
    print(json.dumps({'test':'actual Blender constrained control bake signed precision read-only audit','glb_sha256':GLB_SHA,
        'dcc_control_proof_report_sha256':REPORT_SHA,'verified_dcc_source_and_baked_samples':27,
        'verified_vertex_mapping':mapping,'source_witness_negative_cases':source_negatives,'native_authored_key_samples':15,
        'native_midpoint_samples':0,'base_skin_only':True,'results':results,'runtime_editor_bundle_refused':True,
        'production_admitted':False,'art_accepted':False},sort_keys=True))

if __name__=='__main__':main(*(Path(p).resolve() for p in sys.argv[1:]))
