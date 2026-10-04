#version 450
// Rendered tessellation: patch p becomes one triangle in its own quarter of the target.
layout(triangles, equal_spacing, cw) in;
layout(location=0) flat out vec4 color;
void main() {
    int p = gl_PrimitiveID;
    vec2 base = vec2(-1.0 + float(p & 1), -1.0 + float(p >> 1));
    vec2 corner = gl_TessCoord.x * vec2(0.0, 0.0) + gl_TessCoord.y * vec2(1.0, 0.0) + gl_TessCoord.z * vec2(0.0, 1.0);
    gl_Position = vec4(base + corner, 0.0, 1.0);
    color = vec4(float(p + 1) / 4.0, 1.0 - float(p) / 4.0, 0.5, 1.0);
}
