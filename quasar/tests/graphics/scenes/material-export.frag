#version 450
#if DEMOTE
#extension GL_EXT_demote_to_helper_invocation : require
#endif

layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o0;
#if TARGETS == 2
layout(location = 1) out vec4 o1;
#endif

void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    uint pattern = uint(pc.c.x);
    bool live = pattern == 5u;
    if (pattern < 4u)
        live = (((p.x >> pattern) ^ (p.y >> pattern)) & 1u) != 0u;
#if CUTOUT
    if (!live) {
#if DEMOTE
        demote;
#else
        discard;
#endif
    }
#endif
    vec3 color = pc.a.rgb;
#if DEMOTE
    color *= abs(dFdx(gl_FragCoord.x * 0.25)) * 4.0;
#endif
    o0 = vec4(color, pc.a.a);
#if TARGETS == 2
    o1 = vec4(color.bgr, pc.a.a);
#endif
#if WRITE_DEPTH
    gl_FragDepth = gl_FragCoord.z;
#endif
}
