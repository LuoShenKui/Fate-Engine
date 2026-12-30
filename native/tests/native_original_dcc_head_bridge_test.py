"""Optional actual Blender + original native rig integration regression."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
FIXTURE=ROOT/"tests/make_original_dcc_head_fixture.py"
BRIDGE=ROOT/"authoring/character/bind_original_dcc_head.py"

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main(blender,template,legacy_glb,exe):
    template=Path(template).resolve()
    legacy_glb=Path(legacy_glb).resolve()
    template_sha=sha(template)
    with tempfile.TemporaryDirectory() as directory:
        d=Path(directory)
        fixture=d/"fixture"
        subprocess.run([blender,"-b","-t","1","--python-exit-code","2","--python",str(FIXTURE),"--",str(fixture)],
                       check=True,capture_output=True,text=True)
        source=fixture/"source.blend";mapping=fixture/"mapping.json"
        source_sha=sha(source)
        dest=d/"bridged"
        def bridge(recipe,output,art_source=source):
            return subprocess.run([blender,"-b","-t","1","--python-exit-code","2","--python",str(BRIDGE),"--",
                                   str(template),str(art_source),str(recipe),str(output)],
                                  capture_output=True,text=True)
        result=bridge(mapping,dest)
        if result.returncode:
            raise RuntimeError(result.stdout+result.stderr)
        receipt=json.loads((dest/"receipt.json").read_text())
        assert receipt["rig_rest_preserved"] and receipt["preflight"]["checks_pass"]
        assert receipt["meshes"][0]["source_vertices"]==6
        assert receipt["uv0_correspondence"]["meshes"][0]["status"]=="no-source-uv"
        assert receipt["meshes"][0]["replaced_vertices"]>6
        assert receipt["meshes"][0]["canonical_material"]=="Fate_Head_Skin"
        assert all(e<=2e-6 for e in receipt["meshes"][0]["pose_checks"].values())
        assert receipt["preflight"]["inventory"]["authored_expression_bindings"]==2
        subprocess.run([exe,str(legacy_glb),str(dest/"character.glb")],check=True)
        before=sha(dest/"character.glb")
        seam=d/"seam"
        subprocess.run([blender,"-b","-t","1","--python-exit-code","2","--python",str(FIXTURE),"--",str(seam),"--uv-seam"],
                       check=True,capture_output=True,text=True)
        seam_out=d/"seam-bridged"
        result=bridge(seam/"mapping.json",seam_out,seam/"source.blend")
        if result.returncode:raise RuntimeError(result.stdout+result.stderr)
        seam_receipt=json.loads((seam_out/"receipt.json").read_text())
        assert seam_receipt["uv0_correspondence"]["meshes"][0]["split_source_vertex_count"]==2
        subprocess.run([blender,"-b","-t","1","--python-exit-code","2","--python",
                        str(ROOT/"tests/verify_original_dcc_uv0_fixture.py"),"--",str(seam/"source.blend"),str(seam_out)],check=True)
        subprocess.run([exe,str(legacy_glb),str(seam_out/"character.glb"),"9"],check=True)
        base=json.loads(mapping.read_text())
        for case in ("reflection","nonuniform","wrong-role","body-replacement","missing-source","false-replacement","far-mapped","occupied"):
            r=copy.deepcopy(base);entry=r["meshes"][0];out=d/case
            if case=="reflection":entry["source_to_head_rest"][2][2]*=-1
            elif case=="nonuniform":entry["source_to_head_rest"][2][2]*=2
            elif case=="wrong-role":entry["material_role"]="HairBase"
            elif case=="body-replacement":entry["export_node"]="Fate_BaseBody_v01"
            elif case=="missing-source":entry["source_object"]="NotPresent"
            elif case=="false-replacement":entry["replace_existing"]=False
            elif case=="far-mapped":entry["source_to_head_rest"][0][3]=.8
            else:out=dest
            recipe=d/(case+".json");recipe.write_text(json.dumps(r))
            result=bridge(recipe,out)
            assert result.returncode!=0,(case,result.stdout,result.stderr)
            assert sha(dest/"character.glb")==before and (case=="occupied" or not out.exists()),case
            print("Rejected",case)
        # A source material image cannot be silently copied into this
        # role-only artifact, even though the source object would be valid.
        pixel_source=d/"source-with-image.blend"
        command=f"import bpy; m=bpy.data.objects['ArtistFace'].data.materials[0]; m.use_nodes=True; i=bpy.data.images.new('PrivateSourceImage',width=2,height=2); i.pack(); t=m.node_tree.nodes.new('ShaderNodeTexImage'); t.image=i; bpy.ops.wm.save_as_mainfile(filepath={str(pixel_source)!r})"
        subprocess.run([blender,"-b",str(source),"-t","1","--python-exit-code","2","--python-expr",command],
                       check=True,capture_output=True,text=True)
        rejected=d/"image-dependency"
        result=bridge(mapping,rejected,pixel_source)
        assert result.returncode!=0 and not rejected.exists() and "Source image dependencies" in result.stdout+result.stderr
        print("Rejected source image dependency")
        assert sha(template)==template_sha and sha(source)==source_sha
    print("Blender head rig, native reload/Cook and nine non-destructive input negatives passed.")

if __name__=="__main__":main(*sys.argv[1:])
