/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
typedef unsigned VkCullModeFlags;
typedef unsigned VkFrontFace;
typedef unsigned VkCompareOp;
#define ALWAYS_INLINE
enum { DYN_LINE_WIDTH, DYN_CULL_MODE, DYN_FRONT_FACE, DYN_DEPTH_TEST_ENABLE,
       DYN_DEPTH_WRITE_ENABLE, DYN_DEPTH_COMPARE_OP, DYN_VIEWPORT_WITH_COUNT,
       DYN_SCISSOR_WITH_COUNT };
#define RADV_DYNAMIC(x) (UINT64_C(1) << DYN_##x)
#define RADV_CMD_DIRTY(x) UINT64_C(1)
struct radv_cmd_state {
   uint64_t recorded_dynamic, dirty_dynamic, dirty;
   struct { struct {
      struct { struct { struct { float width; } line; } rs_dummy; } unused;
      struct { struct { float width; } line; unsigned cull_mode, front_face; } rs;
      struct { struct { bool test_enable, write_enable; unsigned compare_op; } depth; } ds;
      struct { uint32_t viewport_count, scissor_count; } vp;
   } vk; } dynamic;
};
struct radv_cmd_buffer { struct radv_cmd_state state; };
#include "tested_command_state.inc"
#define CHECK_SET(fn, value, bit, changed) do { \
   cmd.state.dirty_dynamic = 0; cmd.state.dirty = 0; \
   fn(&cmd, value); assert(cmd.state.dirty_dynamic & RADV_DYNAMIC(bit)); \
   cmd.state.dirty_dynamic = 0; cmd.state.dirty = 0; \
   fn(&cmd, value); assert(!cmd.state.dirty_dynamic && !cmd.state.dirty); \
   fn(&cmd, changed); assert(cmd.state.dirty_dynamic & RADV_DYNAMIC(bit)); \
} while (0)
int main(void)
{
   struct radv_cmd_buffer cmd = {0};
   CHECK_SET(radv_cmd_set_line_width, 0.0f, LINE_WIDTH, -0.0f);
   CHECK_SET(radv_cmd_set_cull_mode, 0, CULL_MODE, 3);
   CHECK_SET(radv_cmd_set_front_face, 0, FRONT_FACE, 1);
   CHECK_SET(radv_cmd_set_depth_test_enable, false, DEPTH_TEST_ENABLE, true);
   CHECK_SET(radv_cmd_set_depth_write_enable, false, DEPTH_WRITE_ENABLE, true);
   CHECK_SET(radv_cmd_set_depth_compare_op, 0, DEPTH_COMPARE_OP, 4);
   CHECK_SET(radv_cmd_set_viewport_with_count, 0, VIEWPORT_WITH_COUNT, 2);
   assert(cmd.state.dirty);
   CHECK_SET(radv_cmd_set_scissor_with_count, 0, SCISSOR_WITH_COUNT, 2);
   return 0;
}
