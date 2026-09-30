#version 450
layout(location = 0) in vec4 pos;
layout(location = 1) in vec4 col;
layout(location = 2) in vec2 off;
layout(location = 0) out vec4 vc;
layout(location = 1) flat out vec4 vf;
void main() {
    gl_Position = vec4(pos.xy + off, 0.0, 1.0);
    vf = vec4(col.r, col.g, float(gl_VertexIndex & 7) * 0.125,
              float(gl_InstanceIndex & 15) * 0.0625 + 0.03125);
    vc = vf;
}
