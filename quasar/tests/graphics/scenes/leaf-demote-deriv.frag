#version 450
#extension GL_EXT_demote_to_helper_invocation : require

layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* 4x4-pixel checker: the leaf (alpha 1) and the hole around it (alpha 0). */
float leaf_alpha() { uvec2 p = uvec2(gl_FragCoord.xy) >> 2u; return ((p.x ^ p.y) & 1u) != 0u ? 1.0 : 0.0; }
/* Demoted lanes become helpers and must keep feeding derivatives: d = 0.25 everywhere. */
void main() {
    float alpha = leaf_alpha();
    float f = gl_FragCoord.x * 0.25;
    if (alpha < 0.5) demote;
    float d = abs(dFdx(f));
    o = vec4(pc.a.rgb * (d * 4.0), alpha);
}
