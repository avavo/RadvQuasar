# Provenance and notices

Quasar builds on Mesa RADV, NIR and ACO. The vendored Mesa source retains its
upstream copyright and license notices. The [source manifest](quasar/radv-integration/vendored-mesa-v053/source.json)
records the base and local changes. The [v0.5.5 source manifest](quasar/radv-integration/vendored-mesa-v055/source.json)
records the current build inputs.

The Xclipse port has historical contributions from JimVulkan's RADV Xclipse
work. Some policies have been independently implemented in `quasar/include/`,
but earlier contributions and their attribution remain part of the history.
The [R3 review](docs/investigations/quasar-050-xclipse-r3.md) records the
additional reference to paulowesll's RADV Xclipse release and the supplied R12
package description.

The raw access chain lowering was informed by JimVulkan's MIT-licensed
[RADV Xclipse implementation](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f).
The Quasar implementation uses guarded per-element loads and stores.

The v0.5.3 comparison and selected adaptations use
[JimVulkan's RADV Xclipse at 1fb017bd](https://github.com/JimVulkan/radv-xclipse/commit/1fb017bd6fd0509b82f08463b89b53d05409b35f).
The reference is distributed under the MIT License, copyright 2026 JimVulkan
and the Mesa authors. Its license text is included in the third-party notices.
The [validation matrix](docs/releases/0.5.3-validation.md) identifies the
implemented changes and remaining differences.
The [v0.5.4 matrix](docs/releases/0.5.4-validation.md) records the query
synchronization comparison and outstanding work.

The v0.5.5 work uses the same MIT-licensed JimVulkan reference for the
Xclipse model profiles and Android multi-plane import review. Original Mesa
and reference notices remain in the source and third-party notices.

The root MIT license covers project-owned material. Third-party components retain
their own licenses. Samsung firmware, proprietary libraries and vendor material
are excluded from that grant and must remain private unless redistribution rights
are established. Trademarks belong to their respective owners. See the
[license inventory](docs/provenance/license-inventory.md).

Binary packages include the project license and [third-party notices](dist/THIRD_PARTY_NOTICES.txt). The notices cover source compilation units and bundled license texts.

## Quasar 0.5.9

The supplied QAS-07 Round 15 source archive was integrated with the existing
Quasar source. Its root MIT license matches this repository's LICENSE. Existing
Mesa and third-party notices remain in place. The
[0.5.9 source manifest](quasar/radv-integration/vendored-mesa-v059-qas07/source.json)
records the build inputs.
