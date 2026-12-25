#!/usr/bin/env python3
"""Native signed color override fixture, with positive and negative source-immutability controls."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

TARGETS=("F00_000_00_FaceEyeline_00_FACE","F00_000_00_FaceEyelash_00_FACE")
INK=[.028,.024,.040]

def encoded(value):return (json.dumps(value,ensure_ascii=False,indent=2)+'\n').encode()
def sha(value):return hashlib.sha256(value).hexdigest()
def tree(root):return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in root.rglob('*') if p.is_file()}

def stage(source,dest):
    shutil.copytree(source.parent,dest)
    project=dest/source.name
    base=json.loads(project.read_bytes())
    link=base["character"]["material_profile"]
    profile=dest/link["path"]
    original=profile.read_bytes()
    if sha(original)!=link["sha256"]:raise ValueError("Unsigned profile")
    base_profile=json.loads(original)
    for target in TARGETS:
        if target not in base_profile["materials"]:raise ValueError("Missing exact selected eye-line source slot")
    initial=tree(dest)
    results={}
    for name,value in [('ink',INK),('boolean',[True,.02,.04]),('short',[.02,.04]),('string',['.02',.02,.04]),
                       ('too_high',[.02,1.01,.04]),('negative',[-.01,.02,.04]),('null',None),('object',{'r':.02,'g':.02,'b':.04})]:
        prof=json.loads(original)
        for target in TARGETS:prof["materials"][target]["base_color_rgb"]=value
        new=profile.parent/f'profile-rgb-{name}.material.json'
        raw=encoded(prof);new.write_bytes(raw)
        p=json.loads(project.read_bytes())
        p["character"]["material_profile"]={"path":new.relative_to(dest).as_posix(),"sha256":sha(raw)}
        descriptor=dest/f'profile-rgb-{name}.project.json'
        descriptor.write_bytes(encoded(p))
        results[name]=descriptor
    after=tree(dest)
    if {k:after[k] for k in initial}!=initial:raise ValueError('Original copied pre-ink files changed')
    return results,initial

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('runtime',type=Path);ap.add_argument('source',type=Path);ap.add_argument('output',type=Path)
    a=ap.parse_args();runtime=a.runtime.resolve();source=a.source.resolve()
    source_before=tree(source.parent)
    a.output.mkdir()
    fixtures,initial=stage(source,a.output/'source-copy')
    before=tree(a.output/'source-copy')
    results={}
    for name,path in fixtures.items():
        proc=subprocess.run([runtime,'--check-project',path.resolve()],capture_output=True,text=True,timeout=60)
        log=proc.stdout+proc.stderr
        (a.output/f'{name}.log').write_text(log)
        if name=='ink':
            if proc.returncode!=0:raise ValueError(log)
        elif proc.returncode==0 or 'Character base color' not in log:
            raise ValueError(f'Invalid signed {name} profile incorrectly accepted or wrong refusal: {log}')
        results[name]={'exit_code':proc.returncode,'expected_valid':name=='ink'}
    if tree(source.parent)!=source_before or tree(a.output/'source-copy')!=before:
        raise ValueError("Runtime check mutated original asset or profile")
    (a.output/'receipt.json').write_bytes(encoded(dict(runtime_sha256=sha(runtime.read_bytes()),
        original_files_unchanged=len(source_before),case_results=results,imported_asset_unchanged=True)))
if __name__=='__main__':main()
