# Linux ARM64 glibc build

The `Quasar_0.5.1_glibc_aarch64.zip` package contains a Linux AArch64 Vulkan
ICD built against the glibc 2.31 ABI. It targets Linux display and headless WSI.
It does not provide Android native-window WSI or replace the Android Bionic
driver in a custom-driver loader. Device and Vulkan CTS validation remain pending.

Extract the archive into one directory. With a Linux Vulkan loader, point
`VK_DRIVER_FILES` at the absolute path of `quasar_icd.json`. The process needs
access to the GPU render node. The kernel revision identifies supported Xclipse
models. If a kernel omits the revision, `QUASAR_SOC_MODEL` can supply the known
SoC identifier such as `s5e8855` for Xclipse 540. Check the actual device first.

Build with Zig 0.15.2, Meson, Ninja, Mako, PyYAML, packaging, Bison, Flex and
the AArch64 binutils. Run `python quasar/scripts/ci-build-glibc.py --help` for
the required tool paths and a new output directory. The build verifies the
source profile, ELF architecture, glibc symbol versions and ZIP integrity.
The [workflow](../.github/workflows/glibc.yml) records the tool download checksum.

The [glibc build record](../quasar/radv-integration/vendored-mesa-v051/build-validation-glibc.json) pins the library and ZIP hashes.
