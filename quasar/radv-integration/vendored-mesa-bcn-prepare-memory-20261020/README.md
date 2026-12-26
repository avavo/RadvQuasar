# BCn preparation memory candidate

Derived from the BC7 memory-preference candidate. The only production change
is `quasar/src/quasar_meta_bc.c`: serialize internal BCn pipeline cache misses
using the existing meta mutex and check the cache again after locking.
Cached pipelines retain their existing fast path.

Use this directory's `source.json` explicitly with `build-vendored-mesa.ps1`.
It pins 13,049 inputs. The delivered library used a seven-step dependency
rebuild on the existing Android build. Shaders, formats and cache UUIDs are
inherited. No interlock or pageable extension was enabled.

See [the investigation](../../../docs/investigations/bcn-prepare-memory-20261020.md)
and [device evidence](../../../docs/reports/bcn-prepare-memory-20261020/README.md).
