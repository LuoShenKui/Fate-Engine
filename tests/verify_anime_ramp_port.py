# SPDX-License-Identifier: MPL-2.0
"""Compare the exact HLSL arithmetic to archived v0.2 CPU reference samples."""
import json
import pathlib
import subprocess
import tempfile
import os

ROOT = pathlib.Path(__file__).resolve().parents[1]
SHADER = ROOT / 'adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateRamp.hlsl'
FIXTURES = ROOT / 'experiments/npr/v0.2/evidence/pixel-fixtures.json'

def number(value):
    # Always create a C++ floating-point literal, including integer-valued JSON numbers.
    s = format(float(value), '.17g')
    return s + ('.0' if '.' not in s and 'e' not in s else '') + 'f'

fixtures = json.loads(FIXTURES.read_text())
source = ['#include <algorithm>', '#include <cmath>', '#include <iostream>',
          'struct float3 {float x,y,z; float3(float a,float b,float c):x(a),y(b),z(c){}};',
          'struct float4 {float x,y,z,w;};', 'using std::max;',
          'float saturate(float x){return std::max(0.0f,std::min(1.0f,x));}',
          'float3 lerp(float3 a,float3 b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}',
          '#include ' + json.dumps(str(SHADER)), 'int main(){float worst=0; int samples=0;']
for case in fixtures:
    r = case['r']
    def floats(values): return ','.join(map(number, values))
    # Arrays are padded with zero by C++ aggregate initialization, matching the adapter binder.
    source += ['{float4 c[8]={' + ','.join('{' + floats(rgb) + ',0}' for rgb in r['colors']) + '};',
               'float e[7]={' + floats(r['thresholds']) + '}, w[7]={' + floats(r['softness']) + '};',
               'float expected[][3]={' + ','.join('{' + floats(rgb) + '}' for rgb in case['expected']) + '};',
               'for(int i=0;i<256;++i){auto actual=FateSampleRamp((i+0.5f)/256,1.0f/256,' + str(len(r['colors'])) + ',c,e,w,' + str(int(r['antialias'])) + ');',
               'worst=std::max({worst,std::abs(actual.x-expected[i][0]),std::abs(actual.y-expected[i][1]),std::abs(actual.z-expected[i][2])});++samples;}}']
source += ['std::cout<<samples<<" samples, max absolute channel error="<<worst<<"\\n"; return worst>1e-5f ? 1:0;}']
with tempfile.TemporaryDirectory() as tmp:
    path = pathlib.Path(tmp)
    (path/'verify.cpp').write_text('\n'.join(source))
    subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-Wall','-Wextra','-Werror',str(path/'verify.cpp'),'-o',str(path/'verify')],check=True)
    subprocess.run([str(path/'verify')],check=True)
