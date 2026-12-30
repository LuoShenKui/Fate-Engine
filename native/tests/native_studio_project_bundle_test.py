"""Signed scene + mock Studio/rig bridge + exact relocated NativeBundle gate."""

import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

from native_editor_doorless_play_test import stage


def sha(data):
    return hashlib.sha256(data).hexdigest()


def digest(path):
    return sha(path.read_bytes())


def gltf(path):
    raw=path.read_bytes()
    return json.loads(raw[20:20+struct.unpack_from("<I",raw,12)[0]])


def write_json(path, data):
    path.write_text(json.dumps(data,indent=2)+"\n")
    return path


def signed_link(root, path):
    return {"path":path.relative_to(root).as_posix(),"sha256":digest(path)}


def face_field_png():
    def chunk(kind,body):
        return struct.pack(">I",len(body))+kind+body+struct.pack(">I",zlib.crc32(kind+body)&0xffffffff)
    # Synthetic signed luminance field only: no user references or photo data.
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",2,2,8,6,0,0,0))+chunk(
        b"IDAT",zlib.compress((b"\x00"+b"\x80\x10\x00\xff"*2)*2))+chunk(b"IEND",b"")


def run(binary,*args,expect=None):
    process=subprocess.run([str(binary),*map(str,args)],capture_output=True,text=True,timeout=75)
    if expect:
        assert process.returncode!=0 and expect in process.stderr, (args,process.stdout,process.stderr)
        print("Rejected:",expect)
        return None
    assert process.returncode==0,(args,process.stdout,process.stderr)
    return json.loads(process.stdout.strip().splitlines()[-1])


def exercise(root, source, verifier, kernel, template, candidate):
    source_root=root/"source"
    source_root.mkdir()
    project,recipe=stage(source_root,source)
    folder=project.parent/"composition"
    folder.mkdir()
    data=gltf(template)
    bound=gltf(candidate)
    material_names=[m["name"] for m in data["materials"]]
    assert material_names==[m["name"] for m in bound["materials"]]
    assert len(bound["skins"])==len(data["skins"])==1
    face=folder/"fixture-face.png"
    face.write_bytes(face_field_png())
    materials={}
    for name in material_names:
        materials[name]={"semantic":"Skin" if name in ("Fate_Head_Skin","Fate_Neck_Skin") else
                         "Hair" if name.startswith("Fate_Hair") else
                         "Eye" if name.startswith("Fate_Eye") else "Generic"}
    materials["Fate_Head_Skin"].update(region="Face",face_field={
        "head":"Fate_Head","png":face.name,"sha256":digest(face),
        "softness":.1,"seam":.1,"shadow":.2,"light":.8})
    fit_regions={"Fate_BaseBody_Neutral":"Fate.BodyFit.Base",
                 "Fate_Original_Tailored_Vest":"Fate.BodyFit.Vest",
                 "Fate_Original_Pleated_Skirt":"Fate.BodyFit.Skirt"}
    for name,region in fit_regions.items():materials[name]["region"]=region
    material=write_json(folder/"material.json",{"version":1,"materials":materials})
    # Source-only editable body-fit morph roles are stripped by the real Cook.
    # Mirror the existing project cook policy for this test-only descriptor.
    cooked_materials=json.loads(json.dumps(materials))
    for name in fit_regions:cooked_materials[name]["region"]=""
    cooked_material=write_json(folder/"cooked.material.json",{"version":1,"materials":cooked_materials})
    motion=write_json(folder/"signed-motion.json",{"version":1,"duration_seconds":1.0,
        "tracks":[{"node":"Fate_Head","rotation_xyzw":[[0,0,0,0,1],[.5,0,.2588190451,0,.9659258263],[1,0,0,0,1]]}]})
    project_bytes=project.read_bytes()
    recipe_bytes=recipe.read_bytes()
    def make_asset(src,name,cook=None):
        # Preserve actual Fate origin and owner-only redistribution scope.
        target=folder/(name+".glb")
        if src!=target:shutil.copyfile(src,target)
        manifest={"asset":{"id":"fate.character.original."+name,"type":"CharacterAsset","version":"0.1.0"},
            "runtime":{"format":"glb","entry":target.name,"sha256":digest(target)},
            "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
            "dependencies":[],"semantic":{"tags":["fate-original","synthetic-composition-test"]},
            "license":{"id":"Fate-Internal-Original","commercial_use":True,"redistribution":False,
                       "derivatives":True,"attribution":"project-owner"},
            "provenance":{"author":"Fate Engine project, original generated source authored for this project",
                          "source":"Fate original template / synthetic mock head composition"}}
        if cook:
            assert cook["cooked_asset_sha256"]==digest(target)
            manifest["asset"]["id"]="fate.character.original.cooked."+cook["cooked_asset_sha256"][:16]
            manifest["provenance"]["source"]="Fate native identity cooker; source GLB "+cook["source_asset_sha256"]+"; signed identity "+cook["source_identity_sha256"]
        return write_json(folder/(name+".asset.json"),manifest),target
    def describe(manifest, name, blink=False, profile=material):
        doc=json.loads(project_bytes)
        doc["character"]={"asset_manifest":manifest.relative_to(project.parent).as_posix(),
            "position_meters":[2.125,0,0],"binding":"scene",
            "material_profile":signed_link(project.parent,profile),
            "motion":signed_link(project.parent,motion),"presentation_pose_hz":12}
        if blink:doc["character"]["facial_presentation"]={"blink":{"id":"blink","period_seconds":1.2,"duration_seconds":.3}}
        return write_json(project.parent/(name+".project.json"),doc)

    baseline_asset,baseline_glb=make_asset(template,"original")
    bound_asset,bound_glb=make_asset(candidate,"studio-rigged")
    original_project=describe(baseline_asset,"baseline")
    bound_project=describe(bound_asset,"bound",blink=True)
    original=run(verifier,"inspect",original_project)
    authored=run(verifier,"inspect",bound_project)
    invariant=("scene","recipe","material","motion","skin_joint_count","rig_sha256","motion_pose_sha256","face_fields")
    assert all(original[key]==authored[key] for key in invariant),(original,authored)
    assert authored["skin_joint_count"]==38 and authored["moved_expression_samples"]>0
    assert authored["expressions"] and "blink" in authored["expressions"]
    print("Original template rig, actual Ozz motion and signed material/mask match Studio-bound mock Project.")

    cooked_file=folder/"cooked.glb"
    cook=run(verifier,"cook",bound_project,bound_glb,cooked_file)
    assert cook["source_asset_sha256"]==digest(bound_glb) and cook["cooked_asset_sha256"]==digest(cooked_file)
    cooked_manifest,_=make_asset(cooked_file,"cooked",cook=cook)
    cooked_project=describe(cooked_manifest,"cooked",blink=True,profile=cooked_material)
    cooked=run(verifier,"inspect",cooked_project)
    assert all(authored[key]==cooked[key] for key in tuple(key for key in invariant if key!="material")+("expressions","expression_samples","moved_expression_samples"))
    assert cooked["material"]==digest(cooked_material)
    assert all(materials[name]==cooked_materials[name] for name in materials if name not in fit_regions)
    assert cooked["character"]==cook["cooked_asset_sha256"]
    print("Signed Cooked mock Project retains exact scheduled authored blink vertex samples.")

    # Verify digest/closure through the same packager and native C++ gate.
    spec=importlib.util.spec_from_file_location("fate_stage",source/"native/stage_native_project.py")
    packager=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(packager)
    try:
        packager.stage(source_root,cooked_project,verifier,kernel,root/"must-not-publish",verify=False)
    except ValueError as ex:
        assert "disallows redistribution" in str(ex)
    else:
        raise AssertionError("Private original asset accepted for redistribution")
    assert not (root/"must-not-publish").exists()
    print("Rejected: public redistribution of owner-original asset")
    package=root/"package"
    manifest=packager.stage(source_root,cooked_project,verifier,kernel,package,
                           verify=True,owner_internal_original=True)
    relative=lambda p:"project/"+p.relative_to(source_root).as_posix()
    closure={entry["path"]:entry["sha256"] for entry in manifest["files"]}
    for p in (face,cooked_material,motion,cooked_file,cooked_manifest,cooked_project):
        assert closure[relative(p)]==digest(p)
    assert relative(baseline_glb) not in closure and relative(bound_glb) not in closure and relative(material) not in closure
    assert recipe.read_bytes()==recipe_bytes
    hidden=root/"source-hidden"
    source_root.rename(hidden)
    relocated=root/"relocated"
    package.rename(relocated)
    assert not source_root.exists()
    binary=relocated/"bin"/"fate_native_room"
    readback=run(binary,"--check-bundle")
    assert readback==cooked
    print("Relocated native closure gate consumed exact signed Project, GLB, motion, material and expression samples.")

    packed_glb=relocated/relative(cooked_file)
    before=packed_glb.read_bytes()
    packed_glb.write_bytes(before+b"x")
    run(binary,"--check-bundle",expect="bundle checksum mismatch")
    packed_glb.write_bytes(before)
    receipt=relocated/"bundle.json"
    before_receipt=receipt.read_bytes()
    removed=json.loads(before_receipt)
    removed["files"]=[entry for entry in removed["files"] if entry["path"]!=relative(face)]
    write_json(receipt,removed)
    run(binary,"--check-bundle",expect="project dependency is not listed")
    receipt.write_bytes(before_receipt)
    assert run(binary,"--check-bundle")==cooked
    assert digest(template)==original["character"] and digest(candidate)==authored["character"]
    print(json.dumps({"baseline":original,"bound":authored,"cooked":cooked,"bundle_files":len(closure),
        "bundle_manifest_sha256":digest(receipt),"cook":cook,"public_redistribution":"rejected",
        "lost_mask_and_tampered_glb":"rejected","runtime_scope":"native file integrity, signed project closure, actual CPU Cook/Ozz/facial samples; test-only binary; no gameplay, physics, graphics, artist acceptance"},indent=2))


def main():
    source,verifier,kernel,template,candidate=[Path(x).resolve() for x in sys.argv[1:6]]
    with tempfile.TemporaryDirectory(prefix="fate-studio-composition-") as temp:
        exercise(Path(temp),source,verifier,kernel,template,candidate)


if __name__=="__main__":
    main()
