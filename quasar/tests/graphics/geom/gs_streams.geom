#version 450
// One point per input on stream 0 and two on stream 1, each stream to its own buffer.
layout(points) in;
layout(points, max_vertices=3) out;
layout(location=0) flat in int vidx[];
layout(stream=0, location=0, xfb_buffer=0, xfb_stride=16, xfb_offset=0) out vec4 s0;
layout(stream=1, location=1, xfb_buffer=1, xfb_stride=16, xfb_offset=0) out vec4 s1;
void main() {
    s0 = vec4(float(vidx[0]) + 0.25, 0.5, 0.75, 1.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
    EmitStreamVertex(0);
    EndStreamPrimitive(0);
    for (int k = 0; k < 2; k++) {
        s1 = vec4(float(vidx[0] * 2 + k) + 0.5, 1.5, 2.5, 3.5);
        EmitStreamVertex(1);
        EndStreamPrimitive(1);
    }
}
