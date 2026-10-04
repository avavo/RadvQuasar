#version 450
// Passes the vertex index to the next stage; position is irrelevant (rasterizer discard).
layout(location=0) flat out int vidx;
void main() {
    vidx = gl_VertexIndex;
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
