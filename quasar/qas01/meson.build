qas01_telemetry = static_library('qas01_telemetry',
  'src/qas01_telemetry.c',
  include_directories: include_directories('include'),
  install: false)

executable('qas01-thermal-probe',
  'tools/qas01-thermal-probe.c',
  include_directories: include_directories('include'),
  link_with: qas01_telemetry,
  install: false)
