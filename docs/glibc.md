# Linux ARM64 glibc build

The `Quasar_0.5.2_glibc_aarch64.zip` package contains a Linux AArch64 Vulkan
ICD built against the glibc 2.31 ABI. It includes X11/XCB, Wayland, and headless
WSI in one ICD. A separate Wayland archive is not required. It does not provide
Android native-window WSI or replace the Android Bionic driver in a
custom-driver loader. Runtime dependencies include `libwayland-client`,
`libX11-xcb`, the listed XCB libraries, `libelf` and `libxshmfence`. Device and
Vulkan CTS validation remain pending.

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

The build enables ThinLTO and reuses the existing Xclipse 940 PGO profile. The
profile was trained on an earlier source version, so this is not 0.5.2 PGO
training.

The [glibc build manifest](../quasar/radv-integration/vendored-mesa-v052/build-manifest-glibc-arm64.json)
pins the library and ZIP hashes. The [validation matrix](releases/0.5.2-validation.md)
links the CI run and records that device and Vulkan CTS validation remain pending.
