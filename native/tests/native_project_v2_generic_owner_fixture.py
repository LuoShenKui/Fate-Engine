"""Actual retained typed owner, independently compared to prior DCC/GLB witnesses."""
import json
import math
import subprocess

from native_project_v2_precision_fixture import inventory
from native_project_v2_control_bake_fixture import native_compare
from native_project_v2_dcc_precision_fixture import EPS, diff


def check_owner(exe,project,reviewed,receipt,rig,clip,bake,tracks,mapping,relocated,baseline):
    root=project.parent
    def open_owner(path,expected=reviewed):
        r=subprocess.run([str(exe),'generic-owner',str(path),expected],capture_output=True,text=True,timeout=30)
        assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
        return json.loads(r.stdout)
    owner=open_owner(project)
    assert owner==open_owner(relocated/'project.json')
    def refused(path,expected,reason):
        r=subprocess.run([str(exe),'generic-owner',str(path),expected],capture_output=True,text=True,timeout=30)
        assert r.returncode==1 and reason in r.stderr,(r.returncode,r.stderr)
    refused(project,'0'*64,'reviewed Project digest mismatch')
    from native_project_v2_precision_fixture import dump,sha
    raw_project=project.read_bytes();old=json.loads(raw_project)
    old['profile']='authored-precision-scene-clip'
    old['character'].pop('rig_semantics')
    for k in ('semantics/rig-plan.json','semantics/rig-semantics.json'):old['dependency_sha256'].pop(k)
    try:
        dump(project,old);refused(project,sha(project),'requires generic-rig-creator-preview profile')
    finally:project.write_bytes(raw_project)
    for field in ('project_sha256','manifest_sha256','glb_sha256','material_sha256','motion_sha256',
                  'scene_sha256','recipe_sha256','dependency_sha256','node_names','samples'):
        assert owner[field]==receipt[field],field
    semantic=receipt['rig_semantics']
    for field in ('wrapper_sha256','plan_sha256','motion_track_bone_ids','neutral_shape_targets'):
        assert owner[field]==semantic[field],field
    assert owner['rig_node']==semantic['rig_node']['node'] and owner['mesh_node']==semantic['mesh_node']['node']
    assert owner['bones']==[dict(id=x['bone_id'],name=x['name'],node=x['node'],parent=x['parent_bone_id']) for x in semantic['bones']]
    assert owner['groups']==[dict(id=x['id'],kind=x['kind'],root=x['root']['node'],nodes=[n['node'] for n in x['members']],
        protected=[n['node'] for n in x['protected_nodes']]) for x in semantic['groups']]
    native_compare(dict(receipt,samples=owner['samples']),rig,clip,bake,tracks,mapping)
    bind=owner['bind'];assert len(bind['pose'])==20 and len(bind['skin'])==1
    assert len(bind['skin'][0]['positions'])==54
    # Independently reconstruct actual bound neutral GLB transforms/skin
    # without assuming key zero is literally raw bind.
    neutral=rig.world({'tracks':[]},0)
    from native_project_v2_dcc_precision_fixture import flat
    for m,expected in zip(bind['pose'],neutral,strict=True):assert diff(m,flat(expected))<=EPS
    for p,expected in zip(bind['skin'][0]['positions'],rig.skin(neutral),strict=True):assert diff(p,expected)<=EPS
    all_points=[p for f in [bind]+owner['samples'] for s in f['skin'] for p in s['positions']]
    assert len(all_points)==324
    center=[(min(p[i] for p in all_points)+max(p[i] for p in all_points))/2 for i in range(3)]
    radius=max(math.dist(p,center) for p in all_points)
    assert diff(center,owner['bounds']['center'])<=1e-10 and abs(radius-owner['bounds']['radius'])<=1e-10
    # Independent projection of actual points in fitting sphere at four
    # aspects and azimuths; real GPU viewport is a separate later stage.
    tan=math.tan(math.radians(27.5))
    for f in owner['bounds']['fit']:
        aspect,d=f['aspect'],f['distance'];assert d and d-radius>.05 and d+radius<120
        for deg in (0,45,90,180):
            angle=math.radians(deg);s,c=math.sin(angle),math.cos(angle)
            for p in all_points:
                x,y,z=(a-b for a,b in zip(p,center,strict=True))
                depth=d-x*s-z*c
                assert .05<depth<120 and abs(x*c-z*s)<depth*tan*aspect and abs(y)<depth*tan
    # Prove a typed owner can retain a source snapshot after another actor
    # modifies the disposable fixture and a new open refuses. Restore exact.
    wrapper=root/'semantics/rig-semantics.json';raw=wrapper.read_bytes()
    with subprocess.Popen([str(exe),'generic-owner-retained',str(project),reviewed],
            stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True) as proc:
        try:
            assert json.loads(proc.stdout.readline())==owner
            wrapper.write_bytes(raw+b' ')
            proc.stdin.write('source-mutated\n');proc.stdin.flush()
            assert proc.stdout.readline().strip()=='retained-stale-source-refused'
            proc.stdin.write(str(relocated/'project.json')+'\n');proc.stdin.flush()
            assert proc.stdout.readline().strip()=='relocated-distinct-owner-exact'
            assert proc.wait(timeout=30)==0
        finally:wrapper.write_bytes(raw)
    assert inventory(root)==inventory(relocated)==baseline
    print(json.dumps({'test':'actual typed generic Creator owner','dependencies':len(owner['dependency_sha256']),
        'keys':len(owner['samples']),'bind_and_key_skin_points':len(all_points),
        'retained_and_relocated_exact':True,'render_executed':False,'creator_admitted':False},sort_keys=True))
