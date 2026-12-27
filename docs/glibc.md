# Linux ARM64 glibc build

The `Quasar_0.5.6_glibc_aarch64.zip` package contains a Linux AArch64 Vulkan
ICD built against the glibc 2.31 ABI. It includes X11/XCB, Wayland, and
headless WSI in one ICD. A separate Wayland archive is not required. It does not provide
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

The CI build enables ThinLTO and uses the Xclipse 940 profile freshly trained
against the v0.5.6 source on Android ARM64. The Linux target uses that profile
across platforms. The package ZIP SHA-256 is
`921cee19a268c325e94369cfcfb9abe957f89660065bdca7134bc1441bb3da7e` and the
ICD library SHA-256 is
`2e3e4af30fc213edbcf8c314554e02b14b72f5434f29e7265e9c5a596837d236`. Linux
device rendering and Vulkan CTS remain unvalidated.

The glibc build manifest accompanies the
[v0.5.6 release assets](https://github.com/avavo/RadvQuasar/releases/tag/v0.5.6).
It pins the library and ZIP hashes. The [validation matrix](releases/0.5.6-validation.md)
records the remaining device and Vulkan CTS work.
