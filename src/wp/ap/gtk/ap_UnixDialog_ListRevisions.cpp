/* AbiWord
 * Copyright (C) 2002 Dom Lachowicz <cinamod@hotmail.com>
 * Copyright (c) 2009-2023 Hubert Figuière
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

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_Dialog_ListRevisions.h"
#include "ap_UnixDialog_ListRevisions.h"

#if GTK_CHECK_VERSION(4, 0, 0)

enum {
	ABI_REV_PROP_0 = 0,
	ABI_REV_PROP_COMMENT,
	ABI_REV_PROP_DATE,
	ABI_REV_PROP_REVID,
	ABI_REV_PROP_TIMET
};

struct _AbiRevisionRow {
	GObject parent_instance;
	char *comment;
	char *date;
	guint revid;
	gint64 timet;
};

G_DECLARE_FINAL_TYPE(AbiRevisionRow, abi_revision_row, ABI, REVISION_ROW, GObject)
G_DEFINE_TYPE(AbiRevisionRow, abi_revision_row, G_TYPE_OBJECT)

static void abi_revision_row_finalize(GObject *object)
{
	AbiRevisionRow *self = ABI_REVISION_ROW(object);
	g_free(self->comment);
	g_free(self->date);
	G_OBJECT_CLASS(abi_revision_row_parent_class)->finalize(object);
}

static void abi_revision_row_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	AbiRevisionRow *self = ABI_REVISION_ROW(object);
	switch (prop_id) {
	case ABI_REV_PROP_COMMENT:
		g_value_set_string(value, self->comment);
		break;
	case ABI_REV_PROP_DATE:
		g_value_set_string(value, self->date);
		break;
	case ABI_REV_PROP_REVID:
		g_value_set_uint(value, self->revid);
		break;
	case ABI_REV_PROP_TIMET:
		g_value_set_int64(value, self->timet);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_revision_row_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	AbiRevisionRow *self = ABI_REVISION_ROW(object);
	switch (prop_id) {
	case ABI_REV_PROP_COMMENT:
		g_free(self->comment);
		self->comment = g_value_dup_string(value);
		break;
	case ABI_REV_PROP_DATE:
		g_free(self->date);
		self->date = g_value_dup_string(value);
		break;
	case ABI_REV_PROP_REVID:
		self->revid = g_value_get_uint(value);
		break;
	case ABI_REV_PROP_TIMET:
		self->timet = g_value_get_int64(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_revision_row_class_init(AbiRevisionRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = abi_revision_row_finalize;
	object_class->get_property = abi_revision_row_get_property;
	object_class->set_property = abi_revision_row_set_property;
	g_object_class_install_property(object_class, ABI_REV_PROP_COMMENT,
		g_param_spec_string("comment", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_REV_PROP_DATE,
		g_param_spec_string("date", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_REV_PROP_REVID,
		g_param_spec_uint("revid", nullptr, nullptr, 0, G_MAXUINT, 0,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_REV_PROP_TIMET,
		g_param_spec_int64("timet", nullptr, nullptr, G_MININT64, G_MAXINT64, 0,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
}

static void abi_revision_row_init(AbiRevisionRow *)
{
}

static AbiRevisionRow *abi_revision_row_new(const char *comment, const char *date, guint revid, gint64 timet)
{
	return ABI_REVISION_ROW(g_object_new(abi_revision_row_get_type(),
		"comment", comment ? comment : "",
		"date", date ? date : "",
		"revid", revid,
		"timet", timet,
		nullptr));
}

static void revision_column_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 4);
	gtk_widget_set_margin_end(label, 4);
	gtk_list_item_set_child(item, label);
}

static void revision_bind_string(GtkSignalListItemFactory *, GtkListItem *item, gpointer prop)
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

static void revision_bind_uint(GtkSignalListItemFactory *, GtkListItem *item, gpointer prop)
{
	GObject *row = G_OBJECT(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (!row || !label || !prop)
		return;
	guint value = 0;
	g_object_get(row, static_cast<const char *>(prop), &value, nullptr);
	char buf[32];
	g_snprintf(buf, sizeof(buf), "%u", value);
	gtk_label_set_text(GTK_LABEL(label), buf);
}

static GtkSorter *revision_string_sorter(const char *prop)
{
	GtkStringSorter *sorter = gtk_string_sorter_new(gtk_property_expression_new(abi_revision_row_get_type(), nullptr, prop));
	gtk_string_sorter_set_ignore_case(sorter, FALSE);
	return GTK_SORTER(sorter);
}

static GtkSorter *revision_numeric_sorter(const char *prop)
{
	return GTK_SORTER(gtk_numeric_sorter_new(gtk_property_expression_new(abi_revision_row_get_type(), nullptr, prop)));
}

static GtkColumnViewColumn *revision_add_column(GtkColumnView *view, const char *title, GCallback bind, const char *prop, GtkSorter *sorter)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(revision_column_setup), nullptr);
	g_signal_connect(factory, "bind", bind, const_cast<char *>(prop));
	GtkColumnViewColumn *column = gtk_column_view_column_new(title ? title : "", factory);
	if (sorter) {
		gtk_column_view_column_set_sorter(column, sorter);
		g_object_unref(sorter);
	}
	gtk_column_view_append_column(view, column);
	return column;
}

void AP_UnixDialog_ListRevisions::selection_changed_cb(GtkSelectionModel *model, guint, guint, AP_UnixDialog_ListRevisions *me)
{
	if (!me || !GTK_IS_SINGLE_SELECTION(model))
		return;
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(model);
	guint pos = gtk_single_selection_get_selected(selection);
	if (pos == GTK_INVALID_LIST_POSITION)
		return;
	AbiRevisionRow *row = ABI_REVISION_ROW(gtk_single_selection_get_selected_item(selection));
	if (!row)
		return;
	me->m_iId = row->revid;
	UT_DEBUGMSG(("DOM: select row: %d\n", me->m_iId));
}

void AP_UnixDialog_ListRevisions::row_activated_cb(GtkColumnView *view, guint position, AP_UnixDialog_ListRevisions *me)
{
	UT_DEBUGMSG(("row_activated\n"));
	GtkSelectionModel *model = gtk_column_view_get_model(view);
	if (GTK_IS_SINGLE_SELECTION(model))
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), position);
	selection_changed_cb(model, position, 1, me);
	abi_gtk_dialog_response(me->m_mainWindow, BUTTON_OK);
}

#else

void 
AP_UnixDialog_ListRevisions::select_row_cb(GtkTreeSelection * select, 
										   AP_UnixDialog_ListRevisions * me )
{
	GtkTreeIter iter;
	GtkTreeModel *model;
	if(gtk_tree_selection_get_selected(select, &model, &iter))
    {
        me->select_Row (iter);
    }
}


void 
AP_UnixDialog_ListRevisions::row_activated_cb(GtkTreeView *, 
											  GtkTreePath *, 
											  GtkTreeViewColumn*, 
											  AP_UnixDialog_ListRevisions * me) 
{
	UT_DEBUGMSG(("row_activated\n"));
	abi_gtk_dialog_response(me->m_mainWindow, BUTTON_OK);
}

#endif


/*****************************************************************/

XAP_Dialog * AP_UnixDialog_ListRevisions::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id id)
{
	AP_UnixDialog_ListRevisions * p = new AP_UnixDialog_ListRevisions(pFactory,id);
	return p;
}

AP_UnixDialog_ListRevisions::AP_UnixDialog_ListRevisions(XAP_DialogFactory * pDlgFactory,
							 XAP_Dialog_Id id)
  : AP_Dialog_ListRevisions(pDlgFactory,id)
  , m_mainWindow(nullptr)
#if !GTK_CHECK_VERSION(4, 0, 0)
  , m_treeModel(nullptr)
#endif
{
}

AP_UnixDialog_ListRevisions::~AP_UnixDialog_ListRevisions(void)
{
}

void AP_UnixDialog_ListRevisions::runModal(XAP_Frame * pFrame)
{
	m_mainWindow = constructWindow();
	UT_return_if_fail(m_mainWindow);

	switch ( abiRunModalDialog(m_mainWindow,
								 pFrame, this, BUTTON_OK, false ) )
	{
		case BUTTON_OK:
			event_OK () ; break ;
		default:
			event_Cancel () ; break ;
	}

	abiDestroyWidget ( m_mainWindow ) ;
}

void AP_UnixDialog_ListRevisions::event_Cancel ()
{
  m_iId = 0 ;
  m_answer = AP_Dialog_ListRevisions::a_CANCEL ;
}

void AP_UnixDialog_ListRevisions::event_OK ()
{
  m_answer = AP_Dialog_ListRevisions::a_OK ;
}

#if !GTK_CHECK_VERSION(4, 0, 0)
void AP_UnixDialog_ListRevisions::select_Row (GtkTreeIter iter)
{
    guint t = 0;
    gtk_tree_model_get (GTK_TREE_MODEL(m_treeModel), &iter, COL_REVID, &t, -1);
    m_iId = t;
    UT_DEBUGMSG(("DOM: select row: %d\n", m_iId));  
}
#endif

void AP_UnixDialog_ListRevisions::unselect_Row()
{
  UT_DEBUGMSG(("DOM: unselect row: %d 0\n", m_iId));
  m_iId = 0 ;
}

GtkWidget * AP_UnixDialog_ListRevisions::constructWindow ()
{
  GtkWidget *ap_UnixDialog_ListRevisions;
  GtkWidget *vbDialog;

  const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet();
  ap_UnixDialog_ListRevisions = abiDialogNew ( "list revisions dialog", TRUE, getTitle());

  gtk_window_set_modal (GTK_WINDOW (ap_UnixDialog_ListRevisions), TRUE);
  gtk_window_set_default_size ( GTK_WINDOW(ap_UnixDialog_ListRevisions), 800, 450 ) ;

  vbDialog = abi_gtk_dialog_get_content_area(ap_UnixDialog_ListRevisions);
  gtk_widget_set_visible(vbDialog, TRUE);
  XAP_gtk_widget_set_margin(vbDialog, 5);

  constructWindowContents ( vbDialog ) ;

  abiAddButton(ap_UnixDialog_ListRevisions,
               pSS->getValue(XAP_STRING_ID_DLG_Cancel), BUTTON_CANCEL);
  abiAddButton(ap_UnixDialog_ListRevisions,
               pSS->getValue(XAP_STRING_ID_DLG_OK), BUTTON_OK);

  return ap_UnixDialog_ListRevisions;
}

void AP_UnixDialog_ListRevisions::constructWindowContents ( GtkWidget * vbDialog )
{
  GtkWidget *vbContent;
  GtkWidget *lbExistingRevisions;
  GtkWidget *swExistingRevisions;
  GtkWidget *clExistingRevisions;

  vbContent = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_visible(vbContent, TRUE);
  abi_gtk_box_append (GTK_BOX (vbDialog), vbContent, TRUE, TRUE);
  XAP_gtk_widget_set_margin(vbContent, 5);

  std::string s("<b>");
  s += getLabel1();
  s += "</b>";
  lbExistingRevisions = gtk_label_new (s.c_str());
  g_object_set(G_OBJECT(lbExistingRevisions),
                                        "use-markup", TRUE,
                                        "xalign", 0.0, "yalign", 0.5,
                                        nullptr);
  gtk_widget_set_visible(lbExistingRevisions, TRUE);
  abi_gtk_box_append (GTK_BOX (vbContent), lbExistingRevisions, FALSE, FALSE);

  swExistingRevisions = abi_gtk_scrolled_window_new ();
  gtk_widget_set_visible(swExistingRevisions, TRUE);
  abi_gtk_box_append (GTK_BOX (vbContent), swExistingRevisions, TRUE, TRUE);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (swExistingRevisions), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);

#if GTK_CHECK_VERSION(4, 0, 0)
  GListStore *store = g_list_store_new(abi_revision_row_get_type());
  GtkSortListModel *sort = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(store)), nullptr);
  g_object_unref(store);
  GtkSingleSelection *selection = gtk_single_selection_new(G_LIST_MODEL(sort));
  gtk_single_selection_set_autoselect(selection, FALSE);
  gtk_single_selection_set_can_unselect(selection, TRUE);
  clExistingRevisions = gtk_column_view_new(nullptr);
  gtk_column_view_set_model(GTK_COLUMN_VIEW(clExistingRevisions), GTK_SELECTION_MODEL(selection));
  g_object_unref(selection);
  gtk_widget_set_hexpand(clExistingRevisions, TRUE);
  gtk_widget_set_vexpand(clExistingRevisions, TRUE);
  gtk_widget_set_visible(clExistingRevisions, TRUE);
  abi_gtk_scrolled_window_set_child (swExistingRevisions, clExistingRevisions);

  g_object_unref(revision_add_column(GTK_COLUMN_VIEW(clExistingRevisions), getColumn3Label(),
				     G_CALLBACK(revision_bind_string), "comment", revision_string_sorter("comment")));
  GtkColumnViewColumn *date_column = revision_add_column(GTK_COLUMN_VIEW(clExistingRevisions), getColumn2Label(),
							 G_CALLBACK(revision_bind_string), "date", revision_numeric_sorter("timet"));
  g_object_unref(revision_add_column(GTK_COLUMN_VIEW(clExistingRevisions), getColumn1Label(),
				     G_CALLBACK(revision_bind_uint), "revid", revision_numeric_sorter("revid")));
  gtk_sort_list_model_set_sorter(sort, gtk_column_view_get_sorter(GTK_COLUMN_VIEW(clExistingRevisions)));

  UT_uint32 itemCnt = getItemCount () ;
  UT_DEBUGMSG(("DOM: %d items\n", itemCnt));
  for ( UT_uint32 i = 0; i < itemCnt; i++ )
  {
    char buf [ 35 ] ;
    g_snprintf(buf, 35, "%d", getNthItemId(i));
    gchar * txt = getNthItemText(i, true);
    gchar * itemtime = g_locale_to_utf8(getNthItemTime(i), -1, nullptr, nullptr, nullptr);
    AbiRevisionRow *row = abi_revision_row_new(txt, itemtime ? itemtime : "", getNthItemId(i),
					       static_cast<gint64>(getNthItemTimeT(i)));
    g_list_store_append(store, row);
    g_object_unref(row);
    UT_DEBUGMSG(("appending revision %s : %s, %s\n", itemtime, buf, txt));
    g_free(itemtime);
    FREEP(txt);
  }

  gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(clExistingRevisions), date_column, GTK_SORT_DESCENDING);
  g_object_unref(date_column);

  g_signal_connect(selection, "selection-changed", G_CALLBACK(selection_changed_cb), this);
  g_signal_connect(clExistingRevisions, "activate", G_CALLBACK(row_activated_cb), static_cast<gpointer>(this));
#else
  m_treeModel = gtk_list_store_new(4, G_TYPE_UINT, G_TYPE_STRING,
                                   G_TYPE_STRING, G_TYPE_LONG );

  clExistingRevisions = gtk_tree_view_new_with_model (GTK_TREE_MODEL(m_treeModel));
  gtk_widget_set_visible(clExistingRevisions, TRUE);
  abi_gtk_scrolled_window_set_child (swExistingRevisions, clExistingRevisions);

  // Note that columns are displayed in a different order to the model,
  // data from col2 is shown in the first column in the view.
  GtkCellRenderer *renderer = gtk_cell_renderer_text_new ();
  GtkTreeViewColumn *col;

  // comment column
  col = gtk_tree_view_column_new_with_attributes(getColumn3Label(),
												 renderer, "text", COL_COMMENT, nullptr);
  gtk_tree_view_column_set_sort_column_id(col, COL_COMMENT);
  gtk_tree_view_append_column(GTK_TREE_VIEW(clExistingRevisions), col);

  // revision date column
  col = gtk_tree_view_column_new_with_attributes(getColumn2Label(),
												 renderer, "text", COL_DATE_STRING, nullptr);
  // we sort on the numerical tt column instead of the human readable text
  gtk_tree_view_column_set_sort_column_id(col, COL_DATE_AS_TIMET);
  // later we sort on date desc.
  gtk_tree_view_column_set_sort_order( col, GTK_SORT_DESCENDING);
  gtk_tree_view_column_set_fixed_width(col, 80);
  gtk_tree_view_append_column(GTK_TREE_VIEW(clExistingRevisions), col);

  
  // revision # column
  col = gtk_tree_view_column_new_with_attributes(getColumn1Label(),
												 renderer, "text", COL_REVID, nullptr);
  gtk_tree_view_column_set_fixed_width(col, 80);
  gtk_tree_view_column_set_sort_column_id(col, COL_REVID);
  gtk_tree_view_append_column(GTK_TREE_VIEW(clExistingRevisions), col);


  
  gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(clExistingRevisions), TRUE);


  
//  g_object_freeze_notify(G_OBJECT(m_treeModel));

  UT_uint32 itemCnt = getItemCount () ;

  UT_DEBUGMSG(("DOM: %d items\n", itemCnt));

  GtkTreeIter iter;
  for ( UT_uint32 i = 0; i < itemCnt; i++ )
  {
    char buf [ 35 ] ;

    g_snprintf(buf, 35, "%d", getNthItemId(i));
    gtk_list_store_append(m_treeModel, &iter);

    gchar * txt = getNthItemText(i, true);
    gchar * itemtime = g_locale_to_utf8(getNthItemTime(i), -1, nullptr, nullptr, nullptr);
    gtk_list_store_set(m_treeModel, &iter,
                       COL_REVID,         getNthItemId(i),
                       COL_DATE_STRING,   itemtime?itemtime:"",
                       COL_COMMENT,       txt,
                       COL_DATE_AS_TIMET, getNthItemTimeT(i),
                       -1);
    UT_DEBUGMSG(("appending revision %s : %s, %s\n", itemtime, buf, txt));

    g_free(itemtime);

    FREEP(txt);
  }
//  g_object_thaw_notify(G_OBJECT(list_store));

//  gtk_clist_select_row (GTK_CLIST (clExistingRevisions), 0, 0);

  GtkTreeSelection *select = gtk_tree_view_get_selection(GTK_TREE_VIEW(clExistingRevisions));
  gtk_tree_selection_set_mode (select, GTK_SELECTION_SINGLE);
  g_signal_connect (G_OBJECT(select), "changed",
					G_CALLBACK(select_row_cb), this);

  g_signal_connect(G_OBJECT(clExistingRevisions),
		   "row-activated",
		   G_CALLBACK(row_activated_cb),
		   static_cast<gpointer>(this));

  gtk_tree_sortable_set_sort_column_id( GTK_TREE_SORTABLE(m_treeModel),
                                        3, GTK_SORT_DESCENDING );
#endif
}
