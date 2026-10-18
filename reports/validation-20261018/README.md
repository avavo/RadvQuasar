# Reviewed evidence, 17–18 October 2026

The [consolidated checkpoint](../../docs/investigations/quasar-045-re4-checkpoint-20261018.md)
records completed BC4–BC7 R4 work, RE4 startup/performance investigations and
the automatic RE4 cache profile. This directory contains separate reviewed
JSON derivatives and native synthetic logs. Raw laboratory files remain local.

| Record | Scope |
| --- | --- |
| [BCN options](artifacts/bcn-options-20261017/run01/summary.json) | Initial storage/format alternatives |
| [Follow-up](artifacts/bcn-followup-20261017/summary.json) | Encoder and split-storage experiments |
| [Round 2](artifacts/bcn-round2-20261017/summary.json) | BC5/BC7 ASTC and BC6H split comparisons |
| [Round 3](artifacts/bcn-round3-20261017/summary.json) | BC4/BC7 deeper investigation; precision and preparation costs |
| [R4 final controls](artifacts/bcn-r4-20261017/controls04/results.json) | Completed 118-process matrix on library `09736ef6…` |
| [REEngine check](artifacts/re4-startup-20261018/driver-reengine-validation.json) | Partial game-path check on `0e1fc1ae…`; no stable FPS A/B |
| [RE4 automatic profile](artifacts/re4-auto-profile-20261018/validation.json) | Ten policy cases and two native graphics controls on `be87bc68…` |
| [0.4.5 focused checks](quasar/build-v045-20261017/focused-checks/results.json) | Earlier focused checks; a distinct library hash |

[publication.json](publication.json) records the original and derivative hashes
for each entry. Device serials, private ADB addresses and host user paths are
redacted. Hashes inside original reports continue to identify original files;
they are not hashes of redacted text. Timing variation, lossy controls, rejected
experiments and untested games/CTS remain visible.

The thirteen [native RE4 profile logs](re4-auto-native-logs/windows.log) include
the parent comparison and two graphics controls. They are synthetic outputs,
not captured game logs or application preferences. The device test created
nine Vulkan instances per profile process, including eight concurrent threads.
The current exact binary was not tested in RE4 gameplay.

Reproduce publication with `python quasar/scripts/publish-re4-checkpoint.py`
when the original local artifacts exist. Set `QUASAR_DEVICE_SERIAL` locally
for identifier redaction. No raw preference dump, game screenshot, memory
payload, executable or shared library is included here.

[Publication checks](publication-checks.json) record source identity, staged derivative
hashes, Python/JSON validation and navigation checks from the documentation/push
turn. No additional BC4–BC7 device round was run.
