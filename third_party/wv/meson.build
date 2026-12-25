# Bibliothèque wv 1.2.9 intégrée directement au dépôt (avec correctifs
# de vérification des bornes et d'avertissements compilateurs appliqués).

wv_conf = configuration_data()
wv_conf.set('PACKAGE', 'wv')
wv_conf.set('PACKAGE_NAME', 'wv')
wv_conf.set('PACKAGE_TARNAME', 'wv')
wv_conf.set('PACKAGE_VERSION', '1.2.9')
wv_conf.set('PACKAGE_STRING', 'wv 1.2.9')
wv_conf.set('VERSION', '1.2.9')
wv_conf.set('STDC_HEADERS', 1)
wv_conf.set('HAVE_LIBXML2', 1)
wv_conf.set('HAVE_ZLIB', 1)
wv_conf.set('HasPNG', 1)

if host_machine.endian() == 'big'
  wv_conf.set('WORDS_BIGENDIAN', 1)
  wv_conf.set('XML_BYTE_ORDER', 21)
else
  wv_conf.set('XML_BYTE_ORDER', 12)
endif

foreach hdr : [
  'dlfcn.h', 'errno.h', 'fcntl.h', 'inttypes.h', 'io.h',
  'malloc.h', 'memory.h', 'stdint.h', 'stdlib.h',
  'strings.h', 'string.h', 'sys/file.h', 'sys/ioctl.h',
  'sys/stat.h', 'sys/types.h', 'unistd.h',
]
  if cc.has_header(hdr)
    wv_conf.set('HAVE_' + hdr.underscorify().to_upper(), 1)
  endif
endforeach

if cc.has_function('memcpy')
  wv_conf.set('HAVE_MEMCPY', 1)
endif
if cc.has_function('mmap')
  wv_conf.set('HAVE_MMAP', 1)
endif

wv_sources = files(
  'winmmap.c',
  'list.c',
  'stylesheet.c',
  'sprm.c',
  'blip.c',
  'utf.c',
  'field.c',
  'decompresswmf.c',
  'dop.c',
  'roman.c',
  'fib.c',
  'frd.c',
  'atrd.c',
  'sed.c',
  'font.c',
  'ffn.c',
  'fld.c',
  'bkf.c',
  'dttm.c',
  'generic.c',
  'error.c',
  'unicode.c',
  'sttbf.c',
  'xst.c',
  'fspa.c',
  'fdoa.c',
  'lst.c',
  'lvl.c',
  'lfo.c',
  'filetime.c',
  'chp.c',
  'brc.c',
  'anld.c',
  'shd.c',
  'dcs.c',
  'numrm.c',
  'asumyi.c',
  'version.c',
  'lspd.c',
  'phe.c',
  'tlp.c',
  'tc.c',
  'tap.c',
  'pap.c',
  'bintree.c',
  'decode_simple.c',
  'pcd.c',
  'prm.c',
  'clx.c',
  'bte.c',
  'bx.c',
  'fkp.c',
  'text.c',
  'decode_complex.c',
  'wvTextEngine.c',
  'wvHtmlEngine.c',
  'wvConfig.c',
  'wvparse.c',
  'reasons.c',
  'sep.c',
  'anlv.c',
  'olst.c',
  'asumy.c',
  'bkd.c',
  'bkl.c',
  'dogrid.c',
  'doptypography.c',
  'pgd.c',
  'rs.c',
  'rr.c',
  'tbd.c',
  'ftxbxs.c',
  'wkb.c',
  'picf.c',
  'crc32.c',
  'md5.c',
  'rc4.c',
  'decrypt97.c',
  'decrypt95.c',
  'twips.c',
  'table.c',
  'symbol.c',
  'mtextra.c',
  'fopt.c',
  'fbse.c',
  'escher.c',
  'basename.c',
  'isbidi.c',
  'plcf.c',
  'support.c',
  'laolareplace.c',
)

if not cc.has_function('strcasecmp', prefix: '#include <strings.h>')
  wv_conf.set('DEFINE_STRCASECMP', 1)
  wv_sources += files('strcasecmp.c')
endif

wv_config_h = configure_file(
  input: 'config.h.in',
  output: 'config.h',
  configuration: wv_conf,
)

wv_c_args = [
  '-DHAVE_CONFIG_H',
] + cc.get_supported_arguments([
  '-Wall',
  '-Warray-bounds',
  '-Wformat-overflow',
  '-Wstringop-overflow',
  '-Wno-unused-variable',
  '-Wno-unused-but-set-variable',
  '-Wno-unused-function',
  '-Wno-unused-parameter',
  '-Wno-sign-compare',
  '-Wno-pointer-sign',
  '-Wno-parentheses',
  '-Wno-switch',
  '-Wno-implicit-fallthrough',
  '-Wno-deprecated-declarations',
  '-Wno-format',
  '-Wno-misleading-indentation',
  '-Wno-missing-braces',
  '-Wno-uninitialized',
  '-Wno-maybe-uninitialized',
])

if get_option('fuzz')
  wv_c_args += ['-fsanitize=fuzzer-no-link']
endif

m_dep = cc.find_library('m', required: false)

wv_internal_deps = [
  glib_dep,
  gsf_dep,
  xml2_dep,
  png_dep,
  zlib_dep,
  m_dep,
]

libwv = static_library(
  'wv',
  wv_sources,
  wv_config_h,
  include_directories: include_directories('.', 'include'),
  c_args: wv_c_args,
  dependencies: wv_internal_deps,
  pic: true,
)

wv_dep = declare_dependency(
  link_with: libwv,
  include_directories: include_directories('include'),
  dependencies: wv_internal_deps,
)

if get_option('tests') and not meson.is_cross_build()
  wv_hardening_test = executable(
    'test_wv_hardening',
    files('tests/test_wv_hardening.c'),
    dependencies: [wv_dep, zlib_dep],
  )
  test('wv-hardening', wv_hardening_test)

  wv_sprm_test = executable(
    'test_wv_sprm',
    files('tests/test_wv_sprm.c'),
    dependencies: [wv_dep],
  )
  test('wv-sprm', wv_sprm_test)

  wv_ole_test = executable(
    'test_wv_ole',
    files('tests/test_wv_ole.c'),
    dependencies: [wv_dep],
  )
  test('wv-ole', wv_ole_test,
       args: [meson.project_source_root() / 'test/wp/Word97Test.doc'])
endif
