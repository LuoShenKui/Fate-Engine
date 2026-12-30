#!/usr/bin/env python3
"""Opt-in exact original B05 v3 accessory transfer fixture regression."""
import copy,hashlib,json,shutil,struct,sys
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import apply_original_apparel_support_delta as D

def hashfile(p):return D.sha(p.read_bytes())
def reject(f,why):
    try:f()
    except (ValueError,KeyError) as e:
        assert why in str(e),(why,str(e));return
    raise AssertionError('Unexpected acceptance: '+why)

def test(original,corrected,bound,root):
    a=SimpleNamespace(original=original,corrected=corrected,bound=bound,output=root/'candidate',
        support_receipt_sha256=hashfile(corrected/'support-fit-receipt.json'),bound_receipt_sha256=hashfile(bound/'receipt.json'))
    s0=hashfile(original);b0=hashfile(bound/'character.glb');r0=hashfile(bound/'receipt.json')
    b=copy.copy(a);b.support_receipt_sha256='0'*64
    reject(lambda:D.run(b),'Approved SHA mismatch')
    bad=root/'bad-support';shutil.copytree(corrected,bad);receipt=bad/'support-fit-receipt.json'
    j=json.loads(receipt.read_text());j['cases'][0]['pieces']['Fate_Original_Bow_Knot']['penetrating_samples']=1
    receipt.write_text(json.dumps(j))
    b=copy.copy(a);b.corrected=bad;b.support_receipt_sha256=hashfile(receipt)
    reject(lambda:D.run(b),'not a passing seven-piece candidate')
    b=copy.copy(a);b.bound_receipt_sha256='0'*64
    reject(lambda:D.run(b),'Approved SHA mismatch')
    # Change just one original target accessory X coordinate in an otherwise
    # loadable v3 GLB and recompute its synthetic receipt. The exact old
    # stream correspondence must reject, not silently adapt to unrelated art.
    altered=root/'altered';shutil.copytree(bound,altered)
    g=D.GLB((altered/'character.glb').read_bytes());doc=copy.deepcopy(g.doc);raw=bytearray(g.buf[:g.length])
    _,p=D.primitive(g,'Fate_Original_Bow_Knot');ac=doc['accessors'][p['attributes']['POSITION']]
    v=doc['bufferViews'][ac['bufferView']];off=v.get('byteOffset',0)+ac.get('byteOffset',0)
    struct.pack_into('<f',raw,off,struct.unpack_from('<f',raw,off)[0]+.0001)
    changed=D.wire(doc,raw);(altered/'character.glb').write_bytes(changed)
    r=altered/'receipt.json';j=json.loads(r.read_text());j['glb_sha256']=D.sha(changed);j['preflight']=D.report(changed)
    assert j['preflight']['checks_pass'];r.write_text(json.dumps(j))
    b=copy.copy(a);b.bound=altered;b.bound_receipt_sha256=hashfile(r)
    reject(lambda:D.run(b),'Independent target differs')
    out=D.run(a)
    assert out['existing_binary_prefix_exact'] and out['all_other_GLTF_metadata_and_accessors_exact'] and out['authored_v3_expression_exact']
    assert out['projected_accessory_triangle_corners_exact'] and not out['signed_project']
    assert hashfile(original)==s0 and hashfile(bound/'character.glb')==b0 and hashfile(bound/'receipt.json')==r0
    reject(lambda:D.run(a),'fresh output')
    print('Original B05 verified v3 seven-stream delta; source exact, wrong digest/contact/source delta/overwrite rejected.')

if __name__=='__main__':
    if len(sys.argv)!=4:raise SystemExit('Usage: test_original_apparel_support_delta.py ORIGINAL.glb CORRECTED_SUPPORT_DIR VERIFIED_V3_BOUND_DIR')
    with TemporaryDirectory() as root:test(*map(lambda x:Path(x).resolve(strict=True),sys.argv[1:]),Path(root))
