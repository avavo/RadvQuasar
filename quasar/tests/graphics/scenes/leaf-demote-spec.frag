#version 450
#extension GL_EXT_demote_to_helper_invocation : require
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* Alpha test op and reference as specialization constants, as in DXVK's optimized pipelines.
 * Defaults are ALWAYS / 0: an unapplied specialization keeps every pixel (opaque squares). */
layout(constant_id = 0) const int alpha_op = 7;
layout(constant_id = 1) const float alpha_ref = 0.0;
float leaf_alpha() { uvec2 p = uvec2(gl_FragCoord.xy) >> 2u; return ((p.x ^ p.y) & 1u) != 0u ? 1.0 : 0.0; }
void main() {
    float alpha = leaf_alpha();
    bool pass;
    switch (alpha_op) {
    case 0: pass = false; break;
    case 1: pass = alpha < alpha_ref; break;
    case 2: pass = alpha == alpha_ref; break;
    case 3: pass = alpha <= alpha_ref; break;
    case 4: pass = alpha > alpha_ref; break;
    case 5: pass = alpha != alpha_ref; break;
    case 6: pass = alpha >= alpha_ref; break;
    default: pass = true; break;
    }
    if (!pass) demote;
    o = vec4(pc.a.rgb, alpha);
}
