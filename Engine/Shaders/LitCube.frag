#version 450

layout(location = 0) in vec3 inWorldNormal;
layout(location = 1) in vec2 inTexCoord;
layout(location = 2) in vec3 inWorldPos;
layout(location = 3) in vec4 inTintColor;

layout(set = 0, binding = 0) uniform FSceneUniforms {
    mat4 Model;
    mat4 ViewProj;
    mat4 PreRotation;
    vec4 LightDirection;
    vec4 LightColor;
} Scene;

layout(set = 0, binding = 1) uniform sampler2D AlbedoSampler;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 normal = normalize(inWorldNormal);
    vec3 lightDir = normalize(Scene.LightDirection.xyz);
    float ndotl = max(dot(normal, lightDir), 0.0);

    vec3 viewDir = normalize(-inWorldPos);
    vec3 halfDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(normal, halfDir), 0.0), 32.0) * Scene.LightColor.a;

    vec4 albedo = texture(AlbedoSampler, inTexCoord) * inTintColor;
    vec3 ambient = albedo.rgb * Scene.LightDirection.w;
    vec3 diffuse = albedo.rgb * Scene.LightColor.rgb * ndotl;
    vec3 specular = Scene.LightColor.rgb * spec;

    outColor = vec4(ambient + diffuse + specular, albedo.a);
}
