/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t -*- */
/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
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

//////////////////////////////////////////////////////////////////
// THIS CODE RUNS BOTH THE "Find" AND THE "Find-Replace" DIALOGS.
//////////////////////////////////////////////////////////////////

#include <stdlib.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "xap_UnixDialogHelper.h"
#include "xap_GtkUtils.h"
#include "xap_GtkComboBoxHelpers.h"

#include "xap_App.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_Dialog_Replace.h"
#include "ap_UnixDialog_Replace.h"

XAP_Dialog * AP_UnixDialog_Replace::static_constructor(XAP_DialogFactory * pFactory,
													   XAP_Dialog_Id id)
{
	return new AP_UnixDialog_Replace(pFactory,id);
}

AP_UnixDialog_Replace::AP_UnixDialog_Replace(XAP_DialogFactory * pDlgFactory,
											   XAP_Dialog_Id id)
	: AP_Dialog_Replace(pDlgFactory,id)
	, m_comboFind(nullptr)
	, m_comboReplace(nullptr)
	, m_checkbuttonMatchCase(nullptr)
	, m_checkbuttonWholeWord(nullptr)
	, m_checkbuttonReverseFind(nullptr)
	, m_buttonFind(nullptr)
	, m_buttonFindReplace(nullptr)
	, m_buttonReplaceAll(nullptr)
{
}

AP_UnixDialog_Replace::~AP_UnixDialog_Replace(void)
{
}

/*****************************************************************/

void AP_UnixDialog_Replace::s_response_triggered(GtkWidget * widget, gint resp, AP_UnixDialog_Replace * dlg)
{
	UT_return_if_fail(widget && dlg);

	if ( resp == BUTTON_FIND )
	  dlg->event_Find();
	else if ( resp == BUTTON_REPLACE)
	  dlg->event_Replace();
	else if ( resp == BUTTON_REPLACE_ALL)
	  dlg->event_ReplaceAll();
	else
	  abiDestroyWidget ( widget ) ; // will trigger other events
}

static void s_find_entry_activate(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_Find();
}

static void s_find_entry_change(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_FindEntryChange();
}

static void s_replace_entry_activate(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_Replace();
}

static void s_match_case_toggled(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_MatchCaseToggled();
}

static void s_whole_word_toggled(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_WholeWordToggled();
}

static void s_reverse_find_toggled(GtkWidget * widget, AP_UnixDialog_Replace * dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);
	dlg->event_ReverseFindToggled();
}

static void s_destroy_clicked(GtkWidget * /* widget */,
			      AP_UnixDialog_Replace * dlg)
{
	UT_ASSERT(dlg);
	dlg->event_Cancel();
}

static void s_find_clicked(GtkWidget * /*btn*/, GtkWidget * dlg)
{
	abi_gtk_dialog_response(dlg, AP_UnixDialog_Replace::BUTTON_FIND);
}

static void s_findreplace_clicked(GtkWidget * /*btn*/, GtkWidget * dlg)
{
	abi_gtk_dialog_response(dlg, AP_UnixDialog_Replace::BUTTON_REPLACE);
}

static void s_replaceall_clicked(GtkWidget * /*btn*/, GtkWidget * dlg)
{
	abi_gtk_dialog_response(dlg, AP_UnixDialog_Replace::BUTTON_REPLACE_ALL);
}

/*****************************************************************/

void AP_UnixDialog_Replace::activate(void)
{
	UT_ASSERT(m_windowMain);
	ConstructWindowName();
	gtk_window_set_title (GTK_WINDOW (m_windowMain), m_WindowName);
	XAP_gtk_window_raise(m_windowMain);
}

void AP_UnixDialog_Replace::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
	UT_ASSERT(m_windowMain);
	ConstructWindowName();
	gtk_window_set_title (GTK_WINDOW (m_windowMain), m_WindowName);
}

void AP_UnixDialog_Replace::runModeless(XAP_Frame * pFrame)
{
	// Build the window's widgets and arrange them
	GtkWidget * mainWindow = _constructWindow();
	UT_return_if_fail(mainWindow);

	abiSetupModelessDialog(mainWindow, pFrame, this, BUTTON_CANCEL) ;

	// Populate the window's data items
	_populateWindowData();
	
	// this dialog needs this
	setView(static_cast<FV_View *> (getActiveFrame()->getCurrentView()));
}

static UT_UCS4String
get_combobox_text(GtkWidget* combo)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	/* Avec saisie, get_active_text relit le GtkEntry, pas seulement une ligne d'historique. */
	gchar * text = abi_gtk_combo_text_get_active_text(combo);
	UT_UCS4String ucs(text ? text : "");
	g_free(text);
	return ucs;
#else
	UT_UCS4String ucs = abi_gtk_entry_get_text(abi_gtk_combo_box_get_child(GTK_WIDGET(combo)));

	return ucs;
#endif
}

void AP_UnixDialog_Replace::event_Find(void)
{
	UT_UCS4String findEntryText = get_combobox_text(m_comboFind);
	if (findEntryText.empty()) // do nothing when the find field is empty
		return;

	// utf8->ucs4
	setFindString(findEntryText.ucs4_str());

	UT_UCS4String replaceEntryText = get_combobox_text(m_comboReplace);
	setReplaceString(replaceEntryText.ucs4_str());

	if (!getReverseFind())	
		findNext();
	else
		findPrev();
}

void AP_UnixDialog_Replace::event_FindEntryChange(void)
{
	const UT_UCS4String input = get_combobox_text(m_comboFind);
	bool enable = !input.empty();
	gtk_widget_set_sensitive(m_buttonFind, enable);
	if (m_id == (XAP_Dialog_Id)AP_DIALOG_ID_REPLACE)
	{
		gtk_widget_set_sensitive(m_buttonFindReplace, enable);
		gtk_widget_set_sensitive(m_buttonReplaceAll, enable);
	}
}		

void AP_UnixDialog_Replace::event_Replace(void)
{
	UT_UCS4String findEntryText;
	UT_UCS4String replaceEntryText;

	findEntryText = get_combobox_text(m_comboFind);
	replaceEntryText = get_combobox_text(m_comboReplace);
	
	setFindString(findEntryText.ucs4_str());
	setReplaceString(replaceEntryText.ucs4_str());

	if(!getReverseFind())	
		findReplace();
	else
		findReplaceReverse();
}

void AP_UnixDialog_Replace::event_ReplaceAll(void)
{
	UT_UCS4String findEntryText;
	UT_UCS4String replaceEntryText;

	findEntryText = get_combobox_text(m_comboFind);
	replaceEntryText = get_combobox_text(m_comboReplace);
	
	setFindString(findEntryText.ucs4_str());
	setReplaceString(replaceEntryText.ucs4_str());
	
	findReplaceAll();
}

void AP_UnixDialog_Replace::event_MatchCaseToggled(void)
{
	setMatchCase(abi_gtk_toggle_get_active(m_checkbuttonMatchCase));
}

void AP_UnixDialog_Replace::event_WholeWordToggled(void)
{
	setWholeWord(abi_gtk_toggle_get_active(m_checkbuttonWholeWord));
}

void AP_UnixDialog_Replace::event_ReverseFindToggled(void)
{
	setReverseFind(abi_gtk_toggle_get_active(m_checkbuttonReverseFind));
}

void AP_UnixDialog_Replace::event_Cancel(void)
{
	m_answer = AP_Dialog_Replace::a_CANCEL;
	destroy();
}

void AP_UnixDialog_Replace::destroy(void)
{
	_storeWindowData();
	modeless_cleanup();
	abiDestroyWidget(m_windowMain);
	m_windowMain = nullptr;
}

/*****************************************************************/

#if GTK_CHECK_VERSION(4, 0, 0)
/* Le .ui reste un GtkComboBox has-entry : GtkBuilder refuse AbiEntryCombo.
 * On le remplace par abi_gtk_combo_text_new(TRUE), dans la même cellule. */
static GtkWidget * replace_builder_combo_with_entry(GtkWidget * old_combo)
{
	if (!old_combo)
		return nullptr;

	GtkWidget * combo = abi_gtk_combo_text_new(TRUE);
	gtk_widget_set_visible(combo, TRUE);
	gtk_widget_set_hexpand(combo, gtk_widget_get_hexpand(old_combo));
	gtk_widget_set_vexpand(combo, gtk_widget_get_vexpand(old_combo));

	int req_width = -1;
	int req_height = -1;
	gtk_widget_get_size_request(old_combo, &req_width, &req_height);
	gtk_widget_set_size_request(combo, req_width, req_height);
	gtk_widget_set_margin_start(combo, gtk_widget_get_margin_start(old_combo));
	gtk_widget_set_margin_end(combo, gtk_widget_get_margin_end(old_combo));
	gtk_widget_set_margin_top(combo, gtk_widget_get_margin_top(old_combo));
	gtk_widget_set_margin_bottom(combo, gtk_widget_get_margin_bottom(old_combo));

	GtkWidget * parent = gtk_widget_get_parent(old_combo);
	if (parent && GTK_IS_GRID(parent))
	{
		int col = 0;
		int row = 0;
		int width = 1;
		int height = 1;
		gtk_grid_query_child(GTK_GRID(parent), old_combo, &col, &row, &width, &height);
		gtk_grid_remove(GTK_GRID(parent), old_combo);
		gtk_grid_attach(GTK_GRID(parent), combo, col, row, width, height);
		return combo;
	}

	g_object_ref_sink(combo);
	g_object_unref(combo);
	return old_combo;
}

/* L'historique est une ligne : set_active_text la sélectionne.
 * Sinon le texte libre est écrit dans l'entrée. */
static void set_entry_combo_text(GtkWidget * combo, const UT_UCS4Char * str)
{
	if (!combo)
		return;
	UT_UCS4String ucs(str, 0);
	const char * utf8 = ucs.utf8_str() ? ucs.utf8_str() : "";
	if (abi_gtk_combo_text_set_active_text(combo, utf8))
		return;
	GtkWidget * entry = abi_gtk_combo_text_get_entry(combo);
	if (entry)
		abi_gtk_entry_set_text(entry, utf8);
}
#endif

GtkWidget * AP_UnixDialog_Replace::_constructWindow(void)
{
	const XAP_StringSet * pSS = m_pApp->getStringSet();

	char * unixstr = nullptr;

	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_Replace.ui");

	m_windowMain = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_Replace"));
	m_buttonFind = GTK_WIDGET(gtk_builder_get_object(builder, "btnFind"));
	m_buttonFindReplace = GTK_WIDGET(gtk_builder_get_object(builder, "btnFindReplace"));
	m_buttonReplaceAll = GTK_WIDGET(gtk_builder_get_object(builder, "btnReplaceAll"));
	m_comboFind = GTK_WIDGET(gtk_builder_get_object(builder, "comboFind"));
	m_comboReplace = GTK_WIDGET(gtk_builder_get_object(builder, "comboReplace"));
	m_checkbuttonMatchCase = GTK_WIDGET(gtk_builder_get_object(builder, "chkMatchCase"));
	m_checkbuttonWholeWord = GTK_WIDGET(gtk_builder_get_object(builder, "chkWholeWord"));
	m_checkbuttonReverseFind = GTK_WIDGET(gtk_builder_get_object(builder, "chkReverseFind"));

#if GTK_CHECK_VERSION(4, 0, 0)
	m_comboFind = replace_builder_combo_with_entry(m_comboFind);
	m_comboReplace = replace_builder_combo_with_entry(m_comboReplace);
#else
	GtkListStore* comboFind_model = gtk_list_store_new (2, G_TYPE_STRING, G_TYPE_POINTER);
	gtk_combo_box_set_model(GTK_COMBO_BOX(m_comboFind), GTK_TREE_MODEL(comboFind_model));

	GtkListStore* comboReplace_model = gtk_list_store_new (2, G_TYPE_STRING, G_TYPE_POINTER);
	gtk_combo_box_set_model(GTK_COMBO_BOX(m_comboReplace), GTK_TREE_MODEL(comboReplace_model));
#endif

	GtkWidget * labelFind = GTK_WIDGET(gtk_builder_get_object(builder, "lblFind"));
	GtkWidget * labelReplace = GTK_WIDGET(gtk_builder_get_object(builder, "lblReplace"));

	ConstructWindowName();
	gtk_window_set_title(GTK_WINDOW(m_windowMain), m_WindowName);

	UT_UTF8String s;
	CONVERT_TO_ACC_STRING(dummy,AP_STRING_ID_DLG_FR_MatchCase,unixstr);
	abi_gtk_set_buttonish_label(m_checkbuttonMatchCase, unixstr);

	CONVERT_TO_ACC_STRING(dummy,AP_STRING_ID_DLG_FR_WholeWord,unixstr);
	abi_gtk_set_buttonish_label(m_checkbuttonWholeWord, unixstr);

	CONVERT_TO_ACC_STRING(dummy,AP_STRING_ID_DLG_FR_ReverseFind,unixstr);
	abi_gtk_set_buttonish_label(m_checkbuttonReverseFind, unixstr);

	CONVERT_TO_UNIX_STRING(dummy,AP_STRING_ID_DLG_FR_ReplaceWithLabel,unixstr);
	gtk_label_set_text(GTK_LABEL(labelReplace), unixstr);

	CONVERT_TO_UNIX_STRING(dummy,AP_STRING_ID_DLG_FR_FindLabel,unixstr);
	gtk_label_set_text(GTK_LABEL(labelFind), unixstr);

	CONVERT_TO_UNIX_STRING(dummy,AP_STRING_ID_DLG_FR_ReplaceAllButton,unixstr);
	gtk_button_set_label(GTK_BUTTON(m_buttonReplaceAll), unixstr);
	FREEP(unixstr);

	// create and disable the find button initially
	gtk_widget_set_sensitive(m_buttonFind, FALSE);
	gtk_widget_set_sensitive(m_buttonFindReplace, FALSE);
	gtk_widget_set_sensitive(m_buttonReplaceAll, FALSE);

	abi_gtk_toggle_set_active(m_checkbuttonMatchCase, getMatchCase());
	abi_gtk_toggle_set_active(m_checkbuttonWholeWord, getWholeWord());
	abi_gtk_toggle_set_active(m_checkbuttonReverseFind, getReverseFind());
	
	abi_gtk_widget_show_all (m_windowMain);

	
	if (m_id != (XAP_Dialog_Id)AP_DIALOG_ID_REPLACE){
		// todo: get rid of this code once bug # 5085 is closed
		gtk_widget_set_visible(labelReplace, FALSE);
		gtk_widget_set_visible(m_comboReplace, FALSE);
		gtk_widget_set_visible(m_buttonFindReplace, FALSE);
		gtk_widget_set_visible(m_buttonReplaceAll, FALSE);
	}

	connectBasicSignals();
	abi_gtk_dialog_connect_response(m_windowMain, 
					 G_CALLBACK(s_response_triggered), this);

	// attach generic signals
	g_signal_connect(G_OBJECT(m_checkbuttonMatchCase),
					 "toggled",
					 G_CALLBACK(s_match_case_toggled),
					 this);

	g_signal_connect(G_OBJECT(m_checkbuttonWholeWord),
					 "toggled",
					 G_CALLBACK(s_whole_word_toggled),
					 this);

	g_signal_connect(G_OBJECT(m_checkbuttonReverseFind),
					 "toggled",
					 G_CALLBACK(s_reverse_find_toggled),
					 this);
	
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkWidget * findEntry = abi_gtk_combo_text_get_entry(m_comboFind);
	GtkWidget * replaceEntry = abi_gtk_combo_text_get_entry(m_comboReplace);
	if (findEntry)
		g_signal_connect(G_OBJECT(findEntry),
				 "activate",
				 G_CALLBACK(s_find_entry_activate),
				 (gpointer) this);
	g_signal_connect(G_OBJECT(m_comboFind),
			 "changed",
			 G_CALLBACK(s_find_entry_change),
			 (gpointer) this);
	if (replaceEntry)
		g_signal_connect(G_OBJECT(replaceEntry),
				 "activate",
				 G_CALLBACK(s_replace_entry_activate),
				 (gpointer) this);
#else
	g_signal_connect(G_OBJECT(abi_gtk_combo_box_get_child(m_comboFind)),
			 "activate",
			 G_CALLBACK(s_find_entry_activate),
			 (gpointer) this);
	g_signal_connect(G_OBJECT(m_comboFind),
			 "changed",
			 G_CALLBACK(s_find_entry_change),
			 (gpointer) this);
	g_signal_connect(G_OBJECT(abi_gtk_combo_box_get_child(m_comboReplace)),
			 "activate",
			 G_CALLBACK(s_replace_entry_activate),
			 (gpointer) this);
#endif

	g_signal_connect (G_OBJECT(m_buttonFind), "clicked", G_CALLBACK(s_find_clicked), m_windowMain);
	g_signal_connect (G_OBJECT(m_buttonFindReplace), "clicked", G_CALLBACK(s_findreplace_clicked), m_windowMain);
	g_signal_connect (G_OBJECT(m_buttonReplaceAll), "clicked", G_CALLBACK(s_replaceall_clicked), m_windowMain);

	// the catch-alls
	// Dont use gtk_signal_connect_after for modeless dialogs
	g_signal_connect(G_OBJECT(m_windowMain),
					   "destroy",
					   G_CALLBACK(s_destroy_clicked),
					   (gpointer) this);

	gtk_widget_queue_resize (m_windowMain);

	g_object_unref(G_OBJECT(builder));

	return m_windowMain;
}

#if !GTK_CHECK_VERSION(4, 0, 0)
static void append_string_to_model(const UT_UCS4Char* str, GtkWidget* combo, AP_UnixDialog_Replace* pThis)
{
	GtkTreeIter iter;
	GtkListStore* model = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));

	UT_UCS4String ucs4s(str, 0);
	gtk_list_store_append(model, &iter);
	gtk_list_store_set(model, &iter,
			   0, ucs4s.utf8_str(),
			   1, pThis,
			   -1);
}
#endif

void AP_UnixDialog_Replace::_populateWindowData(void)
{
	UT_ASSERT(m_comboFind && m_checkbuttonMatchCase);

#if GTK_CHECK_VERSION(4, 0, 0)
	UT_UCS4Char * findStr = getFindString();
	UT_UCS4Char * replaceStr = nullptr;
	if (m_id == (XAP_Dialog_Id)AP_DIALOG_ID_REPLACE)
		replaceStr = getReplaceString();
#else
	// last used find string
	{
		auto str = getFindString();
		append_string_to_model(str, m_comboFind, this);
		FREEP(str);
	}

	// last used replace string
	if (m_id == (XAP_Dialog_Id)AP_DIALOG_ID_REPLACE)
	{
		UT_ASSERT(m_comboReplace);
		auto str = getReplaceString();
		append_string_to_model(str, m_comboReplace, this);
		FREEP(str);
	}
#endif

	// update lists
	_updateLists();

#if GTK_CHECK_VERSION(4, 0, 0)
	/* Après l'historique : une ligne connue, sinon le texte libre dans l'entrée. */
	set_entry_combo_text(m_comboFind, findStr);
	FREEP(findStr);
	if (m_id == (XAP_Dialog_Id)AP_DIALOG_ID_REPLACE)
	{
		UT_ASSERT(m_comboReplace);
		set_entry_combo_text(m_comboReplace, replaceStr);
		FREEP(replaceStr);
	}
	event_FindEntryChange();
#endif

	// match case button
	abi_gtk_toggle_set_active(m_checkbuttonMatchCase, getMatchCase());

	// Find entry should have focus, for immediate typing
#if GTK_CHECK_VERSION(4, 0, 0)
	{
		GtkWidget * entry = abi_gtk_combo_text_get_entry(m_comboFind);
		gtk_widget_grab_focus(entry ? entry : m_comboFind);
	}
#else
	gtk_widget_grab_focus(m_comboFind);	
#endif
}

void AP_UnixDialog_Replace::_storeWindowData(void)
{
	// TODO: nothing?  The actual methods store
	// out last used data to the persist variables,
	// since we need to save state when things actually
	// happen (not when the dialog closes).
}

void AP_UnixDialog_Replace::_updateLists()
{
	_updateList(m_comboFind, &m_findList);
	_updateList(m_comboReplace, &m_replaceList);
}

void AP_UnixDialog_Replace::_updateList(GtkWidget* combo, UT_GenericVector<UT_UCS4Char*>* list)
{
	if (!combo) return; // no combo? do nothing
	if (!list) return; // no list? do nothing

#if GTK_CHECK_VERSION(4, 0, 0)
	gchar * current = abi_gtk_combo_text_get_active_text(combo);
	abi_gtk_combo_text_remove_all(combo);

	for (UT_sint32 i = 0; i < list->getItemCount(); i++)
	{
		UT_UCS4String ucs4s(list->getNthItem(i), 0);
		abi_gtk_combo_text_append(combo, ucs4s.utf8_str());
	}

	if (current && *current)
	{
		UT_UCS4String kept(current);
		set_entry_combo_text(combo, kept.ucs4_str());
	}
	g_free(current);
#else
	GtkListStore* model = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_clear(model);

	for (UT_sint32 i = 0; i<list->getItemCount(); i++)
	{
		UT_UCS4String ucs4s(list->getNthItem(i), 0); 
		append_string_to_model(list->getNthItem(i), combo, this);
	}
#endif
}
