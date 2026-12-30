# Sekiro, Elden Native and BOTW log review

The supplied logs were captured with the 940 before the current changes. They do not include a GPU fault or a Vulkan device-loss report. The games and their launchers were not run during this review.

## Findings

| Application | Evidence | Status |
| --- | --- | --- |
| Sekiro | DXVK created the Quasar device. DXGI reports missing monitor EDID metadata and OpenVR is absent. The Wayland compositor records variable presentation times. | The log does not establish a driver crash. Check the compositor and display configuration if presentation is the symptom. |
| Elden Native | The application reports about 1,900 draws per frame and roughly 18 ms of replay-thread CPU time. Its log ends with a user stop. | The 940 push-descriptor path now reuses an unchanged buffer-descriptor upload and avoids re-emitting an already bound set. Other descriptor types use the existing update path. The effect on this game remains unmeasured. |
| BOTW | Six formats are reported as nearest-filtered. The log contains 40 messages about draws skipped while shaders were still building. The application also reports that shared-file guest memory previously failed on its first access. | The 940 does not advertise unverified linear filtering for these formats. Keep the application's shared-file import disabled. If missing draws are the symptom, try the application's synchronous shader-building setting if available. This can increase loading or compilation pauses. |

## Regression probe

`quasar/tools/vk-push-descriptor-cache-probe.c` exercises repeated, partial and template-based push updates, a sampler update, earlier dispatches after descriptor changes, and a command-pool reset. Compile `quasar/tests/graphics/push-descriptor-cache.comp` to `push-descriptor-cache.comp.spv` and pass its directory as the probe's second argument after the ICD path. The recording timings are synthetic CPU measurements and do not predict game FPS.

The Xclipse 940 run matched all 19 offscreen scenes with and without PGO and the optional ZPP limit. The stripped Android driver also passed the push-descriptor probe. The build hashes and test scope are recorded in `quasar/pgo/940/validation.json`.

To investigate a remaining game issue, capture the exact visual symptom, driver build identity, device model and the log from the same run. A screenshot or short recording helps distinguish a rendering error from shader compilation or presentation delays.
