# Xclipse 540 PGO

The profile was generated on a Galaxy A56 SM-A566E with Exynos 1580 and
Xclipse 540 using an instrumented Android ARM64 build with ThinLTO. The
training report identifies the exact source profile and instrumented library.

The training ran 19 distinct synthetic Vulkan scenes three times and six
command-recording runs with one or three frames in flight. It used 69 raw
profiles. No game workload was used. The existing Xclipse 940 profile and
default builds are unchanged.

Run `python quasar/scripts/verify-pgo-540.py` to verify the profile and source
identities. For an Android build, pass the verified
`quasar/pgo/540/quasar-540.profdata` to `build-vendored-mesa.ps1` with
`-ProfileData`, `-PortableProfile`, `-ThinLto`, and `-BuildVariant release`.
The script requires the usual NDK, Python, Ninja and glslang paths.

The initial BC5 and BC7 probes encountered existing root-owned output files.
Supplemental probes using an isolated output directory passed on the
instrumented build. Their counters were not merged into the profile. See
`verification.json` for details. The profile does not establish game stability
or performance gains on other GPUs.
