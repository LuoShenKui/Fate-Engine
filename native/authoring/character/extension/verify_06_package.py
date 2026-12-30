"""Verify exact prior module bytes and the two published new canonical files."""
import argparse,hashlib,json
from pathlib import Path
from zipfile import ZipFile
p=argparse.ArgumentParser();p.add_argument("previous",type=Path);p.add_argument("new",type=Path);p.add_argument("out",type=Path);a=p.parse_args()
sha=lambda x:hashlib.sha256(x).hexdigest()
oldhash=sha(a.previous.read_bytes());assert oldhash=="910b59c975246ef0a7b649c506d6871a9ed2d3a1b839ae99ab62fab17225f94a"
except_files={"README.md","__init__.py","source-provenance.json","blender_manifest.toml"}
expected={"fate_hair_plate.py":"66f591ca64521a979fc2bfc8c5c57a9e7e867adc95abffaaffcbcf1fcaa0ece6","fate_artist_eyelid_review.py":"478576124065b2ed147a6c61c123fcfc930d7dd353033ebdcbd7d5121d7abb26"}
with ZipFile(a.previous) as old,ZipFile(a.new) as new:
    os=set(old.namelist());ns=set(new.namelist());assert ns-os==set(expected) and not os-ns
    exact={}
    for n in sorted(os-except_files):
        assert old.read(n)==new.read(n),n
        exact[n]=sha(old.read(n))
    for n,h in expected.items():assert sha(new.read(n))==h
    all_files={n:sha(new.read(n))for n in sorted(ns)}
    assert len(exact)==8
with a.out.open("x") as fh:json.dump({"previous_0.5_binary_unchanged":oldhash,"new_0.6_zip_sha256":sha(a.new.read_bytes()),"exact_prior_module_and_license_bytes":exact,"exact_added_module_sha256":expected,"all_new_zip_entry_sha256":all_files,"private_asset_bundled":False},fh,indent=2)
