"""Synthetic reference sensitivity only (actual Ozz replay separate)."""
import copy
import math
from pathlib import Path
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character"))
from native_reviewed_visual_root_verifier_test import fixture_contract,rows,require
import verify_reviewed_visual_root_relative as rel
import verify_reviewed_visual_root as visual
import verify_reviewed_rolling_sole as sole


def reject(f,why):
    try:f()
    except (ValueError,KeyError) as e:
        require(why in str(e),"wrong baseline rejection "+str(e))
    else:raise RuntimeError("forged baseline accepted")


def main():
    c=fixture_contract();offset=[0,-.02,0];r,s=rows(c,offset)
    old={0:{"project_sha256":"a"*64}};log="b"*64
    def basis(y):
        q=math.cos(y);m=math.sin(y)
        return [q,0,-m,0,1,0,m,0,q]
    rb,pb=basis(.00008),basis(.00004)
    receipt={"schema":"fate.native.reviewed-visual-root-baseline-probe.v1",
             "old_project_sha256":old[0]["project_sha256"],"xy_project_sha256":c["project_sha256"],"actual_trace_sha256":log,
             "runtime_sha256":c["character_sha256"],"root_node":c["root_node"],"parent_node":c["parent_node"],
             "old_standalone_clip_samples":99,"old_and_XY_locomotion_samples_each":200,"actual_rendered_root_rows":168,
             "signed_bind_identity_exact":True,"independent_baseline_relative_basis_pass":True,"motion_admitted":False,
             "old_standalone_relative_basis_max_error":0.,"old_locomotion_relative_basis_max_error":0.,
             "xy_locomotion_relative_basis_max_error":0.,"actual_trace_relative_basis_max_error":0.,
             "old_XY_translation_error_max_m":0.,"old_vs_XY_basis_difference_max":0.,
             "decoded_root_absolute_basis_max_error":max(abs(x-y)for x,y in zip(rb,[1,0,0,0,1,0,0,0,1])),
             "decoded_parent_absolute_basis_max_error":max(abs(x-y)for x,y in zip(pb,[1,0,0,0,1,0,0,0,1])),
             "independent_decoded_root_basis":rb,"independent_decoded_parent_basis":pb}
    ref=rel.validate_probe(receipt,old,c,log)
    for row in r:
        for key,b in (("root",rb),("parent",pb)):
            for i,x in zip(rel.BASIS_INDICES,b):row[key+"_pose"][i]=x
        row["root_world"]=sole.multiply(row["actor_model"],row["root_pose"])
    absolute=visual.evaluate(c,offset,r,s);relative=visual.evaluate(ref,offset,r,s)
    require(not absolute["reviewed_visual_root_pass"] and relative["reviewed_visual_root_pass"],"relative must not rewrite strict absolute outcome")
    for key in ("root","parent"):
        dirty=copy.deepcopy(r);dirty[30][key+"_pose"][2]+=.00005
        dirty[30]["root_world"]=sole.multiply(dirty[30]["actor_model"],dirty[30]["root_pose"])
        bad=visual.evaluate(ref,offset,dirty,s)
        require(not bad["reviewed_visual_root_pass"] and any(q["kind"]=="actual_"+key+"_model_pose" for q in bad["failures"]),
                "genuine changed decoded basis escaped")
    for key,value,why in (("old_project_sha256","0"*64,"not tied"),("actual_trace_sha256","0"*64,"not tied"),
                          ("runtime_sha256","0"*64,"not tied"),("old_standalone_clip_samples",98,"coverage"),
                          ("old_vs_XY_basis_difference_max",.00001,"basis changed"),("old_locomotion_relative_basis_max_error",.00001,"unchanged comparison")):
        dirty=copy.deepcopy(receipt);dirty[key]=value;reject(lambda:rel.validate_probe(dirty,old,c,log),why)
    dirty=copy.deepcopy(receipt);dirty.pop("independent_decoded_root_basis")
    reject(lambda:rel.validate_probe(dirty,old,c,log),"independent_decoded_root_basis")
    with tempfile.TemporaryDirectory(prefix="fate-root-relative-") as tmp:
        p=Path(tmp)/"receipt.json";p.write_text("actual expected bytes");sha=sole.digest_file(p)
        require(rel.exact_file(p,sha)==b"actual expected bytes","expected exact receipt")
        p.write_text("forged bytes");reject(lambda:rel.exact_file(p,sha),"digest mismatch")
    print("Synthetic relative visual-root guard: absolute remains rejected, actual decoded-reference comparison passes, real changed root/parent basis and missing/forged receipt/source/coverage rejected. No actual native gait acceptance.")


if __name__=="__main__":main()
