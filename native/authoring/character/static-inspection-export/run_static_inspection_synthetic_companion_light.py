"""Exact real abstract companion optional technical light variant; no Blender.
Not a reusable artist input route. Existing source/no-light marker immutable.
"""
import copy,json,stat,sys
from pathlib import Path
from static_inspection_request import canonical,sha,need,regular,exclusive
from static_inspection_artist_revision import verify_existing_revision
from static_inspection_face_companion_writer import SPECS,MARKER,make_companion,publish_companion
BASE="d48ce0734ba13f463bc52260f09846ad2cf9f3dceed16c28cb4994d633395c8f"
COMPANION="0fbbde2c4636d578ee89c7596321a00f2a47b8690055f0ea9acaef99e1af3122"
MARKED="c04663d43771f3a72cae2364067660fa3e8610ef454640d109ddc713fb29b10f"
GEOMETRY="9a15679b22906109f69676d010a278c4f4b9658f4401fecbc1d019de943f966b"
def main():
    need(len(sys.argv)==4,"explicit exact abstract base/no-light marker and fresh output")
    base,prior,out=map(Path,sys.argv[1:]);root=base.parent.parent
    need(base==root/"base/artist-revision.json" and prior==root/"companion/artist-face-companion.json" and root.is_absolute() and root.resolve()==root and out.is_absolute() and out.resolve()==out and not out.exists() and not out.is_relative_to(root),"exact prior fixture sibling markers and separate new output")
    oldbytes=regular(prior,65536);old=json.loads(oldbytes)
    need(sha(oldbytes)==COMPANION and canonical(old)==oldbytes and old["base"]["marker_sha256"]==BASE and old["face_light_profile"] is None and old["geometry_mask_sha256"]==GEOMETRY and old["scalar_dependencies"]["marked_glb"]["sha256"]==MARKED,"exact actual previously verified abstract no-light companion")
    original=verify_existing_revision(base,BASE)
    need(original["roles"][0]["object"]=="AbstractCompanionGrid" and original["roles"][0]["material"]=="AbstractCompanionSkinPigment" and old["skin_material"]==original["roles"][0]["material"],"exact known synthetic role")
    paths={k:Path(v["path"]) for k,v in old["scalar_dependencies"].items()}
    need(set(paths)==set(SPECS) and all(p.is_relative_to(root) for p in paths.values()),"exact prior fixture private dependency tree")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private new variant")
    comp=out/"companion";comp.mkdir(mode=0o700)
    profile_dir=out/"profile";profile_dir.mkdir(mode=0o700)
    # Full verification of original closure before creating the separate light.
    old_rederived=make_companion(base,BASE,paths,comp)
    need(old_rederived==old,"exact complete existing no-light companion closure")
    profile={"schema":"fate.static-inspection.face-light.v1","asset_sha256":MARKED,"geometry_mask_sha256":GEOMETRY,"skin_material":old["skin_material"],"ramp_policy":"existing_skin_ramp","key_space":"actor","direction":[0,1,0],"tint_linear":[.70,1,.80]}
    p=profile_dir/"face-light-profile.json";pb=canonical(profile);exclusive(p,pb);ph=sha(pb)
    marker_sha=publish_companion(base,BASE,paths,comp,light=(p,ph))
    marker=comp/MARKER;raw=regular(marker,65536);new=json.loads(raw);expected=copy.deepcopy(old)
    expected["face_light_profile"]={"path":str(p),"sha256":ph,"size_bytes":len(pb)}
    need(sha(raw)==marker_sha and new==expected and regular(p,16384)==pb,"only actual explicit optional Light profile reference changed")
    need(regular(prior,65536)==oldbytes and verify_existing_revision(base,BASE)==original and all(sha(regular(paths[k],SPECS[k][1]))==old["scalar_dependencies"][k]["sha256"] for k in SPECS) and regular(p,16384)==pb,"all original base/no-light/scalar inputs and new profile unchanged")
    exclusive(out/"actual-summary.json",canonical({"base_marker_sha256":BASE,"no_light_companion_sha256":COMPANION,"marked_glb_sha256":MARKED,"geometry_mask_sha256":GEOMETRY,"profile_sha256":ph,"light_companion_sha256":marker_sha,"explicit_technical_actor_key":True,"only_profile_reference_changed":True,"old_closure_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}))
    print("ACTUAL ABSTRACT OPTIONAL FACE LIGHT COMPANION",marker_sha,ph,flush=True)
if __name__=="__main__":main()
