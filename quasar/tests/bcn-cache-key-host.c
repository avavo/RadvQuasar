/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { AC_XCLIPSE_530, AC_XCLIPSE_540, AC_XCLIPSE_920, AC_XCLIPSE_940 };
struct radv_physical_device {
   struct { unsigned xclipse_model; bool xclipse_astc_ldr, xclipse_astc_4x4; } info;
   bool xclipse_bc_astc, xclipse_bc5_astc_3d, xclipse_bc5_alias, xclipse_bc5_astc_alias, xclipse_bc7_alias;
   bool xclipse_bc7_astc8, xclipse_native_astc, xclipse_bc6h_rgb9e5;
};
struct digest { unsigned char data[512]; size_t size; };
static void _mesa_blake3_update(struct digest *d, const void *data, size_t size)
{ assert(d->size + size <= sizeof(d->data)); memcpy(d->data + d->size, data, size); d->size += size; }
static const char *option;
static int option_value;
static bool quasar_bcn_memory_profile_explicit(void) { return false; }
static int quasar_cached_integer(const char *env, const char *prop, int base, int fallback)
{ (void)prop; (void)base; return option && !strcmp(env, option) ? option_value : fallback; }

/* Extracted from radv_device_get_cache_uuid, including the effective policy. */
#include "tested_bcn_cache_key.inc"

static bool equal(const struct digest *a, const struct digest *b)
{ return a->size == b->size && !memcmp(a->data, b->data, a->size); }
int main(void)
{
   struct radv_physical_device p = {.info.xclipse_model = AC_XCLIPSE_940};
   struct digest baseline = storage_key(&p);
#define CHECK_FLAG(field) do { \
   p.field = true; struct digest changed = storage_key(&p); \
   assert(!equal(&baseline, &changed)); p.field = false; \
} while (0)
   CHECK_FLAG(xclipse_bc_astc);
   CHECK_FLAG(xclipse_bc5_astc_3d);
   CHECK_FLAG(xclipse_bc5_alias);
   CHECK_FLAG(xclipse_bc5_astc_alias);
   CHECK_FLAG(xclipse_bc7_alias);
   CHECK_FLAG(xclipse_bc7_astc8);
   CHECK_FLAG(xclipse_bc6h_rgb9e5);
   CHECK_FLAG(xclipse_native_astc);
   CHECK_FLAG(info.xclipse_astc_ldr);
   CHECK_FLAG(info.xclipse_astc_4x4);
#undef CHECK_FLAG
   option = "QUASAR_BC7_BC3"; option_value = 1;
   struct digest explicit_bc3 = storage_key(&p);
   assert(!equal(&baseline, &explicit_bc3));
   option = "QUASAR_530_BCN_EXACT"; option_value = 1;
   struct digest explicit_exact = storage_key(&p);
   assert(!equal(&baseline, &explicit_exact));
   return 0;
}
