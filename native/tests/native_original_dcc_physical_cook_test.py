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
