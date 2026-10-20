# BC7 default BC3 / ASTC8 override candidate

Use this directory's `source.json` explicitly with `build-vendored-mesa.ps1`.
It pins 13,063 repository inputs and derives from the BCn preparation-memory
profile. BC7 mode 1 uses BC3, alias defaults on, and ASTC8 disables alias and
takes selection priority. Other format defaults are unchanged.

The cold internal BCn compilation mutex fix is inherited. The included HDR
prototype reuses palettes but is not integrated into game texture sampling.
No unvalidated extension advertisement is added. The new BC7 cache-policy
tag separates this selection policy from previous packages.

[Implementation and evidence](../../../docs/investigations/bc7-default-20261020.md).
The delivered library used a regenerated existing Android build, not a fresh
isolated build; the stale experimental source record in that build directory
does not describe this candidate. This profile identifies the current inputs.
