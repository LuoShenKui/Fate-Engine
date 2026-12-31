"""Build the version-pinned local Blender extension from canonical Fate add-ons.
Usage: python build_extension.py --studio STUDIO.py --pigment PIGMENT.py --motion MOTION.py --garment GARMENT.py --retopo RETOPO.py --hair HAIR.py --eyelid EYELID.py [--hair-volume HAIR_VOLUME.py --eye-patch EYE_PATCH.py --hair-root HAIR_ROOT.py --eye-ink EYE_INK.py] --license LICENSE --template-dir SOURCE --output FRESH_DIR
No network. This release deliberately rejects source drift until provenance is updated.
"""
import argparse,hashlib,json,shutil,subprocess,tempfile
from pathlib import Path
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('--studio',required=True,type=Path);ap.add_argument('--pigment',required=True,type=Path);ap.add_argument('--license',required=True,type=Path)
ap.add_argument('--motion',required=True,type=Path)
ap.add_argument('--garment',required=True,type=Path)
ap.add_argument('--retopo',required=True,type=Path)
ap.add_argument('--hair',required=True,type=Path);ap.add_argument('--eyelid',required=True,type=Path)
ap.add_argument('--hair-volume',type=Path);ap.add_argument('--eye-patch',type=Path);ap.add_argument('--hair-root',type=Path);ap.add_argument('--eye-ink',type=Path)
ap.add_argument('--template-dir',required=True,type=Path);ap.add_argument('--output',required=True,type=Path)
ap.add_argument('--blender',default='blender')
a=ap.parse_args()
def git_blob(p):
 b=p.read_bytes();return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
prov=json.loads((a.template_dir/'source-provenance.json').read_text())
pinned=[(a.studio,'studio_git_blob'),(a.pigment,'pigment_git_blob'),(a.motion,'motion_git_blob'),(a.garment,'garment_git_blob'),(a.retopo,'retopo_git_blob'),(a.hair,'hair_git_blob'),(a.eyelid,'eyelid_git_blob')]
companions=[(a.hair_volume,'hair_volume_git_blob','fate_hair_volume_lock.py'),(a.eye_patch,'eye_patch_git_blob','fate_artist_eye_patch.py'),(a.hair_root,'hair_root_git_blob','fate_hair_root_witness.py'),(a.eye_ink,'eye_ink_git_blob','fate_artist_eye_ink_attachment.py')]
for p,key,_ in companions:
 if (key in prov)!=(p is not None):raise SystemExit('Exact optional companion argument/provenance mismatch: '+key)
 if p is not None:pinned.append((p,key))
for p,key in pinned:
 if git_blob(p)!=prov[key]:raise SystemExit('Canonical source hash drift: '+str(p))
if not a.license.read_text().startswith('Mozilla Public License Version 2.0'):raise SystemExit('Original MPL-2.0 license required')
a.output.mkdir(parents=True,exist_ok=False)
with tempfile.TemporaryDirectory() as d:
 root=Path(d)/'fate_authoring';root.mkdir()
 for f in ('blender_manifest.toml','__init__.py','readiness.py','README.md','source-provenance.json','handoff.py'):shutil.copy2(a.template_dir/f,root/f)
 for src,dst in [(a.studio,'fate_technical_art_studio.py'),(a.pigment,'fate_artist_pigment.py'),(a.motion,'fate_keypose_authoring.py'),(a.garment,'fate_artist_garment.py'),(a.retopo,'fate_face_retopology_workbench.py'),(a.hair,'fate_hair_plate.py'),(a.eyelid,'fate_artist_eyelid_review.py'),(a.license,'LICENSE')]:shutil.copy2(src,root/dst)
 for src,key,dst in companions:
  if src is not None:shutil.copy2(src,root/dst)
 subprocess.run([a.blender,'--command','extension','build','--source-dir',str(root),'--output-dir',str(a.output)],check=True)
 zipfile=a.output/f'fate_authoring-{prov["extension_version"]}.zip'
 subprocess.run([a.blender,'--command','extension','validate',str(zipfile)],check=True)
 print('SHA256',hashlib.sha256(zipfile.read_bytes()).hexdigest(),zipfile)
