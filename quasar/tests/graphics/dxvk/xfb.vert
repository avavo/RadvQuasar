#version 450
layout(xfb_buffer=0, xfb_stride=16) out;
layout(location=0, xfb_offset=0) out vec4 captured;
void main() {
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
    captured = vec4(float(gl_VertexIndex) + 0.25, 0.5, 0.75, 1.0);
}
