#ifndef SGPU_SHADER_H
#define SGPU_SHADER_H
#include <stddef.h>
#include <stdint.h>

/* Restricted IR: one invocation stores push uint32 + constant into SSBO[16].
 * SPIR-V 1.0 Logical/GLSL450, set0 binding0, one uint32 push constant.
 * Constants 1/2/64 use observed compact forms; constants >=65 use the
 * observed full-width literal form. Other instruction families are rejected.
 * This is a fail-closed subset recognizer, not a general SPIR-V validator.
 */
enum sgpu_shader_input { SGPU_SHADER_INPUT_PUSH = 0, SGPU_SHADER_INPUT_SSBO0 = 1 };
struct sgpu_shader_ir {
    uint32_t add_constant;
    uint32_t output_index;
    uint32_t local_size[3];
    enum sgpu_shader_input input_kind; /* Legacy parser always produces PUSH. */
    uint32_t input_index; /* SSBO0 kind selects observed indices only; PUSH is 0. */
};
int sgpu_shader_parse_spirv(const uint32_t *words, size_t bytes,
                          struct sgpu_shader_ir *out);
#endif
