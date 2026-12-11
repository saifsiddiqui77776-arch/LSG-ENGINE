#version 450
struct Quad { vec4 bounds; vec4 uv; vec4 color; vec4 endColor; vec4 params; vec4 transform; vec4 clip; vec4 roundedClip; vec4 extra; vec4 reserved; };
layout(std430, set=0, binding=0) readonly buffer Instances { Quad quads[]; };
layout(set=0,binding=1) uniform sampler2D atlas;
layout(location=0) in vec2 local;
layout(location=1) in vec2 texCoord;
layout(location=2) flat in uint index;
layout(location=3) in vec2 screen;
layout(location=4) flat in uint stencilMode;
layout(location=0) out vec4 outColor;
float rounded(vec2 p, vec2 halfSize, float radius) {
    radius = min(radius,min(halfSize.x,halfSize.y));
    vec2 d=abs(p)-halfSize+radius;
    return length(max(d,0.0))+min(max(d.x,d.y),0.0)-radius;
}
void main() {
    Quad q=quads[index];
    if(stencilMode==1u) { outColor=vec4(0); return; }
    if(stencilMode==2u) {
        if(rounded(screen-q.roundedClip.xy-q.roundedClip.zw*0.5,q.roundedClip.zw*0.5,q.params.w)>0.0) discard;
        outColor=vec4(0); return;
    }
    if(any(lessThan(screen,q.clip.xy))||any(greaterThanEqual(screen,q.clip.xy+q.clip.zw))) discard;
    float coverage=1.0;
    if(q.params.w>0.0) coverage*=1.0-smoothstep(-0.5,0.5,rounded(screen-q.roundedClip.xy-q.roundedClip.zw*0.5,q.roundedClip.zw*0.5,q.params.w));
    float d=rounded(local,q.bounds.zw*0.5,q.params.x);
    float mode=q.params.z;
    vec4 color=mix(q.color,q.endColor,clamp(local.y/q.bounds.w+0.5,0.0,1.0));
    if(mode<0.5) {
        coverage*=1.0-smoothstep(-0.5,0.5,d);
        if(q.params.y>0.0) coverage*=smoothstep(-q.params.y-0.5,-q.params.y+0.5,d);
    } else if(mode<1.5) {
        float sdf=texture(atlas,texCoord).r;
        float width=max(fwidth(sdf),0.015);
        coverage*=smoothstep(0.5-width,0.5+width,sdf);
    } else if(mode<2.5) color*=texture(atlas,texCoord);
    else {
        float shadowDistance=max(rounded(local,q.extra.yz*0.5,q.params.x),0.0);
        coverage*=exp(-shadowDistance*shadowDistance/max(1.0,2.0*q.extra.x*q.extra.x));
    }
    outColor=vec4(color.rgb,color.a*coverage);
}
