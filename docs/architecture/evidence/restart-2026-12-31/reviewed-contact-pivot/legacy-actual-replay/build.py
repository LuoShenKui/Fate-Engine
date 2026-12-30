"""Portable path-parameterized reproduction of the actual legacy replay build.
The actual run used the exact b70 archive and final reviewed-cap support
objects, no mixed Project loader ABI. This script substitutes explicit paths
for private absolute workspace paths in the archived actual build recipe.
"""
import argparse
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser()
p.add_argument("old_archive", type=Path)
p.add_argument("dependency_build", type=Path)
p.add_argument("new_source", type=Path)
p.add_argument("new_support_objects", type=Path)
p.add_argument("output_dir", type=Path)
a=p.parse_args()
A,B,N,P,D=(x.resolve() for x in (a.old_archive,a.dependency_build,a.new_source,a.new_support_objects,a.output_dir))
D.mkdir(exist_ok=False,parents=True)
old=A/"native/src"
source=Path(__file__).resolve().with_name("replay.cpp")
flags=["g++","-std=c++20","-O0","-DNDEBUG","-pthread","-I"+str(B/"_deps/ozz-src/include"),"-I"+str(B/"_deps/picosha2-src"),"-isystem",str(B/"_deps/ozz-src/src/animation/offline/gltf/extern")]
def run(args):
    print(shlex.join(map(str,args)),flush=True)
    subprocess.run(args,check=True)
for f in ("native_support_foot","native_support_skin"):
    run(flags+["-I"+str(old),"-c",str(old/(f+".cpp")),"-o",str(D/(f+"-old.o"))])
for name,defs,src in (("capture",["-DCAPTURE_REAL_OZZ=1"],old),("old",[],old),("new",["-DREVIEWED_NEW=1"],N)):
    run(flags+["-I"+str(src),*defs,"-c",str(source),"-o",str(D/(name+".o"))])
libs=[A/"libfate_native_project.a",A/"libfate_native_character_motion.a",A/"libfate_native_navigation.a",A/"libfate_native_garment_contacts.a",
      B/"_deps/ozz-build/src/animation/offline/libozz_animation_offline_r.a",B/"_deps/ozz-build/src/animation/runtime/libozz_animation_r.a",
      B/"_deps/ozz-build/src/base/libozz_base_r.a",B/"_deps/recast-build/Recast/libRecast.a",B/"_deps/recast-build/Detour/libDetour.a"]
run(["g++","-pthread",str(D/"capture.o"),"-Wl,--start-group",*map(str,libs),"-Wl,--end-group","-o",str(D/"capture")])
for name,objects in (("old",[D/"native_support_foot-old.o",D/"native_support_skin-old.o"]),("new",[P/"native_support_foot.cpp.o",P/"native_support_skin.cpp.o"])):
    run(["g++","-pthread",str(D/(name+".o")),*map(str,objects),"-o",str(D/name)])
