#version 450
// Tessellation + GS without amplification: one point per input triangle.
layout(triangles) in;
layout(points, max_vertices=1) out;
layout(location=0) flat in int pid[];
layout(xfb_buffer=0, xfb_stride=16) out;
layout(location=0, xfb_offset=0) out vec4 captured;
void main() {
    captured = vec4(float(pid[0]) + 0.25, 0.5, 0.75, 1.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
    EmitVertex();
    EndPrimitive();
}
