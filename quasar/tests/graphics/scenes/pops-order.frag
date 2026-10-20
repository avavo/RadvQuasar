#version 450
#extension GL_ARB_fragment_shader_interlock : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
#ifndef QUASAR_NO_INTERLOCK
layout(pixel_interlock_ordered) in;
#endif
layout(buffer_reference, std430) coherent buffer Counts { uint v[]; };
layout(push_constant) uniform PC { uint64_t addr; uint width; uint pad; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) flat in uint instance;
layout(location = 0) out vec4 o;
void main() {
    Counts c = Counts(pc.addr);
    uint idx = 2u * (uint(gl_FragCoord.y) * pc.width + uint(gl_FragCoord.x));
#ifndef QUASAR_NO_INTERLOCK
    beginInvocationInterlockARB();
#endif
    uint v = c.v[idx];
    c.v[idx + 1u] += uint(v != instance);
    for (uint i = 0u; i < uint(pc.b.x); i++) v = (v * 3u + 7u) - (v * 2u + 7u);
    c.v[idx] = v + 1u;
#ifndef QUASAR_NO_INTERLOCK
    endInvocationInterlockARB();
#endif
    o = vec4(0.0);
}
