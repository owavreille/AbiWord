/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t -*- */

/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2009-2026 Hubert Figuière
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301 USA.
 */

/*
 * Port to Maemo Development Platform
 * Author: INdT - Renato Araujo <renato.filho@indt.org.br>
 */


#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtk/gtk.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ut_string.h"
#include "ut_assert.h"
#include "xap_UnixDialogHelper.h"
#include "xap_GtkComboBoxHelpers.h"
#include "xap_Dialog_Id.h"
#include "xap_Dlg_MessageBox.h"
#include "xap_UnixDlg_FileOpenSaveAs.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"
#include "xap_Strings.h"
#include "xap_Prefs.h"
#include "ut_debugmsg.h"
#include "ut_string_class.h"
#include "ut_path.h"
#include "ut_png.h"
#include "ut_svg.h"
#include "ut_misc.h"
#include "fg_Graphic.h"
#include "fg_GraphicRaster.h"
#include "ie_impGraphic.h"

#include "gr_UnixImage.h"
#include "gr_Painter.h"
#include "gr_UnixCairoGraphics.h"
#include "ut_bytebuf.h"

#include <sys/stat.h>

#include "../../../wp/impexp/xp/ie_types.h"
#include "../../../wp/impexp/xp/ie_imp.h"
#include "../../../wp/impexp/xp/ie_exp.h"
#include "../../../wp/impexp/xp/ie_impGraphic.h"

#define PREVIEW_WIDTH  100
#define PREVIEW_HEIGHT 100



/*****************************************************************/
XAP_Dialog * XAP_UnixDialog_FileOpenSaveAs::static_constructor(XAP_DialogFactory * pFactory,
															 XAP_Dialog_Id id)
{
	XAP_UnixDialog_FileOpenSaveAs * p = new XAP_UnixDialog_FileOpenSaveAs(pFactory,id);
	return p;
}

XAP_UnixDialog_FileOpenSaveAs::XAP_UnixDialog_FileOpenSaveAs(XAP_DialogFactory * pDlgFactory,
														   XAP_Dialog_Id id)
#if GTK_CHECK_VERSION(4, 10, 0)
  : XAP_Dialog_FileOpenSaveAs(pDlgFactory,id), m_preview(nullptr), m_bSave(true)
#else
  : XAP_Dialog_FileOpenSaveAs(pDlgFactory,id), m_FC(nullptr), m_preview(nullptr), m_bSave(true)
#endif
{
}

XAP_UnixDialog_FileOpenSaveAs::~XAP_UnixDialog_FileOpenSaveAs(void)
{
}

/*****************************************************************/

#if !GTK_CHECK_VERSION(4, 10, 0)
static void s_dialog_response(GtkWidget * /* widget */,
						gint answer,
						XAP_Dialog_FileOpenSaveAs::tAnswer * ptr)
{
	switch (answer)
	{
		case GTK_RESPONSE_CANCEL:
		case GTK_RESPONSE_ACCEPT:
		case GTK_RESPONSE_OK:
			if (answer == GTK_RESPONSE_CANCEL)
				*ptr = XAP_Dialog_FileOpenSaveAs::a_CANCEL;
			else
				*ptr = XAP_Dialog_FileOpenSaveAs::a_OK;
			break;
		default:
			// do nothing
			break;
	}
}

static void dialog_response(GtkWidget *widget,
							gint answer,
							XAP_Dialog_FileOpenSaveAs::tAnswer * ptr) {
	s_dialog_response(widget, answer, ptr);
}

#if GTK_CHECK_VERSION(4, 0, 0)
static gchar * s_fc_get_uri(GtkFileChooser * fc)
{
	GFile * file = gtk_file_chooser_get_file(fc);
	gchar * uri = file ? g_file_get_uri(file) : nullptr;
	g_clear_object(&file);
	return uri;
}

static gchar * s_fc_get_filename(GtkFileChooser * fc)
{
	GFile * file = gtk_file_chooser_get_file(fc);
	gchar * path = file ? g_file_get_path(file) : nullptr;
	g_clear_object(&file);
	return path;
}

static void s_fc_set_uri(GtkFileChooser * fc, const char * uri)
{
	if (!uri)
		return;
	GFile * file = g_file_new_for_uri(uri);
	if (file) {
		gtk_file_chooser_set_file(fc, file, nullptr);
		g_object_unref(file);
	}
}

static void s_fc_set_current_folder_uri(GtkFileChooser * fc, const char * uri)
{
	if (!uri)
		return;
	GFile * file = g_file_new_for_uri(uri);
	if (file) {
		gtk_file_chooser_set_current_folder(fc, file, nullptr);
		g_object_unref(file);
	}
}

static gboolean s_close_request_cb(GtkWindow * /*win*/, gpointer data)
{
	XAP_UnixDialog_FileOpenSaveAs *dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *>(data);
	dlg->onDeleteCancel();
	return FALSE;
}

static gboolean fsel_key_pressed_cb(GtkEventControllerKey * ctrl,
                                    guint keyval,
                                    guint /*keycode*/,
                                    GdkModifierType /*state*/,
                                    XAP_Dialog_FileOpenSaveAs::tAnswer * answer)
{
	if (keyval == GDK_KEY_Escape) {
		GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
		s_dialog_response(widget, GTK_RESPONSE_CANCEL, answer);
		return TRUE;
	}
	return FALSE;
}
#else
static gchar * s_fc_get_uri(GtkFileChooser * fc)
{
	return gtk_file_chooser_get_uri(fc);
}

static gchar * s_fc_get_filename(GtkFileChooser * fc)
{
	return gtk_file_chooser_get_filename(fc);
}

static void s_fc_set_uri(GtkFileChooser * fc, const char * uri)
{
	gtk_file_chooser_set_uri(fc, uri);
}

static void s_fc_set_current_folder_uri(GtkFileChooser * fc, const char * uri)
{
	gtk_file_chooser_set_current_folder_uri(fc, uri);
}

static void s_delete_clicked(GtkWidget 	* /*widget*/, 
							 GdkEvent 	* /*event*/, 
							 gpointer 	 data)
{
	XAP_UnixDialog_FileOpenSaveAs *dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *>(data);
	dlg->onDeleteCancel();
}

static gint s_preview_draw(GtkWidget * /* widget */,
			      cairo_t * /* cr */,
			      gpointer ptr)
{
	XAP_UnixDialog_FileOpenSaveAs * dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *> (ptr);
	UT_ASSERT(dlg);
	if (dlg) {
		dlg->previewPicture();
	}
	return FALSE;
}
#endif

static void s_filetypechanged(GtkWidget * w, gpointer p)
{
	XAP_UnixDialog_FileOpenSaveAs * dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *>(p);
	UT_ASSERT(dlg);
	if (dlg) {
		dlg->fileTypeChanged(w);
	}
}

#if !GTK_CHECK_VERSION(4, 0, 0)
static gint
fsel_key_event (GtkWidget * widget, GdkEventKey * event, XAP_Dialog_FileOpenSaveAs::tAnswer * answer)
{
	guint ev_keyval = 0;
	gdk_event_get_keyval((GdkEvent*)event, &ev_keyval);
	if (ev_keyval == GDK_KEY_Escape) {
		g_signal_stop_emission_by_name (G_OBJECT (widget), "key_press_event");
		s_dialog_response(widget, GTK_RESPONSE_CANCEL, answer);
		return TRUE;
	}

	return FALSE;
}

static void s_file_activated(GtkWidget * w, XAP_Dialog_FileOpenSaveAs::tAnswer * answer)
{
	// whenever the "file-activated" signal is called, it will also be followed
	// (or preceded?) by a "response" signal. That "response" signal will manage
	// the closing of the dialog for us. Now we don't want to close the dialog 
	// twice, hence the last 'false' parameter.
	// Hardly elegant, but none of this code is :/ It fixes bug #11647 too - MARCM.
	s_dialog_response(w, GTK_RESPONSE_ACCEPT, answer);
}

static void file_selection_changed  (GtkTreeSelection  * /*selection*/,
                                    gpointer           ptr)
{
  XAP_UnixDialog_FileOpenSaveAs * dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *> (ptr);

  UT_ASSERT(dlg);
  dlg->previewPicture();
}
#endif

bool XAP_UnixDialog_FileOpenSaveAs::_run_main_loop(XAP_Frame * pFrame,
													 GtkWidget * filetypes_pulldown)
{
	/*
	  Run the dialog in a loop to catch bad filenames.
	  The location of this check being in this dialog loop
	  could be considered temporary.  Doing this matches the Windows
	  common control behavior (where the dialog checks everything
	  for the programmer), but lacks flexibility for different
	  uses of this dialog (file export, print export, directory
	  (not file) selection).

	  This check might need to be moved into the ap code which calls
	  this dialog, and certain interfaces exposed so that the
	  dialog is displayed throughout the verification.

	  For right now you can signal this check on and off with
	  bCheckWritePermission.
	*/

	std::string dialogFilename;		// this is the file name returned from the dialog
	std::string finalPathname;		// this is the file name after suffix addition, if any
	std::string finalPathnameCopy;	// one to mangle when looking for dirs, etc.

	std::size_t lastSlash;

	// if m_bSave is not set, we're looking to OPEN a file.
	// otherwise we are looking to SAVE a file.
	if (!m_bSave)
	{
		while (1)
		{
			auto answer = abi_gtk_dialog_run(GTK_DIALOG(m_FC));
			switch (answer) {
			case GTK_RESPONSE_CANCEL: 	// The easy way out
				return false;
				break;
			case GTK_RESPONSE_ACCEPT: {
				char *uri = s_fc_get_uri(m_FC);
				if (uri) {
					m_finalPathnameCandidate = uri;
					g_free(uri);
				}
				UT_ASSERT(!m_finalPathnameCandidate.empty());
				return true;
				break;
			}
			}
		}
	} else {
		while(1)
		{
			auto answer = abi_gtk_dialog_run(GTK_DIALOG(m_FC));
			if (answer == GTK_RESPONSE_CANCEL)			// The easy way out
				return false;
	
			// Give us a filename we can mangle

			const char* uri = s_fc_get_uri(m_FC);
			if (!uri) {
				dialogFilename.clear();
				continue;
			}
			dialogFilename = uri;
			FREEP(uri);
	
			// We append the suffix of the default type, so the user doesn't
			// have to.  This is adapted from the Windows front-end code
			// (xap_Win32Dlg_FileOpenSaveAs.cpp), since it should act the same.
			// If, however, the user doesn't want suffixes, they don't have to have them.  
			{
				//UT_uint32 end = g_strv_length(m_szSuffixes);
   				UT_sint32 nFileType = XAP_comboBoxGetActiveInt(GTK_COMBO_BOX(filetypes_pulldown));
	
				// set to first item, which should probably be auto detect
				// TODO : "probably" isn't very good.
				UT_uint32 nIndex = 0;
				
				// the index in the types table will match the index in the suffix
				// table.  nFileType is the data we are searching for.
				if(m_nTypeList != nullptr)
				{
					for (UT_uint32 i = 0; m_nTypeList[i]; i++)
					{
						if (m_nTypeList[i] == nFileType)
						{
							nIndex = i;
							break;
						}
					}
				}
				
				bool wantSuffix = true;
				XAP_Prefs *pPrefs= XAP_App::getApp()->getPrefs();
				pPrefs->getPrefsValueBool(XAP_PREF_KEY_UseSuffix, wantSuffix);
				UT_DEBUGMSG(("UseSuffix: %d\n", wantSuffix));

				if (nFileType > 0 && getDialogId() != XAP_DIALOG_ID_FILE_SAVE_IMAGE) // 0 means autodetect
				{
					if (!UT_pathSuffix(dialogFilename).empty()) {
						// warn if we have a suffix that doesn't match the selected file type
						IE_ExpSniffer* pSniffer = IE_Exp::snifferForFileType(m_nTypeList[nIndex]);
						if (pSniffer && !pSniffer->recognizeSuffix(UT_pathSuffix(dialogFilename).c_str())) {
							std::string msg;
							const XAP_StringSet * pSS = m_pApp->getStringSet();
							pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_ExtensionDoesNotMatch, msg);
							if (pFrame->showMessageBox(msg.c_str(), XAP_Dialog_MessageBox::b_YN, XAP_Dialog_MessageBox::a_NO) != XAP_Dialog_MessageBox::a_YES)
								goto ContinueLoop;
						}
						finalPathname = dialogFilename;
					}
					else if (wantSuffix)                                
					{
						// if the file doesn't have a suffix already, and the file type
						// is normal (special types are negative, like auto detect),
						// and the user wants extensions, slap a suffix on it.						
						// add suffix based on selected file type
                        // UT_UTF8String suffix (IE_Exp::preferredSuffixForFileType(m_nTypeList[nIndex]));
						// UT_uint32 length = strlen(szDialogFilename) + suffix.size() + 1;
						
						// szFinalPathname = static_cast<char *>(UT_calloc(length,sizeof(char)));
						
						// if (szFinalPathname)                            						
						// {                                               
						// 	char * p = szFinalPathname;             
						// 	strcpy(p,szDialogFilename);             
						// 	strcat(p,suffix.utf8_str());                     
						// }                                               

						std::string n = m_appendDefaultSuffixFunctor( dialogFilename,
																	  m_nTypeList[nIndex] );
						finalPathname = n;
					} else {
						finalPathname = std::move(dialogFilename);
					}
				} else {
					// the file type is special (auto detect)
					// set to plain name, and let the auto detector in the
					// exporter figure it out
					finalPathname = std::move(dialogFilename);
				}

				// g_free szDialogFilename since it's been put into szFinalPathname (with
				// or without changes) and it's invalid (missing an extension which
				// might have been appended)                            
				
				dialogFilename.clear();
			}

			finalPathnameCopy = finalPathname;

			if (UT_go_file_exists(finalPathnameCopy.c_str())) {
				// we have an existing file, ask to overwrite
				if (_askOverwrite_YesNo(pFrame, finalPathname.c_str()))	{
					m_finalPathnameCandidate = finalPathname;
					goto ReturnTrue;
				}
	
				goto ContinueLoop;
			}
				
			// We have a string that may contain a path, and may have a file
			// at the end.  First, strip off a file (if it exists), and test
			// for a matching directory.  We can then proceed with the file
			// if another stat of that dir passes.

			if (!finalPathnameCopy.empty()) {
				lastSlash = finalPathnameCopy.find_last_of('/');
			} else {
				lastSlash = 0;
			}

			if (!lastSlash)	{
				_notifyError_OKOnly(pFrame,XAP_STRING_ID_DLG_InvalidPathname);
				goto ContinueLoop;
			}

			m_finalPathnameCandidate = finalPathname;
			goto ReturnTrue;

		ContinueLoop:
			finalPathnameCopy.clear();
		}
	} /* if m_bSave */
	
	/*NOTREACHED*/

ReturnTrue:
	return true;
}


bool XAP_UnixDialog_FileOpenSaveAs::_askOverwrite_YesNo(XAP_Frame * pFrame, const char * fileName)
{
	return (pFrame->showMessageBox(XAP_STRING_ID_DLG_OverwriteFile,
				       XAP_Dialog_MessageBox::b_YN,
				       XAP_Dialog_MessageBox::a_NO, // should this be YES?
				       fileName)
		== XAP_Dialog_MessageBox::a_YES);
}
	
void XAP_UnixDialog_FileOpenSaveAs::_notifyError_OKOnly(XAP_Frame * pFrame, XAP_String_Id sid)
{
	pFrame->showMessageBox(sid,
			       XAP_Dialog_MessageBox::b_O,
			       XAP_Dialog_MessageBox::a_OK);
}

void XAP_UnixDialog_FileOpenSaveAs::_notifyError_OKOnly(XAP_Frame * pFrame,
							XAP_String_Id sid,
							const char * sz1)
{
	pFrame->showMessageBox(sid,
			       XAP_Dialog_MessageBox::b_O,
			       XAP_Dialog_MessageBox::a_OK,
			       sz1);
}

void XAP_UnixDialog_FileOpenSaveAs::fileTypeChanged(GtkWidget * w)
{
	if (!m_bSave)
		return;

	UT_sint32 nFileType = XAP_comboBoxGetActiveInt(GTK_COMBO_BOX(w));
	UT_DEBUGMSG(("File type widget is %p filetype number is %d \n",w,nFileType));
    // I have no idea for 0, but XAP_DIALOG_FILEOPENSAVEAS_FILE_TYPE_AUTO
    // definitely means "skip this"
	if((nFileType == 0) || (nFileType == XAP_DIALOG_FILEOPENSAVEAS_FILE_TYPE_AUTO))
	{
		return;
	}

	gchar * filename = s_fc_get_filename(m_FC);
	UT_String sFileName = filename;
	FREEP(filename);

	UT_String sSuffix = m_szSuffixes[nFileType-1];
	sSuffix = sSuffix.substr(1,sSuffix.length()-1);
	UT_sint32 i = 0;
	bool bFoundComma = false;
	for(i=0; i< static_cast<UT_sint32>(sSuffix.length()); i++)
	{
		if(sSuffix[i] == ';')
		{
			bFoundComma = true;
			break;
		}
	}
	if(bFoundComma)
	{
		sSuffix = sSuffix.substr(0,i);
	}

//
// Hard code a suffix
//
	if(strstr(sSuffix.c_str(),"gz") != nullptr)
	{
		sSuffix = ".zabw";
	}
	bool bFoundSuffix = false;
	for(i= sFileName.length()-1; i> 0; i--)
	{
		if(sFileName[i] == '.')
		{
			bFoundSuffix = true;
			break;
		}
	}
	if(!bFoundSuffix)
	{
		return;
	}
	sFileName = sFileName.substr(0,i);
	sFileName += sSuffix;
	
	gtk_file_chooser_set_current_name(m_FC, UT_basename(sFileName.c_str()));
}

#endif /* !GTK_CHECK_VERSION(4, 10, 0) */

void XAP_UnixDialog_FileOpenSaveAs::onDeleteCancel() 
{
#if !GTK_CHECK_VERSION(4, 0, 0)
	if (m_FC != nullptr && gtk_widget_has_grab(GTK_WIDGET (m_FC))) {
		gtk_grab_remove (GTK_WIDGET (m_FC));
	}
#endif
#if !GTK_CHECK_VERSION(4, 10, 0)
	m_FC = nullptr;
#endif
	m_answer = a_CANCEL;
}

/*****************************************************************/

#if GTK_CHECK_VERSION(4, 10, 0)
struct AbiFileDialogState
{
	GMainLoop * loop;
	GFile * file;
	bool save;
};

static void s_abi_file_dialog_done(GObject * source, GAsyncResult * res, gpointer user_data)
{
	AbiFileDialogState * state = static_cast<AbiFileDialogState *>(user_data);
	GtkFileDialog * dlg = GTK_FILE_DIALOG(source);
	state->file = state->save
		? gtk_file_dialog_save_finish(dlg, res, nullptr)
		: gtk_file_dialog_open_finish(dlg, res, nullptr);
	if (state->loop && g_main_loop_is_running(state->loop))
		g_main_loop_quit(state->loop);
}

/* GtkFileDialog cannot host a preview widget. This window lists one
 * folder (GtkDirectoryList) and reuses previewPicture() on a drawing area.
 * gtk_single_selection_new() and gtk_list_view_new() take their model and
 * factory; those references are not unref'd again here. */
struct AbiInsertPictureState
{
	XAP_UnixDialog_FileOpenSaveAs *dlg;
	GtkWidget *window;
	GtkWidget *list;
	GtkWidget *up;
	GtkWidget *folderLabel;
	GtkDirectoryList *dir;
	GtkCustomFilter *filter;
	const char **suffixes;
	int suffixCount;
	int filterIndex;
};

static gboolean s_pic_name_matches(const char *name, const char *patterns)
{
	if (!name || !patterns || !*patterns || strcmp(patterns, "*") == 0)
		return TRUE;

	gchar *lowerName = g_ascii_strdown(name, -1);
	gchar **parts = g_strsplit(patterns, ";", -1);
	gboolean ok = FALSE;
	for (gsize i = 0; parts && parts[i]; ++i)
	{
		gchar *pat = g_strstrip(parts[i]);
		if (!pat || !*pat)
			continue;
		gchar *lowerPat = g_ascii_strdown(pat, -1);
		if (g_pattern_match_simple(lowerPat, lowerName))
			ok = TRUE;
		g_free(lowerPat);
		if (ok)
			break;
	}
	g_strfreev(parts);
	g_free(lowerName);
	return ok;
}

static gboolean s_pic_filter_match(gpointer item, gpointer user_data)
{
	AbiInsertPictureState *st = static_cast<AbiInsertPictureState *>(user_data);
	if (!G_IS_FILE_INFO(item))
		return FALSE;

	GFileInfo *info = G_FILE_INFO(item);
	if (g_file_info_get_is_hidden(info))
		return FALSE;

	GFileType type = g_file_info_get_file_type(info);
	if (type == G_FILE_TYPE_DIRECTORY)
		return TRUE;
	if (type != G_FILE_TYPE_REGULAR)
		return FALSE;
	if (!st || st->filterIndex <= 0 || !st->suffixes)
		return TRUE;
	if (st->filterIndex > st->suffixCount)
		return TRUE;

	const char *pattern = st->suffixes[st->filterIndex - 1];
	const char *name = g_file_info_get_name(info);
	if (!pattern || !*pattern)
		return TRUE;
	return name && s_pic_name_matches(name, pattern);
}

/* Full reference. GLib 2.84 has no standard::file attribute macro. */
static GFile *s_pic_info_file(AbiInsertPictureState *st, GFileInfo *info)
{
	if (!st || !st->dir || !info)
		return nullptr;
	const char *name = g_file_info_get_name(info);
	GFile *folder = gtk_directory_list_get_file(st->dir);
	if (!name || !*name || !folder)
		return nullptr;
	return g_file_get_child(folder, name);
}

static GFileInfo *s_pic_selected_info(GtkWidget *list)
{
	if (!list || !GTK_IS_LIST_VIEW(list))
		return nullptr;
	GtkSelectionModel *model = gtk_list_view_get_model(GTK_LIST_VIEW(list));
	if (!model || !GTK_IS_SINGLE_SELECTION(model))
		return nullptr;
	if (gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(model)) == GTK_INVALID_LIST_POSITION)
		return nullptr;
	gpointer item = gtk_single_selection_get_selected_item(GTK_SINGLE_SELECTION(model));
	if (!item || !G_IS_FILE_INFO(item))
		return nullptr;
	return G_FILE_INFO(item);
}

static void s_pic_apply_selection(AbiInsertPictureState *st)
{
	if (!st || !st->dlg)
		return;
	GFileInfo *info = s_pic_selected_info(st->list);
	GFile *file = nullptr;
	if (info && g_file_info_get_file_type(info) == G_FILE_TYPE_REGULAR)
		file = s_pic_info_file(st, info);
	char *uri = file ? g_file_get_uri(file) : nullptr;
	st->dlg->notePreviewSelection(uri);
	g_free(uri);
	if (file)
		g_object_unref(file);
}

static void s_pic_enter_directory(AbiInsertPictureState *st, GFile *folder)
{
	if (!st || !st->dir || !folder)
		return;

	if (st->dlg)
		st->dlg->notePreviewSelection(nullptr);
	if (st->list && GTK_IS_LIST_VIEW(st->list))
	{
		GtkSelectionModel *model = gtk_list_view_get_model(GTK_LIST_VIEW(st->list));
		if (model && GTK_IS_SINGLE_SELECTION(model))
			gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), GTK_INVALID_LIST_POSITION);
	}
	gtk_directory_list_set_file(st->dir, folder);
	if (st->folderLabel)
	{
		char *parse = g_file_get_parse_name(folder);
		gtk_label_set_text(GTK_LABEL(st->folderLabel), parse ? parse : "");
		g_free(parse);
	}
	if (st->up)
	{
		GFile *parent = g_file_get_parent(folder);
		gtk_widget_set_sensitive(st->up, parent != nullptr);
		if (parent)
			g_object_unref(parent);
	}
}

static void s_pic_selection_changed(GtkSelectionModel *, guint, guint, gpointer user_data)
{
	s_pic_apply_selection(static_cast<AbiInsertPictureState *>(user_data));
}

static void s_pic_activate(GtkListView *view, guint position, gpointer user_data)
{
	AbiInsertPictureState *st = static_cast<AbiInsertPictureState *>(user_data);
	GtkSelectionModel *model = gtk_list_view_get_model(view);
	if (!st || !model)
		return;

	GFileInfo *info = G_FILE_INFO(g_list_model_get_item(G_LIST_MODEL(model), position));
	if (!info)
		return;

	GFile *file = s_pic_info_file(st, info);
	GFileType type = g_file_info_get_file_type(info);
	if (type == G_FILE_TYPE_DIRECTORY && file)
		s_pic_enter_directory(st, file);
	else if (type == G_FILE_TYPE_REGULAR && file)
		abi_gtk_window_dialog_response(st->window, GTK_RESPONSE_ACCEPT);
	if (file)
		g_object_unref(file);
	g_object_unref(info);
}

static void s_pic_up_clicked(GtkButton *, gpointer user_data)
{
	AbiInsertPictureState *st = static_cast<AbiInsertPictureState *>(user_data);
	if (!st || !st->dir)
		return;
	GFile *cur = gtk_directory_list_get_file(st->dir);
	GFile *parent = cur ? g_file_get_parent(cur) : nullptr;
	if (parent)
	{
		s_pic_enter_directory(st, parent);
		g_object_unref(parent);
	}
}

static void s_pic_filter_notify(GObject *obj, GParamSpec *, gpointer user_data)
{
	AbiInsertPictureState *st = static_cast<AbiInsertPictureState *>(user_data);
	if (!st)
		return;
	guint selected = gtk_drop_down_get_selected(GTK_DROP_DOWN(obj));
	st->filterIndex = (selected == GTK_INVALID_LIST_POSITION) ? 0 : static_cast<int>(selected);
	if (st->filter)
		gtk_filter_changed(GTK_FILTER(st->filter), GTK_FILTER_CHANGE_DIFFERENT);
	s_pic_apply_selection(st);
}

static void s_pic_row_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_item_set_child(item, label);
}

static void s_pic_row_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_list_item_get_child(item);
	GFileInfo *info = G_FILE_INFO(gtk_list_item_get_item(item));
	if (!label)
		return;
	if (!info)
	{
		gtk_label_set_text(GTK_LABEL(label), "");
		return;
	}
	const char *name = g_file_info_get_display_name(info);
	if (g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY)
	{
		gchar *marked = g_strdup_printf("%s/", name ? name : "");
		gtk_label_set_text(GTK_LABEL(label), marked);
		g_free(marked);
	}
	else
	{
		gtk_label_set_text(GTK_LABEL(label), name ? name : "");
	}
}

static void s_pic_draw(GtkDrawingArea *, cairo_t *cr, int, int, gpointer user_data)
{
	XAP_UnixDialog_FileOpenSaveAs *dlg = static_cast<XAP_UnixDialog_FileOpenSaveAs *>(user_data);
	if (!dlg)
		return;
	dlg->notePreviewCairo(cr);
	dlg->previewPicture();
	dlg->notePreviewCairo(nullptr);
}

static gboolean s_pic_key_pressed(GtkEventControllerKey *, guint keyval, guint, GdkModifierType, gpointer user_data)
{
	AbiInsertPictureState *st = static_cast<AbiInsertPictureState *>(user_data);
	if (st && keyval == GDK_KEY_Escape)
	{
		abi_gtk_window_dialog_response(st->window, GTK_RESPONSE_CANCEL);
		return TRUE;
	}
	return FALSE;
}

void XAP_UnixDialog_FileOpenSaveAs::notePreviewSelection(const char * uri)
{
	if (uri && *uri)
		m_previewUri = uri;
	else
		m_previewUri.clear();
	if (m_preview)
		gtk_widget_queue_draw(m_preview);
}

void XAP_UnixDialog_FileOpenSaveAs::notePreviewCairo(cairo_t * cr)
{
	m_previewCr = cr;
}

void XAP_UnixDialog_FileOpenSaveAs::_runInsertPictureDialog(GtkWidget * parent,
							   const std::string & szTitle,
							   const std::string & szFileTypeLabel)
{
	const XAP_StringSet * pSS = m_pApp->getStringSet();
	m_answer = a_CANCEL;
	m_previewUri.clear();
	m_previewCr = nullptr;
	m_preview = nullptr;

	AbiInsertPictureState st = {};
	st.dlg = this;
	st.suffixes = m_szSuffixes;
	st.suffixCount = 0;
	st.filterIndex = 0;
	if (m_szDescriptions)
		st.suffixCount = static_cast<int>(g_strv_length((gchar **)m_szDescriptions));

	GtkWindow *parentWin = (parent && GTK_IS_WINDOW(parent)) ? GTK_WINDOW(parent) : nullptr;
	GtkWidget *win = abi_gtk_window_dialog_new(szTitle.c_str(), parentWin, true);
	st.window = win;
	gtk_window_set_default_size(GTK_WINDOW(win), 640, 420);
	gtk_window_set_resizable(GTK_WINDOW(win), TRUE);
	if (parent)
		centerDialog(parent, win);

	GtkWidget *content = abi_gtk_window_dialog_get_content_area(win);

	GtkWidget *nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	st.up = gtk_button_new_with_label("..");
	g_signal_connect(st.up, "clicked", G_CALLBACK(s_pic_up_clicked), &st);
	gtk_box_append(GTK_BOX(nav), st.up);
	st.folderLabel = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(st.folderLabel), 0.0f);
	gtk_label_set_ellipsize(GTK_LABEL(st.folderLabel), PANGO_ELLIPSIZE_START);
	gtk_widget_set_hexpand(st.folderLabel, TRUE);
	gtk_box_append(GTK_BOX(nav), st.folderLabel);
	gtk_box_append(GTK_BOX(content), nav);

	std::string autoLabel;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileTypeAutoDetect, autoLabel);
	if (autoLabel.empty())
		autoLabel = "All files";
	GtkStringList *typeNames = gtk_string_list_new(nullptr);
	gtk_string_list_append(typeNames, autoLabel.c_str());
	if (m_szDescriptions)
	{
		for (int i = 0; i < st.suffixCount; ++i)
			gtk_string_list_append(typeNames, m_szDescriptions[i] ? m_szDescriptions[i] : "");
	}
	GtkWidget *types = gtk_drop_down_new(nullptr, nullptr);
	gtk_drop_down_set_model(GTK_DROP_DOWN(types), G_LIST_MODEL(typeNames));
	g_object_unref(typeNames);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(types), 0);
	gtk_widget_set_hexpand(types, TRUE);

	GtkWidget *typeRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	std::string typeLabel = szFileTypeLabel;
	GtkWidget *typeLbl = gtk_label_new_with_mnemonic(convertMnemonics(typeLabel).c_str());
	gtk_label_set_mnemonic_widget(GTK_LABEL(typeLbl), types);
	gtk_box_append(GTK_BOX(typeRow), typeLbl);
	gtk_box_append(GTK_BOX(typeRow), types);
	gtk_box_append(GTK_BOX(content), typeRow);

	GFile *folder = nullptr;
	const std::string & initPath = !m_initialPathname.empty() ? m_initialPathname : m_persistPathname;
	if (!initPath.empty())
	{
		gchar *dirUri = UT_go_dirname_from_uri(initPath.c_str(), FALSE);
		if (dirUri)
		{
			folder = g_file_new_for_uri(dirUri);
			g_free(dirUri);
		}
	}
	if (!folder)
	{
		gchar *cwd = g_get_current_dir();
		if (cwd)
		{
			folder = g_file_new_for_path(cwd);
			g_free(cwd);
		}
	}
	if (!folder)
	{
		const gchar *home = g_get_home_dir();
		if (home && *home)
			folder = g_file_new_for_path(home);
	}

	const char *attrs =
		G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME ","
		G_FILE_ATTRIBUTE_STANDARD_NAME ","
		G_FILE_ATTRIBUTE_STANDARD_TYPE ","
		G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN;
	GtkDirectoryList *dir = gtk_directory_list_new(attrs, folder);
	gtk_directory_list_set_monitored(dir, TRUE);
	st.dir = dir;
	if (folder)
	{
		char *parse = g_file_get_parse_name(folder);
		gtk_label_set_text(GTK_LABEL(st.folderLabel), parse ? parse : "");
		g_free(parse);
		GFile *parentDir = g_file_get_parent(folder);
		gtk_widget_set_sensitive(st.up, parentDir != nullptr);
		if (parentDir)
			g_object_unref(parentDir);
		g_object_unref(folder);
	}

	/* gtk_filter_list_model_new() consumes dir (GTK 4.18). */
	GtkFilterListModel *filtered = gtk_filter_list_model_new(G_LIST_MODEL(dir), nullptr);
	st.filter = gtk_custom_filter_new(s_pic_filter_match, &st, nullptr);
	gtk_filter_list_model_set_filter(filtered, GTK_FILTER(st.filter));

	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(s_pic_row_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(s_pic_row_bind), nullptr);

	/* gtk_single_selection_new() consumes filtered. */
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(filtered));
	gtk_single_selection_set_autoselect(sel, FALSE);
	gtk_single_selection_set_can_unselect(sel, TRUE);
	/* gtk_list_view_new() consumes sel and factory. */
	st.list = gtk_list_view_new(GTK_SELECTION_MODEL(sel), factory);
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(st.list), FALSE);
	gtk_widget_set_hexpand(st.list, TRUE);
	gtk_widget_set_vexpand(st.list, TRUE);
	g_signal_connect(sel, "selection-changed", G_CALLBACK(s_pic_selection_changed), &st);
	g_signal_connect(st.list, "activate", G_CALLBACK(s_pic_activate), &st);
	g_signal_connect(types, "notify::selected", G_CALLBACK(s_pic_filter_notify), &st);

	GtkWidget *scrolled = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), st.list);
	gtk_widget_set_hexpand(scrolled, TRUE);
	gtk_widget_set_vexpand(scrolled, TRUE);
	gtk_widget_set_size_request(scrolled, 280, PREVIEW_HEIGHT);

	GtkWidget *preview = gtk_drawing_area_new();
	m_preview = preview;
	gtk_widget_set_size_request(preview, PREVIEW_WIDTH, PREVIEW_HEIGHT);
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(preview), PREVIEW_WIDTH);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(preview), PREVIEW_HEIGHT);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(preview), s_pic_draw, this, nullptr);
	GtkWidget *previewFrame = gtk_frame_new(nullptr);
	XAP_gtk_widget_set_margin(preview, 4);
	gtk_frame_set_child(GTK_FRAME(previewFrame), preview);
	gtk_widget_set_valign(previewFrame, GTK_ALIGN_START);
	gtk_widget_set_halign(previewFrame, GTK_ALIGN_START);

	GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_set_hexpand(hbox, TRUE);
	gtk_widget_set_vexpand(hbox, TRUE);
	gtk_box_append(GTK_BOX(hbox), scrolled);
	gtk_box_append(GTK_BOX(hbox), previewFrame);
	gtk_box_append(GTK_BOX(content), hbox);

	std::string cancel;
	std::string validate;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_Cancel, cancel);
	pSS->getValueUTF8(XAP_STRING_ID_DLG_Open, validate);
	abi_gtk_window_dialog_add_button(win, convertMnemonics(cancel).c_str(), GTK_RESPONSE_CANCEL);
	abi_gtk_window_dialog_add_button(win, convertMnemonics(validate).c_str(), GTK_RESPONSE_ACCEPT);
	abi_gtk_dialog_set_default_response(win, GTK_RESPONSE_ACCEPT);
	gtk_window_set_focus(GTK_WINDOW(win), st.list);

	GtkEventController *keys = gtk_event_controller_key_new();
	g_signal_connect(keys, "key-pressed", G_CALLBACK(s_pic_key_pressed), &st);
	gtk_widget_add_controller(win, keys);

	for (;;)
	{
		const gint response = abi_gtk_window_dialog_run(win);
		if (response != GTK_RESPONSE_ACCEPT && response != GTK_RESPONSE_OK)
		{
			m_answer = a_CANCEL;
			break;
		}

		GFileInfo *info = s_pic_selected_info(st.list);
		if (!info)
			continue;

		GFile *file = s_pic_info_file(&st, info);
		if (g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY && file)
		{
			s_pic_enter_directory(&st, file);
			g_object_unref(file);
			continue;
		}
		if (g_file_info_get_file_type(info) == G_FILE_TYPE_REGULAR && file)
		{
			char *uri = g_file_get_uri(file);
			g_object_unref(file);
			if (uri)
			{
				m_finalPathname = uri;
				g_free(uri);
				m_answer = a_OK;
				m_nFileType = XAP_DIALOG_FILEOPENSAVEAS_FILE_TYPE_AUTO;
				break;
			}
		}
		else if (file)
			g_object_unref(file);
		m_answer = a_CANCEL;
		break;
	}

	st.list = nullptr;
	st.dir = nullptr;
	st.up = nullptr;
	st.folderLabel = nullptr;
	st.window = nullptr;
	m_preview = nullptr;
	m_previewCr = nullptr;
	m_previewUri.clear();
	gtk_window_destroy(GTK_WINDOW(win));
	if (st.filter)
		g_object_unref(st.filter);
}
#endif

void XAP_UnixDialog_FileOpenSaveAs::runModal(XAP_Frame * pFrame)
{
	const XAP_StringSet * pSS = m_pApp->getStringSet();
    std::string szTitle;
    std::string szFileTypeLabel;
	
	switch (m_id)
	{
		case XAP_DIALOG_ID_INSERT_PICTURE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_IP_Title, szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileOpenTypeLabel, szFileTypeLabel);
				m_bSave = false;    
				break;
			}
		case XAP_DIALOG_ID_FILE_OPEN:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_OpenTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileOpenTypeLabel,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		case XAP_DIALOG_ID_FILE_IMPORT:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_ImportTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileOpenTypeLabel,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		case XAP_DIALOG_ID_INSERTMATHML:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_InsertMath,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileInsertMath,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		case XAP_DIALOG_ID_INSERTOBJECT:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_InsertObject,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileInsertObject,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		case XAP_DIALOG_ID_INSERT_FILE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_InsertTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileOpenTypeLabel,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		case XAP_DIALOG_ID_FILE_SAVEAS:
		case XAP_DIALOG_ID_FILE_SAVE_IMAGE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_SaveAsTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileSaveTypeLabel,szFileTypeLabel);
				m_bSave = true;
				break;
			}
		case XAP_DIALOG_ID_FILE_EXPORT:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_ExportTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileSaveTypeLabel,szFileTypeLabel);
				m_bSave = true;
				break;
			}
		case XAP_DIALOG_ID_PRINTTOFILE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_PrintToFileTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FilePrintTypeLabel,szFileTypeLabel);
				m_bSave = true;
				break;
			}
		case XAP_DIALOG_ID_RECORDTOFILE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_RecordToFileTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_RecordToFileLabel,szFileTypeLabel);
				m_bSave = true;
				break;
			}
		case XAP_DIALOG_ID_REPLAYFROMFILE:
			{
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_ReplayFromFileTitle,szTitle);
				pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_ReplayFromFileLabel,szFileTypeLabel);
				m_bSave = false;
				break;
			}
		default:
			UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
			m_bSave = false;
			break;
	}

	// NOTE: we use our string mechanism to localize the dialog's
	// NOTE: title and the error/confirmation message boxes.  we
	// NOTE: let GTK take care of the localization of the actual
	// NOTE: buttons and labels on the FileSelection dialog.

	// Get the GtkWindow of the parent frame
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(pFrame->getFrameImpl());
	GtkWidget * parent = pUnixFrameImpl->getTopLevelWindow();

	if (parent && !GTK_IS_WINDOW(parent))
	{
        parent = abi_gtk_widget_get_toplevel(parent);
	}

#if GTK_CHECK_VERSION(4, 10, 0)
	/* GtkFileDialog has no preview. Insert Picture uses its own window.
	 * Open, save, import and export stay on GtkFileDialog. */
	if (m_id == XAP_DIALOG_ID_INSERT_PICTURE)
	{
		_runInsertPictureDialog(parent, szTitle, szFileTypeLabel);
		return;
	}

	GtkFileDialog * fd = gtk_file_dialog_new();
	gtk_file_dialog_set_title(fd, szTitle.c_str());
	gtk_file_dialog_set_modal(fd, TRUE);

	GListStore * filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
	GtkFileFilter * autoFilter = gtk_file_filter_new();
	std::string autoLabel;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileTypeAutoDetect, autoLabel);
	gtk_file_filter_set_name(autoFilter, autoLabel.empty() ? "All files" : autoLabel.c_str());
	gtk_file_filter_add_pattern(autoFilter, "*");
	g_list_store_append(filters, autoFilter);
	GtkFileFilter * defaultFilter = autoFilter;

	if (m_szSuffixes && m_szDescriptions)
	{
		UT_uint32 end = g_strv_length((gchar **)m_szDescriptions);
		for (UT_uint32 i = 0; i < end; i++)
		{
			GtkFileFilter * f = gtk_file_filter_new();
			gtk_file_filter_set_name(f, m_szDescriptions[i]);
			if (m_szSuffixes[i] && m_szSuffixes[i][0])
			{
				gchar ** parts = g_strsplit(m_szSuffixes[i], ";", -1);
				for (gsize j = 0; parts && parts[j]; ++j)
				{
					gchar * pat = g_strstrip(parts[j]);
					if (pat && *pat)
						gtk_file_filter_add_pattern(f, pat);
				}
				g_strfreev(parts);
			}
			else
			{
				gtk_file_filter_add_pattern(f, "*");
			}
			g_object_set_data(G_OBJECT(f), "abi-filetype", GINT_TO_POINTER(m_nTypeList[i]));
			g_list_store_append(filters, f);
			if (m_bSave && m_nTypeList[i] == m_nDefaultFileType)
				defaultFilter = f;
			g_object_unref(f);
		}
	}
	gtk_file_dialog_set_filters(fd, G_LIST_MODEL(filters));
	gtk_file_dialog_set_default_filter(fd, defaultFilter);
	g_object_unref(autoFilter);
	g_object_unref(filters);

	std::string acceptLabel;
	pSS->getValueUTF8(m_bSave ? XAP_STRING_ID_DLG_Save : XAP_STRING_ID_DLG_Open, acceptLabel);
	if (!acceptLabel.empty())
	{
		std::string cleanLabel;
		cleanLabel.reserve(acceptLabel.size());
		for (char c : acceptLabel)
		{
			if (c != '&')
				cleanLabel.push_back(c);
		}
		if (!cleanLabel.empty())
			gtk_file_dialog_set_accept_label(fd, cleanLabel.c_str());
	}

	const std::string & initPath = !m_initialPathname.empty() ? m_initialPathname : m_persistPathname;
	if (!initPath.empty())
	{
		gchar * dirUri = UT_go_dirname_from_uri(initPath.c_str(), FALSE);
		if (dirUri)
		{
			GFile * dirFile = g_file_new_for_uri(dirUri);
			if (dirFile)
			{
				gtk_file_dialog_set_initial_folder(fd, dirFile);
				g_object_unref(dirFile);
			}
			g_free(dirUri);
		}
		if (m_bSuggestName && !m_initialPathname.empty())
		{
			const char * base = UT_basename(m_initialPathname.c_str());
			if (base && *base)
				gtk_file_dialog_set_initial_name(fd, base);
		}
	}

	AbiFileDialogState state = { g_main_loop_new(nullptr, FALSE), nullptr, m_bSave };
	if (m_bSave)
		gtk_file_dialog_save(fd, parent ? GTK_WINDOW(parent) : nullptr, nullptr, s_abi_file_dialog_done, &state);
	else
		gtk_file_dialog_open(fd, parent ? GTK_WINDOW(parent) : nullptr, nullptr, s_abi_file_dialog_done, &state);
	g_main_loop_run(state.loop);
	g_main_loop_unref(state.loop);

	if (state.file)
	{
		gchar * uri = g_file_get_uri(state.file);
		if (uri)
		{
			m_finalPathname = uri;
			g_free(uri);
			m_answer = a_OK;
			m_nFileType = XAP_DIALOG_FILEOPENSAVEAS_FILE_TYPE_AUTO;
			if (m_bSave)
			{
				m_nFileType = m_nDefaultFileType;
				bool typeFromFilter = false;
				GtkFileFilter *chosen = gtk_file_dialog_get_default_filter(fd);
				if (chosen)
				{
					gpointer tag = g_object_get_data(G_OBJECT(chosen), "abi-filetype");
					if (tag)
					{
						m_nFileType = GPOINTER_TO_INT(tag);
						typeFromFilter = true;
					}
				}
				if (!typeFromFilter)
				{
					std::string ext = UT_pathSuffix(m_finalPathname);
					if (!ext.empty())
					{
						IEFileType detected = IE_Exp::fileTypeForSuffix(ext.c_str());
						if (detected != IEFT_Unknown)
							m_nFileType = detected;
					}
				}
			}
		}
		else
		{
			m_answer = a_CANCEL;
		}
		g_object_unref(state.file);
	}
	else
	{
		m_answer = a_CANCEL;
	}
	g_object_unref(fd);
	return;
#else

	std::string cancel, validate;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_Cancel, cancel);
	pSS->getValueUTF8(m_bSave ?
					  XAP_STRING_ID_DLG_Save :
					  XAP_STRING_ID_DLG_Open, validate);

	m_FC = GTK_FILE_CHOOSER(
		gtk_file_chooser_dialog_new (szTitle.c_str(),
									 GTK_WINDOW(parent),
									 (!m_bSave ? GTK_FILE_CHOOSER_ACTION_OPEN : GTK_FILE_CHOOSER_ACTION_SAVE),
									 cancel.c_str(), GTK_RESPONSE_CANCEL,
									 convertMnemonics(validate).c_str(),
									 GTK_RESPONSE_ACCEPT,
									 (gchar*)nullptr)
		);

#if !GTK_CHECK_VERSION(4, 0, 0)
	gtk_file_chooser_set_local_only(m_FC, FALSE);
#endif

	abiSetupModalDialog(GTK_DIALOG(m_FC), pFrame, this, GTK_RESPONSE_ACCEPT);
	GtkWidget * filetypes_pulldown = nullptr;

	std::string s;

	/*
	  Add a drop-down list of known types to facilitate a file-types selection.
	  We store an indexer in the user data for each menu item in the popup, so
	  we can read the type we need to return.
	*/

#if !GTK_CHECK_VERSION(4, 0, 0)
	if (m_id == XAP_DIALOG_ID_INSERT_PICTURE)
	{
		GtkWidget * preview = gtk_drawing_area_new();
		gtk_widget_set_visible(preview, TRUE);
		m_preview = preview;
		gtk_widget_set_size_request (preview, PREVIEW_WIDTH, PREVIEW_HEIGHT);
		
		// place the preview area inside a container to get a nice border
		GtkWidget * preview_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
		XAP_gtk_widget_set_margin(preview_hbox, 4);
		abi_gtk_box_append(GTK_BOX(preview_hbox), preview, TRUE, TRUE);
		
		// attach the preview area to the dialog
		gtk_file_chooser_set_preview_widget (m_FC, preview_hbox);
		gtk_file_chooser_set_preview_widget_active (m_FC, true);
		
		// connect some signals
		g_signal_connect (m_FC, "update_preview",
								G_CALLBACK (file_selection_changed), static_cast<gpointer>(this));
		g_signal_connect (preview, "draw",
								G_CALLBACK (s_preview_draw), static_cast<gpointer>(this));
	}
#endif

	// hbox for our pulldown menu (GTK does its pulldown this way */
	GtkWidget * pulldown_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 15);
	gtk_widget_set_visible(pulldown_hbox, TRUE);

	// pulldown label
	GtkWidget * filetypes_label = gtk_label_new(convertMnemonics(szFileTypeLabel).c_str());
	g_object_set(G_OBJECT(filetypes_label),
						 "xalign", 1.0,	 "yalign", 0.5,
						 "justify", GTK_JUSTIFY_RIGHT, nullptr);

	abi_gtk_box_append(GTK_BOX(pulldown_hbox), filetypes_label, TRUE, TRUE);

	// pulldown menu
	filetypes_pulldown = gtk_combo_box_new();
	gtk_widget_set_visible(filetypes_pulldown, TRUE);
	abi_gtk_box_append(GTK_BOX(pulldown_hbox), filetypes_pulldown, TRUE, TRUE);
    gtk_label_set_mnemonic_widget(GTK_LABEL(filetypes_label), filetypes_pulldown);
	//
	// add the filters to the dropdown list
	//
	GtkComboBox* combo = GTK_COMBO_BOX(filetypes_pulldown);
	XAP_makeGtkComboBoxText(combo, G_TYPE_INT);

	// Auto-detect is always an option, but a special one, so we use
	// a pre-defined constant for the type, and don't use the user-supplied
	// types yet.
	pSS->getValueUTF8(XAP_STRING_ID_DLG_FOSA_FileTypeAutoDetect,s);
	XAP_appendComboBoxTextAndInt(combo, s.c_str(), XAP_DIALOG_FILEOPENSAVEAS_FILE_TYPE_AUTO);

	UT_sint32 activeItemIndex = -1;
	
	// add list items
	if (m_szSuffixes)
	{
		UT_ASSERT(g_strv_length((gchar **) m_szSuffixes) == g_strv_length((gchar **) m_szDescriptions));
		
		// measure one list, they should all be the same length
		UT_uint32 end = g_strv_length((gchar **) m_szDescriptions);
	  
		for (UT_uint32 i = 0; i < end; i++)
		{
			// If this type is default, save its index (i) for later use
			if (m_nTypeList[i] == m_nDefaultFileType)
				activeItemIndex = i;
			
			XAP_appendComboBoxTextAndInt(combo, m_szDescriptions[i], m_nTypeList[i]);
//
// Attach a callback when it is activated to change the file suffix
//
//			g_signal_connect(G_OBJECT(thismenuitem), "activate",
//							 G_CALLBACK(s_filetypechanged),	
//							 reinterpret_cast<gpointer>(this));
		}
	}

	m_wFileTypes_PullDown = filetypes_pulldown;
	// dialog; open dialog always does auto-detect
	// TODO: should this also apply to the open dialog?
	if (m_id == XAP_DIALOG_ID_FILE_SAVEAS
        || m_id == XAP_DIALOG_ID_FILE_SAVE_IMAGE
        || ( m_id == XAP_DIALOG_ID_FILE_EXPORT && activeItemIndex >= 0 )
        )
	{
		gtk_combo_box_set_active(combo, activeItemIndex + 1);
	}
	else
	{ 
		gtk_combo_box_set_active(combo, 0);
	}

#if GTK_CHECK_VERSION(4, 0, 0)
	abi_gtk_box_append(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(m_FC))), pulldown_hbox, FALSE, FALSE);

	g_signal_connect(G_OBJECT(m_FC), "close-request", G_CALLBACK(s_close_request_cb), this);
	GtkEventController * keyCtrl = gtk_event_controller_key_new();
	g_signal_connect(keyCtrl, "key-pressed", G_CALLBACK(fsel_key_pressed_cb), &m_answer);
	gtk_widget_add_controller(GTK_WIDGET(m_FC), keyCtrl);
#else
	gtk_file_chooser_set_extra_widget (GTK_FILE_CHOOSER(m_FC), pulldown_hbox);

	// connect the signals for OK and CANCEL and the requisite clean-close signals
	g_signal_connect(G_OBJECT(m_FC),
							 "delete-event",
							 G_CALLBACK(s_delete_clicked),
							 this);

	g_signal_connect(G_OBJECT(m_FC),
			    "key_press_event",
			    G_CALLBACK(fsel_key_event), &m_answer);
#endif

	g_signal_connect (G_OBJECT (m_FC),
				"response",
				G_CALLBACK(dialog_response), &m_answer);
#if !GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect (G_OBJECT (m_FC),
				"file-activated",
				G_CALLBACK(s_file_activated), &m_answer);	
#endif

	g_signal_connect(G_OBJECT(filetypes_pulldown), "changed",
					 G_CALLBACK(s_filetypechanged),	
					 reinterpret_cast<gpointer>(this));

	// use the persistence info and/or the suggested filename
	// to properly seed the dialog.

	gchar * szPersistDirectory = nullptr;	// we must g_free this
	if (m_initialPathname.empty()) {
		// the caller did not supply initial pathname
		// (or supplied an empty one).  see if we have
		// some persistent info.

		UT_ASSERT(!m_bSuggestName);
		if (!m_persistPathname.empty())	{
			// we have a pathname from a previous use,
			// extract the directory portion and start
			// the dialog there (but without a filename).

			szPersistDirectory = UT_go_dirname_from_uri(m_persistPathname.c_str(), FALSE);
			s_fc_set_current_folder_uri(m_FC, szPersistDirectory);
		}
		else
		{
			// no initial pathname given and we don't have
			// a pathname from a previous use, so just let
			// it come up in the current working directory.
		}
	}
	else
	{
		// we have an initial pathname (the name of the document
		// in the frame that we were invoked on).  if the caller
		// wanted us to suggest a filename, use the initial
		// pathname as is.  if not, use the directory portion of
		// it.

		if (m_bSuggestName)
		{
			xxx_UT_DEBUGMSG(("Iniitial filename is %s \n",m_szInitialPathname));
#if 0
			if (!g_path_is_absolute (m_szInitialPathname)) { // DAL: todo: is this correct?
				gchar *dir = g_get_current_dir ();
				gchar *file = m_szInitialPathname;
				gchar *filename = g_build_filename (dir, file, (gchar *)nullptr);
				m_szInitialPathname = UT_go_filename_to_uri(filename);
				g_free(filename);
				g_free (dir);
				g_free (file);
			}
#endif
			if(m_id == XAP_DIALOG_ID_FILE_SAVEAS)
			{
				std::string szInitialSuffix = UT_pathSuffix(m_initialPathname);
				std::string szSaveTypeSuffix = IE_Exp::preferredSuffixForFileType(m_nDefaultFileType).utf8_str();
				if(!szInitialSuffix.empty() && !szSaveTypeSuffix.empty() 
					&& (szSaveTypeSuffix != szInitialSuffix))
				{
					std::string sFileName = m_initialPathname;
					std::string::size_type i = sFileName.find_last_of('.');
                    
					if(i != std::string::npos)
					{
						// erase to the end()
						sFileName.erase(i);
						sFileName += szSaveTypeSuffix;
						m_initialPathname = std::move(sFileName);
					}
				}
			}
			if (UT_go_path_is_uri(m_initialPathname.c_str()) || UT_go_path_is_path(m_initialPathname.c_str())) {
				s_fc_set_uri(m_FC, m_initialPathname.c_str());
			}
		}
		else
		{
			if (UT_go_path_is_uri(m_initialPathname.c_str()) || UT_go_path_is_path(m_initialPathname.c_str())) {
				szPersistDirectory = UT_go_dirname_from_uri(m_initialPathname.c_str(), FALSE);
				s_fc_set_current_folder_uri(m_FC, szPersistDirectory);
			}
			else
			{
				// we are dealing with a plain filename, not an URI or path, so 
				// just let it come up in the current working directory.
			}
		}
	}

	// center the dialog
	xxx_UT_DEBUGMSG(("before center IS WIDGET_TOP_LEVL %d \n",(GTK_WIDGET_TOPLEVEL(parent))));
	xxx_UT_DEBUGMSG(("before center IS WIDGET WINDOW %d \n",(GTK_IS_WINDOW(parent))));
	centerDialog(parent, GTK_WIDGET(m_FC));
	xxx_UT_DEBUGMSG(("After center IS WIDGET WINDOW %d \n",(GTK_IS_WINDOW(parent))));

	gtk_widget_set_visible(GTK_WIDGET(m_FC), TRUE);
#if !GTK_CHECK_VERSION(4, 0, 0)
	gtk_grab_add(GTK_WIDGET(m_FC));
#endif

	bool bResult = _run_main_loop(pFrame, filetypes_pulldown);

	if (bResult)
	{
		UT_ASSERT(!m_finalPathnameCandidate.empty());

		// store final path name and file type
		m_finalPathname = std::move(m_finalPathnameCandidate);
		m_finalPathnameCandidate.clear();

		// what a long ugly line of code
		m_nFileType = XAP_comboBoxGetActiveInt(GTK_COMBO_BOX(filetypes_pulldown));
	}

	if (m_FC != nullptr) {
#if !GTK_CHECK_VERSION(4, 0, 0)
		gtk_grab_remove (GTK_WIDGET(m_FC));
#endif
		abi_gtk_widget_destroy(GTK_WIDGET(m_FC)); // TOPLEVEL
		m_FC = nullptr;
		FREEP(szPersistDirectory);
	}

	return;
#endif
}

gint XAP_UnixDialog_FileOpenSaveAs::previewPicture (void)
{
#if GTK_CHECK_VERSION(4, 10, 0)
	if (!m_preview)
		return 0;
#else
	UT_ASSERT (m_FC && m_preview);
#endif

	UT_ASSERT(XAP_App::getApp());

	const XAP_StringSet * pSS = m_pApp->getStringSet();
	UT_return_val_if_fail( pSS, 0 );

	/* do not try to scale an image to a 1x1 pibuf, this might happen when
	   the widget size has notbeen allocated or if there is no room for it,
	   that might freeze gdk_pixbuf */
	if (abi_gtk_widget_get_width(m_preview) <= 1)
		return 0;
	
	// attach and clear the area immediately
	GR_UnixCairoAllocInfo ai(m_preview);
	GR_CairoGraphics* pGr =
		(GR_CairoGraphics*) XAP_App::getApp()->newGraphics(ai);

#if GTK_CHECK_VERSION(4, 10, 0)
	/* GTK 4 only paints inside the drawing-area callback. Hand it that
	 * cairo context; clear it before the graphics object is destroyed so
	 * its destructor does not cairo_destroy() GTK's context. */
	if (pGr && m_previewCr)
		pGr->setCairo(m_previewCr);
#endif

#if GTK_CHECK_VERSION(4, 10, 0)
	gchar * file_name = nullptr;
	if (!m_previewUri.empty())
		file_name = g_strdup(m_previewUri.c_str());
#else
	const gchar * file_name = s_fc_get_uri (m_FC);
#endif
	
	GR_Font * fnt = pGr->findFont("Times New Roman",
								  "normal", "", "normal",
								  "", "12pt",
								  pSS->getLanguageName());
	pGr->setFont(fnt);

	std::string s;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_IP_No_Picture_Label, s);
	UT_UTF8String str(s);

	int answer = 0;

	FG_ConstGraphicPtr pGraphic;
	GR_Image *pImage = nullptr;

	double		scale_factor = 0.0;
	UT_sint32     scaled_width,scaled_height;
	UT_sint32     iImageWidth,iImageHeight;

	{
	GR_Painter painter(pGr);
	GtkAllocation alloc;
	abi_gtk_widget_get_allocation(m_preview, &alloc);
	painter.clearArea(0, 0, pGr->tlu(alloc.width), pGr->tlu(alloc.height));

	if (!file_name)
	{
		painter.drawChars (str.ucs4_str().ucs4_str(), 0, str.size(), pGr->tlu(12), pGr->tlu(static_cast<int>(alloc.height / 2)) - pGr->getFontHeight(fnt)/2);
	    goto Cleanup;
	}

	// are we dealing with a file or directory here?
	struct stat st;
	if (!stat (file_name, &st)) 
	{
		if (!S_ISREG(st.st_mode)) 
		{
			painter.drawChars (str.ucs4_str().ucs4_str(), 0, str.size(), pGr->tlu(12), pGr->tlu(static_cast<int>(alloc.height / 2)) - pGr->getFontHeight(fnt)/2);
			goto Cleanup;
		}
	}

	GsfInput * input = nullptr;
	UT_DEBUGMSG(("file_name %s \n",file_name));
	input = UT_go_file_open (file_name, nullptr);
	if (!input)
		goto Cleanup;
	char Buf[4097] = "";  // 4096+nul ought to be enough
	UT_uint32 iNumbytes = UT_MIN(4096, gsf_input_size(input));
	gsf_input_read(input, iNumbytes, (guint8 *)(Buf));
	Buf[iNumbytes] = '\0';

	IEGraphicFileType ief = IE_ImpGraphic::fileTypeForContents(Buf,4096);
	if((ief == IEGFT_Unknown) || (ief == IEGFT_Bogus))
	{
		    painter.drawChars (str.ucs4_str().ucs4_str(), 0, str.size(), pGr->tlu(12), pGr->tlu(static_cast<int>(alloc.height / 2)) - pGr->getFontHeight(fnt)/2);
			g_object_unref (G_OBJECT (input));
			goto Cleanup;
	}
	g_object_unref (G_OBJECT (input));
	input = UT_go_file_open (file_name, nullptr);
	size_t num_bytes = gsf_input_size(input);
	UT_Byte * bytes = (UT_Byte *) gsf_input_read(input, num_bytes,nullptr );
	if(bytes == nullptr)
	{
		    painter.drawChars (str.ucs4_str().ucs4_str(), 0, str.size(), pGr->tlu(12), pGr->tlu(static_cast<int>(alloc.height / 2)) - pGr->getFontHeight(fnt)/2);
			g_object_unref (G_OBJECT (input));
			goto Cleanup;
	}
	UT_ByteBuf * pBB = new UT_ByteBuf();
	pBB->append(bytes,num_bytes);
	g_object_unref (G_OBJECT (input));
	//
	// OK load the data into a GdkPixbuf
	//
	// Jean: comented out next line (and an other one below), we don't use it
	// bool bLoadFailed = false;
	//
	GdkPixbuf * pixbuf = pixbufForByteBuf ( pBB);
	delete pBB;
	if(pixbuf == nullptr)
	{
		//
		// Try a fallback loader here.
		//
		painter.drawChars (str.ucs4_str().ucs4_str(), 0, str.size(), pGr->tlu(12), pGr->tlu(static_cast<int>(alloc.height / 2)) - pGr->getFontHeight(fnt)/2);
		// bLoadFailed = true;
	    goto Cleanup;
	}

	pImage = new GR_UnixImage(nullptr,pixbuf);

	iImageWidth = gdk_pixbuf_get_width (pixbuf);
	iImageHeight = gdk_pixbuf_get_height (pixbuf);
	if (alloc.width >= iImageWidth && alloc.height >= iImageHeight)
		scale_factor = 1.0;
	else
		scale_factor = MIN( static_cast<double>(alloc.width)/iImageWidth,
							static_cast<double>(alloc.height)/iImageHeight);
		
	scaled_width  = static_cast<int>(scale_factor * iImageWidth);
	scaled_height = static_cast<int>(scale_factor * iImageHeight);

	static_cast<GR_UnixImage *>(pImage)->scale(scaled_width,scaled_height);	
	painter.drawImage(pImage,
					  pGr->tlu(static_cast<int>((alloc.width  - scaled_width ) / 2)),
					  pGr->tlu(static_cast<int>((alloc.height - scaled_height) / 2)));
		
	answer = 1;
	}
	
 Cleanup:
	FREEP(file_name);
#if GTK_CHECK_VERSION(4, 10, 0)
	if (pGr && m_previewCr)
		pGr->setCairo(nullptr);
#endif
	DELETEP(pImage);
	DELETEP(pGr);

	return answer;
}

GdkPixbuf *  XAP_UnixDialog_FileOpenSaveAs::pixbufForByteBuf (UT_ByteBuf * pBB)
{
	if ( !pBB || !pBB->getLength() )
		return nullptr;

	GdkPixbuf * pixbuf = nullptr;

	bool bIsXPM = false;
	const char * szBuf = reinterpret_cast<const char *>(pBB->getPointer(0));
	if((pBB->getLength() > 9) && (strncmp (szBuf, "/* XPM */", 9) == 0))
	{
		bIsXPM = true;
	}

	if(bIsXPM)
	{
		UT_DEBUGMSG(("XPM is no longer supported\n"));
		UT_ASSERT_NOT_REACHED();
	}
	else
	{
		GError * err = nullptr;
		GdkPixbufLoader * ldr = nullptr;

		ldr = gdk_pixbuf_loader_new ();
		if (!ldr)
			{
				UT_DEBUGMSG (("GdkPixbuf: couldn't create loader! WTF?\n"));
				UT_ASSERT (ldr);
				return nullptr ;
			}

		if ( FALSE== gdk_pixbuf_loader_write (ldr, static_cast<const guchar *>(pBB->getPointer (0)),
											  static_cast<gsize>(pBB->getLength ()), &err) )
			{
				UT_DEBUGMSG(("DOM: couldn't write to loader: %s\n", err->message));
				g_error_free(err);
				gdk_pixbuf_loader_close (ldr, nullptr);
				g_object_unref (G_OBJECT(ldr));
				return nullptr ;
			}
		
		gdk_pixbuf_loader_close (ldr, nullptr);
		pixbuf = gdk_pixbuf_loader_get_pixbuf (ldr);

		// ref before closing the loader
		if ( pixbuf )
			g_object_ref (G_OBJECT(pixbuf));

		g_object_unref (G_OBJECT(ldr));
	}

	return pixbuf;
}
