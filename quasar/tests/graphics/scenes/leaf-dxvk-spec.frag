#version 450
#extension GL_EXT_demote_to_helper_invocation : require
layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;
/* Optimized DXVK pipeline: op and precision are specialization constants (default ALWAYS). */
layout(constant_id = 0) const uint alpha_func = 7u;
layout(constant_id = 1) const uint alpha_prec = 0u;
/* Mirror of DXVK 2.3.1 DoFixedFunctionAlphaTest (src/d3d9/d3d9_fixed_function.cpp): integer
 * precision path with variable shifts and roundEven, float path, phi, switch on the op. */
void dxvk_alpha_test(float alpha, uint func, uint prec, uint ref) {
    if (func != 7u) {
        float aref, a;
        if (prec <= 8u) {
            aref = float((ref << prec) | (ref >> (8u - prec)));
            a = roundEven(alpha * float((256u << prec) - 1u));
        } else {
            aref = float(ref) / 255.0;
            a = alpha;
        }
        bool pass;
        switch (func) {
        case 0u: pass = false; break;
        case 1u: pass = a < aref; break;
        case 2u: pass = a == aref; break;
        case 3u: pass = a <= aref; break;
        case 4u: pass = a > aref; break;
        case 5u: pass = a != aref; break;
        case 6u: pass = a >= aref; break;
        default: pass = true; break;
        }
        if (!pass) demote;
    }
}
/* Alpha ramp: column x of the 32-wide cell has alpha (8x+3)/255. */
float ramp_alpha() { return float((uint(gl_FragCoord.x) & 31u) * 8u + 3u) / 255.0; }
void main() {
    float alpha = ramp_alpha();
    o = vec4(pc.a.rgb, alpha);
    dxvk_alpha_test(alpha, alpha_func, alpha_prec, floatBitsToUint(pc.b.z));
}
