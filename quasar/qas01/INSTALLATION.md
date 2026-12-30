# QAS-01 Local Validation Guide (progress build)

## Python telemetry
From the repository root:

```sh
python3 -m quasar.qas01.cli --profile Balanced --output qas01-snapshot.json
```

The CLI reads Linux sysfs and, on Android where permitted, attempts `dumpsys thermalservice`. It is read-only.

## Native thermal probe
From the repository root:

```sh
gcc -std=c11 -Wall -Wextra -Werror -O2 -Iquasar/qas01/include \
  quasar/qas01/src/qas01_telemetry.c quasar/qas01/tools/qas01-thermal-probe.c \
  -o qas01-thermal-probe
./qas01-thermal-probe /sys/class/thermal
```

## Meson integration
The QAS-01 Meson subdirectory is included by `quasar/meson.build`. Once Meson and the rest of the selected build prerequisites are installed, configure/build the Quasar project using the parent project's documented build procedure.

This progress guide does not provide an Android driver installation package. Device deployment and validation remain pending.
