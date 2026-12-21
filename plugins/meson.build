# Build Meson des 6 greffons actifs (parallèle à Autotools).

enabled_plugins = get_option('plugins')
plugin_cpp_args = common_cpp_args + ['-DABI_DLL']
plugin_suffix = toolkit == 'win' ? 'dll' : 'so'
cocoa_objcpp_args = toolkit == 'cocoa' ? ['-x', 'objective-c++', '-fobjc-arc'] : []

if 'opendocument' in enabled_plugins
  gcrypt_dep = dependency('libgcrypt', required: false)
  od_deps = [libabiword_dep]
  od_args = plugin_cpp_args
  if gcrypt_dep.found()
    od_deps += gcrypt_dep
    od_args += ['-DHAVE_GCRYPT=1']
  endif
  od_inc = include_directories(
    'opendocument/common/xp',
    'opendocument/common/xp/crypto',
    'opendocument/exp/xp',
    'opendocument/imp/xp',
  )
  shared_module('opendocument',
    files(
      'opendocument/imp/xp/ODi_Abi_Data.cpp',
      'opendocument/imp/xp/ODi_ContentStreamAnnotationMatcher_ListenerState.cpp',
      'opendocument/imp/xp/ODi_ContentStream_ListenerState.cpp',
      'opendocument/imp/xp/ODi_ElementStack.cpp',
      'opendocument/imp/xp/ODi_FontFaceDecls.cpp',
      'opendocument/imp/xp/ODi_Frame_ListenerState.cpp',
      'opendocument/imp/xp/ODi_ListLevelStyle.cpp',
      'opendocument/imp/xp/ODi_ListenerStateAction.cpp',
      'opendocument/imp/xp/ODi_ManifestStream_ListenerState.cpp',
      'opendocument/imp/xp/ODi_MetaStream_ListenerState.cpp',
      'opendocument/imp/xp/ODi_NotesConfiguration.cpp',
      'opendocument/imp/xp/ODi_Office_Styles.cpp',
      'opendocument/imp/xp/ODi_Postpone_ListenerState.cpp',
      'opendocument/imp/xp/ODi_StartTag.cpp',
      'opendocument/imp/xp/ODi_StreamListener.cpp',
      'opendocument/imp/xp/ODi_Style_List.cpp',
      'opendocument/imp/xp/ODi_Style_MasterPage.cpp',
      'opendocument/imp/xp/ODi_Style_PageLayout.cpp',
      'opendocument/imp/xp/ODi_Style_Style.cpp',
      'opendocument/imp/xp/ODi_Style_Style_Family.cpp',
      'opendocument/imp/xp/ODi_StylesStream_ListenerState.cpp',
      'opendocument/imp/xp/ODi_TableOfContent_ListenerState.cpp',
      'opendocument/imp/xp/ODi_Table_ListenerState.cpp',
      'opendocument/imp/xp/ODi_TextContent_ListenerState.cpp',
      'opendocument/imp/xp/ODi_XMLRecorder.cpp',
      'opendocument/imp/xp/ie_imp_OpenDocument.cpp',
      'opendocument/imp/xp/ie_imp_OpenDocument_Sniffer.cpp',
      'opendocument/common/xp/ODc_Crypto.cpp',
      'opendocument/common/xp/ODc_util.cpp',
      'opendocument/common/xp/ie_impexp_OpenDocument.cpp',
      'opendocument/common/xp/crypto/aes256.c',
      'opendocument/common/xp/crypto/blowfish.c',
      'opendocument/common/xp/crypto/gc-pbkdf2-sha1.c',
      'opendocument/common/xp/crypto/hmac-sha1.c',
      'opendocument/common/xp/crypto/memxor.c',
      'opendocument/common/xp/crypto/sha1.c',
      'opendocument/common/xp/crypto/sha256.c',
      'opendocument/exp/xp/ODe_AbiDocListener.cpp',
      'opendocument/exp/xp/ODe_AbiDocListenerImpl.cpp',
      'opendocument/exp/xp/ODe_AutomaticStyles.cpp',
      'opendocument/exp/xp/ODe_AuxiliaryData.cpp',
      'opendocument/exp/xp/ODe_Common.cpp',
      'opendocument/exp/xp/ODe_DefaultStyles.cpp',
      'opendocument/exp/xp/ODe_DocumentData.cpp',
      'opendocument/exp/xp/ODe_FontFaceDecls.cpp',
      'opendocument/exp/xp/ODe_Frame_Listener.cpp',
      'opendocument/exp/xp/ODe_HeadingSearcher_Listener.cpp',
      'opendocument/exp/xp/ODe_ListLevelStyle.cpp',
      'opendocument/exp/xp/ODe_Main_Listener.cpp',
      'opendocument/exp/xp/ODe_ManifestWriter.cpp',
      'opendocument/exp/xp/ODe_MetaDataWriter.cpp',
      'opendocument/exp/xp/ODe_Note_Listener.cpp',
      'opendocument/exp/xp/ODe_PicturesWriter.cpp',
      'opendocument/exp/xp/ODe_RDFWriter.cpp',
      'opendocument/exp/xp/ODe_SettingsWriter.cpp',
      'opendocument/exp/xp/ODe_Style_List.cpp',
      'opendocument/exp/xp/ODe_Style_MasterPage.cpp',
      'opendocument/exp/xp/ODe_Style_PageLayout.cpp',
      'opendocument/exp/xp/ODe_Style_Style.cpp',
      'opendocument/exp/xp/ODe_Styles.cpp',
      'opendocument/exp/xp/ODe_TOC_Listener.cpp',
      'opendocument/exp/xp/ODe_Table_Listener.cpp',
      'opendocument/exp/xp/ODe_Text_Listener.cpp',
      'opendocument/exp/xp/ODe_ThumbnailsWriter.cpp',
      'opendocument/exp/xp/ie_exp_OpenDocument.cpp',
      'opendocument/exp/xp/ie_exp_OpenDocument_Sniffer.cpp',
    ),
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, od_inc],
    cpp_args: od_args,
    dependencies: od_deps,
    install: true,
    install_dir: abiword_pluginsdir,
  )
endif

if 'openxml' in enabled_plugins
  oxml_inc = include_directories(
    'openxml/common/xp',
    'openxml/exp/xp',
    'openxml/imp/xp',
  )
  shared_module('openxml',
    files(
      'openxml/imp/xp/OXMLi_ListenerState.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Comment.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Common.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_DocSettings.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Endnote.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Field.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Footnote.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_HdrFtr.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Image.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_MainDocument.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Math.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Numbering.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Styles.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Table.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Textbox.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Theme.cpp',
      'openxml/imp/xp/OXMLi_ListenerState_Valid.cpp',
      'openxml/imp/xp/OXMLi_VmlStyle.cpp',
      'openxml/imp/xp/OXMLi_DrawingContext.cpp',
      'openxml/imp/xp/OXMLi_Namespace_Common.cpp',
      'openxml/imp/xp/OXMLi_PackageManager.cpp',
      'openxml/imp/xp/OXMLi_StreamListener.cpp',
      'openxml/imp/xp/ie_imp_OpenXML.cpp',
      'openxml/imp/xp/ie_imp_OpenXML_Sniffer.cpp',
      'openxml/common/xp/OXML_AnchorLayout.cpp',
      'openxml/common/xp/OXML_Document.cpp',
      'openxml/common/xp/OXML_Element.cpp',
      'openxml/common/xp/OXML_Element_Bookmark.cpp',
      'openxml/common/xp/OXML_Element_Cell.cpp',
      'openxml/common/xp/OXML_Element_Comment.cpp',
      'openxml/common/xp/OXML_Element_Field.cpp',
      'openxml/common/xp/OXML_Element_Hyperlink.cpp',
      'openxml/common/xp/OXML_Element_Image.cpp',
      'openxml/common/xp/OXML_Element_List.cpp',
      'openxml/common/xp/OXML_Element_Math.cpp',
      'openxml/common/xp/OXML_Element_Paragraph.cpp',
      'openxml/common/xp/OXML_Element_Row.cpp',
      'openxml/common/xp/OXML_Element_Run.cpp',
      'openxml/common/xp/OXML_Element_Table.cpp',
      'openxml/common/xp/OXML_Element_Text.cpp',
      'openxml/common/xp/OXML_Element_TextBox.cpp',
      'openxml/common/xp/OXML_FontManager.cpp',
      'openxml/common/xp/OXML_Image.cpp',
      'openxml/common/xp/OXML_List.cpp',
      'openxml/common/xp/OXML_ObjectWithAttrProp.cpp',
      'openxml/common/xp/OXML_Section.cpp',
      'openxml/common/xp/OXML_Style.cpp',
      'openxml/common/xp/OXML_Theme.cpp',
      'openxml/common/xp/ie_impexp_OpenXML.cpp',
      'openxml/exp/xp/ie_exp_OpenXML.cpp',
      'openxml/exp/xp/ie_exp_OpenXML_Listener.cpp',
      'openxml/exp/xp/ie_exp_OpenXML_Sniffer.cpp',
    ),
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, oxml_inc],
    cpp_args: plugin_cpp_args,
    dependencies: [libabiword_dep],
    install: true,
    install_dir: abiword_pluginsdir,
  )
  install_data(
    'openxml/omml_xslt/mml2omml.xsl',
    'openxml/omml_xslt/omml2mml.xsl',
    install_dir: abiword_datadir / 'omml_xslt',
  )
endif

if 'sdw' in enabled_plugins
  shared_module('sdw',
    files(
      'sdw/xp/docinfo.cpp',
      'sdw/xp/ie_imp_StarOffice.cpp',
      'sdw/xp/ie_imp_StarOffice_encodings.cpp',
      'sdw/xp/sdw_cryptor.cpp',
    ),
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, include_directories('sdw/xp')],
    cpp_args: plugin_cpp_args,
    dependencies: [libabiword_dep],
    install: true,
    install_dir: abiword_pluginsdir,
  )
endif

if 'epub' in enabled_plugins
  epub_srcs = files(
    'epub/imp/xp/ie_imp_EPUB.cpp',
    'epub/imp/xp/ie_imp_EPUB_Sniffer.cpp',
    'epub/common/xp/ie_impexp_EPUB.cpp',
    'epub/dialogs/xp/ap_Dialog_EpubExportOptions.cpp',
    'epub/exp/xp/ie_exp_EPUB.cpp',
    'epub/exp/xp/ie_exp_EPUB_EPUB3Writer.cpp',
    'epub/exp/xp/ie_exp_EPUB_Sniffer.cpp',
  )
  epub_inc_dirs = ['epub/common/xp', 'epub/dialogs/xp', 'epub/exp/xp', 'epub/imp/xp']
  if toolkit == 'gtk'
    epub_srcs += files(
      'epub/dialogs/gtk/ap_UnixDialog_EpubExportOptions.cpp',
    )
    epub_inc_dirs += ['epub/dialogs/gtk']
  elif toolkit == 'win'
    epub_srcs += files(
      'epub/dialogs/win/ap_Win32Dialog_EpubExportOptions.cpp',
    )
    epub_inc_dirs += ['epub/dialogs/win']
  elif toolkit == 'cocoa'
    epub_srcs += files(
      'epub/dialogs/cocoa/ap_CocoaDialog_EpubExportOptions.cpp',
    )
    epub_inc_dirs += ['epub/dialogs/cocoa']
  endif
  shared_module('epub',
    epub_srcs,
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, include_directories(epub_inc_dirs)],
    cpp_args: plugin_cpp_args + cocoa_objcpp_args,
    dependencies: [libabiword_dep],
    install: true,
    install_dir: abiword_pluginsdir,
  )
endif

if 'llm' in enabled_plugins
  curl_dep = dependency('libcurl', required: true)
  libsecret_dep = dependency('libsecret-1', required: false)
  llm_deps = [libabiword_dep, curl_dep]
  llm_args = plugin_cpp_args
  llm_srcs = files(
    'llm/xp/ABI_LLM_Client.cpp',
    'llm/xp/ABI_LLM_Plugin.cpp',
  )
  if toolkit == 'gtk' and libsecret_dep.found()
    llm_deps += libsecret_dep
    llm_args += ['-DHAVE_LIBSECRET=1']
  elif toolkit == 'cocoa'
    llm_srcs += files(
      'llm/xp/ABI_LLM_Cocoa.cpp',
    )
    llm_deps += dependency('appleframeworks', modules: ['Security'])
  endif
  shared_module('llm',
    llm_srcs,
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, include_directories('llm/xp')],
    cpp_args: llm_args + cocoa_objcpp_args,
    dependencies: llm_deps,
    install: true,
    install_dir: abiword_pluginsdir,
  )
  if get_option('tests')
    test_llm_exe = executable('test_llm',
      files('llm/xp/ABI_LLM_Client.cpp', 'llm/xp/t/test_LLM.cpp'),
      include_directories: include_directories('llm/xp', '..'),
      cpp_args: ['-DHAVE_CONFIG_H'],
      dependencies: [curl_dep],
    )
    test('test_llm', test_llm_exe)
  endif
endif

if 'collab' in enabled_plugins
  collab_srcs = files(
    'collab/core/plugin/xp/AbiCollab_Command.cpp',
    'collab/core/plugin/xp/AbiCollab_Plugin.cpp',
    'collab/core/plugin/xp/AbiCollab_Regression.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationAccounts.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationAddAccount.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationAddBuddy.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationEditAccount.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationJoin.cpp',
    'collab/core/dialogs/xp/ap_Dialog_CollaborationShare.cpp',
    'collab/core/sync/xp/Synchronizer.cpp',
    'collab/core/account/xp/AccountEvent.cpp',
    'collab/core/account/xp/AccountHandler.cpp',
    'collab/core/account/xp/BackendPackets.cpp',
    'collab/core/account/xp/Buddy.cpp',
    'collab/core/account/xp/SessionEvent.cpp',
    'collab/core/packet/xp/AbiCollab_Packet.cpp',
    'collab/core/packet/xp/CorePackets.cpp',
    'collab/core/packet/xp/Serialization.cpp',
    'collab/core/session/xp/AbiCollab.cpp',
    'collab/core/session/xp/AbiCollabSessionManager.cpp',
    'collab/core/session/xp/AbiCollab_Export.cpp',
    'collab/core/session/xp/AbiCollab_Import.cpp',
    'collab/core/session/xp/AbiCollab_ImportRuleSet.cpp',
    'collab/core/session/xp/DiskSessionRecorder.cpp',
    'collab/backends/tcp/xp/TCPAccountHandler.cpp',
  )
  collab_inc_dirs = [
    'collab',
    'collab/core',
    'collab/core/account/xp',
    'collab/core/dialogs',
    'collab/core/dialogs/xp',
    'collab/core/packet',
    'collab/core/packet/xp',
    'collab/core/plugin',
    'collab/core/plugin/xp',
    'collab/core/session',
    'collab/core/session/xp',
    'collab/core/sync/xp',
    'collab/backends',
    'collab/backends/tcp/xp',
  ]
  if toolkit == 'gtk'
    collab_srcs += files(
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAccounts.cpp',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAddAccount.cpp',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAddBuddy.cpp',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationEditAccount.cpp',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationJoin.cpp',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationShare.cpp',
      'collab/backends/tcp/unix/TCPUnixAccountHandler.cpp',
    )
    collab_inc_dirs += ['collab/core/dialogs/unix', 'collab/backends/tcp/unix']
    collab_ui_files = [
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAccounts.ui',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAddAccount.ui',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationAddBuddy.ui',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationEditAccount.ui',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationJoin.ui',
      'collab/core/dialogs/unix/ap_UnixDialog_CollaborationShare.ui',
    ]
    if with_gtk4
      python3_collab = find_program('python3')
      foreach ui_file : collab_ui_files
        ui_name = ui_file.split('/')[-1]
        custom_target('gtk4_' + ui_name,
          input: ui_file,
          output: ui_name,
          command: [
            python3_collab,
            meson.project_source_root() / 'tools/gtk4/convert_ui_3to4.py',
            '@INPUT@',
            '@OUTPUT@',
          ],
          depend_files: [meson.project_source_root() / 'tools/gtk4/convert_ui_3to4.py'],
          build_by_default: true,
          install: true,
          install_dir: abiword_uidir,
        )
      endforeach
    else
      install_data(
        collab_ui_files,
        install_dir: abiword_uidir,
      )
    endif
  elif toolkit == 'win'
    collab_srcs += files(
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationAccounts.cpp',
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationAddAccount.cpp',
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationAddBuddy.cpp',
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationEditAccount.cpp',
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationJoin.cpp',
      'collab/core/dialogs/win/ap_Win32Dialog_CollaborationShare.cpp',
      'collab/backends/tcp/win/TCPWin32AccountHandler.cpp',
    )
    collab_inc_dirs += ['collab/core/dialogs/win', 'collab/backends/tcp/win']
  elif toolkit == 'cocoa'
    collab_srcs += files(
      'collab/core/dialogs/cocoa/ap_CocoaDialog_Collaboration.cpp',
      'collab/backends/tcp/cocoa/TCPCocoaAccountHandler.cpp',
    )
    collab_inc_dirs += ['collab/core/dialogs/cocoa', 'collab/backends/tcp/cocoa']
  endif
  collab_deps = [libabiword_dep]
  if toolkit == 'win'
    collab_res = win_mod.compile_resources(
      'collab/core/dialogs/win/ap_Win32Res_CollaborationDialogs.rc',
      include_directories: include_directories('collab/core/dialogs/win', 'collab/core'),
      args: ['-DABICOLLAB_HANDLER_TCP'],
    )
    collab_srcs += [collab_res]
    foreach wlib : ['ws2_32', 'mswsock', 'comdlg32', 'gdi32', 'comctl32']
      collab_deps += cxx.find_library(wlib)
    endforeach
  endif
  shared_module('collab',
    collab_srcs,
    name_prefix: '',
    name_suffix: plugin_suffix,
    include_directories: [root_inc, include_directories(collab_inc_dirs)],
    cpp_args: plugin_cpp_args + cocoa_objcpp_args + ['-DABICOLLAB_HANDLER_TCP'],
    dependencies: collab_deps,
    install: true,
    install_dir: abiword_pluginsdir,
  )
  if get_option('tests')
    test_collab_exe = executable('test_collab',
      files('collab/core/packet/xp/Serialization.cpp', 'collab/core/t/test_Collab.cpp'),
      include_directories: include_directories('collab/core/packet/xp', 'collab/core/account/xp', '../src/af/util/xp'),
      cpp_args: ['-DSERIALIZATION_TEST=1'],
    )
    test('test_collab', test_collab_exe)
  endif
endif

