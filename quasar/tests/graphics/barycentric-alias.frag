#version 450
#ifdef USE_NV
#extension GL_NV_fragment_shader_barycentric : require
#define PER_VERTEX pervertexNV
#define BARY gl_BaryCoordNV
#define BARY_LINEAR gl_BaryCoordNoPerspNV
#else
#extension GL_EXT_fragment_shader_barycentric : require
#define PER_VERTEX pervertexEXT
#define BARY gl_BaryCoordEXT
#define BARY_LINEAR gl_BaryCoordNoPerspEXT
#endif
layout(location = 0) PER_VERTEX in vec3 values[];
layout(location = 0) out vec4 color;
layout(push_constant) uniform Push { int mode; } pc;
void main() {
    if (pc.mode == 0) color = vec4(BARY, 1);
    else if (pc.mode == 1) color = vec4(BARY_LINEAR, 1);
    else if (pc.mode == 2) color = vec4(BARY.x * values[0] + BARY.y * values[1] + BARY.z * values[2], 1);
    else color = vec4(values[int(gl_FragCoord.x) % 3], 1);
}
