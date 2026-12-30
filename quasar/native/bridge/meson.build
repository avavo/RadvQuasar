bridge_inc = include_directories('..', '.')
ipc_threads = dependency('threads')
qnil_exporter = static_library('quasar_native_exporter',
  ['quasar_native_exporter.c', 'quasar_native_ipc.c', 'quasar_native_policy.c'],
  include_directories: bridge_inc, dependencies: ipc_threads)
qnil_exporter_test = executable('quasar-native-exporter-test', 'tests/test_exporter.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc,
  dependencies: ipc_threads)
test('quasar-native-exporter-contracts', qnil_exporter_test)
qnil_ipc_fixture = executable('quasar-native-ipc-fixture', 'tests/ipc_fixture.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc,
  dependencies: ipc_threads)
qnil_ipc_stress_fixture = executable('quasar-native-ipc-stress-fixture', 'tests/ipc_stress_fixture.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc, dependencies: ipc_threads)
qnil_ipc_reconnect_fixture = executable('quasar-native-ipc-reconnect-fixture', 'tests/ipc_reconnect_fixture.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc, dependencies: ipc_threads)
qnil_policy_test = executable('quasar-native-policy-test', 'tests/test_policy.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc,
  dependencies: ipc_threads)
test('quasar-native-policy-endpoint', qnil_policy_test)
qnil_policy_daemon = executable('quasar-native-policy-daemon', 'tests/policy_daemon.c',
  link_with: [qnil_exporter, qnil_lib], include_directories: bridge_inc,
  dependencies: ipc_threads)
