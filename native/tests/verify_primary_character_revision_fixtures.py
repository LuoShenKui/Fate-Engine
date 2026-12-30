"""Prove private replacement negative fixtures are accepted by generic native loader.

Fresh separate clone only. No reviewed transaction, UI, GPU or product approval.
Use actual archived native executable with explicit SHA, same immutable source
projects used to stage the independent CPU replacement test.
"""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

from stage_primary_character_revision_test import main as stage


def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def inventory(root):
    files = {}
    for p in sorted(root.rglob("*")):
        if p.is_symlink():
            raise ValueError("Private proof fixture cannot contain symlinks")
        if p.is_file():
            files[str(p.relative_to(root))] = sha(p)
    return files


def digest_map(files):
    return hashlib.sha256(json.dumps(files, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def write_new(p, value):
    with p.open("x") as f:
        json.dump(value, f, indent=2)
        f.write("\n")


def local(root, ref):
    rel = Path(ref)
    if rel.is_absolute() or ".." in rel.parts or "\\" in str(ref):
        raise ValueError("Expected project-local dependency")
    p = root / rel
    if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root.resolve()):
        raise ValueError("Unsafe private dependency")
    return p


def asset(root, ref):
    path = local(root, ref)
    doc = json.loads(path.read_text())
    payload = local(path.parent, doc["runtime"]["entry"])
    if sha(payload) != doc["runtime"]["sha256"]:
        raise ValueError("Actual generic fixture payload digest differs")
    return {"manifest_path": str(path.relative_to(root)), "manifest_sha256": sha(path),
            "runtime_sha256": sha(payload), "asset_id": doc["asset"]["id"]}


def main(binary, binary_sha, old, new, output):
    binary, old, new, output = map(lambda p: Path(p).resolve(), (binary, old, new, output))
    if not binary.is_file() or sha(binary) != binary_sha:
        raise ValueError("Exact native generic loader binary required")
    if output.exists() or not output.parent.is_dir():
        raise ValueError("Choose fresh isolated generic proof output")
    source_old, source_new = inventory(old.parent), inventory(new.parent)
    output.mkdir()
    root = output / "private-generic-only"
    stage(old, new, root)
    project = root / old.name
    descriptor = json.loads(project.read_text())
    recipe = local(root, descriptor["recipe"])
    cases = {}

    def check(label, path, expected_text=None, details=None):
        before = sha(path)
        result = subprocess.run([str(binary), "--check-project", str(path)],
                                cwd=binary.parent, capture_output=True, timeout=120)
        log = output / f"{label}.log"
        with log.open("xb") as f:
            f.write(result.stdout)
            f.write(result.stderr)
        text = log.read_text()
        if result.returncode or (expected_text and expected_text not in text) or before != sha(path):
            raise ValueError(f"Generic native fixture did not load exactly: {label}: {text}")
        cases[label] = {"native_exit": result.returncode, "project_sha256": before,
                        "log_sha256": sha(log), "details": details or {}}

    base = asset(root, descriptor["character"]["asset_manifest"])
    reviewed = asset(root, "reviewed-character-revision/character.asset.json")
    check("original-before", project, details={"primary": base})
    for role in ("negative-model-owner", "negative-expression-owner"):
        variant = copy.deepcopy(descriptor)
        variant["character"]["asset_manifest"] = f"{role}/character.asset.json"
        path = root / f"{role}.project.json"
        write_new(path, variant)
        check(role, path, details={"primary": asset(root, variant["character"]["asset_manifest"])})

    # Actual signed profile/descriptor alternative is loader-valid, not a
    # fabricated GLB extra. No claim that the new replacement allows it.
    material_path = root / "material-alternate.project.json"
    alt = json.loads(material_path.read_text())
    def material(doc):
        ref = doc["character"]["material_profile"]
        p = local(root, ref["path"])
        if sha(p) != ref["sha256"]:
            raise ValueError("Signed material profile hash differs")
        profile = json.loads(p.read_text())
        g = profile["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"]
        return {"profile_sha256": sha(p), "declared_jolt_vertex_radius_metres": g.get("jolt_vertex_radius_metres", .006)}
    old_policy, new_policy = material(descriptor), material(alt)
    if old_policy == new_policy or old_policy["declared_jolt_vertex_radius_metres"] == new_policy["declared_jolt_vertex_radius_metres"]:
        raise ValueError("Expected real signed garment policy variation")
    check("material-alternate", material_path, details={"old_policy": old_policy, "changed_policy": new_policy})

    # Actual independently prepared peer before/after same descriptor. This
    # generic proof deliberately changes only the cloned bound manifest and payload.
    dual = copy.deepcopy(descriptor)
    dual["additional_actors"] = [{"id": "qa_peer", "yaw_degrees": 0,
        "character": {"asset_manifest": "peer-current/character.asset.json",
                      "position_meters": [2.65, 0, 1.5], "binding": "scene"}}]
    dual_path = root / "dual-native-preflight.project.json"
    write_new(dual_path, dual)
    dual_sha, recipe_sha = sha(dual_path), sha(recipe)
    peer_before = asset(root, dual["additional_actors"][0]["character"]["asset_manifest"])
    check("peer-before", dual_path, "Additional actor qa_peer", {"peer": peer_before})
    for name in ("character.asset.json", "character.glb"):
        shutil.copyfile(root / "peer-alternate" / name, root / "peer-current" / name)
    peer_after = asset(root, dual["additional_actors"][0]["character"]["asset_manifest"])
    if peer_before["runtime_sha256"] == peer_after["runtime_sha256"] or sha(dual_path) != dual_sha or sha(recipe) != recipe_sha:
        raise ValueError("Expected distinct actual peer, identical descriptor/Recipe")
    check("peer-after", dual_path, "Additional actor qa_peer", {"peer": peer_after})

    # Actual native Brick default loaded false before and true after coherent
    # manifest/lock mutation without changing descriptor or recipe at all.
    brick = root / "brick-revision.project.json"
    bd = json.loads(brick.read_text())
    brick_recipe = local(root, bd["recipe"])
    brick_lock = local(root, bd["brick_lockfile"])
    brick_sha, brick_recipe_sha = sha(brick), sha(brick_recipe)
    brick_manifest = root / "brick-door/manifest.json"
    def brick_details():
        lock_doc = json.loads(brick_lock.read_text())
        if lock_doc["packages"][0]["checksum"] != "sha256:" + sha(brick_manifest):
            raise ValueError("Local Brick lock checksum not exact")
        return {"manifest_sha256": sha(brick_manifest), "lock_sha256": sha(brick_lock),
                "recipe_sha256": sha(brick_recipe),
                "declared_locked_default": json.loads(brick_manifest.read_text())["params"]["locked"]["default"]}
    check("brick-before", brick, "locked=false", brick_details())
    shutil.copyfile(root / "brick-alternate.manifest.json", brick_manifest)
    shutil.copyfile(root / "brick-alternate.lock.json", brick_lock)
    if sha(brick) != brick_sha or sha(brick_recipe) != brick_recipe_sha:
        raise ValueError("Brick fixture descriptor/Recipe changed")
    check("brick-after", brick, "locked=true", brick_details())

    # Original primary provenance metadata external mutation while runtime
    # and descriptor stay exactly the same, generic loader should accept.
    original_bytes = sha(project)
    manifest = local(root, descriptor["character"]["asset_manifest"])
    doc = json.loads(manifest.read_text())
    doc["asset"]["name"] = "Externally changed original manifest name"
    manifest.write_text(json.dumps(doc, indent=2) + "\n")
    changed = asset(root, descriptor["character"]["asset_manifest"])
    if changed["manifest_sha256"] == base["manifest_sha256"] or changed["runtime_sha256"] != base["runtime_sha256"] or sha(project) != original_bytes:
        raise ValueError("Expected metadata-only primary source change")
    check("primary-metadata-after", project, details={"primary": changed})

    if inventory(old.parent) != source_old or inventory(new.parent) != source_new or sha(binary) != binary_sha:
        raise ValueError("Immutable private prior/candidate source or runtime binary changed")
    receipt = {"schema": 1, "scope": "Existing generic native loader validity of intentionally incompatible or stale fixtures only",
               "runtime_binary_sha256": binary_sha, "prior_source_inventory_sha256": digest_map(source_old),
               "candidate_source_inventory_sha256": digest_map(source_new), "prior_primary": base,
               "reviewed_candidate": reviewed, "actual_generic_loader_checks": cases, "source_inputs_immutable": True,
               "same_descriptor_peer_before_after": dual_sha, "same_descriptor_brick_before_after": brick_sha,
               "same_recipe_peer_before_after": recipe_sha, "same_recipe_brick_before_after": brick_recipe_sha,
               "replacement_transaction_verified": False, "actual_editor_ui_verified": False, "visual_accepted": False}
    write_new(output / "generic-fixture-receipt.json", receipt)
    print(f"Actual generic native loader PASS {len(cases)} cases; transaction and UI still unverified.")


if __name__ == "__main__":
    main(*sys.argv[1:])
