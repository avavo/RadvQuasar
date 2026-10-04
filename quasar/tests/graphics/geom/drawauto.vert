#version 450
// Second pass of DrawAuto: reads the vertices captured by the first pass.
layout(location=0) in vec4 a;
layout(xfb_buffer=0, xfb_stride=16) out;
layout(location=0, xfb_offset=0) out vec4 captured;
void main() {
    captured = a + vec4(100.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
