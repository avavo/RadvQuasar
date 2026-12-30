# QAS-01 — Thermal & Power Intelligence Engine

QAS-01 adds a read-only thermal, frequency and power observation layer for the Quasar Exynos/Xclipse project.

## Implemented components
- `telemetry.py`: thermal zones, CPU cpufreq policies, devfreq and power-supply discovery; optional Android `dumpsys thermalservice` capture.
- `analyzer.py`: temperature summaries and observed CPU/GPU frequency decreases. Frequency changes are not automatically classified as throttling.
- `profiles.py`: Balanced, Performance, Sustained and Efficiency recommendation profiles.
- `session.py`: bounded multi-sample sessions with per-sample analysis.
- `controller.py` / `cli.py`: orchestration and JSON output.
- `src/qas01_telemetry.c`: native read-only thermal-zone reader.
- `tools/qas01-thermal-probe.c`: native probe.
- `tests/test_qas01.py`: synthetic sysfs, analyzer, session and profile tests.
- `meson.build`: native targets integrated through the parent Quasar Meson build.

## Safety contract
All telemetry is read-only. QAS-01 does not write sysfs, change clocks or voltages, alter thermal limits, disable throttling, modify Android properties, or apply power settings. Unavailable values remain unavailable. Power data is explicitly tagged as measured or estimated.

The session sampler runs for the requested sample count and does not automatically stop because of temperature or battery state.

## Usage
From the repository root:

```sh
python3 -m quasar.qas01.cli --profile Balanced --output qas01-snapshot.json
python3 -m unittest quasar.qas01.tests.test_qas01
python3 quasar/scripts/qas01-validate.py
```

See `INSTALLATION.md` for the native probe build command.

## Validation boundary
Host-side Python tests and native GCC/Clang builds passed. Android ARM64/Mesa compilation and physical Exynos/Xclipse validation remain blocked by missing build prerequisites and must be performed on a suitably provisioned Android build host/device. This release does not claim a tested Android driver binary or in-game performance gain.
