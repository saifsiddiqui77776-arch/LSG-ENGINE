#version 450
layout(location = 0) in vec2 TexCoord;
layout(location = 1) in vec4 VertexColor;
layout(location = 0) out vec4 OutColor;
layout(set = 0, binding = 1) uniform sampler2D FontAtlas;
void main() { OutColor = VertexColor * texture(FontAtlas, TexCoord); }
