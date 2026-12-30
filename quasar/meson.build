project('quasar', 'c',
  version: '0.1.0',
  meson_version: '>=0.61.0',
  default_options: ['warning_level=3', 'c_std=c11'])

cc = meson.get_compiler('c')
inc = include_directories('include')
dl_dep = cc.find_library('dl')

common = static_library('xclipse_common',
  files(
    'src/xclipse_profile.c',
    'src/sgpu_backend.c',
    'src/sgpu_program.c',
    'src/sgpu_shader.c',
    'src/sgpu_xir.c',
  ),
  include_directories: inc,
  dependencies: [dl_dep],
)

executable('xclipse-sgpu-probe',
  'tools/xclipse-sgpu-probe.c',
  link_with: common,
  include_directories: inc,
  dependencies: dl_dep,
)

test_exe = executable('xclipse-profile-test',
  'tests/test_profile.c',
  link_with: common,
  include_directories: inc,
)

test('profile', test_exe)

sgpu_uapi_dir = get_option('sgpu_uapi_dir')
if sgpu_uapi_dir != ''
  sgpu_inc = include_directories('include', sgpu_uapi_dir)
  memory = static_library('sgpu_memory', ['src/sgpu_memory.c', 'src/sgpu_layout.c'],
    include_directories: sgpu_inc)
  if get_option('sgpu_cp_dir') != ''
    cp_inc = include_directories(get_option('sgpu_cp_dir'))
    submit = static_library('sgpu_submit', ['src/sgpu_submit.c', 'src/sgpu_submit_validate.c', 'src/sgpu_layout.c'],
      include_directories: [sgpu_inc, cp_inc])
    executable('sgpu-submit-client', 'tools/sgpu-submit-client.c',
      link_with: [common, submit], include_directories: inc, dependencies: dl_dep)
    executable('sgpu-session-rebind-client', 'tools/sgpu-session-rebind-client.c',
      link_with: [common, submit], include_directories: inc, dependencies: dl_dep)
    pipeline = static_library('sgpu_pipeline', ['src/sgpu_pipeline.c', 'src/sgpu_pipeline_dispatch.c', 'src/sgpu_pipeline_session.c'], include_directories: inc)
    executable('sgpu-pipeline-client', 'tools/sgpu-pipeline-client.c',
      link_with: [pipeline, common, submit], include_directories: inc, dependencies: dl_dep)
  endif
  executable('sgpu-memory-probe', 'tools/sgpu-memory-probe.c',
    link_with: memory, include_directories: inc)
  executable('sgpu-import-probe', 'tools/sgpu-import-probe.c',
    include_directories: sgpu_inc, dependencies: dl_dep)
  executable('sgpu-sync-probe', 'tools/sgpu-sync-probe.c', include_directories: sgpu_inc)
endif

# QAS host analysis and native integration.
subdir('qas01')
subdir('qas02')
subdir('qas03')
subdir('qas04')
subdir('qas05')
subdir('qas06')
subdir('qas07')
subdir('native')
