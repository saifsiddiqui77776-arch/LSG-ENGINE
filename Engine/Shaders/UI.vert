#version 450
layout(location = 0) in vec2 Position;
layout(location = 1) in vec2 UV;
layout(location = 2) in vec4 Color;
layout(location = 0) out vec2 TexCoord;
layout(location = 1) out vec4 VertexColor;
layout(set = 0, binding = 0, std140) uniform UIUniforms { mat4 Projection; } UI;
void main() {
    gl_Position = UI.Projection * vec4(Position, 0.0, 1.0);
    TexCoord = UV;
    VertexColor = Color;
}
