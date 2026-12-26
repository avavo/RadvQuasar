# Mesa 27 source profile — 2 November 2026

Upstream: `a1c054214a4a3fdd260e7925429a0221614f7207`, 27.0.0-devel.
[source.json](source.json) pins 13,082 inputs, required absences and local
deviations. Archive SHA-256:
`92448ae21aa033a55dd00e1b7075a6ac613219e92b67e3e0521aef52c83bce43`.
The target commit was checked against the official Mesa Git remote; the archive
is from the mirror at that exact commit. Restricted upstream files are unmodified.

The default verifier and builder select this profile. All variants use normal
BC6H/BC7 storage; ASTC8/12 and RGB9E5 remain opt-in. The named RE9 variants keep
BC4/BC5 sharing, their 2048 MiB reported heap and RADV identity, with O2/memory
logging for Debug and O3/log off for Perf. The general `default` variant uses
automatic identity and no added heap cap. See [building](../../BUILDING.md),
[configuration](../../../docs/bcn-configuration.md),
[validation](../../../docs/investigations/repository-refresh-20261102.md) and
[provenance review](../../../docs/reports/audits/quasar-current-20261102/README.md).

Historical profiles require matching repository revisions. Their ZIP identities
and game evidence do not transfer to this source. Full CTS, game stability and
FPS/stutter improvements are not established by host checks or successful builds.
