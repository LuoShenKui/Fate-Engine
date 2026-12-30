"""Exact expected end-state for the existing private CPU transaction fixture."""
import copy
import json
import struct


def verify_primary_revision_clone(root,project_name,before,after,initial_project,initial_brick):
    allowed={project_name,"peer-current/character.asset.json","peer-current/character.glb",
             "brick-revision.project.json","brick-revision.lock.json","brick-door/manifest.json"}
    if before.keys()!=after.keys():
        raise ValueError("CPU revision clone added/removed unexpected files: "+
                         str(sorted(before.keys()^after.keys())))
    changed={name for name in before if before[name]!=after[name]}
    if changed!=allowed:
        raise ValueError("CPU revision clone exact changed-file mismatch: "+
                         str({"missing":sorted(allowed-changed),"unexpected":sorted(changed-allowed)}))
    for target,expected in (("peer-current/character.asset.json","peer-alternate/character.asset.json"),
                            ("peer-current/character.glb","peer-alternate/character.glb"),
                            ("brick-revision.lock.json","brick-alternate.lock.json"),
                            ("brick-door/manifest.json","brick-alternate.manifest.json")):
        if after[target]!=after[expected]:
            raise ValueError("CPU revision clone did not preserve exact external alternate: "+target)
    # The CPU test intentionally finishes with the original primary restored
    # and one re-opened scene peer referencing the newly reviewed peer bytes.
    if "additional_actors" in initial_project:
        raise ValueError("CPU revision original fixture was not a single primary")
    expected=copy.deepcopy(initial_project)
    coordinate=struct.unpack("<f",struct.pack("<f",2.65))[0]
    expected["additional_actors"]=[{"id":"qa_peer","yaw_degrees":0.,
        "character":{"asset_manifest":"peer-current/character.asset.json","position_meters":[coordinate,0.,1.5],"binding":"scene"}}]
    if json.loads((root/project_name).read_bytes())!=expected:
        raise ValueError("CPU revision final Project differs beyond exact expected peer binding")
    expected_brick=copy.deepcopy(initial_brick)
    expected_brick["character"]["asset_manifest"]="reviewed-character-revision/character.asset.json"
    if json.loads((root/"brick-revision.project.json").read_bytes())!=expected_brick:
        raise ValueError("CPU revision final Brick Project changed beyond reviewed primary")
    return {"exact_expected_changed_files":sorted(changed),"no_added_or_removed_files":True,
            "exact_peer_brick_alternates":True,"final_descriptors_match_expected_semantics":True}
