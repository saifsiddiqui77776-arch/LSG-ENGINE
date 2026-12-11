#version 450
layout(location = 0) in vec2 TexCoord;
layout(location = 0) out vec4 OutColor;
layout(set = 0, binding = 0) uniform sampler2D SceneColor;
layout(set = 0, binding = 1, std140) uniform PostUniforms { vec4 Exposure; } Post;
void main() {
    vec4 color = texture(SceneColor, TexCoord);
    OutColor = vec4(vec3(1.0) - exp(-max(color.rgb, vec3(0.0)) * Post.Exposure.x), color.a);
}
