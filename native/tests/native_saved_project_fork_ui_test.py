"""Actual SDL/ImGui/Vulkan editor control fixture; no OS-window claim."""
import hashlib,json
from pathlib import Path
import subprocess,sys,tempfile
from native_saved_project_fork_test import stage as stage_bound,inventory
from native_saved_hair_catalog_review_test import stage as stage_hair,tree
from native_editor_bind_character_test import renderable_rig

def main(exe,repo,*archives):
    exe,repo=Path(exe).resolve(strict=True),Path(repo).resolve(strict=True)
    assert len(archives) in (0,2)
    catalog=bool(archives)
    with tempfile.TemporaryDirectory(prefix='fate-fork-editor-ui-')as folder:
        root=Path(folder);source=root/'source'
        if catalog:
            b25,n130=(Path(x).resolve(strict=True)for x in archives)
            project=stage_hair(source,b25,n130,root/'recovered-physical')
            marker=source/'unconsumed-not-a-catalog.txt';marker.write_text('unrelated')
            scan=tree
        else:
            project=stage_bound(source,repo)
            # The existing CPU-only skinned triangle intentionally has no
            # NORMAL accessor. Real CharacterGpu requires authored normals.
            # Use the already proven GUI marker helper, not a renderer bypass
            # or a change to the CPU fixture/repository asset. It places the
            # triangle facing the fixed verification camera with valid normals.
            marker_glb=source/'actor/actor.glb'
            raw=marker_glb.read_bytes()
            assert hashlib.sha256(raw).hexdigest()=='08a10c713e1cf06d1df585fd555dda67587c836998af65bf359f3ad6eabfdd12'
            renderable=renderable_rig(raw)
            digest=hashlib.sha256(renderable).hexdigest()
            assert digest=='8128c4a6785976ad3ca53d385612a3e06799d201d5c8a075701d9f6cd9113160'
            marker_glb.write_bytes(renderable)
            manifest=source/'actor/actor.asset.json';document=json.loads(manifest.read_text())
            document['runtime']['sha256']=digest
            manifest.write_text(json.dumps(document,indent=2)+'\n')
            marker=source/'unbound-not-a-backup.txt'
            scan=inventory
        before=scan(source)
        expected={k:v for k,v in before.items()if v[0]=='file'and k!=marker.name}
        recipe=source/json.loads(project.read_text())['recipe']
        p=subprocess.run([str(exe),str(project),str(recipe),'hair' if catalog else 'bound',str(len(expected))],
                         capture_output=True,text=True,timeout=420)
        print(p.stdout+p.stderr,end='')
        assert p.returncode==0,p.returncode
        assert scan(source)==before,'Actual GUI changed original source inventory'
        fork=root/'source.fork'
        assert not (root/'source.fork.fate-fork-pending').exists()
        assert {k:v for k,v in scan(fork).items()if v[0]=='file'}==expected,'Actual GUI fork closure differs from expected bound/reviewed files'
        assert not (fork/marker.name).exists()
        print('Actual GUI exact fork inventory, original unchanged; optional catalog '+('included by explicit reviewed action.'if catalog else 'not selected.'))
if __name__=='__main__':main(*sys.argv[1:])
