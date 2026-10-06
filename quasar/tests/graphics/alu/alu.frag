#version 450
// ALU micro-benchmark for the Xclipse 940: one instruction class per SPIR-V variant, selected with
// glslangValidator -DCLASS_<name>. Each fragment runs `iters` loop iterations over CHAINS independent
// accumulators (8 = throughput, 1 = latency). Operands come from push constants so nothing folds;
// the result reaches the colour output so nothing is dead. See quasar/tools/vk-alu-bench.c.
#extension GL_EXT_shader_explicit_arithmetic_types : enable
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : enable
#extension GL_EXT_shader_explicit_arithmetic_types_float16 : enable

layout(push_constant) uniform PC { vec4 a; vec4 b; vec4 c; vec4 d; } pc;
layout(location = 0) out vec4 o;

#ifndef CHAINS
#define CHAINS 8
#endif

#if defined(CLASS_IADD) || defined(CLASS_IMUL) || defined(CLASS_IDIV) || defined(CLASS_ISHIFT) || \
    defined(CLASS_BFE) || defined(CLASS_I24MUL)
#define T uint
#define INIT(i) (uint(gl_FragCoord.x) * 2654435761u + uint(i) * 40503u + 1u)
#define K0 (floatBitsToUint(pc.c.y) | 1u)
#define K1 (floatBitsToUint(pc.c.z) | 3u)
#define OUT(v) float(v & 0xffu)
#elif defined(CLASS_I64ADD) || defined(CLASS_I64MUL)
#define T uint64_t
#define INIT(i) (uint64_t(uint(gl_FragCoord.x)) * 0x9E3779B97F4A7C15ul + uint64_t(i))
#define K0 (uint64_t(floatBitsToUint(pc.c.y)) | 1ul)
#define K1 (uint64_t(floatBitsToUint(pc.c.z)) | 3ul)
#define OUT(v) float(uint(v) & 0xffu)
#elif defined(CLASS_F16PK)
#define T f16vec2
#define INIT(i) f16vec2(gl_FragCoord.xy * 0.001 + float(i) * 0.01)
#define K0 f16vec2(pc.c.y)
#define K1 f16vec2(pc.c.z)
#define OUT(v) float(v.x + v.y)
#else
#define T float
#define INIT(i) (gl_FragCoord.x * 0.001 + float(i) * 0.01)
#define K0 pc.c.y
#define K1 pc.c.z
#define OUT(v) v
#endif

#if defined(CLASS_FADD)
#define OP(x) x = x + K0
#elif defined(CLASS_FMUL)
#define OP(x) x = x * K0
#elif defined(CLASS_FMA)
#define OP(x) x = fma(x, K0, K1)
#elif defined(CLASS_FMA_MOD) // VOP3 with neg/abs source modifiers
#define OP(x) x = fma(-abs(x), K0, K1)
#elif defined(CLASS_FMED3) // clamp -> v_med3_f32
#define OP(x) x = clamp(x + K0, -K1, K1)
#elif defined(CLASS_FSEL) // compare + v_cndmask
#define OP(x) x = (x > K0) ? x * K1 : x + K1
#elif defined(CLASS_RCP)
#define OP(x) x = 1.0 / (x + K0)
#elif defined(CLASS_RSQ)
#define OP(x) x = inversesqrt(abs(x) + K0)
#elif defined(CLASS_SQRT)
#define OP(x) x = sqrt(abs(x) + K0)
#elif defined(CLASS_EXP2)
#define OP(x) x = exp2(x * K0)
#elif defined(CLASS_LOG2)
#define OP(x) x = log2(abs(x) + K0)
#elif defined(CLASS_SIN)
#define OP(x) x = sin(x + K0)
#elif defined(CLASS_FDIV) // full-precision divide
#define OP(x) x = K1 / (x + K0)
#elif defined(CLASS_CVT) // float -> int -> float round trip
#define OP(x) x = float(int(x * K0)) + K1
#elif defined(CLASS_DOT4)
#define OP(x) x = dot(vec4(x, x + K0, x * K1, K0), vec4(K1, K0, x, x))
#elif defined(CLASS_IADD)
#define OP(x) x = x + K0
#elif defined(CLASS_IMUL)
#define OP(x) x = x * K0
#elif defined(CLASS_I24MUL) // operands that fit 24 bits
#define OP(x) x = ((x & 0xffffu) * (K0 & 0xffffu)) + K1
#elif defined(CLASS_IDIV)
#define OP(x) x = x / K0 + K1
#elif defined(CLASS_ISHIFT)
#define OP(x) x = (x << 3u) ^ (x >> 5u) ^ K0
#elif defined(CLASS_BFE)
#define OP(x) x = bitfieldExtract(x, 3, 13) + (x ^ K0)
#elif defined(CLASS_I64ADD)
#define OP(x) x = x + K0
#elif defined(CLASS_I64MUL)
#define OP(x) x = x * K0 + K1
#elif defined(CLASS_F16PK)
#define OP(x) x = fma(x, K0, K1)
#else
#error "define one CLASS_*"
#endif

void main()
{
    const int iters = int(pc.c.x);
    T x[CHAINS];
    for (int i = 0; i < CHAINS; i++)
        x[i] = INIT(i);
    for (int n = 0; n < iters; n++) {
        for (int i = 0; i < CHAINS; i++)
            OP(x[i]);
    }
    float r = 0.0;
    for (int i = 0; i < CHAINS; i++)
        r += OUT(x[i]);
    // Almost always 0 in the target, but depends on every chain.
    o = vec4(r * pc.c.w, 0.0, 0.0, 1.0);
}
