#version 450
#extension GL_EXT_demote_to_helper_invocation : require
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* DXVK d3d9 packs several states in one uint specialization constant and extracts fields
 * with bitfield ops: op in bits 8..10 here, reference (8-bit) in bits 16..23. Default: ALWAYS. */
layout(constant_id = 0) const uint packed = 0xffffffffu;
float leaf_alpha() { uvec2 p = uvec2(gl_FragCoord.xy) >> 2u; return ((p.x ^ p.y) & 1u) != 0u ? 1.0 : 0.0; }
void main() {
    uint op = bitfieldExtract(packed, 8, 3);
    float ref = float(bitfieldExtract(packed, 16, 8)) / 255.0;
    float alpha = leaf_alpha();
    bool pass;
    switch (op) {
    case 0u: pass = false; break;
    case 1u: pass = alpha < ref; break;
    case 2u: pass = alpha == ref; break;
    case 3u: pass = alpha <= ref; break;
    case 4u: pass = alpha > ref; break;
    case 5u: pass = alpha != ref; break;
    case 6u: pass = alpha >= ref; break;
    default: pass = true; break;
    }
    if (!pass) demote;
    o = vec4(pc.a.rgb, alpha);
}
