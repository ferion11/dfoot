config_test = executable(
  'test-config',
  'test-config.c',
  wl_proto_headers,
  link_with: [common, tokenize],
  dependencies: [pixman, xkb, fontconfig, wayland_client, fcft, tllist])

test('config', config_test)

test('base64', executable(
  'test-base64', 'test-base64.c', '../base64.c', link_with: [common]))
test('tokenize', executable(
  'test-tokenize', 'test-tokenize.c', link_with: [tokenize]))
test('uri', executable('test-uri', 'test-uri.c', link_with: [misc]))

test('install', find_program('../scripts/check-install.sh'),
     args: [meson.global_build_root()], suite: 'packaging', is_parallel: false)
test('release-scripts', find_program('../scripts/check-release-scripts.sh'),
     suite: 'packaging')

if get_option('fuzz')
  executable(
    'fuzz-config',
    'fuzz-config.c',
    wl_proto_headers,
    c_args: ['-fsanitize=fuzzer'],
    link_args: ['-fsanitize=fuzzer'],
    link_with: [common, tokenize],
    dependencies: [pixman, xkb, fontconfig, wayland_client, fcft, tllist])
endif
