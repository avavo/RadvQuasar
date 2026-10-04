#version 450
// Tessellation without a geometry shader: TES streams out its vertices (one triangle per patch).
layout(triangles, equal_spacing, cw, point_mode) in;
layout(xfb_buffer=0, xfb_stride=16) out;
layout(location=0, xfb_offset=0) out vec4 captured;
void main() {
    // point_mode emits the 3 corners of each patch; order the capture by (patch, corner).
    int corner = gl_TessCoord.x > 0.5 ? 0 : gl_TessCoord.y > 0.5 ? 1 : 2;
    captured = vec4(float(gl_PrimitiveID * 3 + corner) + 0.25, 0.5, 0.75, 1.0);
    gl_Position = vec4(gl_TessCoord, 1.0);
}
