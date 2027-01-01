"""Opt-in reconstruction/integration from owner's pinned B25/N130 archives."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
AUTH=ROOT/"authoring/character"
TEST=ROOT/"tests"
B05_HASH="06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76"


def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def run(*cmd,expect_fail=False):
    p=subprocess.run(list(map(str,cmd)),capture_output=True,text=True)
    if (p.returncode!=0)!=expect_fail:
        raise RuntimeError(f"Unexpected exit {p.returncode}: {cmd}\n"+p.stdout[-6000:]+p.stderr[-6000:])
    return p.stdout



def verify_ink_cook(exe,source,template,baseline,d):
    # Existing pinned synthetic six-vertex DCC technical fixture only.
    # Both actual original hair materials are textured opaque Hair, with
    # signed UV0 bounded to [0,1]. This is not production pigment/art.
    from native_surface_ink_project_test import png
    import copy
    clone=d/"ink-source";shutil.copytree(source,clone)
    actor=clone/"dcc-source.project.json";project=json.loads(actor.read_text())
    link=project["character"]["material_profile"]
    material=clone/link["path"];profile=json.loads(material.read_text())
    field=png(64,0,b"".join(bytes([0])+bytes(min(255,abs(x-31)*8) for x in range(64))for _ in range(64)))
    digest=hashlib.sha256(field).hexdigest()
    parameters={"sha256":digest,"resolution":64,"max_distance_texels":32,"half_width_texels":2,
                "strength":.65,"tint_linear_rgb":[.37,.4,.49]}
    slots=("Fate_Hair_Base","Fate_Hair_Cap_Painted")
    files=[]
    for i,slot in enumerate(slots):
        assert profile["materials"][slot]["semantic"]=="Hair"
        assert "internal_ink_distance" not in profile["materials"][slot]
        name=f"independent-ink-{i}/mask.png";path=material.parent/name
        path.parent.mkdir();path.write_bytes(field);files.append(path)
        profile["materials"][slot]["internal_ink_distance"]={"png":name,**parameters}
    material.write_text(json.dumps(profile,indent=2)+"\n");link["sha256"]=sha(material)
    actor.write_text(json.dumps(project,indent=2)+"\n")
    inputs={p:sha(p)for p in clone.rglob("*")if p.is_file()}
    out=d/"ink-cooked"
    print(run(exe,actor,template/"physical-template.project.json",out).strip())
    result=json.loads((out/"cooked.project.json").read_text())["character"]
    cooked_profile=out/result["material_profile"]["path"]
    assert sha(cooked_profile)==result["material_profile"]["sha256"]
    cooked_material=json.loads(cooked_profile.read_text())
    name="ink-"+digest+".png"
    for slot in slots:
        expected=copy.deepcopy(profile["materials"][slot]["internal_ink_distance"]);expected["png"]=name
        assert cooked_material["materials"][slot]["internal_ink_distance"]==expected
    assert (cooked_profile.parent/name).read_bytes()==field
    assert [p.name for p in cooked_profile.parent.glob("ink-*.png")]==[name]
    assert not any((cooked_profile.parent/f"independent-ink-{i}").exists()for i in range(2))
    # Ink is a signed external profile resource, not a GLB geometry change.
    old=json.loads((baseline/"cooked.project.json").read_text())["character"]
    old_profile=baseline/old["material_profile"]["path"]
    expected_material=json.loads(old_profile.read_text())
    for slot in slots:expected_material["materials"][slot]["internal_ink_distance"]={"png":name,**parameters}
    assert cooked_material==expected_material
    def runtime(root,a):
        manifest=root/a["asset_manifest"];link=json.loads(manifest.read_text())["runtime"]
        path=manifest.parent/link["entry"];assert sha(path)==link["sha256"];return path
    assert runtime(baseline,old).read_bytes()==runtime(out,result).read_bytes()
    face=cooked_material["materials"]["Fate_Head_Skin"]["face_field"]
    assert sha(cooked_profile.parent/face["png"])==face["sha256"]
    relocated=d/"ink-relocated";shutil.copytree(out,relocated)
    print(run(exe,"--verify-relocated",relocated/"cooked.project.json").strip())
    assert (relocated/cooked_profile.relative_to(out)).read_bytes()==cooked_profile.read_bytes()
    assert (relocated/cooked_profile.parent.relative_to(out)/name).read_bytes()==field
    assert all(sha(p)==h for p,h in inputs.items())
    # Source profile stays signed to the original bytes. A changed resource
    # must be rejected by the actual editable source loader, not published.
    files[1].write_bytes(field[:-1]+bytes([field[-1]^1]))
    bad=d/"ink-tampered-cooked"
    rejected=subprocess.run([str(exe),str(actor),str(template/"physical-template.project.json"),str(bad)],capture_output=True,text=True)
    assert rejected.returncode!=0 and "Surface ink image checksum mismatch" in rejected.stderr
    assert not bad.exists()and not Path(str(bad)+".fate-cook-pending").exists()
    assert all(sha(p)==h for p,h in inputs.items()if p!=files[1])
    print("Original synthetic signed ink Cook/relocation: two owners, one exact content-addressed resource, unchanged GLB and face field; tamper refused.")


def main(blender,b25,n130,exe,workflow_cli=None,face_cli=None,combined_cli=None,move_cli=None,full_head_probe=None):
    b25,n130=Path(b25).resolve(),Path(n130).resolve()
    with tempfile.TemporaryDirectory() as folder:
        d=Path(folder)
        def b(script,*args):return run(blender,"-b","-t","2","--python-exit-code","2","--python",script,"--",*args)
        def py(script,*args,**kw):return run(sys.executable,"-B",script,*args,**kw)
        bad=d/"bad-recovery"
        py(AUTH/"recover_original_physical_template.py",n130,n130,bad,expect_fail=True)
        assert not bad.exists()
        template=d/"physical-template"
        py(AUTH/"recover_original_physical_template.py",b25,n130,template)
        b(AUTH/"generate_fate_head.py",d/"head")
        b(AUTH/"generate_fate_body.py",d/"head/fate-original-head-v01.blend",d/"body")
        b(AUTH/"author_original_outfit.py",d/"body/fate-original-body-v01.blend",d/"outfit")
        b(AUTH/"author_original_appearance.py",d/"outfit/fate-original-body-v01.blend",d/"painted")
        assert sha(d/"painted/fate-original-body-v01.glb")==B05_HASH
        b(TEST/"make_original_dcc_head_fixture.py",d/"head-fixture","--uv")
        bridge=d/"bridged"
        b(AUTH/"bind_original_dcc_head.py",d/"painted/fate-original-body-v01.blend",
          d/"head-fixture/source.blend",d/"head-fixture/mapping.json",bridge)
        bad=d/"bad-source-receipt";bad.mkdir()
        shutil.copyfile(bridge/"character.glb",bad/"character.glb")
        receipt=json.loads((bridge/"receipt.json").read_text());receipt["glb_sha256"]="0"*64
        (bad/"receipt.json").write_text(json.dumps(receipt))
        py(AUTH/"stage_original_dcc_physical_source.py",template,bad,d/"bad-source",expect_fail=True)
        assert not (d/"bad-source").exists()
        source=d/"editable-source"
        py(AUTH/"stage_original_dcc_physical_source.py",template,bridge,source)
        cooked=d/"physical-cooked"
        print(run(exe,source/"dcc-source.project.json",template/"physical-template.project.json",cooked).strip())
        relocated=d/"source-hidden-copy"
        shutil.copytree(cooked,relocated)
        print(run(exe,"--verify-relocated",relocated/"cooked.project.json").strip())
        verify_ink_cook(exe,source,template,cooked,d)
        if workflow_cli:
            print(run(sys.executable,"-B",TEST/"native_artist_head_workflow_test.py",blender,
                d/"painted/fate-original-body-v01.blend",d/"head-fixture/source.blend",
                d/"head-fixture/mapping.json",source/"dcc-source.project.json",
                template/"physical-template.project.json",workflow_cli).strip())
        if face_cli and combined_cli:
            print(run(sys.executable,"-B",TEST/"native_artist_combined_base_face_test.py",blender,
                d/"head-fixture/source.blend",bridge,source/"dcc-source.project.json",face_cli,combined_cli,
                workflow_cli,template/"physical-template.project.json").strip())
        if move_cli:
            motion=d/"keypose-diagnostic"
            original_project=template/"physical-template.project.json"
            a=json.loads(original_project.read_text())["character"]
            m=template/a["asset_manifest"]
            glb=m.parent/json.loads(m.read_text())["runtime"]["entry"]
            old=template/a["locomotion"]["move"]["path"]
            run(blender,"-b",d/"painted/fate-original-body-v01.blend","--disable-autoexec","-t","2","--python-exit-code","2",
                "--python",AUTH/"keypose/test_keypose_authoring.py","--",glb,old,motion)
            print(run(sys.executable,"-B",TEST/"native_reviewed_original_move_test.py",
                original_project,motion/"motion-draft",move_cli).strip())
        if full_head_probe and workflow_cli:
            print(run(sys.executable,"-B",TEST/"native_original_full_head_expression_test.py",blender,
                d/"painted/fate-original-body-v01.blend",d/"painted/fate-original-body-v01.glb",template,
                workflow_cli,full_head_probe).strip())
    print("Exact archive recovery, source digest negative, original B05 regeneration, independent DCC physical Cook/relocation passed.")

if __name__=="__main__":main(*sys.argv[1:])
