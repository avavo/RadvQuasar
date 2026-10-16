#version 450
#extension GL_EXT_demote_to_helper_invocation : require

layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* 4x4-pixel checker: the leaf (alpha 1) and the hole around it (alpha 0). */
float leaf_alpha() { uvec2 p = uvec2(gl_FragCoord.xy) >> 2u; return ((p.x ^ p.y) & 1u) != 0u ? 1.0 : 0.0; }
/* DXVK d3d9 alpha test: the compare op and reference come from state, not the shader. */
void main() {
    float alpha = leaf_alpha();
    int op = int(pc.b.x);
    float ref = pc.b.y;
    bool pass;
    switch (op) {
    case 0: pass = false; break;
    case 1: pass = alpha < ref; break;
    case 2: pass = alpha == ref; break;
    case 3: pass = alpha <= ref; break;
    case 4: pass = alpha > ref; break;
    case 5: pass = alpha != ref; break;
    case 6: pass = alpha >= ref; break;
    default: pass = true; break;
    }
    if (!pass) demote;
    o = vec4(pc.a.rgb, alpha);
}
