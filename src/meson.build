# Généré à partir des listes de sources src/*/Makefile.am (build Meson parallèle à Autotools).

gnome = import('gnome')

abi_sidebar_cpp = custom_target('ap_wp_sidebar.cpp',
  input: 'wp/ap/xp/sidebar.png',
  output: 'ap_wp_sidebar.cpp',
  command: [perl, meson.project_source_root() / 'tools/cdump/xp/cdump.pl', '@INPUT@', 'g_pngSidebar'],
  capture: true,
)

empty_conf = configuration_data()
builtin_decls_inc = configure_file(
  output: 'abi-builtin-plugins-decls.inc',
  configuration: empty_conf,
)
builtin_calls_inc = configure_file(
  output: 'abi-builtin-plugins-calls.inc',
  configuration: empty_conf,
)

libabiword_sources = files('wp/main/xp/abi_ver.cpp')
libabiword_sources += [abi_sidebar_cpp]

# --- util (src/af/util/Makefile.am) ---
libabiword_sources += files(
  'af/util/xp/ut_AdobeEncoding.cpp',
  'af/util/xp/ut_base64.cpp',
  'af/util/xp/ut_base64_TestRoutines.cpp',
  'af/util/xp/ut_bijection.cpp',
  'af/util/xp/ut_bytebuf.cpp',
  'af/util/xp/ut_dib.cpp',
  'af/util/xp/ut_color.cpp',
  'af/util/xp/ut_crc32.cpp',
  'af/util/xp/ut_decompress.cpp',
  'af/util/xp/ut_Encoding.cpp',
  'af/util/xp/ut_go_file.cpp',
  'af/util/xp/ut_growbuf.cpp',
  'af/util/xp/ut_hash.cpp',
  'af/util/xp/ut_html.cpp',
  'af/util/xp/ut_iconv.cpp',
  'af/util/xp/ut_idle.cpp',
  'af/util/xp/ut_jpeg.cpp',
  'af/util/xp/ut_Language.cpp',
  'af/util/xp/ut_locale.cpp',
  'af/util/xp/ut_math.cpp',
  'af/util/xp/ut_mbtowc.cpp',
  'af/util/xp/ut_misc.cpp',
  'af/util/xp/ut_mutex.cpp',
  'af/util/xp/ut_OverstrikingChars.cpp',
  'af/util/xp/ut_path.cpp',
  'af/util/xp/ut_png.cpp',
  'af/util/xp/ut_rand.cpp',
  'af/util/xp/ut_Script.cpp',
  'af/util/xp/ut_std_string.cpp',
  'af/util/xp/ut_stringbuf.cpp',
  'af/util/xp/ut_string_class.cpp',
  'af/util/xp/ut_string.cpp',
  'af/util/xp/ut_strptime.c',
  'af/util/xp/ut_svg.cpp',
  'af/util/xp/ut_test.cpp',
  'af/util/xp/ut_timer.cpp',
  'af/util/xp/ut_types.cpp',
  'af/util/xp/ut_unicode.cpp',
  'af/util/xp/ut_units.cpp',
  'af/util/xp/ut_uuid.cpp',
  'af/util/xp/ut_wctomb.cpp',
  'af/util/xp/ut_worker.cpp',
  'af/util/xp/ut_xml.cpp',
  'af/util/xp/ut_xml_libxml2.cpp',
)
if platform == 'unix'
  libabiword_sources += files(
    'af/util/unix/ut_debugmsg.cpp',
    'af/util/unix/ut_files.cpp',
    'af/util/unix/ut_path.cpp',
    'af/util/unix/ut_unixAssert.cpp',
    'af/util/unix/ut_unixIdle.cpp',
    'af/util/unix/ut_unixMisc.cpp',
    'af/util/unix/ut_unixColor.cpp',
    'af/util/unix/ut_unixTimer.cpp',
  )
endif
if platform == 'win'
  libabiword_sources += files(
    'af/util/xp/ut_stack.cpp',
    'af/util/win/ut_debugmsg.cpp',
    'af/util/win/ut_path.cpp',
    'af/util/win/ut_sleep.cpp',
    'af/util/win/ut_Win32Idle.cpp',
    'af/util/win/ut_Win32Locale.cpp',
    'af/util/win/ut_Win32Misc.cpp',
    'af/util/win/ut_Win32OS.cpp',
    'af/util/win/ut_Win32String.cpp',
    'af/util/win/ut_Win32Timer.cpp',
    'af/util/win/ut_Win32Uuid.cpp',
    'af/util/win/ut_Xpm2Bmp.cpp',
    'af/util/win/ut_Win32LocaleString.cpp',
  )
endif

# --- gr (src/af/gr/Makefile.am) ---
libabiword_sources += files(
  'af/gr/xp/gr_Caret.cpp',
  'af/gr/xp/gr_CharWidthsCache.cpp',
  'af/gr/xp/gr_CharWidths.cpp',
  'af/gr/xp/gr_DrawArgs.cpp',
  'af/gr/xp/gr_EmbedManager.cpp',
  'af/gr/xp/gr_Graphics.cpp',
  'af/gr/xp/gr_Image.cpp',
  'af/gr/xp/gr_Painter.cpp',
  'af/gr/xp/gr_RenderInfo.cpp',
  'af/gr/xp/gr_Transform.cpp',
  'af/gr/xp/gr_VectorImage.cpp',
)
if with_cairo
  libabiword_sources += files(
    'af/gr/xp/gr_CairoGraphics.cpp',
    'af/gr/xp/gr_CairoNullGraphics.cpp',
  )
endif
if toolkit == 'gtk'
  libabiword_sources += files(
    'af/gr/gtk/gr_CairoPrintGraphics.cpp',
    'af/gr/gtk/gr_UnixCairoGraphics.cpp',
    'af/gr/gtk/gr_UnixImage.cpp',
    'af/gr/gtk/gr_CairoImage.cpp',
  )
endif
if toolkit == 'cocoa'
  libabiword_sources += files(
    'af/gr/cocoa/gr_CocoaGraphics.cpp',
    'af/gr/cocoa/gr_CocoaFont.cpp',
    'af/gr/cocoa/gr_CocoaImage.cpp',
  )
endif
if toolkit == 'win'
  libabiword_sources += files(
    'af/gr/win/gr_Win32CharWidths.cpp',
    'af/gr/win/gr_Win32Graphics.cpp',
    'af/gr/win/gr_Win32Image.cpp',
    'af/gr/win/gr_Win32USPGraphics.cpp',
  )
endif
if toolkit == 'win' and with_cairo
  libabiword_sources += files(
    'af/gr/win/gr_Win32CairoPrintGraphics.cpp',
  )
endif

# --- ev (src/af/ev/Makefile.am) ---
libabiword_sources += files(
  'af/ev/xp/ev_EditBinding.cpp',
  'af/ev/xp/ev_EditEventMapper.cpp',
  'af/ev/xp/ev_EditMethod.cpp',
  'af/ev/xp/ev_Keyboard.cpp',
  'af/ev/xp/ev_Menu_Actions.cpp',
  'af/ev/xp/ev_Menu.cpp',
  'af/ev/xp/ev_Menu_Labels.cpp',
  'af/ev/xp/ev_Menu_Layouts.cpp',
  'af/ev/xp/ev_Mouse.cpp',
  'af/ev/xp/ev_NamedVirtualKey.cpp',
  'af/ev/xp/ev_Toolbar_Actions.cpp',
  'af/ev/xp/ev_Toolbar_Control.cpp',
  'af/ev/xp/ev_Toolbar.cpp',
  'af/ev/xp/ev_Toolbar_Labels.cpp',
  'af/ev/xp/ev_Toolbar_Layouts.cpp',
)
if toolkit == 'gtk'
  libabiword_sources += files(
    'af/ev/gtk/ev_UnixFontCombo.cpp',
    'af/ev/gtk/ev_UnixKeyboard.cpp',
    'af/ev/gtk/ev_UnixKeysym2ucs.cpp',
    'af/ev/gtk/ev_UnixMenu.cpp',
    'af/ev/gtk/ev_UnixMouse.cpp',
    'af/ev/gtk/ev_UnixToolbar.cpp',
    'af/ev/gtk/ev_UnixToolbar_ViewListener.cpp',
  )
endif
if toolkit == 'cocoa'
  libabiword_sources += files(
    'af/ev/cocoa/ev_CocoaKeyboard.cpp',
    'af/ev/cocoa/ev_CocoaMenu.cpp',
    'af/ev/cocoa/ev_CocoaMouse.cpp',
    'af/ev/cocoa/ev_CocoaToolbar.cpp',
    'af/ev/cocoa/ev_CocoaToolbar_ViewListener.cpp',
  )
endif
if toolkit == 'win'
  libabiword_sources += files(
    'af/ev/win/ev_Win32Keyboard.cpp',
    'af/ev/win/ev_Win32Menu.cpp',
    'af/ev/win/ev_Win32Mouse.cpp',
    'af/ev/win/ev_Win32Toolbar.cpp',
    'af/ev/win/ev_Win32Toolbar_ViewListener.cpp',
  )
endif

# --- xap (src/af/xap/Makefile.am) ---
libabiword_sources += files(
  'af/xap/xp/xad_Document.cpp',
  'af/xap/xp/xap_App.cpp',
  'af/xap/xp/xap_AppImpl.cpp',
  'af/xap/xp/xap_Args.cpp',
  'af/xap/xp/xap_Clipboard.cpp',
  'af/xap/xp/xap_CustomWidget.cpp',
  'af/xap/xp/xap_Dialog.cpp',
  'af/xap/xp/xap_DialogFactory.cpp',
  'af/xap/xp/xap_Dictionary.cpp',
  'af/xap/xp/xap_Dlg_About.cpp',
  'af/xap/xp/xap_Dlg_ClipArt.cpp',
  'af/xap/xp/xap_Dlg_DocComparison.cpp',
  'af/xap/xp/xap_Dlg_Encoding.cpp',
  'af/xap/xp/xap_Dlg_FileOpenSaveAs.cpp',
  'af/xap/xp/xap_Dlg_FontChooser.cpp',
  'af/xap/xp/xap_Dlg_History.cpp',
  'af/xap/xp/xap_Dlg_HTMLOptions.cpp',
  'af/xap/xp/xap_Dlg_Image.cpp',
  'af/xap/xp/xap_Dlg_Insert_Symbol.cpp',
  'af/xap/xp/xap_Dlg_Language.cpp',
  'af/xap/xp/xap_Dlg_ListDocuments.cpp',
  'af/xap/xp/xap_Dlg_MessageBox.cpp',
  'af/xap/xp/xap_Dlg_Password.cpp',
  'af/xap/xp/xap_Dlg_PluginManager.cpp',
  'af/xap/xp/xap_Dlg_Print.cpp',
  'af/xap/xp/xap_Dlg_PrintPreview.cpp',
  'af/xap/xp/xap_Dlg_WindowMore.cpp',
  'af/xap/xp/xap_Dlg_Zoom.cpp',
  'af/xap/xp/xap_Draw_Symbol.cpp',
  'af/xap/xp/xap_EncodingManager.cpp',
  'af/xap/xp/xap_FakeClipboard.cpp',
  'af/xap/xp/xap_FontPreview.cpp',
  'af/xap/xp/xap_Frame.cpp',
  'af/xap/xp/xap_FrameImpl.cpp',
  'af/xap/xp/xap_InputModes.cpp',
  'af/xap/xp/xap_LoadBindings.cpp',
  'af/xap/xp/xap_Log.cpp',
  'af/xap/xp/xap_Module.cpp',
  'af/xap/xp/xap_ModuleManager.cpp',
  'af/xap/xp/xap_Prefs.cpp',
  'af/xap/xp/xap_Preview.cpp',
  'af/xap/xp/xap_Preview_Zoom.cpp',
  'af/xap/xp/xap_Resource.cpp',
  'af/xap/xp/xap_ResourceManager.cpp',
  'af/xap/xp/xap_Scrollbar_ViewListener.cpp',
  'af/xap/xp/xap_Strings.cpp',
  'af/xap/xp/xap_Toolbar_ControlFactory.cpp',
  'af/xap/xp/xap_ViewListener.cpp',
  'af/xap/xp/xav_View.cpp',
)
if get_option('statusbar')
  libabiword_sources += files(
    'af/xap/xp/xap_StatusBar.cpp',
  )
endif
if enchant_dep.found()
  libabiword_sources += files(
    'af/xap/xp/barbarisms.cpp',
    'af/xap/xp/enchant_checker.cpp',
    'af/xap/xp/spell_manager.cpp',
  )
endif
if toolkit == 'gtk'
  libabiword_sources += files(
    'af/xap/gtk/xap_GtkUtils.cpp',
    'af/xap/gtk/xap_GtkComboBoxHelpers.cpp',
    'af/xap/gtk/xap_GtkStyle.cpp',
    'af/xap/gtk/xap_UnixApp.cpp',
    'af/xap/gtk/xap_UnixAppImpl.cpp',
    'af/xap/gtk/xap_UnixClipboard.cpp',
    'af/xap/gtk/xap_UnixCustomWidget.cpp',
    'af/xap/gtk/xap_UnixDialogHelper.cpp',
    'af/xap/gtk/xap_UnixDialog.cpp',
    'af/xap/gtk/xap_UnixDlg_About.cpp',
    'af/xap/gtk/xap_UnixDlg_ClipArt.cpp',
    'af/xap/gtk/xap_UnixDlg_ColorChooser.cpp',
    'af/xap/gtk/xap_UnixDlg_DocComparison.cpp',
    'af/xap/gtk/xap_UnixDlg_Encoding.cpp',
    'af/xap/gtk/xap_UnixDlg_FileOpenSaveAs.cpp',
    'af/xap/gtk/xap_UnixDlg_FontChooser.cpp',
    'af/xap/gtk/xap_UnixDlg_History.cpp',
    'af/xap/gtk/xap_UnixDlg_HTMLOptions.cpp',
    'af/xap/gtk/xap_UnixDlg_Image.cpp',
    'af/xap/gtk/xap_UnixDlg_Insert_Symbol.cpp',
    'af/xap/gtk/xap_UnixDlg_Language.cpp',
    'af/xap/gtk/xap_UnixDlg_ListDocuments.cpp',
    'af/xap/gtk/xap_UnixDlg_MessageBox.cpp',
    'af/xap/gtk/xap_UnixDlg_Password.cpp',
    'af/xap/gtk/xap_UnixDlg_PluginManager.cpp',
    'af/xap/gtk/xap_UnixDlg_Print.cpp',
    'af/xap/gtk/xap_UnixDlg_PrintPreview.cpp',
    'af/xap/gtk/xap_UnixDlg_WindowMore.cpp',
    'af/xap/gtk/xap_UnixDlg_Zoom.cpp',
    'af/xap/gtk/xap_UnixEncodingManager.cpp',
    'af/xap/gtk/xap_UnixFontPreview.cpp',
    'af/xap/gtk/xap_UnixFrameImpl.cpp',
    'af/xap/gtk/xap_UnixModule.cpp',
    'af/xap/gtk/xap_UnixTableWidget.cpp',
    'af/xap/gtk/xap_UnixWidget.cpp',
  )
endif
if toolkit == 'cocoa'
  libabiword_sources += files(
    'af/xap/cocoa/xap_CocoaAbiConversions.cpp',
    'af/xap/cocoa/xap_CocoaAppController.cpp',
    'af/xap/cocoa/xap_CocoaAppImpl.cpp',
    'af/xap/cocoa/xap_CocoaApp.cpp',
    'af/xap/cocoa/xap_CocoaAssert.cpp',
    'af/xap/cocoa/xap_CocoaClipboard.cpp',
    'af/xap/cocoa/xap_CocoaDialog_Utilities.cpp',
    'af/xap/cocoa/xap_CocoaDlg_About.cpp',
    'af/xap/cocoa/xap_CocoaDlg_ClipArt.cpp',
    'af/xap/cocoa/xap_CocoaDlg_DocComparison.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Encoding.cpp',
    'af/xap/cocoa/xap_CocoaDlg_FileOpenSaveAs.cpp',
    'af/xap/cocoa/xap_CocoaDlg_FontChooser.cpp',
    'af/xap/cocoa/xap_CocoaDlg_History.cpp',
    'af/xap/cocoa/xap_CocoaDlg_HTMLOptions.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Image.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Insert_Symbol.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Language.cpp',
    'af/xap/cocoa/xap_CocoaDlg_ListDocuments.cpp',
    'af/xap/cocoa/xap_CocoaDlg_MessageBox.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Password.cpp',
    'af/xap/cocoa/xap_CocoaDlg_PluginManager.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Print.cpp',
    'af/xap/cocoa/xap_CocoaDlg_PrintPreview.cpp',
    'af/xap/cocoa/xap_CocoaDlg_WindowMore.cpp',
    'af/xap/cocoa/xap_CocoaDlg_Zoom.cpp',
    'af/xap/cocoa/xap_CocoaEncodingManager.cpp',
    'af/xap/cocoa/xap_CocoaFrameImpl.cpp',
    'af/xap/cocoa/xap_CocoaFrame.cpp',
    'af/xap/cocoa/xap_CocoaModule.cpp',
    'af/xap/cocoa/xap_Cocoa_NSTableUtils.cpp',
    'af/xap/cocoa/xap_CocoaPlugin.cpp',
    'af/xap/cocoa/xap_Cocoa_ResourceIDs.cpp',
    'af/xap/cocoa/xap_CocoaTextView.cpp',
    'af/xap/cocoa/xap_CocoaTimer.cpp',
    'af/xap/cocoa/xap_CocoaToolbar_Icons.cpp',
    'af/xap/cocoa/xap_CocoaToolbarWindow.cpp',
    'af/xap/cocoa/xap_CocoaToolPalette.cpp',
    'af/xap/cocoa/xap_CocoaToolProvider.cpp',
    'af/xap/cocoa/xap_CocoaWidget.cpp',
    'af/xap/cocoa/xap_CocoaWindow.cpp',
    'af/xap/cocoa/xap_FrameNSWindow.cpp',
    'af/xap/cocoa/xap_GenericListChooser_Controller.cpp',
    'af/xap/cocoa/xap_PrintingDelegate.cpp',
    'af/xap/cocoa/xap_PrintingNSView.cpp',
  )
endif
if toolkit == 'win'
  libabiword_sources += files(
    'af/xap/win/xap_Win32App.cpp',
    'af/xap/win/xap_Win32AppImpl.cpp',
    'af/xap/win/xap_Win32Clipboard.cpp',
    'af/xap/win/xap_Win32DialogBase.cpp',
    'af/xap/win/xap_Win32DialogHelper.cpp',
    'af/xap/win/xap_Win32Dlg_About.cpp',
    'af/xap/win/xap_Win32Dlg_ClipArt.cpp',
    'af/xap/win/xap_Win32Dlg_DocComparison.cpp',
    'af/xap/win/xap_Win32Dlg_Encoding.cpp',
    'af/xap/win/xap_Win32Dlg_FileOpenSaveAs.cpp',
    'af/xap/win/xap_Win32Dlg_FontChooser.cpp',
    'af/xap/win/xap_Win32Dlg_History.cpp',
    'af/xap/win/xap_Win32Dlg_HTMLOptions.cpp',
    'af/xap/win/xap_Win32Dlg_Image.cpp',
    'af/xap/win/xap_Win32Dlg_Insert_Symbol.cpp',
    'af/xap/win/xap_Win32Dlg_Language.cpp',
    'af/xap/win/xap_Win32Dlg_ListDocuments.cpp',
    'af/xap/win/xap_Win32Dlg_MessageBox.cpp',
    'af/xap/win/xap_Win32Dlg_Password.cpp',
    'af/xap/win/xap_Win32Dlg_PluginManager.cpp',
    'af/xap/win/xap_Win32Dlg_Print.cpp',
    'af/xap/win/xap_Win32Dlg_PrintPreview.cpp',
    'af/xap/win/xap_Win32Dlg_WindowMore.cpp',
    'af/xap/win/xap_Win32Dlg_Zoom.cpp',
    'af/xap/win/xap_Win32DragAndDrop.cpp',
    'af/xap/win/xap_Win32EncodingManager.cpp',
    'af/xap/win/xap_Win32FontPreview.cpp',
    'af/xap/win/xap_Win32FrameImpl.cpp',
    'af/xap/win/xap_Win32LabelledSeparator.cpp',
    'af/xap/win/xap_Win32Module.cpp',
    'af/xap/win/xap_Win32PreviewWidget.cpp',
    'af/xap/win/xap_Win32PropertySheet.cpp',
    'af/xap/win/xap_Win32Slurp.cpp',
    'af/xap/win/xap_Win32Toolbar_Icons.cpp',
  )
endif

# --- text (src/text/Makefile.am) ---
libabiword_sources += files(
  'text/fmt/xp/fb_Alignment.cpp',
  'text/fmt/xp/fb_ColumnBreaker.cpp',
  'text/fmt/xp/fb_LineBreaker.cpp',
  'text/fmt/xp/fg_Graphic.cpp',
  'text/fmt/xp/fg_GraphicRaster.cpp',
  'text/fmt/xp/fg_GraphicVector.cpp',
  'text/fmt/xp/fl_AutoLists.cpp',
  'text/fmt/xp/fl_AutoNum.cpp',
  'text/fmt/xp/fl_BlockLayout.cpp',
  'text/fmt/xp/fl_ContainerLayout.cpp',
  'text/fmt/xp/fl_DocLayout.cpp',
  'text/fmt/xp/fl_DocListener.cpp',
  'text/fmt/xp/fl_FootnoteLayout.cpp',
  'text/fmt/xp/fl_FrameLayout.cpp',
  'text/fmt/xp/fl_Layout.cpp',
  'text/fmt/xp/fl_PartOfBlock.cpp',
  'text/fmt/xp/fl_SectionLayout.cpp',
  'text/fmt/xp/fl_SelectionPreserver.cpp',
  'text/fmt/xp/fl_TableLayout.cpp',
  'text/fmt/xp/fl_TestRoutines.cpp',
  'text/fmt/xp/fl_TOCLayout.cpp',
  'text/fmt/xp/fp_AnnotationRun.cpp',
  'text/fmt/xp/fp_RDFAnchorRun.cpp',
  'text/fmt/xp/fp_Column.cpp',
  'text/fmt/xp/fp_ContainerObject.cpp',
  'text/fmt/xp/fp_DirectionMarkerRun.cpp',
  'text/fmt/xp/fp_EmbedRun.cpp',
  'text/fmt/xp/fp_FieldListLabelRun.cpp',
  'text/fmt/xp/fp_FieldTableSumRun.cpp',
  'text/fmt/xp/fp_FieldTOCNum.cpp',
  'text/fmt/xp/fp_FmtMarkRun.cpp',
  'text/fmt/xp/fp_FootnoteContainer.cpp',
  'text/fmt/xp/fp_FrameContainer.cpp',
  'text/fmt/xp/fp_Line.cpp',
  'text/fmt/xp/fp_MathRun.cpp',
  'text/fmt/xp/fp_Page.cpp',
  'text/fmt/xp/fp_PageSize.cpp',
  'text/fmt/xp/fp_Run.cpp',
  'text/fmt/xp/fp_TableContainer.cpp',
  'text/fmt/xp/fp_TestRoutines.cpp',
  'text/fmt/xp/fp_TextRun.cpp',
  'text/fmt/xp/fp_TOCContainer.cpp',
  'text/fmt/xp/fv_Base.cpp',
  'text/fmt/xp/fv_FrameEdit.cpp',
  'text/fmt/xp/fv_InlineImage.cpp',
  'text/fmt/xp/fv_Selection.cpp',
  'text/fmt/xp/fv_SelectionHandles.cpp',
  'text/fmt/xp/fv_View_cmd.cpp',
  'text/fmt/xp/fv_View.cpp',
  'text/fmt/xp/fv_View_protected.cpp',
  'text/fmt/xp/fv_View_TestRoutines.cpp',
  'text/fmt/xp/fv_VisualDragText.cpp',
  'text/fmt/xp/fv_ViewDoubleBuffering.cpp',
  'text/ptbl/xp/fd_Field.cpp',
  'text/ptbl/xp/pd_Document.cpp',
  'text/ptbl/xp/pd_Document_TestRoutines.cpp',
  'text/ptbl/xp/pd_DocumentRDF.cpp',
  'text/ptbl/xp/pd_RDFQuery.cpp',
  'text/ptbl/xp/pd_RDFSupport.cpp',
  'text/ptbl/xp/pd_Iterator.cpp',
  'text/ptbl/xp/pd_Style.cpp',
  'text/ptbl/xp/pf_Frag.cpp',
  'text/ptbl/xp/pf_Frag_FmtMark.cpp',
  'text/ptbl/xp/pf_Fragments.cpp',
  'text/ptbl/xp/pf_Frag_Object.cpp',
  'text/ptbl/xp/pf_Frags_TestRoutines.cpp',
  'text/ptbl/xp/pf_Frag_Strux_Block.cpp',
  'text/ptbl/xp/pf_Frag_Strux.cpp',
  'text/ptbl/xp/pf_Frag_Strux_Section.cpp',
  'text/ptbl/xp/pf_Frag_TestRoutines.cpp',
  'text/ptbl/xp/pf_Frag_Text.cpp',
  'text/ptbl/xp/pl_ListenerCoupleCloser.cpp',
  'text/ptbl/xp/po_Bookmark.cpp',
  'text/ptbl/xp/pp_AttrProp.cpp',
  'text/ptbl/xp/pp_Property.cpp',
  'text/ptbl/xp/pp_PropertyMap.cpp',
  'text/ptbl/xp/pp_Revision.cpp',
  'text/ptbl/xp/pp_TableAttrProp.cpp',
  'text/ptbl/xp/pt_PieceTable.cpp',
  'text/ptbl/xp/pt_PT_Append.cpp',
  'text/ptbl/xp/pt_PT_ChangeObject.cpp',
  'text/ptbl/xp/pt_PT_ChangeSpan.cpp',
  'text/ptbl/xp/pt_PT_ChangeStrux.cpp',
  'text/ptbl/xp/pt_PT_DeleteObject.cpp',
  'text/ptbl/xp/pt_PT_DeleteSpan.cpp',
  'text/ptbl/xp/pt_PT_DeleteStrux.cpp',
  'text/ptbl/xp/pt_PT_FmtMark.cpp',
  'text/ptbl/xp/pt_PT_Glob.cpp',
  'text/ptbl/xp/pt_PT_InsertObject.cpp',
  'text/ptbl/xp/pt_PT_InsertSpan.cpp',
  'text/ptbl/xp/pt_PT_InsertStrux.cpp',
  'text/ptbl/xp/pt_PT_Listener.cpp',
  'text/ptbl/xp/pt_PT_Styles.cpp',
  'text/ptbl/xp/pt_PT_TestRoutines.cpp',
  'text/ptbl/xp/pt_PT_Undo.cpp',
  'text/ptbl/xp/pt_VarSet.cpp',
  'text/ptbl/xp/px_ChangeHistory.cpp',
  'text/ptbl/xp/px_ChangeRecord.cpp',
  'text/ptbl/xp/px_CH_TestRoutines.cpp',
  'text/ptbl/xp/px_CR_DataItem.cpp',
  'text/ptbl/xp/px_CR_DocProp.cpp',
  'text/ptbl/xp/px_CR_FmtMarkChange.cpp',
  'text/ptbl/xp/px_CR_FmtMark.cpp',
  'text/ptbl/xp/px_CR_Glob.cpp',
  'text/ptbl/xp/px_CR_ObjectChange.cpp',
  'text/ptbl/xp/px_CR_Object.cpp',
  'text/ptbl/xp/px_CR_SpanChange.cpp',
  'text/ptbl/xp/px_CR_Span.cpp',
  'text/ptbl/xp/px_CR_StruxChange.cpp',
  'text/ptbl/xp/px_CR_Strux.cpp',
  'text/ptbl/xp/px_CR_Style.cpp',
  'text/ptbl/xp/px_CR_TestRoutines.cpp',
  'text/ptbl/xp/pp_Author.cpp',
)
if enchant_dep.found()
  libabiword_sources += files(
    'text/fmt/xp/fl_Squiggles.cpp',
  )
endif
if toolkit == 'gtk'
  libabiword_sources += files(
    'text/fmt/gtk/fv_UnixFrameEdit.cpp',
    'text/fmt/gtk/fv_UnixInlineImage.cpp',
    'text/fmt/gtk/fv_UnixVisualDrag.cpp',
    'text/fmt/gtk/fv_UnixSelectionHandles.cpp',
    'text/fmt/gtk/gtktexthandle.cpp',
  )
endif

# --- impexp (src/wp/impexp/Makefile.am) ---
libabiword_sources += files(
  'wp/impexp/xp/ie_exp_AbiWord_1.cpp',
  'wp/impexp/xp/ie_exp_AWT.cpp',
  'wp/impexp/xp/ie_exp.cpp',
  'wp/impexp/xp/ie_exp_HTML.cpp',
  'wp/impexp/xp/ie_exp_HTML_DocumentWriter.cpp',
  'wp/impexp/xp/ie_exp_HTML_StyleTree.cpp',
  'wp/impexp/xp/ie_exp_HTML_util.cpp',
  'wp/impexp/xp/ie_exp_HTML_UtilListeners.cpp',
  'wp/impexp/xp/ie_exp_HTML_Listener.cpp',
  'wp/impexp/xp/ie_exp_HTML_NavigationHelper.cpp',
  'wp/impexp/xp/ie_exp_RTF_AttrProp.cpp',
  'wp/impexp/xp/ie_exp_RTF.cpp',
  'wp/impexp/xp/ie_exp_RTF_listenerGetProps.cpp',
  'wp/impexp/xp/ie_exp_RTF_listenerWriteDoc.cpp',
  'wp/impexp/xp/ie_exp_Text.cpp',
  'wp/impexp/xp/ie_exp_XML.cpp',
  'wp/impexp/xp/ie_FileInfo.cpp',
  'wp/impexp/xp/ie_imp_AbiWord_1.cpp',
  'wp/impexp/xp/ie_imp.cpp',
  'wp/impexp/xp/ie_impexp_Register.cpp',
  'wp/impexp/xp/ie_imp_GraphicAsDocument.cpp',
  'wp/impexp/xp/ie_impGraphic.cpp',
  'wp/impexp/xp/ie_impGraphic_PNG.cpp',
  'wp/impexp/xp/ie_impGraphic_SVG.cpp',
  'wp/impexp/xp/ie_impGraphic_Metafile.cpp',
  'wp/impexp/xp/ie_exp_MsWord_97.cpp',
  'wp/impexp/xp/ie_imp_MsWord_97.cpp',
  'wp/impexp/xp/ie_imp_PasteListener.cpp',
  'wp/impexp/xp/ie_imp_RTF.cpp',
  'wp/impexp/xp/ie_imp_RTFObjectsAndPicts.cpp',
  'wp/impexp/xp/ie_imp_RTFParse.cpp',
  'wp/impexp/xp/ie_imp_Text.cpp',
  'wp/impexp/xp/ie_imp_RDF.cpp',
  'wp/impexp/xp/ie_imp_XHTML.cpp',
  'wp/impexp/xp/ie_imp_XML.cpp',
  'wp/impexp/xp/ie_mailmerge.cpp',
  'wp/impexp/xp/ie_math_convert.cpp',
  'wp/impexp/xp/ie_Table.cpp',
  'wp/impexp/xp/ie_TOC.cpp',
  'wp/impexp/xp/ie_exp_DocRangeListener.cpp',
)
if toolkit == 'gtk'
  libabiword_sources += files(
    'wp/impexp/gtk/ie_exp_PDF.cpp',
    'wp/impexp/gtk/ie_impexp_RegisterUnix.cpp',
    'wp/impexp/gtk/ie_impGraphic_GdkPixbuf.cpp',
  )
endif
if toolkit == 'cocoa'
  libabiword_sources += files(
    'wp/impexp/cocoa/ie_impexp_RegisterCocoa.cpp',
    'wp/impexp/cocoa/ie_exp_PDF.cpp',
    'wp/impexp/cocoa/ie_impGraphic_Cocoa.cpp',
  )
endif
if toolkit == 'win'
  libabiword_sources += files(
    'wp/impexp/win/ie_impexp_RegisterWin32.cpp',
    'wp/impexp/win/ie_impGraphic_Win32GDIPlus.cpp',
    'wp/impexp/win/ie_impGraphic_Win32Native.cpp',
  )
endif
if toolkit == 'win' and with_cairo
  libabiword_sources += files(
    'wp/impexp/gtk/ie_exp_PDF.cpp',
  )
endif

# --- ap (src/wp/ap/Makefile.am) ---
libabiword_sources += files(
  'wp/ap/xp/ap_App.cpp',
  'wp/ap/xp/ap_Recovery.cpp',
  'wp/ap/xp/ap_Args.cpp',
  'wp/ap/xp/ap_Convert.cpp',
  'wp/ap/xp/ap_Dialog_Modeless.cpp',
  'wp/ap/xp/ap_Dialog_Modal.cpp',
  'wp/ap/xp/ap_Dialog_Background.cpp',
  'wp/ap/xp/ap_Dialog_Border_Shading.cpp',
  'wp/ap/xp/ap_Dialog_Break.cpp',
  'wp/ap/xp/ap_Dialog_Columns.cpp',
  'wp/ap/xp/ap_Dialog_Field.cpp',
  'wp/ap/xp/ap_Dialog_FormatFootnotes.cpp',
  'wp/ap/xp/ap_Dialog_FormatFrame.cpp',
  'wp/ap/xp/ap_Dialog_FormatTable.cpp',
  'wp/ap/xp/ap_Dialog_FormatTOC.cpp',
  'wp/ap/xp/ap_Dialog_Goto.cpp',
  'wp/ap/xp/ap_Dialog_HdrFtr.cpp',
  'wp/ap/xp/ap_Dialog_GetStringCommon.cpp',
  'wp/ap/xp/ap_Dialog_InsertBookmark.cpp',
  'wp/ap/xp/ap_Dialog_InsertXMLID.cpp',
  'wp/ap/xp/ap_Dialog_Insert_DateTime.cpp',
  'wp/ap/xp/ap_Dialog_InsertHyperlink.cpp',
  'wp/ap/xp/ap_Dialog_InsertTable.cpp',
  'wp/ap/xp/ap_Dialog_Latex.cpp',
  'wp/ap/xp/ap_Dialog_ListRevisions.cpp',
  'wp/ap/xp/ap_Dialog_Lists.cpp',
  'wp/ap/xp/ap_Dialog_MailMerge.cpp',
  'wp/ap/xp/ap_Dialog_MarkRevisions.cpp',
  'wp/ap/xp/ap_Dialog_MergeCells.cpp',
  'wp/ap/xp/ap_Dialog_New.cpp',
  'wp/ap/xp/ap_Dialog_Options.cpp',
  'wp/ap/xp/ap_Dialog_PageNumbers.cpp',
  'wp/ap/xp/ap_Dialog_PageSetup.cpp',
  'wp/ap/xp/ap_Dialog_Paragraph.cpp',
  'wp/ap/xp/ap_Dialog_Replace.cpp',
  'wp/ap/xp/ap_Dialog_SplitCells.cpp',
  'wp/ap/xp/ap_Dialog_Styles.cpp',
  'wp/ap/xp/ap_Dialog_Stylist.cpp',
  'wp/ap/xp/ap_Dialog_Tab.cpp',
  'wp/ap/xp/ap_Dialog_ToggleCase.cpp',
  'wp/ap/xp/ap_Dialog_WordCount.cpp',
  'wp/ap/xp/ap_Dialog_RDFQuery.cpp',
  'wp/ap/xp/ap_Dialog_RDFEditor.cpp',
  'wp/ap/xp/ap_EditMethods.cpp',
  'wp/ap/xp/ap_FontMenu.cpp',
  'wp/ap/xp/ap_Frame.cpp',
  'wp/ap/xp/ap_FrameData.cpp',
  'wp/ap/xp/ap_LB_DeadAbovedot.cpp',
  'wp/ap/xp/ap_LB_DeadAcute.cpp',
  'wp/ap/xp/ap_LB_DeadBreve.cpp',
  'wp/ap/xp/ap_LB_DeadCaron.cpp',
  'wp/ap/xp/ap_LB_DeadCedilla.cpp',
  'wp/ap/xp/ap_LB_DeadCircumflex.cpp',
  'wp/ap/xp/ap_LB_DeadDiaeresis.cpp',
  'wp/ap/xp/ap_LB_DeadDoubleacute.cpp',
  'wp/ap/xp/ap_LB_DeadGrave.cpp',
  'wp/ap/xp/ap_LB_DeadMacron.cpp',
  'wp/ap/xp/ap_LB_DeadOgonek.cpp',
  'wp/ap/xp/ap_LB_DeadTilde.cpp',
  'wp/ap/xp/ap_LB_Default.cpp',
  'wp/ap/xp/ap_LeftRuler.cpp',
  'wp/ap/xp/ap_LoadBindings.cpp',
  'wp/ap/xp/ap_Menu_ActionSet.cpp',
  'wp/ap/xp/ap_Menu_Functions.cpp',
  'wp/ap/xp/ap_Menu_Layouts.cpp',
  'wp/ap/xp/ap_Prefs.cpp',
  'wp/ap/xp/ap_Preview_Abi.cpp',
  'wp/ap/xp/ap_Preview_Annotation.cpp',
  'wp/ap/xp/ap_Preview_Paragraph.cpp',
  'wp/ap/xp/ap_Ruler.cpp',
  'wp/ap/xp/ap_Strings.cpp',
  'wp/ap/xp/ap_Toolbar_ActionSet.cpp',
  'wp/ap/xp/ap_Toolbar_Functions.cpp',
  'wp/ap/xp/ap_Toolbar_Icons.cpp',
  'wp/ap/xp/ap_Toolbar_LabelSet.cpp',
  'wp/ap/xp/ap_Toolbar_Layouts.cpp',
  'wp/ap/xp/ap_TopRuler.cpp',
  'wp/ap/xp/ap_RDFContact.cpp',
  'wp/ap/xp/ap_RDFEvent.cpp',
  'wp/ap/xp/ap_RDFLocation.cpp',
)
if enchant_dep.found()
  libabiword_sources += files(
    'wp/ap/xp/ap_Dialog_Spell.cpp',
  )
endif
if get_option('statusbar')
  libabiword_sources += files(
    'wp/ap/xp/ap_StatusBar.cpp',
  )
endif
if toolkit == 'gtk'
  libabiword_sources += files(
    'wp/ap/gtk/GTKCommon.cpp',
    'wp/ap/gtk/ap_DocView.cpp',
    'wp/ap/gtk/ap_UnixApp.cpp',
    'wp/ap/gtk/ap_UnixAppImpl.cpp',
    'wp/ap/gtk/ap_UnixClipboard.cpp',
    'wp/ap/gtk/ap_UnixDialog_Annotation.cpp',
    'wp/ap/gtk/ap_UnixDialog_Background.cpp',
    'wp/ap/gtk/ap_UnixDialog_Border_Shading.cpp',
    'wp/ap/gtk/ap_UnixDialog_Break.cpp',
    'wp/ap/gtk/ap_UnixDialog_Columns.cpp',
    'wp/ap/gtk/ap_UnixDialogFactory.cpp',
    'wp/ap/gtk/ap_UnixDialog_Field.cpp',
    'wp/ap/gtk/ap_UnixDialog_FormatFootnotes.cpp',
    'wp/ap/gtk/ap_UnixDialog_FormatFrame.cpp',
    'wp/ap/gtk/ap_UnixDialog_FormatTable.cpp',
    'wp/ap/gtk/ap_UnixDialog_FormatTOC.cpp',
    'wp/ap/gtk/ap_UnixDialog_Goto.cpp',
    'wp/ap/gtk/ap_UnixDialog_HdrFtr.cpp',
    'wp/ap/gtk/ap_UnixDialog_InsertBookmark.cpp',
    'wp/ap/gtk/ap_UnixDialog_InsertXMLID.cpp',
    'wp/ap/gtk/ap_UnixDialog_Insert_DateTime.cpp',
    'wp/ap/gtk/ap_UnixDialog_InsertHyperlink.cpp',
    'wp/ap/gtk/ap_UnixDialog_InsertTable.cpp',
    'wp/ap/gtk/ap_UnixDialog_Latex.cpp',
    'wp/ap/gtk/ap_UnixDialog_ListRevisions.cpp',
    'wp/ap/gtk/ap_UnixDialog_Lists.cpp',
    'wp/ap/gtk/ap_UnixDialog_MailMerge.cpp',
    'wp/ap/gtk/ap_UnixDialog_MarkRevisions.cpp',
    'wp/ap/gtk/ap_UnixDialog_MergeCells.cpp',
    'wp/ap/gtk/ap_UnixDialog_MetaData.cpp',
    'wp/ap/gtk/ap_UnixDialog_New.cpp',
    'wp/ap/gtk/ap_UnixDialog_Options.cpp',
    'wp/ap/gtk/ap_UnixDialog_PageNumbers.cpp',
    'wp/ap/gtk/ap_UnixDialog_PageSetup.cpp',
    'wp/ap/gtk/ap_UnixDialog_Paragraph.cpp',
    'wp/ap/gtk/ap_UnixDialog_Replace.cpp',
    'wp/ap/gtk/ap_UnixDialog_SplitCells.cpp',
    'wp/ap/gtk/ap_UnixDialog_Styles.cpp',
    'wp/ap/gtk/ap_UnixDialog_Stylist.cpp',
    'wp/ap/gtk/ap_UnixDialog_Tab.cpp',
    'wp/ap/gtk/ap_UnixDialog_ToggleCase.cpp',
    'wp/ap/gtk/ap_UnixDialog_WordCount.cpp',
    'wp/ap/gtk/ap_UnixDialog_RDFQuery.cpp',
    'wp/ap/gtk/ap_UnixDialog_RDFEditor.cpp',
    'wp/ap/gtk/ap_UnixFrame.cpp',
    'wp/ap/gtk/ap_UnixFrameImpl.cpp',
    'wp/ap/gtk/ap_UnixLeftRuler.cpp',
    'wp/ap/gtk/ap_UnixPrefs.cpp',
    'wp/ap/gtk/ap_UnixPreview_Annotation.cpp',
    'wp/ap/gtk/ap_UnixRuler.cpp',
    'wp/ap/gtk/ap_UnixStockIcons.cpp',
    'wp/ap/gtk/ap_Unix_TB_CFactory.cpp',
    'wp/ap/gtk/ap_UnixToolbar_FontCombo.cpp',
    'wp/ap/gtk/ap_UnixToolbar_SizeCombo.cpp',
    'wp/ap/gtk/ap_UnixToolbar_StyleCombo.cpp',
    'wp/ap/gtk/ap_UnixToolbar_ZoomCombo.cpp',
    'wp/ap/gtk/ap_UnixTopRuler.cpp',
    'wp/ap/gtk/ap_UnixViewListener.cpp',
    'wp/ap/gtk/ap_RDFContactGTK.cpp',
    'wp/ap/gtk/ap_RDFEventGTK.cpp',
    'wp/ap/gtk/ap_RDFLocationGTK.cpp',
    'wp/ap/gtk/ap_RDFSemanticItemFactoryGTK.cpp',
    'wp/ap/gtk/ap_RDFSemanticItemGTKInjected.cpp',
    'wp/ap/gtk/abiwidget.cpp',
  )
endif
if toolkit == 'gtk' and enchant_dep.found()
  libabiword_sources += files(
    'wp/ap/gtk/ap_UnixDialog_Spell.cpp',
  )
endif
if toolkit == 'gtk' and get_option('statusbar')
  libabiword_sources += files(
    'wp/ap/gtk/ap_UnixStatusBar.cpp',
  )
endif
if toolkit == 'cocoa'
  libabiword_sources += files(
    'wp/ap/cocoa/ap_CocoaAppImpl.cpp',
    'wp/ap/cocoa/ap_CocoaApp.cpp',
    'wp/ap/cocoa/ap_CocoaClipboard.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Annotation.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Background.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Border_Shading.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Break.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Columns.cpp',
    'wp/ap/cocoa/ap_CocoaDialogFactory.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Field.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_FormatFootnotes.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_FormatFrame.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_FormatTable.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_FormatTOC.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Goto.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_HdrFtr.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_InsertBookmark.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Insert_DateTime.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_InsertHyperlink.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_InsertXMLID.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_InsertTable.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Latex.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_ListRevisions.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Lists.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_MailMerge.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_MarkRevisions.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_MergeCells.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_MetaData.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_New.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Options.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_PageNumbers.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_PageSetup.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Paragraph.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Replace.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_RDFEditor.cpp',
    'wp/ap/cocoa/ap_CocoaRDFSemanticItem.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_RDFQuery.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_SplitCells.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Styles.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Stylist.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_Tab.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_ToggleCase.cpp',
    'wp/ap/cocoa/ap_CocoaDialog_WordCount.cpp',
    'wp/ap/cocoa/ap_CocoaFrameImpl.cpp',
    'wp/ap/cocoa/ap_CocoaFrame.cpp',
    'wp/ap/cocoa/ap_CocoaLeftRuler.cpp',
    'wp/ap/cocoa/ap_CocoaPlugin.cpp',
    'wp/ap/cocoa/ap_CocoaPrefs.cpp',
    'wp/ap/cocoa/ap_CocoaPreview_Annotation.cpp',
    'wp/ap/cocoa/ap_Cocoa_ResourceIDs.cpp',
    'wp/ap/cocoa/ap_CocoaStatusBar.cpp',
    'wp/ap/cocoa/ap_Cocoa_TB_CFactory.cpp',
    'wp/ap/cocoa/ap_CocoaToolbar_FontCombo.cpp',
    'wp/ap/cocoa/ap_CocoaToolbar_SizeCombo.cpp',
    'wp/ap/cocoa/ap_CocoaToolbar_StyleCombo.cpp',
    'wp/ap/cocoa/ap_CocoaToolbar_ZoomCombo.cpp',
    'wp/ap/cocoa/ap_CocoaTool.cpp',
    'wp/ap/cocoa/ap_CocoaTopRuler.cpp',
    'wp/ap/cocoa/ap_CocoaViewListener.cpp',
    'wp/ap/cocoa/ap_PrintingDelegate.cpp',
  )
endif
if toolkit == 'cocoa' and enchant_dep.found()
  libabiword_sources += files(
    'wp/ap/cocoa/ap_CocoaDialog_Spell.cpp',
  )
endif
if toolkit == 'win'
  libabiword_sources += files(
    'wp/ap/win/ap_Win32App.cpp',
    'wp/ap/win/ap_Win32AppImpl.cpp',
    'wp/ap/win/ap_Win32Clipboard.cpp',
    'wp/ap/win/ap_Win32Dialog_Annotation.cpp',
    'wp/ap/win/ap_Win32Dialog_Background.cpp',
    'wp/ap/win/ap_Win32Dialog_Border_Shading.cpp',
    'wp/ap/win/ap_Win32Dialog_Break.cpp',
    'wp/ap/win/ap_Win32Dialog_Columns.cpp',
    'wp/ap/win/ap_Win32DialogFactory.cpp',
    'wp/ap/win/ap_Win32Dialog_Field.cpp',
    'wp/ap/win/ap_Win32Dialog_FormatFootnotes.cpp',
    'wp/ap/win/ap_Win32Dialog_FormatFrame.cpp',
    'wp/ap/win/ap_Win32Dialog_FormatTable.cpp',
    'wp/ap/win/ap_Win32Dialog_FormatTOC.cpp',
    'wp/ap/win/ap_Win32Dialog_Goto.cpp',
    'wp/ap/win/ap_Win32Dialog_HdrFtr.cpp',
    'wp/ap/win/ap_Win32Dialog_InsertBookmark.cpp',
    'wp/ap/win/ap_Win32Dialog_InsertXMLID.cpp',
    'wp/ap/win/ap_Win32Dialog_Insert_DateTime.cpp',
    'wp/ap/win/ap_Win32Dialog_InsertHyperlink.cpp',
    'wp/ap/win/ap_Win32Dialog_InsertTable.cpp',
    'wp/ap/win/ap_Win32Dialog_Latex.cpp',
    'wp/ap/win/ap_Win32Dialog_ListRevisions.cpp',
    'wp/ap/win/ap_Win32Dialog_Lists.cpp',
    'wp/ap/win/ap_Win32Dialog_MailMerge.cpp',
    'wp/ap/win/ap_Win32Dialog_MarkRevisions.cpp',
    'wp/ap/win/ap_Win32Dialog_MergeCells.cpp',
    'wp/ap/win/ap_Win32Dialog_MetaData.cpp',
    'wp/ap/win/ap_Win32Dialog_New.cpp',
    'wp/ap/win/ap_Win32Dialog_Options.cpp',
    'wp/ap/win/ap_Win32Dialog_RDFEditor.cpp',
    'wp/ap/win/ap_Win32Dialog_RDFQuery.cpp',
    'wp/ap/win/ap_Win32RDFSemanticItem.cpp',
    'wp/ap/win/ap_Win32Dialog_PageNumbers.cpp',
    'wp/ap/win/ap_Win32Dialog_PageSetup.cpp',
    'wp/ap/win/ap_Win32Dialog_Paragraph.cpp',
    'wp/ap/win/ap_Win32Dialog_Replace.cpp',
    'wp/ap/win/ap_Win32Dialog_Spell.cpp',
    'wp/ap/win/ap_Win32Dialog_SplitCells.cpp',
    'wp/ap/win/ap_Win32Dialog_Styles.cpp',
    'wp/ap/win/ap_Win32Dialog_Stylist.cpp',
    'wp/ap/win/ap_Win32Dialog_Tab.cpp',
    'wp/ap/win/ap_Win32Dialog_ToggleCase.cpp',
    'wp/ap/win/ap_Win32Dialog_WordCount.cpp',
    'wp/ap/win/ap_Win32Frame.cpp',
    'wp/ap/win/ap_Win32FrameImpl.cpp',
    'wp/ap/win/ap_Win32LeftRuler.cpp',
    'wp/ap/win/ap_Win32Prefs.cpp',
    'wp/ap/win/ap_Win32Preview_Annotation.cpp',
    'wp/ap/win/ap_Win32StatusBar.cpp',
    'wp/ap/win/ap_Win32_TB_CFactory.cpp',
    'wp/ap/win/ap_Win32Toolbar_FontCombo.cpp',
    'wp/ap/win/ap_Win32Toolbar_SizeCombo.cpp',
    'wp/ap/win/ap_Win32Toolbar_StyleCombo.cpp',
    'wp/ap/win/ap_Win32Toolbar_ZoomCombo.cpp',
    'wp/ap/win/ap_Win32TopRuler.cpp',
  )
endif

# --- plugins_stub (src/plugins/Makefile.am) ---
libabiword_sources += files(
  'plugins/abi-builtin-plugins.cpp',
)

abiword_exe_sources = []
abiword_exe_link_args = []
abiword_exe_subsystem = 'console'
if toolkit == 'gtk'
  if with_gtk4
    python3 = find_program('python3')
    abi_gtk4_resources_xml = custom_target('resources-gtk4.xml',
      input: 'wp/main/gtk/resources.xml',
      output: 'resources-gtk4.xml',
      command: [
        python3,
        meson.project_source_root() / 'tools/gtk4/convert_ui_3to4.py',
        '--gresource', '@INPUT@',
        '--src-root', meson.current_source_dir(),
        '--out-dir', meson.current_build_dir() / 'gtk4-ui',
        '--out-xml', '@OUTPUT@',
      ],
      depend_files: [meson.project_source_root() / 'tools/gtk4/convert_ui_3to4.py'],
    )
    abi_resources = gnome.compile_resources(
      'abi-resources',
      abi_gtk4_resources_xml,
      source_dir: [meson.current_build_dir() / 'gtk4-ui', meson.current_source_dir()],
      c_name: 'abi',
    )
  else
    abi_resources = gnome.compile_resources(
      'abi-resources',
      'wp/main/gtk/resources.xml',
      source_dir: '.',
      c_name: 'abi',
    )
  endif
  libabiword_sources += [abi_resources, files('wp/main/gtk/libabiword.cpp')]
  main_src = files('wp/main/gtk/UnixMain.cpp')
elif toolkit == 'win'
  win_mod = import('windows')
  win_rc_inc = include_directories('af/xap/win', 'af/util/win', 'wp/ap/win')
  win_res = win_mod.compile_resources(
    'wp/main/win/Win32Main.rc',
    include_directories: win_rc_inc,
  )
  win_manifest = win_mod.compile_resources(
    'wp/main/win/Win32Manifest.rc',
    include_directories: win_rc_inc,
  )
  win_exe_icon = win_mod.compile_resources(
    'wp/main/win/Win32ExeIcon.rc',
    include_directories: win_rc_inc,
  )
  libabiword_sources += [win_res]
  main_src = files('wp/main/win/Win32Main.cpp')
  abiword_exe_sources += [win_manifest, win_exe_icon]
  abiword_exe_link_args += ['-municode']
  abiword_exe_subsystem = 'windows'
elif toolkit == 'cocoa'
  main_src = files('wp/main/cocoa/CocoaMain.cpp')
endif

libabiword_cpp_args = common_cpp_args
exe_cpp_args = libabiword_cpp_args
if toolkit == 'cocoa'
  libabiword_cpp_args += ['-x', 'objective-c++', '-fobjc-arc']
  exe_cpp_args = libabiword_cpp_args
elif toolkit == 'win'
  exe_cpp_args += ['-DABI_DLL']
endif

lib_install_dir = get_option('libdir')
exe_name = 'abiword'
exe_install_dir = get_option('bindir')
if toolkit == 'cocoa'
  lib_install_dir = abiword_libdir
  exe_name = 'AbiWord'
  exe_install_dir = '/AbiWord.app/Contents/MacOS'
endif

libabiword = shared_library(
  'abiword-' + abi_series,
  libabiword_sources,
  include_directories: root_inc,
  cpp_args: libabiword_cpp_args,
  c_args: common_c_args,
  dependencies: core_deps + [wv_dep],
  install: true,
  install_dir: lib_install_dir,
)

libabiword_dep = declare_dependency(
  link_with: libabiword,
  include_directories: root_inc,
  dependencies: core_deps,
  compile_args: common_c_args,
)

abiword_exe = executable(
  exe_name,
  [main_src, abiword_exe_sources],
  dependencies: [libabiword_dep],
  cpp_args: exe_cpp_args,
  link_args: abiword_exe_link_args,
  win_subsystem: abiword_exe_subsystem,
  install: true,
  install_dir: exe_install_dir,
)

if get_option('tests')
  if toolkit == 'win'
    libabiword_test = shared_library(
      'abiword-' + abi_series + '-test',
      files('af/tf/xp/tf_test.cpp'),
      include_directories: root_inc,
      cpp_args: common_cpp_args + ['-DTF_TEST_BUILD'],
      dependencies: core_deps,
    )
  else
    libabiword_test = static_library(
      'abiword-' + abi_series + '-test',
      files('af/tf/xp/tf_test.cpp'),
      include_directories: root_inc,
      cpp_args: common_cpp_args + ['-DTF_TEST_BUILD'],
      dependencies: core_deps,
    )
  endif

  if toolkit == 'gtk'
    test_main_src = files('wp/test/unix/test_main.cpp')
  elif toolkit == 'win'
    test_main_src = files('wp/test/win/test_main.cpp')
  else
    test_main_src = files('wp/test/cocoa/test_main.cpp')
  endif

  abiword_test_exe = executable(
    'AbiWord-test',
    test_main_src,
    link_with: [libabiword, libabiword_test],
    include_directories: root_inc,
    cpp_args: exe_cpp_args,
    dependencies: core_deps,
  )

  test('AbiWord-test', abiword_test_exe,
    env: {
      'ABI_TEST_SRC_DIR': meson.project_source_root(),
      'ABI_TEST_PLUGIN_DIR': meson.project_build_root() / 'plugins',
    },
    timeout: 180,
  )

  if with_gtk4
    abiword_ui_smoke_exe = executable(
      'abiword-ui-smoke',
      files('wp/test/unix/ui_smoke_gtk4.cpp'),
      link_with: [libabiword],
      include_directories: root_inc,
      cpp_args: exe_cpp_args,
      dependencies: core_deps,
    )
  endif
endif

if get_option('fuzz') and toolkit == 'gtk'
  executable(
    'abiword-fuzz',
    files('wp/test/fuzz/fuzz_import.cpp'),
    link_with: [libabiword],
    include_directories: root_inc,
    cpp_args: libabiword_cpp_args,
    link_args: ['-fsanitize=fuzzer'],
    dependencies: core_deps,
  )
endif

# Le bundle Cocoa reprend l'installation Autotools : exécutable dans
# Contents/MacOS, bibliothèque dans Frameworks, nibs à plat dans Resources.
if toolkit == 'cocoa'
  plist_conf = configuration_data()
  plist_conf.set('VERSION', abi_version)
  configure_file(
    input: 'wp/main/cocoa/bundle/Info.plist.in',
    output: 'Info.plist',
    configuration: plist_conf,
    install: true,
    install_dir: '/AbiWord.app/Contents',
  )
  install_data(
    'wp/main/cocoa/bundle/PkgInfo',
    install_dir: '/AbiWord.app/Contents',
  )
  install_subdir('wp/main/cocoa/bundle/en.lproj', install_dir: abiword_datadir)
  install_subdir('wp/main/cocoa/bundle/fr.lproj', install_dir: abiword_datadir)
  install_subdir('wp/ap/xp/ToolbarIcons', install_dir: abiword_datadir)

  find_prog = find_program('find')
  bundle_icons = run_command(
    find_prog,
    meson.current_source_dir() / 'wp/main/cocoa/bundle',
    '-maxdepth', '1', '-type', 'f',
    '(', '-name', '*.icns', '-o', '-name', '*.png', '-o', '-name', '*.tif', ')',
    check: true,
  ).stdout().strip().split('\n')
  install_data(bundle_icons, install_dir: abiword_datadir)

  nibs = run_command(
    find_prog,
    meson.current_source_dir() / 'wp',
    meson.current_source_dir() / 'af',
    '-type', 'd', '-name', '*.nib',
    check: true,
  ).stdout().strip().split('\n')
  foreach nib : nibs
    if nib != ''
      install_subdir(nib, install_dir: abiword_datadir)
    endif
  endforeach
endif

