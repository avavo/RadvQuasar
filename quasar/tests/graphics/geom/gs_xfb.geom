#version 450
// Two captured points per input point: D3D10/11 stream output from a geometry shader.
layout(points) in;
layout(points, max_vertices=2) out;
layout(location=0) flat in int vidx[];
layout(xfb_buffer=0, xfb_stride=16) out;
layout(location=0, xfb_offset=0) out vec4 captured;
void main() {
    for (int k = 0; k < 2; k++) {
        captured = vec4(float(vidx[0] * 2 + k) + 0.25, 0.5, 0.75, 1.0);
        gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
        EmitVertex();
        EndPrimitive();
    }
}
