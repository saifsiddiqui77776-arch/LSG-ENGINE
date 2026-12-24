#version 450

layout(location = 0) in vec3 in_position;
layout(location = 0) out vec3 vertex_color;

void main() {
    gl_Position = vec4(in_position, 1.0);
    vertex_color = in_position * 0.5 + 0.5;
}
