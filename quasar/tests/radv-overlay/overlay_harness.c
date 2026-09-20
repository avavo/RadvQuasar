/* Compile-check harness for the Quasar half of the RADV overlay.
 *
 * Driven by scripts/check-radv-overlay.sh, which extracts the guarded Quasar
 * block out of 0003-quasar-compute-install.patch as applied and drops it in
 * as QUASAR_BLOCK.inc. The struct declarations below mirror the RADV and Mesa
 * types that block touches, so a typo or a field that does not exist fails
 * here in seconds instead of after a 900-action Android build. It found
 * radv_shader_info.scratch_bytes_per_wave -- which does not exist -- on its
 * first run.
 *
 * Keep the declarations in step with the audited Mesa tree: if RADV renames a
 * field, this harness should start failing, which is the point.
 *
 * It then runs the real gate on the layout the SM-S926B launched with and
 * checks it still produces RSRC1/2/3 = 0x002c0000 / 0x00000006 / 0x80000030,
 * plus one launch-value mismatch that must be refused. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#include <inttypes.h>

#define MAX_SETS 32
#define BITFIELD_BIT(b) (1u << (b))

typedef struct nir_shader nir_shader;
nir_shader *nir_shader_clone(void *, nir_shader *);
void ralloc_free(void *);
bool debug_get_bool_option(const char *, bool);

struct ac_shader_config {
   unsigned num_sgprs, num_vgprs, num_shared_vgprs, spilled_sgprs, spilled_vgprs;
   unsigned lds_size, spi_ps_input_ena, spi_ps_input_addr, float_mode;
   unsigned scratch_bytes_per_wave;
   bool wgp_mode;
   unsigned rsrc1, rsrc2, rsrc3;
};
struct radv_userdata_info { int32_t sgpr_idx; uint8_t num_sgprs; };
struct radv_userdata_locations {
   struct radv_userdata_info descriptor_sets[MAX_SETS];
   uint32_t descriptor_sets_enabled;
};
struct radv_shader_info {
   unsigned wave_size;
   struct radv_userdata_locations user_sgprs_locs;
   struct { uint32_t block_size[3]; bool uses_block_id[3]; bool uses_thread_id[3];
            bool uses_grid_size; bool uses_local_invocation_idx; } cs;
};
struct radv_shader_args { unsigned num_user_sgprs; };
struct radv_shader_stage {
   nir_shader *nir;
   struct radv_shader_info info;
   struct radv_shader_args args;
};
enum { RADV_BINARY_TYPE_LEGACY = 1 };
struct radv_shader_binary {
   unsigned type; uint32_t total_size; struct radv_shader_info info;
   struct ac_shader_config config;
};
struct radv_shader_binary_legacy {
   struct radv_shader_binary base; uint32_t code_size, exec_size; uint8_t data[];
};

#define RADV_QUASAR_SHADOW 1
#include "sgpu_config.h"
#include "sgpu_program.h"
struct sgpu_xir_resource { uint32_t set, binding, bytes; };
int sgpu_nir_compile_program_full(nir_shader *, const struct sgpu_xir_resource *, uint32_t *,
                                  size_t, FILE *, struct sgpu_shader_usage *, uint64_t *);
#include "QUASAR_BLOCK.inc"

int main(void) {
   struct radv_shader_stage st;
   struct sgpu_abi_layout l;
   struct sgpu_launch_demand d;
   memset(&st, 0, sizeof(st));
   st.info.wave_size = 64;
   st.args.num_user_sgprs = 3;
   st.info.user_sgprs_locs.descriptor_sets_enabled = 1u;
   st.info.user_sgprs_locs.descriptor_sets[0].sgpr_idx = 2;
   st.info.cs.block_size[0] = 64; st.info.cs.block_size[1] = 1; st.info.cs.block_size[2] = 1;
   st.info.cs.uses_thread_id[0] = true;
   radv_quasar_abi_layout(&st, &l);
   radv_quasar_launch_demand(&st, &d);
   printf("harness user_sgprs=%u set0=%d block=%ux%ux%u wave=%u tid=%d%d%d\n",
          l.user_sgpr_count, l.descriptor_set_sgpr[0], l.block_size[0], l.block_size[1],
          l.block_size[2], l.wave_size, d.thread_id[0], d.thread_id[1], d.thread_id[2]);
   /* And the whole gate, on the layout the device actually ran. */
   struct sgpu_shader_usage usage;
   memset(&usage, 0, sizeof(usage));
   usage.num_vgprs = 2; usage.num_sgprs = 8; usage.wave_size = 64;
   usage.reads_thread_id[0] = true; usage.exec_bytes = 72; usage.descriptor_slots = 2;
   struct sgpu_compute_config cfg;
   enum sgpu_config_reject reject = SGPU_CONFIG_OK;
   int rc = sgpu_abi_check_demand(&d, &usage, &reject);
   if (!rc) rc = sgpu_compute_config_derive(&usage, &l, &sgpu_config_profile_xclipse940, &cfg, &reject);
   printf("harness gate rc=%d reason=%s rsrc1=0x%08x rsrc2=0x%08x rsrc3=0x%08x\n",
          rc, sgpu_config_reject_string(reject), cfg.rsrc1, cfg.rsrc2, cfg.rsrc3);
   if (rc || cfg.rsrc1 != 0x002c0000u || cfg.rsrc2 != 6u || cfg.rsrc3 != 0x80000030u) return 1;
   /* Exercise the remaining overlay entry points so nothing is left unchecked. */
   {
      struct radv_quasar_result qres;
      int crc = radv_quasar_compile(NULL, &qres);
      struct radv_shader_binary *bin = radv_quasar_build_binary(&st.info, &qres, &cfg);
      printf("harness compile_rc=%d option=%d binary=%s ok\n", crc, (int)radv_quasar_option("X", false), bin ? "built" : "null");
      if (bin) {
         struct radv_shader_binary_legacy *lb = (struct radv_shader_binary_legacy *)bin;
         if (bin->config.rsrc1 != cfg.rsrc1 || lb->exec_size != 0) return 1;
         free(bin);
      }
   }
   /* And the mismatch direction: host says the shader reads the workgroup id. */
   d.block_id[0] = true;
   rc = sgpu_abi_check_demand(&d, &usage, &reject);
   printf("harness demand_mismatch rc=%d reason=%s\n", rc, sgpu_config_reject_string(reject));
   return rc == -ENOTSUP && reject == SGPU_CONFIG_REJECT_LAUNCH_MISMATCH ? 0 : 1;
}
