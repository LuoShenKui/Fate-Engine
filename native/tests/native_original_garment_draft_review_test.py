"""Actual native authoring dry-run regression; private original signed fixture required."""
import csv, hashlib, json, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'authoring'/'character'))
from review_original_garment_draft import review, sha, inventory

def gate(receipt,expected):
    d=json.loads(receipt.read_bytes())
    assert d['original_inventory_unchanged'] and d['clone_inventory_unchanged']
    assert not d['published'] and not d['automatic_signing'] and not d['visual_accepted']
    assert d['strict_physical_pass'] is expected
    return d

def main(fixture,binary,project):
    fixture,binary,project=(Path(x).resolve(strict=True) for x in (fixture,binary,project))
    before=inventory(project.parent);fixture_hash=sha(fixture);binary_hash=sha(binary)
    with tempfile.TemporaryDirectory(prefix='fate-original-garment-review-test-') as temp:
        out=Path(temp);draft=out/'periodic.json';result=subprocess.run([str(fixture),str(project)],capture_output=True,timeout=60)
        assert result.returncode==0,result.stderr.decode(errors='replace')
        with draft.open('xb') as f:f.write(result.stdout)
        cage=json.loads(draft.read_bytes());assert len(cage['vertices'])==168 and len(cage['triangles'])==864 and len(cage['pins'])==24 and cage['periodic_grid']==[7,24]
        positive=out/'positive.json'
        assert review(binary,project,draft,sha(draft),binary_hash,'Fate_Original_Pleated_Skirt',positive)
        d=gate(positive,True);lines=d['native_stdout'].splitlines();header=lines.index('frame,steps,published,speed,grounded,pin,cage,mapped,axis_clearance,move,initial_pairs,residual')
        rows=list(csv.DictReader(lines[header:header+169]));assert len(rows)==168
        assert all(int(r['frame'])==i and int(r['steps'])==2*(i+1) and int(r['residual'])==0 and float(r['pin'])<.002 and float(r['cage'])<.5 and float(r['mapped'])<.5 and float(r['axis_clearance'])>-.04 and float(r['move'])<.5 for i,r in enumerate(rows))
        assert 32<=sum(int(r['published']) for r in rows)<=35
        for title,mutate,reason in (('pin',lambda x:x['pins'][0][1][0].__setitem__(0,999999999),'pin source or weight is invalid'),('triangle',lambda x:x['triangles'].__setitem__(0,len(x['vertices'])),'triangle index outside cage')):
            bad=json.loads(draft.read_bytes());mutate(bad);path=out/(title+'.json');path.write_text(json.dumps(bad)+'\n');receipt=out/(title+'-receipt.json')
            assert not review(binary,project,path,sha(path),binary_hash,'Fate_Original_Pleated_Skirt',receipt)
            assert reason in gate(receipt,False)['native_stderr']
        malformed=out/'malformed.json';malformed.write_text('{"vertices":[');receipt=out/'malformed-receipt.json'
        assert not review(binary,project,malformed,sha(malformed),binary_hash,'Fate_Original_Pleated_Skirt',receipt)
        assert 'parse error' in gate(receipt,False)['native_stderr']
        wrong=out/'wrong-digest.json'
        try:review(binary,project,draft,'0'*64,binary_hash,'Fate_Original_Pleated_Skirt',wrong)
        except ValueError as e:assert 'draft SHA256 mismatch' in str(e)
        else:raise AssertionError('Wrong draft digest unexpectedly accepted')
        assert not wrong.exists()
        assert inventory(project.parent)==before and sha(fixture)==fixture_hash and sha(binary)==binary_hash
        print('Actual original cage draft + 3 native malformed/ownership/topology negatives + wrong digest; no publication; original and clone inventories exact; 168/336 strict physical pass.')
        print(next(x for x in lines if x.startswith('SUMMARY ')))
if __name__=='__main__':main(*sys.argv[1:])
