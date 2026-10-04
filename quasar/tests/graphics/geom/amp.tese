#version 450
// Level 1 everywhere: exactly one triangle per patch.
layout(triangles, equal_spacing, cw) in;
layout(location=0) flat out int pid;
void main() {
    gl_Position = vec4(gl_TessCoord, 1.0);
    pid = gl_PrimitiveID;
}
