#version 450
#extension GL_NV_shader_subgroup_partitioned : require
#extension GL_KHR_shader_subgroup_ballot : require
#extension GL_KHR_shader_subgroup_basic : require
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* Self-checking partitioned ops in a fragment shader (what vkd3d emits for WaveMatch and
 * WaveMultiPrefix*): the reference partition of each lane is the ballot of its key value, built
 * from 8 plain ballots. Green = every op matches the reference, red = mismatch. */
uint bits(uvec4 m) { return bitCount(m.x) + bitCount(m.y) + bitCount(m.z) + bitCount(m.w); }
void main() {
    uvec2 p = uvec2(gl_FragCoord.xy);
    uint key = (p.x * 7u + p.y * 3u + uint(pc.b.x)) % 5u;
    float fkey = float(key) * 0.5;
    uvec4 ref = uvec4(0);
    for (uint k = 0u; k < 8u; k++) {
        uvec4 bk = subgroupBallot(key == k);
        if (key == k) ref = bk;
    }
    uvec4 part = subgroupPartitionNV(key);
    uvec4 partf = subgroupPartitionNV(fkey);
    uint count = subgroupPartitionedAddNV(1u, part);
    uint excl = subgroupPartitionedExclusiveAddNV(1u, part);
    uint incl = subgroupPartitionedInclusiveAddNV(1u, part);
    uint mx = subgroupPartitionedMaxNV(gl_SubgroupInvocationID, part);
    float fsum = subgroupPartitionedAddNV(0.25, partf);
    uint below = bits(ref & gl_SubgroupLtMask);
    uint total = bits(ref);
    uint highest = findMSB(ref.w) >= 0 ? 96u + uint(findMSB(ref.w)) : findMSB(ref.z) >= 0 ? 64u + uint(findMSB(ref.z))
                 : findMSB(ref.y) >= 0 ? 32u + uint(findMSB(ref.y)) : uint(findMSB(ref.x));
    bool ok = part == ref && partf == ref && count == total && excl == below && incl == below + 1u &&
              mx == highest && abs(fsum - 0.25 * float(total)) < 1e-4;
    o = ok ? vec4(0.0, 1.0, 0.0, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
}
