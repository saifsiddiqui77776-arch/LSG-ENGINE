layout(set = 0, binding = 0) uniform FSceneUniforms {
    mat4 Model;
    mat4 ViewProj;
    mat4 PreRotation;
    vec4 LightDirection; // xyz = direction toward light, w = ambient intensity
    vec4 LightColor;     // rgb = directional color, a = specular intensity
} Scene;
