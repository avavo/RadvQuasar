# QAS-07 strict parser and host-side native event bridge tests.
python = import('python').find_installation('python3', required: false)
if python.found()
  qas07_project_root = meson.current_source_dir() / '../..'
  qas07_python_root = meson.current_source_dir() / '..'
  qas07_test_file = meson.current_source_dir() / 'tests/test_qas07.py'
  qas07_bridge_test_file = meson.current_source_dir() / 'tests/test_native_event_bridge.py'
  qas07_receiver_test_file = meson.current_source_dir() / 'tests/test_external_event_receiver.py'
  qas07_python_path = 'PYTHONPATH=' + qas07_project_root + ':' + qas07_python_root
  test('qas07-native-events', python,
       args: ['-m', 'pytest', '-q', qas07_test_file],
       env: [qas07_python_path])
  test('qas07-native-event-bridge', python,
       args: ['-m', 'pytest', '-q', qas07_bridge_test_file],
       env: [qas07_python_path])
  test('qas07-external-ipc-receiver', python,
       args: ['-m', 'pytest', '-q', qas07_receiver_test_file],
       env: [qas07_python_path])
endif

# QAS-07 Round11 bidirectional policy command/ACK protocol tests.
if python.found()
  qas07_policy_test_file = meson.current_source_dir() / 'tests/test_native_policy_control.py'
  test('qas07-native-policy-control', python, args: ['-m', 'pytest', '-q', qas07_policy_test_file], env: [qas07_python_path])
endif

# QAS-07 Round12 adaptive feedback engine tests.
if python.found()
  qas07_feedback_test_file = meson.current_source_dir() / 'tests/test_adaptive_feedback.py'
  test('qas07-adaptive-feedback', python, args: ['-m', 'pytest', '-q', qas07_feedback_test_file], env: [qas07_python_path])
endif
