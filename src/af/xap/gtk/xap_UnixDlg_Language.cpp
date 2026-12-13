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

#if GTK_CHECK_VERSION(4, 0, 0)
void XAP_UnixDialog_Language::s_lang_activated(GtkListView *, guint, XAP_UnixDialog_Language * me)
{
	abi_gtk_dialog_response(me->m_windowMain, GTK_RESPONSE_CLOSE);
}

static void s_lang_setup(GtkSignalListItemFactory *, GtkListItem * item, gpointer)
{
	GtkWidget * label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_item_set_child(item, label);
}

static void s_lang_bind(GtkSignalListItemFactory *, GtkListItem * item, gpointer)
{
	GtkStringObject * text = GTK_STRING_OBJECT(gtk_list_item_get_item(item));
	GtkWidget * label = gtk_list_item_get_child(item);
	if (label && text)
		gtk_label_set_text(GTK_LABEL(label), gtk_string_object_get_string(text));
}
#endif

XAP_UnixDialog_Language::~XAP_UnixDialog_Language(void)
{
}

void XAP_UnixDialog_Language::event_setLang()
{
	gint row = 0;

#if GTK_CHECK_VERSION(4, 0, 0)
	GtkSelectionModel * selection = gtk_list_view_get_model(GTK_LIST_VIEW(m_pLanguageList));
	if (!selection || !GTK_IS_SINGLE_SELECTION(selection))
	{
		m_answer = XAP_Dialog_Language::a_CANCEL;
		return;
	}
	guint pos = gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(selection));
	if (pos == GTK_INVALID_LIST_POSITION)
	{
		m_answer = XAP_Dialog_Language::a_CANCEL;
		return;
	}
	row = static_cast<gint>(pos);
#else
	GtkTreeSelection * selection;
	GtkTreeIter iter;
	GtkTreeModel * model;

	selection = gtk_tree_view_get_selection( GTK_TREE_VIEW(m_pLanguageList) );

	// if there is no selection, or the selection's data (GtkListItem widget)
	// is empty, return cancel.  GTK can make this happen.
	if ( !selection || 
		 !gtk_tree_selection_get_selected (selection, &model, &iter)
	   )
	{
		m_answer = XAP_Dialog_Language::a_CANCEL;
		return;
	}

	// get the ID of the selected Type
	gtk_tree_model_get (model, &iter, 1, &row, -1);
#endif
  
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

#if GTK_CHECK_VERSION(4, 0, 0)
	GtkWidget * list = gtk_list_view_new(nullptr, nullptr);
	gtk_widget_set_hexpand(list, TRUE);
	gtk_widget_set_vexpand(list, TRUE);
	gtk_widget_set_visible(list, TRUE);
	GtkWidget * scrolled = gtk_widget_get_parent(m_pLanguageList);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
	m_pLanguageList = list;
	(void)renderer;
	(void)column;
#else
	// add a column to our TreeViews

	renderer = gtk_cell_renderer_text_new ();
	column = gtk_tree_view_column_new_with_attributes ("Format",
													   renderer,
													   "text", 
													   0,
													   nullptr);
	gtk_tree_view_append_column( GTK_TREE_VIEW(m_pLanguageList), column);
#endif
	  
	g_object_unref(G_OBJECT(builder));

	return m_windowMain;
}

void XAP_UnixDialog_Language::_populateWindowData()
{
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkStringList * strings = gtk_string_list_new(nullptr);
	for (UT_uint32 i = 0; i < m_iLangCount; i++)
		gtk_string_list_append(strings, m_ppLanguages[i]);

	GtkSingleSelection * selection = gtk_single_selection_new(G_LIST_MODEL(strings));
	gtk_single_selection_set_autoselect(selection, TRUE);
	gtk_single_selection_set_can_unselect(selection, FALSE);

	GtkListItemFactory * factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(s_lang_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(s_lang_bind), nullptr);
	gtk_list_view_set_factory(GTK_LIST_VIEW(m_pLanguageList), factory);
	gtk_list_view_set_model(GTK_LIST_VIEW(m_pLanguageList), GTK_SELECTION_MODEL(selection));
	g_object_unref(factory);

	gtk_widget_grab_focus(m_pLanguageList);
	if (m_pLanguage) {
		for (UT_uint32 i = 0; i < m_iLangCount; i++)
		{
			if (!g_ascii_strcasecmp(m_pLanguage, m_ppLanguages[i])) {
				gtk_single_selection_set_selected(selection, i);
				gtk_list_view_scroll_to(GTK_LIST_VIEW(m_pLanguageList), i,
										GTK_LIST_SCROLL_FOCUS, nullptr);
				break;
			}
		}
	}
	g_object_unref(selection);
	return;
#else
	GtkListStore *model;
	GtkTreeIter iter;
	
	model = gtk_list_store_new (2, 
							    G_TYPE_STRING,
								G_TYPE_INT);
	
	for (UT_uint32 i = 0; i < m_iLangCount; i++)
	{		
		// Add a new row to the model
		gtk_list_store_append (model, &iter);
		
		gtk_list_store_set (model, &iter,
							0, m_ppLanguages[i],
							1, i,
							-1);
	}
	
	gtk_tree_view_set_model(GTK_TREE_VIEW(m_pLanguageList), reinterpret_cast<GtkTreeModel *>(model));
	
	g_object_unref (model);	
	
	// now select first item in box
 	gtk_widget_grab_focus (m_pLanguageList);
	
	if (m_pLanguage) {
		gint foundAt = -1;
		for (UT_uint32 i = 0; i < m_iLangCount; i++)
		{
			if (!g_ascii_strcasecmp(m_pLanguage, m_ppLanguages[i])) {
				foundAt = i;
				break;
			}
		}  
		
		if (foundAt != -1) {
			GtkTreePath* path = gtk_tree_path_new ();
			gtk_tree_path_append_index (path, foundAt);
			
			gtk_tree_view_set_cursor(GTK_TREE_VIEW(m_pLanguageList),
									 path, 
									 gtk_tree_view_get_column (GTK_TREE_VIEW(m_pLanguageList), 0), 
									 FALSE);
			gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(m_pLanguageList),
						     path, nullptr, TRUE, 0.5, 0.0);
			gtk_widget_grab_focus (m_pLanguageList);
			
			gtk_tree_path_free (path);
		}
	}
#endif
}

void XAP_UnixDialog_Language::runModal(XAP_Frame * pFrame)
{
  // build the dialog
  GtkWidget * cf = constructWindow();    
  UT_return_if_fail(cf);	
	
  _populateWindowData();
  
#if GTK_CHECK_VERSION(4, 0, 0)
  g_signal_connect(G_OBJECT(m_pLanguageList),
				   "activate",
				   G_CALLBACK(s_lang_activated),
				   static_cast<gpointer>(this));
#else
  // connect a dbl-clicked signal to the column
  g_signal_connect_after(G_OBJECT(m_pLanguageList),
						   "row-activated",
						   G_CALLBACK(s_lang_dblclicked),
						   static_cast<gpointer>(this));
#endif

  abiRunModalDialog(cf, pFrame, this, GTK_RESPONSE_CLOSE, false );
  event_setLang();
  
  abiDestroyWidget(cf);
}
