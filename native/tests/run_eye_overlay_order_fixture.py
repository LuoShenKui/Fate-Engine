"""Stage unique disposable synthetic fixture, reject signed invalid descriptors,
then run independent real native alpha raster proof. No shared fixture edits."""
import subprocess,sys,tempfile
from pathlib import Path
def main():
 if len(sys.argv)!=4:raise SystemExit('usage: runner repo native_room render_test')
 root,room,gpu=map(Path,sys.argv[1:])
 with tempfile.TemporaryDirectory(prefix='fate-eye-overlay-order-')as temp:
  out=Path(temp)/'fixture'
  subprocess.run([sys.executable,str(Path(__file__).with_name('make_eye_overlay_order_fixture.py')),str(root),str(out)],check=True)
  dst=out/'native/fixtures'
  for invalid in sorted(dst.glob('overlay-invalid-*.project.json')):
   proc=subprocess.run([str(room),'--check-project',str(invalid)],capture_output=True,text=True)
   if proc.returncode==0:raise RuntimeError(f'Signed invalid eye profile was accepted: {invalid.name}')
   diagnostic=proc.stdout+'\n'+proc.stderr
   if 'overlay' not in diagnostic.lower():raise RuntimeError(f'Unrelated failure for {invalid.name}: {diagnostic}')
   print(f'Actual signed malformed profile rejected: {invalid.name}')
  paths=[str(dst/f'overlay-{name}.project.json')for name in ('ordinary','red-green','green-red')]
  for path in paths:subprocess.run([str(room),'--check-project',path],check=True)
  subprocess.run([str(gpu),*paths],check=True)
if __name__=='__main__':main()
