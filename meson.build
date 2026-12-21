project('abiword', ['c', 'cpp'],
  version: '3.1.0',
  license: 'GPL-2.0-or-later',
  meson_version: '>= 0.61.0',
  default_options: [
    'cpp_std=c++17',
    'warning_level=1',
  ],
)

abi_series = '3.1'
abi_version = meson.project_version()

cc = meson.get_compiler('c')
cxx = meson.get_compiler('cpp')
perl = find_program('perl')
host_sys = host_machine.system()

if host_sys == 'darwin'
  platform = 'unix'
  toolkit = 'cocoa'
  add_languages('objcpp', native: false)
elif host_sys == 'windows'
  platform = 'win'
  toolkit = 'win'
else
  platform = 'unix'
  toolkit = 'gtk'
endif

prefix = get_option('prefix')
datadir = get_option('datadir')
libdir = get_option('libdir')
includedir = get_option('includedir')

if toolkit == 'cocoa'
  abiword_datadir = '/AbiWord.app/Contents/Resources'
  abiword_uidir = abiword_datadir
  abiword_libdir = '/AbiWord.app/Contents/Frameworks'
  abiword_pluginsdir = '/AbiWord.app/Contents/PlugIns'
else
  abiword_datadir = prefix / datadir / ('abiword-' + abi_series)
  abiword_uidir = abiword_datadir / 'ui'
  abiword_libdir = prefix / libdir / ('abiword-' + abi_series)
  abiword_pluginsdir = abiword_libdir / 'plugins'
endif

# Dépendances multiplateformes
glib_dep = dependency('glib-2.0', version: '>= 2.74.0')
gobject_dep = dependency('gobject-2.0', version: '>= 2.74.0')
gthread_dep = dependency('gthread-2.0', version: '>= 2.74.0')
gmodule_dep = dependency('gmodule-2.0', version: '>= 2.74.0')
gio_dep = dependency('gio-2.0', required: false)
fribidi_dep = dependency('fribidi', version: '>= 0.10.4')
gsf_dep = dependency('libgsf-1', version: '>= 1.14.26')
xslt_dep = dependency('libxslt')
xml2_dep = dependency('libxml-2.0')
png_dep = dependency('libpng')
jpeg_dep = dependency('libjpeg', required: false)
if not jpeg_dep.found()
  jpeg_dep = cxx.find_library('jpeg', required: true)
endif
zlib_dep = dependency('zlib')
threads_dep = dependency('threads')

enchant_dep = dependency('enchant-2', required: get_option('spell'))
redland_dep = dependency('redland', version: '>= 1.0.10', required: get_option('redland'))
rasqal_dep = dependency('rasqal', version: '>= 0.9.17', required: get_option('redland'))
have_redland = redland_dep.found() and rasqal_dep.found()

core_deps = [
  glib_dep, gobject_dep, gthread_dep, gmodule_dep,
  fribidi_dep, gsf_dep, xslt_dep, xml2_dep,
  png_dep, jpeg_dep, zlib_dep, threads_dep,
]
if gio_dep.found()
  core_deps += gio_dep
endif
if enchant_dep.found()
  core_deps += enchant_dep
endif
if have_redland
  core_deps += [redland_dep, rasqal_dep]
endif

with_cairo = false
with_gtk4 = (toolkit == 'gtk') and get_option('gtk4')
have_goffice = false
if toolkit == 'gtk'
  if with_gtk4
    gtk_dep = dependency('gtk4', version: '>= 4.12.0')
    gtk_print_dep = dependency('gtk4-unix-print', version: '>= 4.10.0', required: false)
    rsvg_dep = dependency('librsvg-2.0', version: '>= 2.52.0')
    pango_dep = dependency('pango', version: '>= 1.44')
    pangocairo_dep = dependency('pangocairo')
    cairo_fc_dep = dependency('cairo-fc')
    fontconfig_dep = dependency('fontconfig')
    cairo_pdf_dep = dependency('cairo-pdf')
    cairo_ps_dep = dependency('cairo-ps')
    core_deps += [
      gtk_dep, rsvg_dep, pango_dep,
      pangocairo_dep, cairo_fc_dep, fontconfig_dep,
      cairo_pdf_dep, cairo_ps_dep,
    ]
    if gtk_print_dep.found()
      core_deps += [gtk_print_dep]
    endif
  else
    warning('L\'option -Dgtk4=false (GTK 3.24) est dépréciée et sera retirée une fois GTK 4 validé en production (voir docs/GTK3_REMOVAL_PLAN.md).')
    gtk_dep = dependency('gtk+-3.0', version: '>= 3.24.0')
    gtk_print_dep = dependency('gtk+-unix-print-3.0', version: '>= 3.24.0')
    rsvg_dep = dependency('librsvg-2.0', version: '>= 2.52.0')
    pango_dep = dependency('pango', version: '>= 1.44')
    pangocairo_dep = dependency('pangocairo')
    cairo_fc_dep = dependency('cairo-fc')
    fontconfig_dep = dependency('fontconfig')
    cairo_pdf_dep = dependency('cairo-pdf')
    cairo_ps_dep = dependency('cairo-ps')
    goffice_dep = dependency('libgoffice-0.10', version: '>= 0.10.12')
    have_goffice = true
    core_deps += [
      gtk_dep, gtk_print_dep, rsvg_dep, pango_dep,
      pangocairo_dep, cairo_fc_dep, fontconfig_dep,
      cairo_pdf_dep, cairo_ps_dep, goffice_dep,
    ]
  endif
  with_cairo = true
elif toolkit == 'win'
  pangocairo_dep = dependency('pangocairo')
  cairo_pdf_dep = dependency('cairo-pdf')
  cairo_ps_dep = dependency('cairo-ps')
  core_deps += [pangocairo_dep, cairo_pdf_dep, cairo_ps_dep]
  foreach winlib : ['advapi32', 'comctl32', 'comdlg32', 'gdi32', 'kernel32',
                    'ole32', 'oleaut32', 'shell32', 'user32', 'uuid',
                    'version', 'winspool']
    core_deps += cxx.find_library(winlib)
  endforeach
  with_cairo = true
elif toolkit == 'cocoa'
  apple_dep = dependency('appleframeworks',
    modules: ['Cocoa', 'CoreText', 'CoreGraphics', 'PDFKit', 'UniformTypeIdentifiers'])
  core_deps += [apple_dep]
endif

# Génération de config.h compatible avec Autotools
conf = configuration_data()
conf.set_quoted('PACKAGE', 'abiword')
conf.set_quoted('PACKAGE_NAME', 'abiword')
conf.set_quoted('PACKAGE_TARNAME', 'abiword')
conf.set_quoted('PACKAGE_VERSION', abi_series)
conf.set_quoted('PACKAGE_STRING', 'abiword ' + abi_series)
conf.set_quoted('PACKAGE_BUGREPORT', 'http://www.abisource.com/')
conf.set_quoted('PACKAGE_URL', '')
conf.set_quoted('VERSION', abi_version)
conf.set_quoted('ABIWORD_SERIES', abi_series)
conf.set_quoted('PLATFORM', platform)
conf.set_quoted('TOOLKIT', toolkit)
conf.set('HAVE_CXX17', 1)
conf.set('HAVE_BOOST', 1)
conf.set('HAVE_LIBJPEG', 1)
conf.set('STDC_HEADERS', 1)
conf.set('EMBEDDED_TARGET_GENERIC', 1)
conf.set('EMBEDDED_TARGET_POKY', 3)

if get_option('print')
  conf.set('ENABLE_PRINT', 1)
endif
if enchant_dep.found()
  conf.set('ENABLE_SPELL', 1)
  conf.set('WITH_ENCHANT', 1)
endif
if get_option('statusbar')
  conf.set('ENABLE_STATUSBAR', 1)
endif
if gio_dep.found()
  conf.set('WITH_GIO', 1)
endif
if have_redland
  conf.set('WITH_REDLAND', 1)
endif
if with_cairo
  conf.set('WITH_CAIRO', 1)
endif
if toolkit == 'gtk'
  conf.set('TOOLKIT_GTK', 1)
  conf.set('TOOLKIT_GTK_ALL', 1)
  if with_gtk4
    conf.set('TOOLKIT_GTK4', 1)
  endif
  if have_goffice
    conf.set('HAVE_GOFFICE', 1)
    conf.set('HAVE_GO_MATH_EDITOR_NEW', 1)
  endif
elif toolkit == 'win'
  conf.set('TOOLKIT_WIN', 1)
  conf.set('UNICODE', 1)
elif toolkit == 'cocoa'
  conf.set('TOOLKIT_COCOA', 1)
  conf.set('XAP_DONTUSE_XOR', 1)
endif

foreach hdr : ['dlfcn.h', 'inttypes.h', 'stdint.h', 'stdio.h', 'stdlib.h',
               'strings.h', 'string.h', 'sys/stat.h', 'sys/time.h',
               'sys/types.h', 'unistd.h', 'valgrind/memcheck.h']
  if cxx.has_header(hdr)
    conf.set('HAVE_' + hdr.underscorify().to_upper(), 1)
  endif
endforeach
if cxx.has_header('boost/asio.hpp')
  conf.set('HAVE_BOOST_ASIO_HPP', 1)
endif

foreach fn : ['alarm', 'floor', 'gettimeofday', 'localeconv', 'mkdir',
              'strcspn', 'strncasecmp', 'strtoul']
  if cc.has_function(fn)
    conf.set('HAVE_' + fn.to_upper(), 1)
  endif
endforeach

if get_option('buildtype') == 'debug'
  conf.set('DEBUG', 1)
else
  conf.set('NDEBUG', 1)
endif

configure_file(output: 'config.h', configuration: conf)

abiword_icondir = prefix / datadir / 'icons'

common_c_args = [
  '-DHAVE_CONFIG_H',
  '-DABI_BUILD_VERSION="' + abi_version + '"',
  '-DABIWORD_DATADIR="' + abiword_datadir + '"',
  '-DABIWORD_PLUGINSDIR="' + abiword_pluginsdir + '"',
  '-DABIWORD_UIDIR="' + abiword_uidir + '"',
]
if toolkit == 'gtk'
  common_c_args += [
    '-DICONDIR="' + abiword_icondir + '"',
    '-DDATADIR="' + (prefix / datadir) + '"',
  ]
  if with_gtk4
    common_c_args += [
      '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_4_12',
      '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_4_12',
      '-DGDK_DISABLE_DEPRECATED',
      '-DGTK_DISABLE_DEPRECATED',
    ]
  else
    common_c_args += [
      '-DGDK_VERSION_MIN_REQUIRED=GDK_VERSION_3_24',
      '-DGDK_VERSION_MAX_ALLOWED=GDK_VERSION_3_24',
      '-DGDK_DISABLE_DEPRECATED',
      '-DGTK_DISABLE_DEPRECATED',
    ]
  endif
elif toolkit == 'win'
  common_c_args += [
    '-D_WIN32_WINNT=0x0A00',
    '-D_WIN32_IE=0x0A00',
    '-DWINVER=0x0A00',
    '-DUNICODE',
    '-D_UNICODE',
    '-mthreads',
  ]
elif toolkit == 'cocoa'
  common_c_args += ['-mmacosx-version-min=26.0']
  # Tous les objets, y compris les tests qui remplacent cpp_args.
  add_project_arguments('-mmacosx-version-min=26.0', language: ['c', 'cpp', 'objcpp'])
  # La marge permet de rallonger les chemins Homebrew vers @executable_path
  # sans dépendre d'install_name_tool, qui refuse le __LINKEDIT de ld récent.
  cocoa_link_args = ['-mmacosx-version-min=26.0', '-Wl,-headerpad_max_install_names']
  if cxx.has_link_argument('-Wl,-no_warn_duplicate_libraries')
    cocoa_link_args += ['-Wl,-no_warn_duplicate_libraries']
  endif
  add_project_link_arguments(cocoa_link_args, language: ['c', 'cpp', 'objcpp'])
endif
if get_option('fuzz')
  common_c_args += ['-fsanitize=fuzzer-no-link']
endif
common_cpp_args = common_c_args + cxx.get_supported_arguments([
  '-Wno-overloaded-virtual',
  '-Wno-switch',
  '-Wno-reorder',
  '-Wno-nonnull-compare',
  '-Wformat-truncation=2',
  '-Wsign-compare',
  '-Wmisleading-indentation',
])

root_inc_dirs = [
  '.',
  'src/af/ev/' + toolkit,
  'src/af/ev/xp',
  'src/af/gr/' + toolkit,
  'src/af/gr/xp',
  'src/af/util/' + platform,
  'src/af/util/xp',
  'src/af/xap/' + toolkit,
  'src/af/xap/xp',
  'src/af/tf/xp',
  'src/text/fmt/xp',
  'src/text/ptbl/xp',
  'src/wp/impexp/' + toolkit,
  'src/wp/impexp/xp',
  'src/wp/ap/' + toolkit,
  'src/wp/ap/xp',
  'src/wp/ap/xp/ToolbarIcons',
  'src/plugins',
]
if toolkit == 'gtk'
  root_inc_dirs += ['src/text/fmt/gtk']
endif
# L'export PDF Windows réutilise l'en-tête GTK, comme -I gtk dans Makefile.am.
if toolkit == 'win' and with_cairo
  root_inc_dirs += ['src/wp/impexp/gtk']
endif
root_inc = include_directories(root_inc_dirs)

subdir('third_party/wv')
subdir('src')
subdir('plugins')
subdir('po')
subdir('user/wp')

if toolkit == 'gtk'
  install_data('com.abisource.AbiWord.desktop',
    install_dir: datadir / 'applications',
  )
  metainfo_conf = configuration_data()
  metainfo_conf.set('VERSION', abi_version)
  configure_file(
    input: 'com.abisource.AbiWord.metainfo.xml.in',
    output: 'com.abisource.AbiWord.metainfo.xml',
    configuration: metainfo_conf,
    install: true,
    install_dir: datadir / 'metainfo',
  )
  install_data('abiword.keys',
    install_dir: abiword_datadir / 'mime-info',
  )
  install_man('abiword.1')

  foreach sz : ['16x16', '22x22', '32x32', '48x48', '256x256', '512x512']
    install_data(
      'icons/hicolor_apps_' + sz + '_com.abisource.AbiWord.png',
      rename: 'com.abisource.AbiWord.png',
      install_dir: datadir / 'icons/hicolor' / sz / 'apps',
    )
  endforeach
  install_data(
    'icons/hicolor_apps_scalable_com.abisource.AbiWord.svg',
    rename: 'com.abisource.AbiWord.svg',
    install_dir: datadir / 'icons/hicolor/scalable/apps',
  )

  pkg = import('pkgconfig')
  pkg.generate(libabiword,
    filebase: 'abiword-' + abi_series,
    name: 'abiword-' + abi_series,
    description: 'AbiWord word processing library',
    version: abi_version,
    subdirs: 'abiword-' + abi_series,
    variables: [
      'pkgdatadir=' + abiword_datadir,
      'libabiword=true',
    ],
  )
endif

if toolkit == 'cocoa'
  install_data(['COPYING', 'TRADEMARK.TXT'], install_dir: abiword_datadir)
elif toolkit == 'win'
  install_data(['COPYING', 'TRADEMARK.TXT'], install_dir: get_option('prefix'))
else
  install_data(['COPYING', 'TRADEMARK.TXT'], install_dir: datadir / 'doc' / 'abiword-3.1')
endif

summary({
  'Version': abi_version,
  'Platform': platform,
  'Toolkit': toolkit,
  'GTK 4': with_gtk4,
  'GOffice': have_goffice,
  'Cairo': with_cairo,
  'Enchant (spell)': enchant_dep.found(),
  'Redland (RDF/SPARQL)': have_redland,
  'Plugins': get_option('plugins'),
  'Tests': get_option('tests'),
}, section: 'AbiWord Meson Build')
