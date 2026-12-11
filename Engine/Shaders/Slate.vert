#version 450
struct Quad { vec4 bounds; vec4 uv; vec4 color; vec4 endColor; vec4 params; vec4 transform; vec4 clip; vec4 roundedClip; vec4 extra; vec4 reserved; };
// 64 * 160 bytes fits the GLES minimum 16 KiB uniform-block limit.
layout(std140, set=0, binding=0) uniform Instances { Quad quads[64]; };
layout(push_constant) uniform SlatePush { vec4 viewport; uvec4 draw; } pc;
layout(location=0) out vec2 local;
layout(location=1) out vec2 texCoord;
layout(location=2) flat out uint index;
layout(location=3) out vec2 screen;
layout(location=4) flat out uint stencilMode;
void main() {
    const vec2 corners[6] = vec2[](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1));
    index = pc.draw.x + gl_InstanceIndex;
    Quad q = quads[index]; vec2 p = corners[gl_VertexIndex];
    local = (p - 0.5) * q.bounds.zw;
    vec2 rotated = vec2(local.x*q.transform.x-local.y*q.transform.y,local.x*q.transform.y+local.y*q.transform.x);
    screen = q.bounds.xy + q.bounds.zw*0.5 + rotated;
    stencilMode=pc.draw.y;
    if(stencilMode==1u) screen=p*pc.viewport.xy;
    if(stencilMode==2u) screen=q.roundedClip.xy+p*q.roundedClip.zw;
    texCoord = q.uv.xy + p*q.uv.zw;
    vec2 ndc = screen/pc.viewport.xy*2.0-1.0;
    ndc.y *= pc.viewport.z;
    gl_Position = vec4(ndc,0,1);
}
