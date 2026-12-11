#version 450
layout(set=0,binding=1) uniform sampler2D atlas;
layout(location=0) in vec2 local;
layout(location=1) in vec2 texCoord;
layout(location=2) flat in vec4 quadColor;
layout(location=3) in vec2 screen;
layout(location=4) flat in uint stencilMode;
layout(location=5) flat in vec4 quadEndColor;
layout(location=6) flat in vec4 quadParams;
layout(location=7) flat in vec4 quadClip;
layout(location=8) flat in vec4 quadRoundedClip;
layout(location=9) flat in vec4 quadExtra;
layout(location=10) flat in vec2 quadSize;
layout(location=0) out vec4 outColor;
float rounded(vec2 p, vec2 halfSize, float radius) {
    radius = min(radius,min(halfSize.x,halfSize.y));
    vec2 d=abs(p)-halfSize+radius;
    return length(max(d,0.0))+min(max(d.x,d.y),0.0)-radius;
}
void main() {
    if(stencilMode==1u) { outColor=vec4(0); return; }
    if(stencilMode==2u) {
        if(rounded(screen-quadRoundedClip.xy-quadRoundedClip.zw*0.5,quadRoundedClip.zw*0.5,quadParams.w)>0.0) discard;
        outColor=vec4(0); return;
    }
    if(any(lessThan(screen,quadClip.xy))||any(greaterThanEqual(screen,quadClip.xy+quadClip.zw))) discard;
    float coverage=1.0;
    if(quadParams.w>0.0) coverage*=1.0-smoothstep(-0.5,0.5,rounded(screen-quadRoundedClip.xy-quadRoundedClip.zw*0.5,quadRoundedClip.zw*0.5,quadParams.w));
    float d=rounded(local,quadSize*0.5,quadParams.x);
    float mode=quadParams.z;
    vec4 color=mix(quadColor,quadEndColor,clamp(local.y/quadSize.y+0.5,0.0,1.0));
    if(mode<0.5) {
        coverage*=1.0-smoothstep(-0.5,0.5,d);
        if(quadParams.y>0.0) coverage*=smoothstep(-quadParams.y-0.5,-quadParams.y+0.5,d);
    } else if(mode<1.5) {
        float sdf=texture(atlas,texCoord).r;
        float width=max(fwidth(sdf),0.015);
        coverage*=smoothstep(0.5-width,0.5+width,sdf);
    } else if(mode<2.5) color*=texture(atlas,texCoord);
    else {
        float shadowDistance=max(rounded(local,quadExtra.yz*0.5,quadParams.x),0.0);
        coverage*=exp(-shadowDistance*shadowDistance/max(1.0,2.0*quadExtra.x*quadExtra.x));
    }
    outColor=vec4(color.rgb,color.a*coverage);
}
