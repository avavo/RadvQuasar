# Quasar 0.4.5 R4 RE4 Auto

Delivered 18 October 2026, Android arm64 / Xclipse 940 (SM-S926B).
Import `Quasar-v0.4.5-R4-RE4-Auto.zip` through the custom-driver selector,
select it on the RE4 shortcut and restart the game. The package was copied
to Download on the PC and phone; selecting it in the launcher was not confirmed.

- Existing BCN R4 render paths, partial unroll 8 and enabled RE Engine FUSE fix.
- Mesa disk cache defaults to 2 GiB only for basename `re4.exe`, case insensitive.
- Explicit/legacy cache sizes are preserved. The shader compiler and cache UUID are unchanged.
- `VKD3D_SHADER_CACHE_PATH` stays in the launcher; FEX options belong to the preset.
- Driver ZIP only: no Wine, FEX, Wrapper or Android/kernel thermal changes.

[Configuration](CONFIGURACAO.txt) · [FEX preset](presets/fexcore_RE4-Quasar.wbp)
· [Complete checkpoint](../../../docs/investigations/quasar-045-re4-checkpoint-20261018.md)
· [R4 texture closure](../../../docs/investigations/bcn-r4-20261017.md)

## Identities and validation

Library SHA-256: `be87bc68b1d47a0bf3510021d57161fdb3bd458b247392f4d54701bb861f9529`.
ZIP SHA-256: `542eb02f7e6eb1bc4a76a33bef8968dc53e1185e32a43ba75a55520fd0e546e1` (4,538,006 bytes).
Pipeline-cache UUID: `082f798adbd1f28276ad9acccb6fe7a9`.
[Source profile](source-profile.json), [metadata](meta.json) and
[package verification](package-validation.json) identify the exact build.

Ten profile cases plus frontface/shared-array controls passed on the phone;
the six GPU fault counters did not increase. The parent cache UUID matched.
[Reviewed evidence](../../../docs/reports/validation-20261018/README.md) includes
separate public derivatives and source hashes. Game FPS, repeated RE4 startup
and full CTS were not tested on this exact binary. Completed BCN R4 evidence
belongs to its own library hash and is not a full regression of this update.

ZIPs, libraries and raw game captures remain local. Sources, required notices,
preset and reviewed metadata are versioned. The final preset file follows the
native Winlator `.wbp` format; its import/selection was not confirmed.
