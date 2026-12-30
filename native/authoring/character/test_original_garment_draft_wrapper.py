"""Focused wrapper guards only; not native Jolt/Cook/artist acceptance."""
import os, tempfile
from pathlib import Path
from review_original_garment_draft import review, sha, inventory

with tempfile.TemporaryDirectory() as td:
    root=Path(td); source=root/'source';source.mkdir();project=source/'p.project.json';project.write_text('{}\n');draft=root/'draft.json';draft.write_text('{}\n')
    baseline=inventory(source)
    # Diagnostic stub deliberately never returns a fake native success receipt.
    refuse=root/'refuse';refuse.write_text('#!/bin/sh\necho intentional diagnostic refusal >&2\nexit 7\n');refuse.chmod(0o700)
    mutate=root/'mutate';mutate.write_text('#!/bin/sh\nprintf tampered > "$1"\nexit 7\n');mutate.chmod(0o700)
    output=root/'failed.json'
    assert review(refuse,project,draft,sha(draft),sha(refuse),'Fate_Original_Pleated_Skirt',output) is False
    assert output.exists() and inventory(source)==baseline
    old=output.read_bytes()
    def throws(binary,cage_hash,binary_hash,receipt,reason):
        try:review(binary,project,draft,cage_hash,binary_hash,'Fate_Original_Pleated_Skirt',receipt)
        except ValueError as e:assert reason in str(e),str(e)
        else:raise AssertionError('Expected rejection '+reason)
    throws(refuse,'0'*64,sha(refuse),root/'wrong-draft.json','draft SHA256 mismatch')
    throws(refuse,sha(draft),'0'*64,root/'wrong-binary.json','reviewer hash')
    throws(refuse,sha(draft),sha(refuse),output,'fresh receipt')
    throws(refuse,sha(draft),sha(refuse),source/'inside.json','fresh receipt')
    throws(mutate,sha(draft),sha(mutate),root/'mutated.json','clone inventory')
    assert output.read_bytes()==old and inventory(source)==baseline
    assert not any((root/n).exists() for n in ('wrong-draft.json','wrong-binary.json','mutated.json'))
    # Reject symlinked owner input before clone, no actual source write.
    (source/'external').symlink_to(draft)
    throws(refuse,sha(draft),sha(refuse),root/'symlink.json','no symlinks')
    (source/'external').unlink()
    assert inventory(source)==baseline
print('Garment draft wrapper: one clean refusal receipt, six rejection guards, original inventory exact. No native physical diagnostic executed.')
