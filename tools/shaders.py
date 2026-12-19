"""Translate Glimlow's deliberately small, shared HLSL dialect into MSL and GLSL."""
import argparse, re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root/'src/art.hlsl').read_text()
fields = re.findall(r'^    float4 (\w+);', source.split('};')[0], re.M)
assert len(fields)==10
body = source[source.index('float2 rotate('):source.index('// Native entry points')]
body = re.sub(r'\[(unroll|loop|branch)\] ', '', body)
body = body.replace('Pixel i','float2 uv').replace('i.uv','uv').replace('(i,','(uv,')
# GLSL ES requires matching operand types. Preserve integer loop indices.
def floats(line):
    if line.strip().startswith('for('):
        return line
    line=line.replace('n<6','n<6.0').replace('n>3','n>3.0')
    line=re.sub(r'\bn([<>])', r'float(n)\1',line)
    return re.sub(r'(?<![.\w])(\d+)(?![.\w])',r'\1.0',line)
body='\n'.join(map(floats,body.splitlines())).replace('1e9','1.0e9')
body=body.replace('rcp(1.0+grad*4.0)','(1.0/(1.0+grad*4.0))').replace('lerp(', 'mix(').replace('frac(', 'fract(')
banner='// Generated from src/art.hlsl by tools/shaders.py.\n'

def glsl(web):
    header='#version 300 es\nprecision highp float;\n' if web else '#version 330 core\n'
    return header+banner+'uniform vec4 '+', '.join(fields)+''';
in vec2 coord;
out vec4 frag;
float saturate(float x){ return clamp(x,0.,1.); }
'''+body.replace('float2','vec2').replace('float3','vec3').replace('float4','vec4')+'''
void main(){ frag=compose(vec2(coord.x,1.-coord.y),morph.xyz,extra.xyz); }
'''

def metal():
    return banner+'''#include <metal_stdlib>
using namespace metal;
struct Pixel { float4 pos [[position]]; float2 uv; };
vertex Pixel triangle(uint id [[vertex_id]]) {
    float2 uv=float2((id<<1)&2,id&2);
    return {float4(uv*float2(2,-2)+float2(-1,1),0,1),uv};
}
struct Scene {
    float4 '''+', '.join(fields)+''';
'''+body+'''
};
fragment float4 paint(Pixel i [[stage_in]],constant Scene &data [[buffer(0)]]) {
    Scene s=data;
    return s.compose(i.uv,s.morph.xyz,s.extra.xyz);
}
'''

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--native',type=Path)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    if args.native:
        args.native.mkdir(exist_ok=True,parents=True)
        for lang,code in [('metal',metal()),('glsl',glsl(False))]:
            (args.native/(lang+'.h')).write_text('R"GLIM('+code+')GLIM"\n')
    else:
        names=re.findall(r'PRESET\((\w+)\)',(root/'src/presets.def').read_text())
        for name,code in [('field.frag',glsl(True)),('presets.js',banner+f'export const presets = {names};\n')]:
            target=root/'public'/name
            if args.check:
                if target.read_text()!=code: raise SystemExit(f'Stale {target}, run python3 tools/shaders.py')
            else:
                target.write_text(code)
