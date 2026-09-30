#version 450
layout(location = 0) in vec4 pos;
layout(location = 1) in uvec4 col;
layout(location = 0) out vec4 vc;
layout(location = 1) flat out vec4 vf;
void main() {
    uvec4 f = (col ^ (col >> 8) ^ (col >> 16) ^ (col >> 24)) & 255u;
    gl_Position = pos; vc = vec4(f) * (1.0 / 256.0); vf = vc;
}
