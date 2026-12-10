#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;

layout(set = 0, binding = 0) uniform FSceneUniforms {
    mat4 Model;
    mat4 ViewProj;
    mat4 PreRotation;
    vec4 LightDirection; // xyz = direction toward light (normalized), w = ambient intensity
    vec4 LightColor;     // rgb = directional light color, a = specular intensity
} Scene;

layout(push_constant) uniform FDrawPushConstants {
    vec4 TintColor;
} Push;

layout(location = 0) out vec3 outWorldNormal;
layout(location = 1) out vec2 outTexCoord;
layout(location = 2) out vec3 outWorldPos;
layout(location = 3) out vec4 outTintColor;

void main() {
    vec4 worldPos = Scene.Model * vec4(inPosition, 1.0);
    vec4 clipPos = Scene.ViewProj * worldPos;
    gl_Position = Scene.PreRotation * clipPos;
    outWorldNormal = normalize(mat3(Scene.Model) * inNormal);
    outTexCoord = inTexCoord;
    outWorldPos = worldPos.xyz;
    outTintColor = Push.TintColor;
}
