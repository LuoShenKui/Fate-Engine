#!/usr/bin/env python3
"""Compile exact old/new Fate fragment shader bodies with a minimal C++ scalar/vector shim. This is arithmetic evidence, not shaderc/Vulkan."""
from pathlib import Path
import subprocess,sys
repo=Path(sys.argv[1]); work=Path('/tmp/fate-effect-arithmetic-proof'); work.mkdir(exist_ok=True)
pre='''#include <algorithm>
#include <cmath>
#include <iostream>
#include <array>
#include <cstdlib>
struct vec2 { float x{}, y{}; };
struct vec3 { float x{}, y{}, z{}; };
struct vec4 { vec3 rgb{}; float a{}; };
vec3 operator*(vec3 l,vec3 r){return {l.x*r.x,l.y*r.y,l.z*r.z};}
float smoothstep(float a,float b,float x){float t=std::clamp((x-a)/(b-a),0.f,1.f);return t*t*(3.f-2.f*t);}
vec3 mix(vec3 a,vec3 b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
using std::abs;
#define uniform
'''
parts=[pre]
for effect, path, varying in [('smear','native/shaders/fs_motion_smear.sc','vec2 v_smear;'),('ribbon','native/shaders/fs_sprint_ribbon.sc','vec3 v_ribbon;')]:
 for variant in ['baseline','candidate']:
  src=(subprocess.check_output(['git','show',f'ed61d1ed732c80cf94f0f3c4a102136235870c18:{path}'],cwd=repo).decode() if variant=='baseline' else (repo/path).read_text())
  src='\n'.join(l for l in src.splitlines() if not l.startswith('$input') and not l.startswith('#include'))
  src=src.replace('void main()', 'void shade()')
  parts.append(f'namespace {effect}_{variant} {{\n{varying}\nvec4 gl_FragColor;\n{src}\n}}\n')
parts.append('''
int main(){
 size_t comparisons=0, controls=0;
 for(int i=0;i<=100;i++)for(int j=0;j<=100;j++){
  float x=i/100.f,y=j/100.f;
  smear_baseline::v_smear=smear_candidate::v_smear={x,2*y-1};
  smear_baseline::u_smearPaint=smear_candidate::u_smearPaint={{.9f,.25f,.7f},.84f};
  ribbon_baseline::v_ribbon=ribbon_candidate::v_ribbon={x,y,.85f};
  smear_baseline::shade();ribbon_baseline::shade();
  const std::array old={smear_baseline::gl_FragColor,ribbon_baseline::gl_FragColor};
  for(auto grade:{vec3{1,1,1},vec3{0,0,0},vec3{1,0,0},vec3{.31f,.09f,.58f}}){
   smear_candidate::u_actorEffectExposure=ribbon_candidate::u_actorEffectExposure={grade,1};
   smear_candidate::shade();ribbon_candidate::shade();
   std::array now={smear_candidate::gl_FragColor,ribbon_candidate::gl_FragColor};
   for(int k=0;k<2;k++){
    auto expected=old[k].rgb*grade;
    if(now[k].a!=old[k].a||now[k].rgb.x!=expected.x||now[k].rgb.y!=expected.y||now[k].rgb.z!=expected.z){
     std::cerr<<"mismatch "<<k<<' '<<i<<' '<<j<<'\\n';return 1;
    }
    if(grade.x==0&&old[k].a>0&&(old[k].rgb.x>0||old[k].rgb.y>0||old[k].rgb.z>0)) controls++;
    comparisons++;
   }
  }
 }
 if(controls==0)return 2;
 std::cout<<"exact shader-body arithmetic: "<<comparisons<<" old/new pigment and alpha cases passed; "<<controls<<" old full-bright blackout negative-control samples had nonzero coverage/pigment. No rasterizer.\\n";
}
''')
cpp=work/'probe.cpp';cpp.write_text('\n'.join(parts));binary=work/'probe';subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror','-O2',str(cpp),'-o',str(binary)],check=True);subprocess.run([str(binary)],check=True)
