# BC6H ASTC HDR encoder prototype — 2026-10-19

This is a standalone encoder/test manifest, not a Mesa driver build profile.
The [manifest](manifest.json) binds the encoder, host comparison, GPU fixture
runner and the unchanged parent driver used to execute the new compute shader.

[Implementation and results](../../../docs/investigations/bc6h-astc-hdr-prototype-20261019.md)
and [public evidence](../../../docs/reports/bc6h-astc-hdr-20261019/README.md).
The encoder runs on the Xclipse 940 and emits independently decoded HDR blocks.
Stock and Quasar do not expose the queried native HDR sampling formats.
No runtime selector, driver integration, new driver library or ZIP is claimed.
Signed inputs with negative values are rejected, and lossy quality remains open.
