# Quasar 0.5.1 optimizations

Android release builds enable ThinLTO and reuse the [Xclipse 940 PGO profile](../../quasar/pgo/940/training.json).
The profile was collected with synthetic offscreen scenes on an Exynos 2400.
The 0.5.1 source was not retrained. Its [reuse record](../../quasar/pgo/940/compatibility.json)
binds the profile to the exact source manifest. Linux glibc builds use a
separate configuration without the Android PGO and ThinLTO settings.

The Android build rebases portable LLVM function names to the checkout and
build paths. Use `-NoPgo` or `-NoThinLto` in the Windows build script for
comparison builds. CI accepts `--no-pgo` and `--no-thin-lto`.

Runtime changes include skipping unchanged dynamic descriptor updates,
guarded raw access-chain lowering, nonuniform filtering improvements and
bounded compute loop unrolling. Optional adaptive ZPP on Xclipse 940 is
controlled by `QUASAR_ZPP_MAX_VERTICES` and is off by default.

These changes do not establish game performance or hardware compatibility.
See the [530/920 review](../../quasar/docs/xclipse-920-530-review.md) for
the reported crash and pending validation.
