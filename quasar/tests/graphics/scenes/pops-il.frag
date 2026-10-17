#version 450
#extension GL_ARB_fragment_shader_interlock : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
layout(pixel_interlock_ordered) in;
/* Per-pixel read-modify-write of a counter; with the interlock every overlapping fragment must
 * see the previous one's store. pops-noil is the same without the critical section (control). */
layout(buffer_reference, std430) buffer Counts { uint v[]; };
layout(push_constant) uniform PC { uint64_t addr; uint width; uint pad; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
void main() {
    Counts c = Counts(pc.addr);
    uint idx = uint(gl_FragCoord.y) * pc.width + uint(gl_FragCoord.x);
    beginInvocationInterlockARB();
    uint v = c.v[idx];
    for (uint i = 0u; i < uint(pc.b.x); i++) v = (v * 3u + 7u) - (v * 2u + 7u); /* = v, widens the race window */
    c.v[idx] = v + 1u;
    endInvocationInterlockARB();
    o = vec4(0.0);
}
