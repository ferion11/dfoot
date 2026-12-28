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

vt_deps = [math, threads, libepoll, pixman, wayland_client, xkb, utf8proc, fcft, tllist]
vt_test = executable(
  'test-vt', 'test-vt.c', '../async.c', wl_proto_src + wl_proto_headers,
  include_directories: include_directories('..'),
  link_with: pgolib, dependencies: vt_deps)

foreach name : [
  'sixel_ra_narrower',
  'sixel_ra_shorter',
  'sixel_ra_after_newline',
  'sixel_ra_grows',
  'sixel_too_tall',
  'sixel_repeat_too_many',
  'sixel_geometry_too_large',
  'sixel_below_scroll_region',
  'sixel_no_scrolling_wraps',
  'sixel_width',
  'sixel_color_out_of_range',
  'sixel_empty',
  'reflow_cut_wide_char',
  'reflow_cut_multi_column_text',
  'selection_start_erased',
  'selection_start_scrolled_out',
  'selection_previous_row_erased',
  'selection_reset_in_alt_screen',
  'selection_start_kept',
  'selection_one_column',
  'origin_mode_resized',
  'color_with_too_many_digits',
]
  test(name, vt_test, args: [name], suite: 'vt')
endforeach

# The fuzzer's seeds, which include the crashes it found
foreach seed : [
  'charset',
  'edit',
  'modes',
  'osc8',
  'osc99',
  'oscs',
  'queries',
  'reflow-one-column',
  'sel',
  'select-erase',
  'select-pivot',
  'sgr',
  'sixel',
  'sixel-raster',
  'sixel-region',
  'sixel-repeat',
  'sixel2',
  'utf8',
  'wide-cut',
]
  test('fuzz-' + seed, vt_test, args: ['--play', files('fuzz-vt-seeds' / seed)], suite: 'vt')
endforeach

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

  executable(
    'fuzz-vt', 'fuzz-vt.c', '../async.c', wl_proto_src + wl_proto_headers,
    c_args: ['-fsanitize=fuzzer'],
    link_args: ['-fsanitize=fuzzer'],
    include_directories: include_directories('..'),
    link_with: pgolib,
    dependencies: vt_deps)
endif
