/* AbiWord
 * Copyright (C) 2000 AbiSource, Inc.
 * Copyright (C) 2004 Martin Sevior <msevior@physics.unimelb.edu.au>
 * Copyright (C) 2025 Hubert Figuière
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

#include <stdlib.h>
#include <time.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"

// This header defines some functions for Unix dialogs,
// like centering them, measuring them, etc.
#include "xap_UnixDialogHelper.h"

#include "xap_App.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "xap_Strings.h"
#include "xap_Dialog_Id.h"
#include "xap_Dlg_History.h"
#include "xap_UnixDlg_History.h"

/*****************************************************************/

#if GTK_CHECK_VERSION(4, 0, 0)

enum {
	ABI_HIST_PROP_0 = 0,
	ABI_HIST_PROP_VERSION,
	ABI_HIST_PROP_STARTED,
	ABI_HIST_PROP_COMMENT,
	ABI_HIST_PROP_ID
};

struct _AbiHistoryRow {
	GObject parent_instance;
	char *version;
	char *started;
	char *comment;
	int item_id;
};

G_DECLARE_FINAL_TYPE(AbiHistoryRow, abi_history_row, ABI, HISTORY_ROW, GObject)
G_DEFINE_TYPE(AbiHistoryRow, abi_history_row, G_TYPE_OBJECT)

static void abi_history_row_finalize(GObject *object)
{
	AbiHistoryRow *self = ABI_HISTORY_ROW(object);
	g_free(self->version);
	g_free(self->started);
	g_free(self->comment);
	G_OBJECT_CLASS(abi_history_row_parent_class)->finalize(object);
}

static void abi_history_row_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	AbiHistoryRow *self = ABI_HISTORY_ROW(object);
	switch (prop_id) {
	case ABI_HIST_PROP_VERSION:
		g_value_set_string(value, self->version);
		break;
	case ABI_HIST_PROP_STARTED:
		g_value_set_string(value, self->started);
		break;
	case ABI_HIST_PROP_COMMENT:
		g_value_set_string(value, self->comment);
		break;
	case ABI_HIST_PROP_ID:
		g_value_set_int(value, self->item_id);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_history_row_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	AbiHistoryRow *self = ABI_HISTORY_ROW(object);
	switch (prop_id) {
	case ABI_HIST_PROP_VERSION:
		g_free(self->version);
		self->version = g_value_dup_string(value);
		break;
	case ABI_HIST_PROP_STARTED:
		g_free(self->started);
		self->started = g_value_dup_string(value);
		break;
	case ABI_HIST_PROP_COMMENT:
		g_free(self->comment);
		self->comment = g_value_dup_string(value);
		break;
	case ABI_HIST_PROP_ID:
		self->item_id = g_value_get_int(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_history_row_class_init(AbiHistoryRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = abi_history_row_finalize;
	object_class->get_property = abi_history_row_get_property;
	object_class->set_property = abi_history_row_set_property;
	g_object_class_install_property(object_class, ABI_HIST_PROP_VERSION,
		g_param_spec_string("version", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_HIST_PROP_STARTED,
		g_param_spec_string("started", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_HIST_PROP_COMMENT,
		g_param_spec_string("comment", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_HIST_PROP_ID,
		g_param_spec_int("item-id", nullptr, nullptr, G_MININT, G_MAXINT, 0,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
}

static void abi_history_row_init(AbiHistoryRow *)
{
}

static AbiHistoryRow *abi_history_row_new(const char *version, const char *started, const char *comment, int item_id)
{
	return ABI_HISTORY_ROW(g_object_new(abi_history_row_get_type(),
		"version", version ? version : "",
		"started", started ? started : "",
		"comment", comment ? comment : "",
		"item-id", item_id,
		nullptr));
}

static void history_column_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 4);
	gtk_widget_set_margin_end(label, 4);
	gtk_list_item_set_child(item, label);
}

static void history_column_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer prop)
{
	GObject *row = G_OBJECT(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (!row || !label || !prop)
		return;
	gchar *text = nullptr;
	g_object_get(row, static_cast<const char *>(prop), &text, nullptr);
	gtk_label_set_text(GTK_LABEL(label), text ? text : "");
	g_free(text);
}

static void history_add_column(GtkColumnView *view, const char *title, const char *prop)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(history_column_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(history_column_bind), const_cast<char *>(prop));
	GtkColumnViewColumn *column = gtk_column_view_column_new(title ? title : "", factory);
	gtk_column_view_append_column(view, column);
	g_object_unref(column);
}

static void s_history_selection_changed(GtkSelectionModel *model, guint, guint, XAP_UnixDialog_History *dlg)
{
	if (!dlg || !GTK_IS_SINGLE_SELECTION(model))
		return;
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(model);
	guint pos = gtk_single_selection_get_selected(selection);
	if (pos == GTK_INVALID_LIST_POSITION)
		return;
	AbiHistoryRow *row = ABI_HISTORY_ROW(gtk_single_selection_get_selected_item(selection));
	if (!row)
		return;
	UT_DEBUGMSG(("Vlaue of id selected %d \n", row->item_id));
	dlg->setSelectionId(static_cast<UT_uint32>(row->item_id));
}

#else
static void s_history_selected(GtkTreeView *treeview,
                            XAP_UnixDialog_History * dlg)
{
	UT_ASSERT(treeview && dlg);

	GtkTreeSelection * selection;
	GtkTreeIter iter;
	GtkTreeModel * model;
	UT_sint32 item;
	selection = gtk_tree_view_get_selection( GTK_TREE_VIEW(treeview) );
	if (!selection || !gtk_tree_selection_get_selected (selection, &model, &iter)) {
		return;
	}
	UT_DEBUGMSG(("In s_history_selected \n"));
	// Get the row and col number
	GValue value;
    value.g_type = 0;
	gtk_tree_model_get_value (model, &iter,3,&value);
	item = g_value_get_int(&value);
	UT_DEBUGMSG(("Vlaue of id selected %d \n",item));
    g_value_unset(&value);
	dlg->setSelectionId(item);
}
#endif
XAP_Dialog * XAP_UnixDialog_History::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id id)
{
	XAP_UnixDialog_History * p = new XAP_UnixDialog_History(pFactory,id);
	return p;
}

XAP_UnixDialog_History::XAP_UnixDialog_History(XAP_DialogFactory * pDlgFactory,
										 XAP_Dialog_Id id)
	: XAP_Dialog_History(pDlgFactory,id),
	  m_windowMain(nullptr),
	  m_wListWindow(nullptr),
	  m_wTreeView(nullptr)
{
}

XAP_UnixDialog_History::~XAP_UnixDialog_History(void)
{
}

void XAP_UnixDialog_History::runModal(XAP_Frame * pFrame)
{
	UT_ASSERT(pFrame);
	// build the dialog
	GtkWidget * cf = _constructWindow();    
	UT_return_if_fail(cf);	

	switch (abiRunModalDialog(cf, pFrame, this, GTK_RESPONSE_CLOSE,false ))
	{
	case GTK_RESPONSE_CLOSE:
		m_answer = a_CANCEL;
		break;
	case GTK_RESPONSE_OK:
		m_answer = a_OK;
		break;
	default:
		m_answer = a_CANCEL;
		break;
	}
	abiDestroyWidget(cf);
}

GtkWidget * XAP_UnixDialog_History::_constructWindow(void)
{
    const XAP_StringSet * pSS = m_pApp->getStringSet();
	
	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("xap_UnixDlg_History.ui");

	// Update our member variables with the important widgets that 
	// might need to be queried or altered later
	m_windowMain = GTK_WIDGET(gtk_builder_get_object(builder, "xap_UnixDlg_History"));
	UT_ASSERT(m_windowMain);
	std::string s;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_History_WindowLabel,s);
	gtk_window_set_title (GTK_WINDOW(m_windowMain), s.c_str());
	m_wListWindow = GTK_WIDGET(gtk_builder_get_object(builder, "wListWindow"));

	_fillHistoryTree();

#if GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect(gtk_column_view_get_model(GTK_COLUMN_VIEW(m_wTreeView)),
			 "selection-changed",
			 G_CALLBACK(s_history_selection_changed),
			 static_cast<gpointer>(this));
#else
	// set the single selection mode for the TreeView
    gtk_tree_selection_set_mode (gtk_tree_view_get_selection (GTK_TREE_VIEW (m_wTreeView)), GTK_SELECTION_SINGLE);	
	g_signal_connect_after(G_OBJECT(m_wTreeView),
						   "cursor-changed",
						   G_CALLBACK(s_history_selected),
						   static_cast<gpointer>(this));
#endif
	abi_gtk_scrolled_window_set_child (m_wListWindow, m_wTreeView);
	abi_gtk_widget_show_all(m_wTreeView);	

	_populateWindowData(builder);

	g_object_unref(G_OBJECT(builder));

	return m_windowMain;
}

void XAP_UnixDialog_History::_fillHistoryTree(void)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	GListStore *store = g_list_store_new(abi_history_row_get_type());
	GtkSingleSelection *selection = gtk_single_selection_new(G_LIST_MODEL(store));
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);
	m_wTreeView = gtk_column_view_new(nullptr);
	gtk_column_view_set_model(GTK_COLUMN_VIEW(m_wTreeView), GTK_SELECTION_MODEL(selection));
	g_object_unref(selection);
	gtk_widget_set_hexpand(m_wTreeView, TRUE);
	gtk_widget_set_vexpand(m_wTreeView, TRUE);
	gtk_widget_set_visible(m_wTreeView, TRUE);
	history_add_column(GTK_COLUMN_VIEW(m_wTreeView), getListHeader(0), "version");
	history_add_column(GTK_COLUMN_VIEW(m_wTreeView), getListHeader(1), "started");
	history_add_column(GTK_COLUMN_VIEW(m_wTreeView), getListHeader(2), "comment");

	for (UT_uint32 i = 0; i < getListItemCount(); i++)
	{
		gchar *itime = g_locale_to_utf8(getListValue(i, 1).c_str(), -1, nullptr, nullptr, nullptr);
		AbiHistoryRow *row = abi_history_row_new(getListValue(i, 0).c_str(),
							 itime ? itime : "",
							 getListValue(i, 2).c_str(),
							 static_cast<int>(getListItemId(i)));
		g_list_store_append(store, row);
		g_object_unref(row);
		g_free(itime);
	}
#else
	UT_uint32 i;
	
	GtkTreeIter iter;

	GtkTreeStore * model = gtk_tree_store_new (4, // Total number of columns
                                          G_TYPE_STRING,   //Version number
										  G_TYPE_STRING, //           
										  G_TYPE_STRING,
										  G_TYPE_INT); //

	// build a list of all items
    for (i = 0; i < getListItemCount(); i++)
	{
		// Add a new row to the model
		gchar *itime = g_locale_to_utf8(getListValue(i, 1).c_str(), -1, nullptr, nullptr, nullptr);
		gtk_tree_store_append (model, &iter,nullptr);
		gtk_tree_store_set (model, &iter, 0, getListValue(i, 0).c_str(),
							1, itime,
							2, getListValue(i, 2).c_str(),
							3, getListItemId(i),
							-1);
		g_free(itime);
	}
    m_wTreeView = gtk_tree_view_new_with_model (GTK_TREE_MODEL (model));

	g_object_unref (model);	
//
// Renderer for the view
//
	GtkCellRenderer * renderer = gtk_cell_renderer_text_new ();
//
// Now create columns and add them to the tree
//
	GtkTreeViewColumn * column0 = gtk_tree_view_column_new_with_attributes (getListHeader(0), renderer,
                                                      "text", 0,
                                                      nullptr);
	gtk_tree_view_append_column (GTK_TREE_VIEW (m_wTreeView), column0);
	GtkTreeViewColumn * column1 = gtk_tree_view_column_new_with_attributes (getListHeader(1), renderer,
                                                      "text", 1,
                                                      nullptr);
	gtk_tree_view_append_column (GTK_TREE_VIEW (m_wTreeView), column1);
	GtkTreeViewColumn * column2 = gtk_tree_view_column_new_with_attributes (getListHeader(2), renderer,
                                                      "text", 2,
                                                      nullptr);
	gtk_tree_view_append_column (GTK_TREE_VIEW (m_wTreeView), column2);
#endif
	
	// now select first item in box
 	gtk_widget_grab_focus (m_wTreeView);

}

void XAP_UnixDialog_History::_populateWindowData(GtkBuilder* builder)
{
    const XAP_StringSet * pSS = m_pApp->getStringSet();

	localizeLabelMarkup (GTK_WIDGET(gtk_builder_get_object(builder, "lbDocumentDetails")), pSS, XAP_STRING_ID_DLG_History_DocumentDetails);
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbDocumentName")), getHeaderLabel(0));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbDocNameVal")), getHeaderValue(0).c_str());
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbVersion")), getHeaderLabel(1));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbVersionVal")), getHeaderValue(1).c_str());
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbCreated")), getHeaderLabel(2));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbCreatedVal")), getHeaderValue(2).c_str());
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbSaved")), getHeaderLabel(3));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbSavedVal")), getHeaderValue(3).c_str());
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbEditTime")), getHeaderLabel(4));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbEditTimeVal")), getHeaderValue(4).c_str());
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbIdentifier")), getHeaderLabel(5));
	gtk_label_set_text (GTK_LABEL(gtk_builder_get_object(builder, "lbIdentifierVal")), getHeaderValue(5).c_str());
	setLabelMarkup (GTK_WIDGET(gtk_builder_get_object(builder, "lbVersionHistory")), getListTitle());
	localizeButton(GTK_WIDGET(gtk_builder_get_object(builder, "okbutton1")), pSS, XAP_STRING_ID_DLG_History_Restore);
}


