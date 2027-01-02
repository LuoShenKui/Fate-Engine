"""Explicit separate textured pose selection; no neutral receipt promotion."""
from generic_multisurface_handoff_v2 import canonical,pin,MiB
from generic_multisurface_pose_v2 import SCHEMA as NEUTRAL_POSE,validate as validate_pose
from generic_multisurface_textured_v2 import validate_plan,neutral_plan
from verify_generic_multisurface_glb import need,shape,digest_string,strict

SCHEMA="fate.artist.generic-multisurface-textured-pose-selection.v2"
LINEAGE=("source_sha256","plan_sha256","glb_sha256","source_witness_sha256","source_map_sha256","pigment_witness_sha256","actual_export_map_sha256","stage_receipt_sha256","cold_receipt_sha256")
CONTROLS=("rotations","required_moving_owners","require_mixed_positive")
def validate(spec,plan):
    validate_plan(plan)
    shape(spec,("schema",*LINEAGE,*CONTROLS))
    need(spec["schema"]==SCHEMA and all(digest_string(spec[k]) for k in LINEAGE),"exact independently selected nine textured closure pins")
    p={k:spec[k] for k in ("source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256",*CONTROLS)}
    # Reuse pure existing local control policy, not old source authority.
    validate_pose({"schema":NEUTRAL_POSE,**p},neutral_plan(plan))
    return spec
def read_spec(path,h,plan):
    b=pin(path,h,MiB);s=validate(strict(b,MiB),plan);need(canonical(s)==b,"exact canonical textured pose selection");return s,b
def match_lineage(spec,actual):
    need(set(actual)==set(LINEAGE) and all(spec[k]==actual[k] for k in LINEAGE),"actual nine-pin textured stock/cold lineage exact")
    return dict(actual)
