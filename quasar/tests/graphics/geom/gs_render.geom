#version 450
// One quad per input point in a 4x4 grid; max_vertices (6) exceeds the 4 emitted.
layout(points) in;
layout(triangle_strip, max_vertices=6) out;
layout(location=0) flat in int vidx[];
layout(location=0) flat out vec4 color;
void main() {
    int i = vidx[0];
    float x0 = -1.0 + 0.5 * float(i % 4), y0 = -1.0 + 0.5 * float(i / 4);
    vec4 c = vec4(float(i + 1) / 16.0, 1.0 - float(i) / 16.0, 0.5, 1.0);
    vec2 v[4] = vec2[](vec2(x0, y0), vec2(x0 + 0.5, y0), vec2(x0, y0 + 0.5), vec2(x0 + 0.5, y0 + 0.5));
    for (int k = 0; k < 4; k++) {
        color = c;
        gl_Position = vec4(v[k], 0.0, 1.0);
        EmitVertex();
    }
    EndPrimitive();
}
