"""Actual reviewed generic owner -> unsigned scale layer; independent DCC rows."""
import copy
import json
import os
from pathlib import Path
import subprocess
import selectors
import stat
import tempfile
import time

from native_project_v2_precision_fixture import sha, inventory
from native_project_v2_control_bake_fixture import flat, diff, EPS
from native_project_v2_dcc_precision_fixture import matrix,mul


def check_scale_layer(repo, exe, project, reviewed, owner_receipt, rig, mapping, relocated, baseline):
    proof=repo/'native/authoring/character/generic-display-scale-proof/actual1/receipt.json'
    assert sha(proof)=='6b61c630428f82f53f0f10dc0087b8f56a29fc1030a57b8d5820841875a8d31e'
    evidence=json.loads(proof.read_bytes())
    assert evidence['underlying_motion_sha256']==owner_receipt['motion_sha256']
    assert evidence['neutral_glb_sha256']==owner_receipt['glb_sha256']
    assert evidence['neutral_plan_sha256']==owner_receipt['rig_semantics']['plan_sha256']
    output=project.parent.parent/'wing.fate-display-scale.json'
    def run(*args, good=True):
        p=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=35)
        assert (p.returncode==0)==good,(p.returncode,p.stdout,p.stderr)
        return json.loads(p.stdout) if good else p.stderr
    result=run('create',project,reviewed,proof,output)
    layer=result['evaluation'];digest=result['draft_sha256']
    assert sha(output)==digest
    doc=json.loads(output.read_bytes())
    assert doc['unsigned'] and not doc['production_admitted']
    assert doc['source']['dependency_sha256']==owner_receipt['dependency_sha256']
    assert layer['root_bone_id']=='b:WingA' and layer['group_id']=='wing-a'
    assert (layer['affected'],layer['unaffected'],layer['changed_frames'])==(9,45,3)
    assert layer['scales']==[k[1:] for k in evidence['component_track_draft']['keys']]
    related_nodes,related_vertices=rig.related(evidence['branch'])
    max_matrix=0.;max_skin=0.
    for f,base,dcc in zip(layer['frames'],owner_receipt['samples'],evidence['samples'][::2],strict=True):
        assert f['seconds']==base['seconds']==dcc['phase']
        for i,p in enumerate(f['pose']):
            if i<18:
                error=diff(p,flat(dcc['actual_scaled_world_rows'][rig.names[i]]));max_matrix=max(max_matrix,error)
                assert error<=EPS
            if i not in related_nodes:assert p==base['pose'][i]
        for i,p in enumerate(f['skin'][0]['positions']):
            error=diff(p,dcc['actual_scaled_skin_rows'][mapping[i]]);max_skin=max(max_skin,error)
            assert error<=EPS
            if i not in related_vertices:assert p==base['skin'][0]['positions'][i]
    assert layer['frames'][0]==(layer['frames'][-1] | {'seconds':0.})
    changed=result['edited_evaluation']
    assert changed['frames'][2]!=layer['frames'][2] and changed['scales'][2]!=layer['scales'][2]
    assert all(changed['frames'][i]==layer['frames'][i] for i in (0,1,3,4))
    # New artist edit is not claimed to have a Blender witness. Independently
    # derive its affine matrix from actual unscaled reviewed key plus local
    # diagonal scale, then use exact GLB palette/weights for all skin rows.
    base=owner_receipt['samples'][2];root=rig.names.index('WingA')
    w=matrix(base['pose'][root]);inv=[[w[j][i] for j in range(3)]+[0.] for i in range(3)]
    for i in range(3):inv[i][3]=-sum(inv[i][j]*w[j][3] for j in range(3))
    inv.append([0.,0.,0.,1.])
    diag=[[0.]*4 for _ in range(4)]
    for i,v in enumerate(changed['scales'][2]):diag[i][i]=v
    diag[3][3]=1.
    affine=mul(mul(w,diag),inv)
    expected=[mul(affine,matrix(p)) if i in related_nodes else matrix(p) for i,p in enumerate(base['pose'])]
    edited_frame=changed['frames'][2]
    for i,p in enumerate(edited_frame['pose']):
        assert diff(p,flat(expected[i]))<=EPS
        if i not in related_nodes:assert p==base['pose'][i]
    for i,p in enumerate(edited_frame['skin'][0]['positions']):
        assert diff(p,rig.skin(expected)[i])<=EPS
        if i not in related_vertices:assert p==base['skin'][0]['positions'][i]
    edited_path=output.with_name('edited.fate-display-scale.json')
    assert sha(edited_path)==result['edited_sha256'] and sha(output)==digest
    assert run('open',project,reviewed,edited_path,result['edited_sha256'])==changed
    assert run('open',project,reviewed,output,digest)==layer
    assert run('open',relocated/'project.json',reviewed,output,digest)==layer
    negatives=[]
    for name, mutation in (
        ('foreign source',lambda x:x['source'].update(glb_sha256='0'*64)),
        ('clock',lambda x:x['keys'][2].update(seconds=.6)),
        ('root',lambda x:x.update(root_bone_id='b:Chassis')),
        ('unknown flag',lambda x:x.update(reviewed=True)),
        ('limit',lambda x:x['keys'][2].update(scale_xyz=[1.26,1,1])),
        ('endpoint',lambda x:x['keys'][4].update(scale_xyz=[1.1,1,1])),
        ('group',lambda x:x.update(group_id='foreign')),
    ):
        trial=copy.deepcopy(doc);mutation(trial)
        path=output.with_name(name.replace(' ','-')+'.fate-display-scale.json')
        path.write_text(json.dumps(trial,sort_keys=True,indent=2)+'\n')
        assert run('open',project,reviewed,path,sha(path),good=False)
        negatives.append(name)
    duplicate=output.with_name('duplicate.fate-display-scale.json')
    duplicate.write_text('{"unsigned":true,'+output.read_text()[1:])
    assert run('open',project,reviewed,duplicate,sha(duplicate),good=False);negatives.append('duplicate field')
    link=output.with_name('linked.fate-display-scale.json');link.symlink_to(output)
    assert run('open',project,reviewed,link,digest,good=False);negatives.append('symlink')
    # Retain the actual native source owner before changing only the
    # generated disposable clone. Exact canonical paths, single links,
    # descriptor and Recipe digests and inode are verified before writing.
    stale=output.with_name('stale.fate-display-scale.json')
    root=project.parent;temp=root.parent;recipe=root/'recipe.json'
    assert temp.name.startswith('fate-v2-generic-semantic-') and temp.parent==Path(tempfile.gettempdir()).resolve()
    assert root.name=='source' and project==root/'project.json'
    assert all(p.resolve(strict=True)==p for p in (temp,root,project,recipe))
    assert temp.is_dir() and root.is_dir()
    descriptor_stat=project.lstat();recipe_stat=recipe.lstat()
    assert all(stat.S_ISREG(x.st_mode) and x.st_nlink==1 for x in (descriptor_stat,recipe_stat))
    assert sha(project)==reviewed and json.loads(project.read_bytes())['recipe']=='recipe.json'
    old=recipe.read_bytes();changed=old.replace(b' ',b'\t',1)
    assert sha(recipe)==owner_receipt['dependency_sha256']['recipe.json'] and changed!=old and len(changed)==len(old)
    def same_file(path,identity):
        now=path.lstat()
        return stat.S_ISREG(now.st_mode) and now.st_nlink==1 and (now.st_dev,now.st_ino)==(identity.st_dev,identity.st_ino)
    def exact_fd(fd,identity,expected):
        now=os.fstat(fd)
        assert stat.S_ISREG(now.st_mode) and now.st_nlink==1 and (now.st_dev,now.st_ino)==(identity.st_dev,identity.st_ino)
        assert now.st_size==len(expected) and os.pread(fd,len(expected),0)==expected
    def replace_owned(expected,replacement,restore=False):
        assert same_file(recipe,recipe_stat) and same_file(project,descriptor_stat) and sha(project)==reviewed
        fd=os.open(recipe,os.O_RDWR|os.O_NOFOLLOW|os.O_CLOEXEC)
        try:
            exact_fd(fd,recipe_stat,expected)
            assert os.pwrite(fd,replacement,0)==len(replacement)
            os.fsync(fd);exact_fd(fd,recipe_stat,replacement)
            if restore:os.utime(fd,ns=(recipe_stat.st_atime_ns,recipe_stat.st_mtime_ns))
        finally:os.close(fd)
    def ready_line(proc):
        deadline=time.monotonic()+35;data=b''
        with selectors.DefaultSelector() as selector:
            selector.register(proc.stdout,selectors.EVENT_READ)
            while time.monotonic()<deadline:
                if not selector.select(max(0.,deadline-time.monotonic())):break
                chunk=os.read(proc.stdout.fileno(),4096)
                if not chunk:break
                data+=chunk
                assert len(data)<=4096
                if b'\n' in data:
                    assert data==b'retained-scale-layer-source-ready\n'
                    return
        raise AssertionError('Timed out waiting for actual retained scale source readiness')
    proc=subprocess.Popen([str(exe),'wait-stale',str(project),reviewed,str(proof),str(stale)],
                          stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    mutated=False
    try:
        ready_line(proc)
        replace_owned(old,changed);mutated=True
        stdout,stderr=proc.communicate(b'source-mutated\n',timeout=35)
        assert proc.returncode==0 and b'retained-scale-layer-save-refused' in stdout,(stdout,stderr)
        assert not stale.exists()
    finally:
        # Never overwrite a foreign replacement or unmodified source.
        # If a partial write or a still-live child prevents safe restore,
        # retain the complete private fixture for diagnosis.
        if proc.poll() is None:
            if proc.stdin and not proc.stdin.closed:proc.stdin.close()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:pass
        if mutated and proc.poll() is not None:
            replace_owned(changed,old,restore=True)
    assert proc.poll() is not None,'Retained live stale-source fixture; no forced cleanup'
    assert inventory(project.parent)==inventory(relocated)==baseline
    print(json.dumps({'local_unsigned_scale_layer':digest,'five_actual_DCC_keys':True,'native_pose_rows':5*20,
                      'native_skin_rows':5*54,'max_matrix_error':max_matrix,'max_skin_error':max_skin,
                      'negative_cases':negatives,'retained_stale_save_refused':True,
                      'cold_and_relocated_exact':True,'edited_new_layer_sha256':result['edited_sha256'],
                      'edited_key_independent_affine_and_lbs':True,'physics':False,'render':False,'production':False},sort_keys=True))
