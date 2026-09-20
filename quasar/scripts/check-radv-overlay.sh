#!/bin/sh
# Type-check the Quasar half of the RADV compute-install overlay without a
# full Mesa build.
#
# The overlay lives in a patch, so nothing in this repository compiles it and
# a wrong RADV field name -- radv_shader_info has no scratch_bytes_per_wave,
# for instance -- would only surface after a 900-action Android build.  This
# script extracts the guarded Quasar block straight out of
# 0003-quasar-compute-install.patch as applied, compiles it against declared
# RADV/Mesa types, and runs the resulting gate on the layout the SM-S926B
# actually launched with.
#
# It is a type and logic check, not a substitute for the device run: it proves
# the overlay's Quasar-facing code is consistent with the headers it claims to
# use and that the gate reproduces RSRC1/2/3, nothing about the GPU.
#
# Usage: check-radv-overlay.sh <radv-source-dir-with-overlay-applied> [cc]
set -e

radv="$1"
cc="${2:-cc}"
here=$(cd "$(dirname "$0")/.." && pwd)
src="$radv/src/amd/vulkan/radv_pipeline_compute.c"

if [ ! -f "$src" ]; then
    echo "usage: $0 <radv-source-dir-with-overlay-applied> [cc]" >&2
    exit 2
fi
if ! grep -q RADV_QUASAR_INSTALL "$src"; then
    echo "overlay is not applied in $radv" >&2
    exit 2
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# The first guarded region is the include block, the second is the code.  Take
# both, drop the guards and the Mesa-only includes the harness declares itself.
awk '/^#ifdef RADV_QUASAR_SHADOW$/{c++} c>=1 && c<3 {print} /^#endif$/ && c==2 {exit}' "$src" \
  | grep -v '^#ifdef RADV_QUASAR_SHADOW$' \
  | grep -v '^#endif$' \
  | grep -v '#include "util/u_debug.h"' \
  | grep -v '#include <inttypes.h>' \
  | grep -v '#include "sgpu_nir.h"' \
  | grep -v '#include "sgpu_xir.h"' \
  > "$work/QUASAR_BLOCK.inc"

lines=$(wc -l < "$work/QUASAR_BLOCK.inc")
if [ "$lines" -lt 50 ]; then
    echo "extracted only $lines lines of overlay code; the guards moved" >&2
    exit 2
fi

"$cc" -std=c11 -Wall -Wextra -Werror -O1 \
    -I"$work" -I"$here/include" \
    "$here/tests/radv-overlay/overlay_harness.c" \
    "$here/tests/radv-overlay/overlay_stubs.c" \
    "$here/src/sgpu_config.c" \
    -o "$work/overlay_harness"

"$work/overlay_harness"
echo "radv_overlay_check=PASS extracted_lines=$lines gpu_tested=0"
