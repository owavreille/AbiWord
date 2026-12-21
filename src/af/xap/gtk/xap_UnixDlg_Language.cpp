/* AbiSource Application Framework
 * Copyright (C) 1998-2000 AbiSource, Inc.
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <gtk/gtk.h>

#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "xap_UnixDialogHelper.h"
#include "xap_UnixDlg_Language.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"


XAP_Dialog * XAP_UnixDialog_Language::static_constructor(XAP_DialogFactory * pFactory,
							 XAP_Dialog_Id id)
{
	return new XAP_UnixDialog_Language(pFactory,id);
}

XAP_UnixDialog_Language::XAP_UnixDialog_Language(XAP_DialogFactory * pDlgFactory,
						 XAP_Dialog_Id id)
  : XAP_Dialog_Language(pDlgFactory,id), m_pLanguageList ( nullptr )
{
}

void XAP_UnixDialog_Language::s_lang_dblclicked(GtkTreeView * /*treeview*/,
												GtkTreePath * /*arg1*/,
												GtkTreeViewColumn * /*arg2*/,
												XAP_UnixDialog_Language * me)
{
	abi_gtk_dialog_response(me->m_windowMain, GTK_RESPONSE_CLOSE);
}

void XAP_UnixDialog_Language::s_lang_activated(GtkListView *, guint, XAP_UnixDialog_Language * me)
{
	abi_gtk_dialog_response(me->m_windowMain, GTK_RESPONSE_CLOSE);
}

XAP_UnixDialog_Language::~XAP_UnixDialog_Language(void)
{
}

void XAP_UnixDialog_Language::event_setLang()
{
	gint row = 0;

	row = abi_gtk_string_list_view_get_selected(m_pLanguageList);
	if (row < 0)
	{
		m_answer = XAP_Dialog_Language::a_CANCEL;
		return;
	}
  
	if (row >= 0) {
	  if (!m_pLanguage || g_ascii_strcasecmp(m_pLanguage, m_ppLanguages[row]))
	    {
	      _setLanguage(m_ppLanguages[row]);
	      m_bChangedLanguage = true;
		  m_answer = XAP_Dialog_Language::a_OK;

		  bool b = abi_gtk_toggle_get_active(m_cbDefaultLanguage);
		  setMakeDocumentDefault(b);
	    }
	  else {
		  m_answer = XAP_Dialog_Language::a_CANCEL;
	  }
	} else {
		UT_ASSERT_NOT_REACHED();
		m_answer = XAP_Dialog_Language::a_CANCEL;
	}
}

GtkWidget * XAP_UnixDialog_Language::constructWindow(void)
{
	const XAP_StringSet * pSS = m_pApp->getStringSet();
	GtkCellRenderer *renderer;
	GtkTreeViewColumn *column;
	
	GtkBuilder * builder = newDialogBuilderFromResource("xap_UnixDlg_Language.ui");

	// Update our member variables with the important widgets that 
	// might need to be queried or altered later
	m_windowMain = GTK_WIDGET(gtk_builder_get_object(builder, "xap_UnixDlg_Language"));
	m_pLanguageList = GTK_WIDGET(gtk_builder_get_object(builder, "tvAvailableLanguages"));
	m_lbDefaultLanguage = GTK_WIDGET(gtk_builder_get_object(builder, "lbDefaultLanguage"));
	m_cbDefaultLanguage = GTK_WIDGET(gtk_builder_get_object(builder, "cbDefaultLanguage"));

	std::string s;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_ULANG_LangTitle,s);
	gtk_window_set_title (GTK_WINDOW(m_windowMain), s.c_str());
	localizeLabelMarkup (GTK_WIDGET(gtk_builder_get_object(builder, "lbAvailableLanguages")), pSS, XAP_STRING_ID_DLG_ULANG_AvailableLanguages);
	getDocDefaultLangDescription(s);
	gtk_label_set_text (GTK_LABEL(m_lbDefaultLanguage), s.c_str());
	getDocDefaultLangCheckboxLabel(s);
	abi_gtk_set_buttonish_label(m_cbDefaultLanguage, s.c_str());
	abi_gtk_toggle_set_active(m_cbDefaultLanguage, isMakeDocumentDefault());

	m_pLanguageList = abi_gtk_string_list_view_take(m_pLanguageList);
	(void)renderer;
	(void)column;
	  
	g_object_unref(G_OBJECT(builder));

	return m_windowMain;
}

void XAP_UnixDialog_Language::_populateWindowData()
{
	abi_gtk_string_list_view_clear(m_pLanguageList);
	for (UT_uint32 i = 0; i < m_iLangCount; i++)
		abi_gtk_string_list_view_append(m_pLanguageList, m_ppLanguages[i]);

	gtk_widget_grab_focus(m_pLanguageList);
	if (m_pLanguage) {
		for (UT_uint32 i = 0; i < m_iLangCount; i++)
		{
			if (!g_ascii_strcasecmp(m_pLanguage, m_ppLanguages[i])) {
				abi_gtk_string_list_view_select(m_pLanguageList, static_cast<gint>(i));
				break;
			}
		}
	}
	return;
}

void XAP_UnixDialog_Language::runModal(XAP_Frame * pFrame)
{
  // build the dialog
  GtkWidget * cf = constructWindow();    
  UT_return_if_fail(cf);	
	
  _populateWindowData();
  
  g_signal_connect(G_OBJECT(m_pLanguageList),
				   "activate",
				   G_CALLBACK(s_lang_activated),
				   static_cast<gpointer>(this));

  abiRunModalDialog(cf, pFrame, this, GTK_RESPONSE_CLOSE, false );
  event_setLang();
  
  abiDestroyWidget(cf);
}
