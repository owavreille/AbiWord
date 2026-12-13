/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) Robert Staudinger <robsta@stereolyzer.net>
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
#include <string.h>

#include <gtk/gtk.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "xap_UnixDialogHelper.h"
#include "xap_GtkSignalBlocker.h"

#include "xap_Dialog_Id.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_Dialog_Goto.h"
#include "ap_UnixDialog_Goto.h"

#include "GTKCommon.h"

#if GTK_CHECK_VERSION(4, 0, 0)

enum {
	ABI_GOTO_ANNO_PROP_0 = 0,
	ABI_GOTO_ANNO_PROP_ID,
	ABI_GOTO_ANNO_PROP_TITLE,
	ABI_GOTO_ANNO_PROP_AUTHOR
};

struct _AbiGotoAnnoRow {
	GObject parent_instance;
	int anno_id;
	char *title;
	char *author;
};

G_DECLARE_FINAL_TYPE(AbiGotoAnnoRow, abi_goto_anno_row, ABI, GOTO_ANNO_ROW, GObject)
G_DEFINE_TYPE(AbiGotoAnnoRow, abi_goto_anno_row, G_TYPE_OBJECT)

static void abi_goto_anno_row_finalize(GObject *object)
{
	AbiGotoAnnoRow *self = ABI_GOTO_ANNO_ROW(object);
	g_free(self->title);
	g_free(self->author);
	G_OBJECT_CLASS(abi_goto_anno_row_parent_class)->finalize(object);
}

static void abi_goto_anno_row_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	AbiGotoAnnoRow *self = ABI_GOTO_ANNO_ROW(object);
	switch (prop_id) {
	case ABI_GOTO_ANNO_PROP_ID:
		g_value_set_int(value, self->anno_id);
		break;
	case ABI_GOTO_ANNO_PROP_TITLE:
		g_value_set_string(value, self->title);
		break;
	case ABI_GOTO_ANNO_PROP_AUTHOR:
		g_value_set_string(value, self->author);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_goto_anno_row_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	AbiGotoAnnoRow *self = ABI_GOTO_ANNO_ROW(object);
	switch (prop_id) {
	case ABI_GOTO_ANNO_PROP_ID:
		self->anno_id = g_value_get_int(value);
		break;
	case ABI_GOTO_ANNO_PROP_TITLE:
		g_free(self->title);
		self->title = g_value_dup_string(value);
		break;
	case ABI_GOTO_ANNO_PROP_AUTHOR:
		g_free(self->author);
		self->author = g_value_dup_string(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void abi_goto_anno_row_class_init(AbiGotoAnnoRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = abi_goto_anno_row_finalize;
	object_class->get_property = abi_goto_anno_row_get_property;
	object_class->set_property = abi_goto_anno_row_set_property;
	g_object_class_install_property(object_class, ABI_GOTO_ANNO_PROP_ID,
		g_param_spec_int("anno-id", nullptr, nullptr, G_MININT, G_MAXINT, 0,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_GOTO_ANNO_PROP_TITLE,
		g_param_spec_string("title", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
	g_object_class_install_property(object_class, ABI_GOTO_ANNO_PROP_AUTHOR,
		g_param_spec_string("author", nullptr, nullptr, nullptr,
			static_cast<GParamFlags>(G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS)));
}

static void abi_goto_anno_row_init(AbiGotoAnnoRow *)
{
}

static AbiGotoAnnoRow *abi_goto_anno_row_new(int anno_id, const char *title, const char *author)
{
	return ABI_GOTO_ANNO_ROW(g_object_new(abi_goto_anno_row_get_type(),
		"anno-id", anno_id,
		"title", title ? title : "",
		"author", author ? author : "",
		nullptr));
}

static void goto_column_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_item_set_child(item, label);
}

static void goto_column_bind_string(GtkSignalListItemFactory *, GtkListItem *item, gpointer prop)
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

static void goto_column_bind_int(GtkSignalListItemFactory *, GtkListItem *item, gpointer prop)
{
	GObject *row = G_OBJECT(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (!row || !label || !prop)
		return;
	gint value = 0;
	g_object_get(row, static_cast<const char *>(prop), &value, nullptr);
	char buf[32];
	g_snprintf(buf, sizeof(buf), "%d", value);
	gtk_label_set_text(GTK_LABEL(label), buf);
}

static GtkSorter *goto_string_sorter(GType type, const char *prop)
{
	GtkStringSorter *sorter = gtk_string_sorter_new(gtk_property_expression_new(type, nullptr, prop));
	gtk_string_sorter_set_ignore_case(sorter, FALSE);
	return GTK_SORTER(sorter);
}

static GtkSorter *goto_numeric_sorter(GType type, const char *prop)
{
	return GTK_SORTER(gtk_numeric_sorter_new(gtk_property_expression_new(type, nullptr, prop)));
}

static GtkColumnViewColumn *goto_add_column(GtkColumnView *view, const char *title, GCallback bind, const char *prop, GtkSorter *sorter)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(goto_column_setup), nullptr);
	g_signal_connect(factory, "bind", bind, const_cast<char *>(prop));
	GtkColumnViewColumn *column = gtk_column_view_column_new(title ? title : "", factory);
	if (sorter) {
		gtk_column_view_column_set_sorter(column, sorter);
		g_object_unref(sorter);
	}
	gtk_column_view_append_column(view, column);
	return column;
}

static GtkWidget *goto_place_widget(GtkWidget *old_widget, GtkWidget *replacement)
{
	if (!replacement)
		return nullptr;
	gtk_widget_set_hexpand(replacement, TRUE);
	gtk_widget_set_vexpand(replacement, TRUE);
	gtk_widget_set_visible(replacement, TRUE);
	if (!old_widget)
		return replacement;
	GtkWidget *parent = gtk_widget_get_parent(old_widget);
	if (GTK_IS_SCROLLED_WINDOW(parent)) {
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), replacement);
		return replacement;
	}
	if (parent && GTK_IS_BOX(parent)) {
		GtkWidget *previous = gtk_widget_get_prev_sibling(old_widget);
		gtk_box_remove(GTK_BOX(parent), old_widget);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), replacement, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), replacement);
		return replacement;
	}
	if (GTK_IS_NOTEBOOK(parent)) {
		GtkNotebook *notebook = GTK_NOTEBOOK(parent);
		int page = gtk_notebook_page_num(notebook, old_widget);
		if (page >= 0) {
			GtkWidget *tab = gtk_notebook_get_tab_label(notebook, old_widget);
			if (tab)
				g_object_ref(tab);
			gtk_notebook_remove_page(notebook, page);
			gtk_notebook_insert_page(notebook, replacement, tab, page);
			if (tab)
				g_object_unref(tab);
		}
	}
	return replacement;
}

static GtkWidget *goto_make_string_column_view(const char *title)
{
	/* gtk_sort_list_model_new takes the string list and the null sorter.
	 * gtk_single_selection_new takes the sort model.
	 * gtk_column_view_new takes the selection model.
	 * goto_add_column consumes the factory via column_new, unrefs the sorter
	 * after set_sorter, and leaves the column ref for the caller. */
	GtkStringList *store = gtk_string_list_new(nullptr);
	GtkSortListModel *sort = gtk_sort_list_model_new(G_LIST_MODEL(store), nullptr);
	GtkSingleSelection *selection = gtk_single_selection_new(G_LIST_MODEL(sort));
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);
	GtkWidget *view = gtk_column_view_new(GTK_SELECTION_MODEL(selection));
	GtkColumnViewColumn *column = goto_add_column(GTK_COLUMN_VIEW(view),
		title ? title : "",
		G_CALLBACK(goto_column_bind_string),
		"string",
		goto_string_sorter(GTK_TYPE_STRING_OBJECT, "string"));
	gtk_column_view_column_set_expand(column, TRUE);
	g_object_unref(column);
	gtk_sort_list_model_set_sorter(sort, gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)));
	gtk_widget_set_hexpand(view, TRUE);
	gtk_widget_set_vexpand(view, TRUE);
	gtk_widget_set_visible(view, TRUE);
	return view;
}

static GtkWidget *goto_make_anno_view(const char *id_title, const char *title_title, const char *author_title)
{
	GType row_type = abi_goto_anno_row_get_type();
	GListStore *store = g_list_store_new(row_type);
	GtkSortListModel *sort = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(store)), nullptr);
	g_object_unref(store);
	GtkSingleSelection *selection = gtk_single_selection_new(G_LIST_MODEL(sort));
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);
	GtkWidget *view = gtk_column_view_new(nullptr);
	gtk_column_view_set_model(GTK_COLUMN_VIEW(view), GTK_SELECTION_MODEL(selection));
	g_object_unref(selection);
	g_object_unref(goto_add_column(GTK_COLUMN_VIEW(view), id_title, G_CALLBACK(goto_column_bind_int), "anno-id", goto_numeric_sorter(row_type, "anno-id")));
	g_object_unref(goto_add_column(GTK_COLUMN_VIEW(view), title_title, G_CALLBACK(goto_column_bind_string), "title", goto_string_sorter(row_type, "title")));
	g_object_unref(goto_add_column(GTK_COLUMN_VIEW(view), author_title, G_CALLBACK(goto_column_bind_string), "author", goto_string_sorter(row_type, "author")));
	gtk_sort_list_model_set_sorter(sort, gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)));
	gtk_widget_set_hexpand(view, TRUE);
	gtk_widget_set_vexpand(view, TRUE);
	gtk_widget_set_visible(view, TRUE);
	return view;
}

static GtkWidget *goto_notebook_placeholder(GtkWidget *notebook, GtkWidget *tab)
{
	if (!GTK_IS_NOTEBOOK(notebook))
		return nullptr;
	if (tab && gtk_widget_get_parent(tab))
		tab = nullptr;
	GtkWidget *placeholder = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand(placeholder, TRUE);
	gtk_widget_set_vexpand(placeholder, TRUE);
	gtk_widget_set_visible(placeholder, TRUE);
	gtk_notebook_append_page(GTK_NOTEBOOK(notebook), placeholder, tab);
	return placeholder;
}

static GListStore *goto_anno_store(GtkWidget *view)
{
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return nullptr;
	GtkSelectionModel *model = gtk_column_view_get_model(GTK_COLUMN_VIEW(view));
	if (!GTK_IS_SINGLE_SELECTION(model))
		return nullptr;
	GtkSortListModel *sort = GTK_SORT_LIST_MODEL(gtk_single_selection_get_model(GTK_SINGLE_SELECTION(model)));
	if (!GTK_IS_SORT_LIST_MODEL(sort))
		return nullptr;
	return G_LIST_STORE(gtk_sort_list_model_get_model(sort));
}

static GtkStringList *goto_string_column_store(GtkWidget *view)
{
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return nullptr;
	GtkSelectionModel *model = gtk_column_view_get_model(GTK_COLUMN_VIEW(view));
	if (!GTK_IS_SINGLE_SELECTION(model))
		return nullptr;
	GListModel *sorted = gtk_single_selection_get_model(GTK_SINGLE_SELECTION(model));
	if (!GTK_IS_SORT_LIST_MODEL(sorted))
		return nullptr;
	GListModel *base = gtk_sort_list_model_get_model(GTK_SORT_LIST_MODEL(sorted));
	if (!GTK_IS_STRING_LIST(base))
		return nullptr;
	return GTK_STRING_LIST(base);
}

static void goto_string_column_clear(GtkWidget *view)
{
	GtkStringList *strings = goto_string_column_store(view);
	if (!strings)
		return;
	guint count = g_list_model_get_n_items(G_LIST_MODEL(strings));
	if (count)
		gtk_string_list_splice(strings, 0, count, nullptr);
}

static void goto_string_column_append(GtkWidget *view, const char *text)
{
	GtkStringList *strings = goto_string_column_store(view);
	if (strings)
		gtk_string_list_append(strings, text ? text : "");
}

static void goto_column_select_next(GtkWidget *view)
{
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return;
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(view)));
	guint count = g_list_model_get_n_items(G_LIST_MODEL(selection));
	if (count == 0)
		return;
	guint selected = gtk_single_selection_get_selected(selection);
	if (selected != GTK_INVALID_LIST_POSITION && selected + 1 < count)
		gtk_single_selection_set_selected(selection, selected + 1);
	else
		gtk_single_selection_set_selected(selection, 0);
}

static void goto_column_select_prev(GtkWidget *view)
{
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return;
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(view)));
	guint count = g_list_model_get_n_items(G_LIST_MODEL(selection));
	if (count == 0)
		return;
	guint selected = gtk_single_selection_get_selected(selection);
	if (selected != GTK_INVALID_LIST_POSITION && selected > 0)
		gtk_single_selection_set_selected(selection, selected - 1);
	else
		gtk_single_selection_set_selected(selection, count - 1);
}

static std::string goto_string_column_selected(GtkWidget *view)
{
	/* The selected position indexes the sorted model. The row text lives on
	 * the GtkStringObject, so a header click cannot make this return another row. */
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return "";
	GtkSelectionModel *model = gtk_column_view_get_model(GTK_COLUMN_VIEW(view));
	if (!GTK_IS_SINGLE_SELECTION(model))
		return "";
	GObject *item = G_OBJECT(gtk_single_selection_get_selected_item(GTK_SINGLE_SELECTION(model)));
	if (!item || !GTK_IS_STRING_OBJECT(item))
		return "";
	const char *text = gtk_string_object_get_string(GTK_STRING_OBJECT(item));
	return text ? text : "";
}

static std::string goto_anno_selected_label(GtkWidget *view)
{
	if (!view || !GTK_IS_COLUMN_VIEW(view))
		return tostr(static_cast<long>(0));
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(view)));
	guint selected = gtk_single_selection_get_selected(selection);
	if (selected == GTK_INVALID_LIST_POSITION)
		return tostr(static_cast<long>(0));
	AbiGotoAnnoRow *row = ABI_GOTO_ANNO_ROW(gtk_single_selection_get_selected_item(selection));
	if (!row)
		return tostr(static_cast<long>(0));
	return tostr(static_cast<long>(row->anno_id));
}

static void AP_UnixDialog_Goto__onBookmarkActivated(GtkColumnView *view, guint position, gpointer data)
{
	GtkSelectionModel *model = gtk_column_view_get_model(view);
	if (GTK_IS_SINGLE_SELECTION(model))
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), position);
	static_cast<AP_UnixDialog_Goto *>(data)->onBookmarkDblClicked();
}

static void AP_UnixDialog_Goto__onXMLIDActivated(GtkColumnView *view, guint position, gpointer data)
{
	GtkSelectionModel *model = gtk_column_view_get_model(view);
	if (GTK_IS_SINGLE_SELECTION(model))
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), position);
	static_cast<AP_UnixDialog_Goto *>(data)->onXMLIDDblClicked();
}

static void AP_UnixDialog_Goto__onAnnoActivated(GtkColumnView *view, guint position, gpointer data)
{
	GtkSelectionModel *model = gtk_column_view_get_model(view);
	if (GTK_IS_SINGLE_SELECTION(model))
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), position);
	static_cast<AP_UnixDialog_Goto *>(data)->onAnnoDblClicked();
}

#endif


static void AP_UnixDialog_Goto__onSwitchPage (GtkNotebook *notebook,
											  gpointer Page,
											  guint page,
											  gpointer data)
{
	UT_UNUSED(notebook);
	UT_UNUSED(Page);
	UT_DEBUGMSG(("_onSwitchPage() '%d'\n", page));

	if (page == 0)
	{
		AP_UnixDialog_Goto *dlg = static_cast<AP_UnixDialog_Goto *>(data);
		dlg->updatePosition();
	}
}

/*!
* Event dispatcher for spinbutton "page".
*/
#if GTK_CHECK_VERSION(4, 0, 0)
static void AP_UnixDialog_Goto__onFocusPageEnter(GtkEventControllerFocus *, gpointer data)
{
	static_cast<AP_UnixDialog_Goto *>(data)->updateCache(AP_JUMPTARGET_PAGE);
}
static void AP_UnixDialog_Goto__onFocusLineEnter(GtkEventControllerFocus *, gpointer data)
{
	static_cast<AP_UnixDialog_Goto *>(data)->updateCache(AP_JUMPTARGET_LINE);
}
static void AP_UnixDialog_Goto__onFocusBookmarksEnter(GtkEventControllerFocus *, gpointer data)
{
	static_cast<AP_UnixDialog_Goto *>(data)->updateCache(AP_JUMPTARGET_BOOKMARK);
}
static void AP_UnixDialog_Goto__onFocusXMLIDsEnter(GtkEventControllerFocus *, gpointer data)
{
	static_cast<AP_UnixDialog_Goto *>(data)->updateCache(AP_JUMPTARGET_XMLID);
}
static void AP_UnixDialog_Goto__onFocusAnnoEnter(GtkEventControllerFocus *, gpointer data)
{
	static_cast<AP_UnixDialog_Goto *>(data)->updateCache(AP_JUMPTARGET_ANNOTATION);
}
static void s_goto_connect_focus_enter(GtkWidget * widget, GCallback cb, gpointer data)
{
	GtkEventController * ctrl = gtk_event_controller_focus_new();
	g_signal_connect(ctrl, "enter", cb, data);
	gtk_widget_add_controller(widget, ctrl);
}
#else
gboolean 
AP_UnixDialog_Goto__onFocusPage (GtkWidget 		  * /*widget*/,
								 GdkEventFocus    *event,
								 gpointer 		  data) 
{
	gboolean ev_in = event->in;
	GdkEventType ev_type = gdk_event_get_event_type((GdkEvent*)event);
	UT_DEBUGMSG (("ROB: _onFocusPage () '%d', '%d'\n", ev_type, ev_in));
	if (ev_type == GDK_FOCUS_CHANGE && ev_in) {
		AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
		dlg->updateCache (AP_JUMPTARGET_PAGE);
	}
	/* propagate further */
	return FALSE;
}

/*!
* Event dispatcher for spinbutton "line".
*/
gboolean 
AP_UnixDialog_Goto__onFocusLine (GtkWidget 		  * /*widget*/,
								 GdkEventFocus    *event,
								 gpointer 		  data) 
{
	gboolean ev_in = event->in;
	GdkEventType ev_type = gdk_event_get_event_type((GdkEvent*)event);
	UT_DEBUGMSG (("ROB: _onFocusLine () '%d', '%d'\n", ev_type, ev_in));
	if (ev_type == GDK_FOCUS_CHANGE && ev_in) {
		AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
		dlg->updateCache (AP_JUMPTARGET_LINE);
	}
	/* propagate further */
	return FALSE;
}

/*!
* Event dispatcher for treeview "bookmarks".
*/
gboolean 
AP_UnixDialog_Goto__onFocusBookmarks (GtkWidget 	   * /*widget*/,
									  GdkEventFocus    *event,
									  gpointer 		   data) 
{
	gboolean ev_in = event->in;
	GdkEventType ev_type = gdk_event_get_event_type((GdkEvent*)event);
	UT_DEBUGMSG (("ROB: _onFocusBookmarks () '%d', '%d'\n", ev_type, ev_in));
	if (ev_type == GDK_FOCUS_CHANGE && ev_in) {
		AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
		dlg->updateCache (AP_JUMPTARGET_BOOKMARK);
	}
	/* propagate further */
	return FALSE;
}
gboolean 
AP_UnixDialog_Goto__onFocusXMLIDs (GtkWidget 	   * /*widget*/,
									  GdkEventFocus    *event,
									  gpointer 		   data) 
{
	gboolean ev_in = event->in;
	GdkEventType ev_type = gdk_event_get_event_type((GdkEvent*)event);
	UT_DEBUGMSG (("MIQ: _onFocusXMLIDs () '%d', '%d'\n", ev_type, ev_in));
	if (ev_type == GDK_FOCUS_CHANGE && ev_in)
    {
		AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
		dlg->updateCache (AP_JUMPTARGET_XMLID);
	}
	/* propagate further */
	return FALSE;
}
gboolean 
AP_UnixDialog_Goto__onFocusAnno (GtkWidget 	   * /*widget*/,
                                 GdkEventFocus    *event,
                                 gpointer 		   data) 
{
	gboolean ev_in = event->in;
	GdkEventType ev_type = gdk_event_get_event_type((GdkEvent*)event);
	UT_DEBUGMSG (("MIQ: _onFocusAnno () '%d', '%d'\n", ev_type, ev_in));
	if (ev_type == GDK_FOCUS_CHANGE && ev_in)
    {
		AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
		dlg->updateCache (AP_JUMPTARGET_ANNOTATION);
	}
	/* propagate further */
	return FALSE;
}
#endif

/*!
* Event dispatcher for spinbutton "page".
*/
void 
AP_UnixDialog_Goto__onPageChanged (GtkSpinButton * /*spinbutton*/,
								   gpointer 	  data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onPageChanged ();
}

/*!
* Event dispatcher for spinbutton "line".
*/
void 
AP_UnixDialog_Goto__onLineChanged (GtkSpinButton * /*spinbutton*/,
								   gpointer 	  data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onLineChanged ();
}

/*!
* Event dispatcher for treeview "bookmarks".
*/
#if !GTK_CHECK_VERSION(4, 0, 0)
void
AP_UnixDialog_Goto__onBookmarkDblClicked (GtkTreeView       * /*tree*/,
										  GtkTreePath       * /*path*/,
										  GtkTreeViewColumn * /*col*/,
										  gpointer		    data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onBookmarkDblClicked ();
}
void
AP_UnixDialog_Goto__onXMLIDDblClicked (GtkTreeView       * /*tree*/,
                                       GtkTreePath       * /*path*/,
                                       GtkTreeViewColumn * /*col*/,
                                       gpointer		    data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onXMLIDDblClicked ();
}
void
AP_UnixDialog_Goto__onAnnoDblClicked (GtkTreeView       * /*tree*/,
                                      GtkTreePath       * /*path*/,
                                      GtkTreeViewColumn * /*col*/,
                                      gpointer		    data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onAnnoDblClicked ();
}
#endif

/*!
* Event dispatcher for button "jump".
*/
void
AP_UnixDialog_Goto__onJumpClicked (GtkButton * /*button*/,
								   gpointer   data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onJumpClicked ();
}

/*!
* Event dispatcher for button "prev".
*/
void
AP_UnixDialog_Goto__onPrevClicked (GtkButton * /*button*/,
								   gpointer   data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onPrevClicked ();
}

/*!
* Event dispatcher for button "next".
*/
void
AP_UnixDialog_Goto__onNextClicked (GtkButton * /*button*/,
								   gpointer   data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	dlg->onNextClicked ();
}

/*!
* Event dispatcher for button "close".
*/
void
AP_UnixDialog_Goto__onDialogResponse (GtkDialog * /*dialog*/,
									  gint 		response,
									  gpointer  data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	if (response == GTK_RESPONSE_CLOSE) {
		dlg->destroy ();		
	}
}

/*!
* Event dispatcher for window.
*/
#if GTK_CHECK_VERSION(4, 0, 0)
static gboolean
AP_UnixDialog_Goto__onCloseRequest (GtkWindow * /*window*/, gpointer data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	if (dlg->getWindow ()) {
		dlg->destroy ();
	}
	return TRUE;
}
#else
gboolean
AP_UnixDialog_Goto__onDeleteWindow (GtkWidget * /*widget*/,
									GdkEvent  * /*event*/,
									gpointer  data)
{
	AP_UnixDialog_Goto *dlg = static_cast <AP_UnixDialog_Goto *>(data);
	if (dlg->getWindow ()) {
		dlg->destroy ();
	}
	return TRUE;
}
#endif



/*!
* Static ctor.
*/
XAP_Dialog * 
AP_UnixDialog_Goto::static_constructor(XAP_DialogFactory *pFactory,
									   XAP_Dialog_Id 	 id)
{
	AP_UnixDialog_Goto *dlg = new AP_UnixDialog_Goto (pFactory, id);
	return dlg;
}

/*!
* Ctor.
*/
AP_UnixDialog_Goto::AP_UnixDialog_Goto(XAP_DialogFactory *pDlgFactory,
									   XAP_Dialog_Id 	 id)
	: AP_Dialog_Goto(pDlgFactory, id),
	  m_wDialog(nullptr),
	  m_nbNotebook(nullptr),
	  m_lbPage(nullptr),
	  m_lbLine(nullptr),
	  m_lbBookmarks(nullptr),
	  m_lbXMLids(nullptr),
	  m_lbAnnotations(nullptr),
	  m_sbPage(nullptr),
	  m_sbLine(nullptr),
	  m_lvBookmarks(nullptr),
	  m_btJump(nullptr),
	  m_btPrev(nullptr),
	  m_btNext(nullptr),
	  m_lvXMLIDs(nullptr),
	  m_lvAnno(nullptr),
	  m_btClose(nullptr),
	  m_iPageConnect(0),
	  m_iLineConnect(0),
	  m_JumpTarget(AP_JUMPTARGET_BOOKMARK)
{
}

/*!
* Dtor.
*/
AP_UnixDialog_Goto::~AP_UnixDialog_Goto ()
{
	UT_DEBUGMSG (("ROB: ~AP_UnixDialog_Goto ()\n"));
}



/*!
* Event handler for spinbutton "page".
*/
void 
AP_UnixDialog_Goto::onPageChanged () 
{
	UT_DEBUGMSG (("ROB: onPageChanged () maxpage='%d'\n", m_DocCount.page));
	m_JumpTarget = AP_JUMPTARGET_PAGE;
	UT_uint32 page = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbPage));
	if (page > m_DocCount.page) {
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbPage), 1);
	}
	onJumpClicked();
}

/*!
* Event handler for spinbutton "line".
*/
void 
AP_UnixDialog_Goto::onLineChanged () 
{
	UT_DEBUGMSG (("ROB: onLineChanged () maxline='%d'\n", m_DocCount.line));
	m_JumpTarget = AP_JUMPTARGET_LINE;
	UT_uint32 line = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbLine));
	if (line > m_DocCount.line) {
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbLine), 1);
	}
	if (line == 0) {
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbLine), m_DocCount.line);
	}
	onJumpClicked();
}

/*!
* Event handler for treeview "bookmarks".
*/
void
AP_UnixDialog_Goto::onBookmarkDblClicked ()
{
	m_JumpTarget = AP_JUMPTARGET_BOOKMARK;
	onJumpClicked();
}
void
AP_UnixDialog_Goto::onXMLIDDblClicked ()
{
	m_JumpTarget = AP_JUMPTARGET_XMLID;
	onJumpClicked();
}
void
AP_UnixDialog_Goto::onAnnoDblClicked ()
{
	m_JumpTarget = AP_JUMPTARGET_ANNOTATION;
	onJumpClicked();
}

/*!
* Event handler for button "jump".
*/
void 
AP_UnixDialog_Goto::onJumpClicked () 
{
    std::string text;
    XAP_GtkSignalBlocker b(G_OBJECT(m_sbLine), m_iLineConnect);

	switch (m_JumpTarget) {
		case AP_JUMPTARGET_PAGE:
			gtk_spin_button_set_value(GTK_SPIN_BUTTON(m_sbLine), 0);
			text = tostr(GTK_ENTRY (m_sbPage));
			break;
		case AP_JUMPTARGET_LINE:
			text = tostr(GTK_ENTRY (m_sbLine));
			if (text == "0") return;
			break;
		case AP_JUMPTARGET_BOOKMARK:
			text = _getSelectedBookmarkLabel ();
			break;
		case AP_JUMPTARGET_XMLID:
			text = _getSelectedXMLIDLabel();
			break;
		case AP_JUMPTARGET_ANNOTATION:
			text = _getSelectedAnnotationLabel();
			break;
		default:
			UT_DEBUGMSG (("AP_UnixDialog_Goto::onJumpClicked () no jump target\n"));
			return;
			// UT_ASSERT_NOT_REACHED ();
	}

	if (text.empty())
		return;		

	performGoto(m_JumpTarget, text.c_str());
}

/*!
* Event handler for button "prev".
*/
void 
AP_UnixDialog_Goto::onPrevClicked () 
{
	UT_DEBUGMSG (("ROB: onPrevClicked () '%d'\n", m_JumpTarget));

	UT_uint32 num = 0;
	switch (m_JumpTarget) {
		case AP_JUMPTARGET_PAGE:
			num = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbPage));
			if (num == 1)
				num = m_DocCount.page;
			else
				num--;
			gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbPage), num);
			break;
		case AP_JUMPTARGET_LINE:
			num = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbLine));
			if (num == 1)
				num = m_DocCount.line;
			else
				num--;
			gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbLine), num);
			break;
		case AP_JUMPTARGET_BOOKMARK:
			_selectPrevBookmark ();
			break;
		case AP_JUMPTARGET_XMLID:
#if GTK_CHECK_VERSION(4, 0, 0)
			goto_column_select_prev(m_lvXMLIDs);
#else
            selectPrev(GTK_TREE_VIEW (m_lvXMLIDs));
#endif
			break;
		case AP_JUMPTARGET_ANNOTATION:
#if GTK_CHECK_VERSION(4, 0, 0)
			goto_column_select_prev(m_lvAnno);
#else
            selectPrev(GTK_TREE_VIEW (m_lvAnno));
#endif
			break;
		default:
			UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::onPrevClicked () no jump target\n"));
			return;
			// UT_ASSERT_NOT_REACHED ();
	}

	onJumpClicked ();
}

/*!
* Event handler for button "next".
*/
void 
AP_UnixDialog_Goto::onNextClicked () 
{
	UT_DEBUGMSG (("ROB: onNextClicked () '%d'\n", m_JumpTarget));

	UT_uint32 num = 0;
	switch (m_JumpTarget) {
		case AP_JUMPTARGET_PAGE:
			num = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbPage));
			num++;
			gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbPage), num);
			break;
		case AP_JUMPTARGET_LINE:
			num = (UT_uint32)gtk_spin_button_get_value (GTK_SPIN_BUTTON (m_sbLine));
			num++;
			gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbLine), num);
			break;
		case AP_JUMPTARGET_BOOKMARK:
			_selectNextBookmark ();
			break;
		case AP_JUMPTARGET_XMLID:
#if GTK_CHECK_VERSION(4, 0, 0)
			goto_column_select_next(m_lvXMLIDs);
#else
            selectNext(GTK_TREE_VIEW (m_lvXMLIDs));
#endif
			break;
		case AP_JUMPTARGET_ANNOTATION:
#if GTK_CHECK_VERSION(4, 0, 0)
			goto_column_select_next(m_lvAnno);
#else
            selectNext(GTK_TREE_VIEW (m_lvAnno));
#endif
			break;
		default:
			UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::onNextClicked () no jump target\n"));
			return;
			// UT_ASSERT_NOT_REACHED ();
	}

	onJumpClicked ();
}

/*!
* Set jump target and update cached data like number of lines and pages.
* @see ap_types.h
*/
void 
AP_UnixDialog_Goto::updateCache (AP_JumpTarget target) 
{
	m_JumpTarget = target;
	updateDocCount ();
}

/*!
* Update cached data like number of lines and pages.
*/
void
AP_UnixDialog_Goto::updateDocCount ()
{
	m_DocCount = getView()->countWords(false); 
	UT_DEBUGMSG (("ROB: updateCache () page='%d' line='%d'\n", m_DocCount.page, m_DocCount.line));
}

void AP_UnixDialog_Goto::updatePosition (void)
{
	// pages, page increment of 10 is pretty arbitrary (set in the GtkBuilder UI file)
	UT_uint32 currentPage = getView()->getCurrentPageNumForStatusBar ();
	XAP_GtkSignalBlocker b1(G_OBJECT(m_sbPage), m_iPageConnect);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbPage), currentPage);

	// lines, line increment of 10 is pretty arbitrary (set in the GtkBuilder UI file)
	UT_uint32 currentLine = 0; /* FIXME get current line */
	XAP_GtkSignalBlocker b2(G_OBJECT(m_sbLine), m_iLineConnect);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (m_sbLine), currentLine);
}

void
AP_UnixDialog_Goto::setupXMLIDList( GtkWidget* w )
{
#if GTK_CHECK_VERSION(4, 0, 0)
	m_lvXMLIDs = goto_place_widget(w, goto_make_string_column_view("Name"));
	if (!m_lvXMLIDs)
		return;
	s_goto_connect_focus_enter(m_lvXMLIDs, G_CALLBACK(AP_UnixDialog_Goto__onFocusXMLIDsEnter), static_cast<gpointer>(this));
	g_signal_connect(m_lvXMLIDs, "activate",
			 G_CALLBACK(AP_UnixDialog_Goto__onXMLIDActivated), static_cast<gpointer>(this));
#else
	// Liststore and -view
	GtkListStore *store = gtk_list_store_new ( NUM_COLUMNS, G_TYPE_STRING );
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), GTK_TREE_MODEL (store));
	g_object_unref (G_OBJECT (store));

	// Column Bookmark
	GtkCellRenderer *renderer = nullptr;
	renderer = gtk_cell_renderer_text_new ();
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (w),
												-1, "Name", renderer,
												"text", COLUMN_NAME,
												nullptr);
	GtkTreeViewColumn *column = gtk_tree_view_get_column (GTK_TREE_VIEW (w), 0);
	gtk_tree_view_column_set_sort_column_id (column, COLUMN_NAME);

#if GTK_CHECK_VERSION(4, 0, 0)
	s_goto_connect_focus_enter(GTK_WIDGET(w), G_CALLBACK(AP_UnixDialog_Goto__onFocusXMLIDsEnter), static_cast<gpointer>(this));
#else
	g_signal_connect (GTK_TREE_VIEW (w), "focus-in-event", 
					  G_CALLBACK (AP_UnixDialog_Goto__onFocusXMLIDs), static_cast <gpointer>(this)); 
#endif
	g_signal_connect (GTK_TREE_VIEW (w), "row-activated", 
					  G_CALLBACK (AP_UnixDialog_Goto__onXMLIDDblClicked), static_cast <gpointer>(this));
#endif
}


void
AP_UnixDialog_Goto::setupAnnotationList( GtkWidget* w )
{
#if GTK_CHECK_VERSION(4, 0, 0)
	const XAP_StringSet * pSS = m_pApp->getStringSet ();
	std::string id, title, author;
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_ID, id);
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_Title, title);
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_Author, author);
	m_lvAnno = goto_place_widget(w, goto_make_anno_view(id.c_str(), title.c_str(), author.c_str()));
	if (!m_lvAnno)
		return;
	s_goto_connect_focus_enter(m_lvAnno, G_CALLBACK(AP_UnixDialog_Goto__onFocusAnnoEnter), static_cast<gpointer>(this));
	g_signal_connect(m_lvAnno, "activate",
			 G_CALLBACK(AP_UnixDialog_Goto__onAnnoActivated), static_cast<gpointer>(this));
#else
	GtkTreeViewColumn *column = nullptr;
	GtkCellRenderer *renderer = nullptr;
	// Liststore and -view
	GtkListStore *store = gtk_list_store_new ( NUM_ANNO_COLUMNS,
                                               G_TYPE_INT,
                                               G_TYPE_STRING, G_TYPE_STRING );
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), GTK_TREE_MODEL (store));
	g_object_unref (G_OBJECT (store));

	// localization
	const XAP_StringSet * pSS = m_pApp->getStringSet ();
	std::string id, title, author;
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_ID, id);
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_Title, title);
	pSS->getValueUTF8(AP_STRING_ID_DLG_Goto_Column_Author, author);

	renderer = gtk_cell_renderer_text_new ();
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (w),
												-1, id.c_str(), renderer,
												"text", COLUMN_ANNO_ID,
												nullptr);
	column = gtk_tree_view_get_column (GTK_TREE_VIEW (w), COLUMN_ANNO_ID );
	gtk_tree_view_column_set_sort_column_id (column, COLUMN_ANNO_ID );

	renderer = gtk_cell_renderer_text_new ();
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (w),
												-1, title.c_str(), renderer,
												"text", COLUMN_ANNO_TITLE,
												nullptr);
	column = gtk_tree_view_get_column (GTK_TREE_VIEW (w), COLUMN_ANNO_TITLE );
	gtk_tree_view_column_set_sort_column_id (column, COLUMN_ANNO_TITLE );


	renderer = gtk_cell_renderer_text_new ();
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (w),
												-1, author.c_str(), renderer,
												"text", COLUMN_ANNO_AUTHOR,
												nullptr);
	column = gtk_tree_view_get_column (GTK_TREE_VIEW (w), COLUMN_ANNO_AUTHOR );
	gtk_tree_view_column_set_sort_column_id (column, COLUMN_ANNO_AUTHOR );
    

    
#if GTK_CHECK_VERSION(4, 0, 0)
	s_goto_connect_focus_enter(GTK_WIDGET(w), G_CALLBACK(AP_UnixDialog_Goto__onFocusAnnoEnter), static_cast<gpointer>(this));
#else
	g_signal_connect (GTK_TREE_VIEW (w), "focus-in-event", 
					  G_CALLBACK (AP_UnixDialog_Goto__onFocusAnno), static_cast <gpointer>(this)); 
#endif
	g_signal_connect (GTK_TREE_VIEW (w), "row-activated", 
					  G_CALLBACK (AP_UnixDialog_Goto__onAnnoDblClicked), static_cast <gpointer>(this));
#endif
}


/*!
* Build dialog.
*/
void 
AP_UnixDialog_Goto::_constructWindow (XAP_Frame * /*pFrame*/) 
{
	UT_DEBUGMSG (("ROB: _constructWindow ()\n"));		

	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_Goto.ui");

	m_wDialog = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_Goto"));
	m_nbNotebook = GTK_WIDGET(gtk_builder_get_object(builder, "nbNotebook"));
	m_lbPage = GTK_WIDGET(gtk_builder_get_object(builder, "lbPage"));
	m_lbLine = GTK_WIDGET(gtk_builder_get_object(builder, "lbLine"));
	m_lbBookmarks = GTK_WIDGET(gtk_builder_get_object(builder, "lbBookmarks"));
	m_lbXMLids = GTK_WIDGET(gtk_builder_get_object(builder, "lbXMLids"));
	m_lbAnnotations = GTK_WIDGET(gtk_builder_get_object(builder, "lbAnnotations"));
	m_sbPage = GTK_WIDGET(gtk_builder_get_object(builder, "sbPage"));
	m_sbLine = GTK_WIDGET(gtk_builder_get_object(builder, "sbLine"));
	m_lvBookmarks = GTK_WIDGET(gtk_builder_get_object(builder, "lvBookmarks"));
	m_btJump = GTK_WIDGET(gtk_builder_get_object(builder, "btJump"));
	m_btPrev = GTK_WIDGET(gtk_builder_get_object(builder, "btPrev"));
	m_btNext = GTK_WIDGET(gtk_builder_get_object(builder, "btNext"));
	m_lvXMLIDs = GTK_WIDGET(gtk_builder_get_object(builder, "lvXMLIDs"));
	m_lvAnno   = GTK_WIDGET(gtk_builder_get_object(builder, "lvAnno"));
	m_btClose = GTK_WIDGET(gtk_builder_get_object(builder, "btClose"));


	// localise	
	const XAP_StringSet * pSS = m_pApp->getStringSet();
	localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbPosition")), pSS, AP_STRING_ID_DLG_Goto_Label_Position);
	/* FIXME jump targets localised in xp land, make sure they work for non ascii characters */
	const gchar **targets = getJumpTargets ();
	const gchar *text = nullptr;
	if ((text = targets[AP_JUMPTARGET_PAGE]) != nullptr)
		gtk_label_set_text (GTK_LABEL (m_lbPage), text);
	if ((text = targets[AP_JUMPTARGET_LINE]) != nullptr)
		gtk_label_set_text (GTK_LABEL (m_lbLine), text);
	if ((text = targets[AP_JUMPTARGET_BOOKMARK]) != nullptr)
		gtk_label_set_text (GTK_LABEL (m_lbBookmarks), text);
	if ((text = targets[AP_JUMPTARGET_XMLID]) != nullptr)
		gtk_label_set_text (GTK_LABEL (m_lbXMLids), text);
	if ((text = targets[AP_JUMPTARGET_ANNOTATION]) != nullptr)
		gtk_label_set_text (GTK_LABEL (m_lbAnnotations), text);


#if GTK_CHECK_VERSION(4, 0, 0)
	if (!m_lvXMLIDs)
		m_lvXMLIDs = goto_notebook_placeholder(m_nbNotebook, m_lbXMLids);
	if (!m_lvAnno)
		m_lvAnno = goto_notebook_placeholder(m_nbNotebook, m_lbAnnotations);
#endif
    setupXMLIDList( m_lvXMLIDs );
    setupAnnotationList( m_lvAnno );
    
#if GTK_CHECK_VERSION(4, 0, 0)
	if (!m_lvBookmarks) {
		GtkWidget *sw = GTK_WIDGET(gtk_builder_get_object(builder, "scrolledwindow4"));
		if (sw) {
			m_lvBookmarks = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
			gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), m_lvBookmarks);
		}
	}
	m_lvBookmarks = goto_place_widget(m_lvBookmarks, goto_make_string_column_view("Name"));
#else
	// Liststore and -view
	GtkListStore *store = gtk_list_store_new (NUM_COLUMNS, G_TYPE_STRING);
	gtk_tree_view_set_model (GTK_TREE_VIEW (m_lvBookmarks), GTK_TREE_MODEL (store));
	g_object_unref (G_OBJECT (store));

	// Column Bookmark
	GtkCellRenderer *renderer = nullptr;
	renderer = gtk_cell_renderer_text_new ();
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (m_lvBookmarks),
												-1, "Name", renderer,
												"text", COLUMN_NAME,
												nullptr);
	GtkTreeViewColumn *column = gtk_tree_view_get_column (GTK_TREE_VIEW (m_lvBookmarks), 0);
	gtk_tree_view_column_set_sort_column_id (column, COLUMN_NAME);
#endif

	// Signals
	g_signal_connect (GTK_NOTEBOOK (m_nbNotebook), "switch-page", 
					  G_CALLBACK (AP_UnixDialog_Goto__onSwitchPage), static_cast <gpointer>(this)); 
#if GTK_CHECK_VERSION(4, 0, 0)
	s_goto_connect_focus_enter(m_sbPage, G_CALLBACK(AP_UnixDialog_Goto__onFocusPageEnter), static_cast<gpointer>(this));
#else
	g_signal_connect (GTK_SPIN_BUTTON (m_sbPage), "focus-in-event", 
					  G_CALLBACK (AP_UnixDialog_Goto__onFocusPage), static_cast <gpointer>(this)); 
#endif
	m_iPageConnect = g_signal_connect (GTK_SPIN_BUTTON (m_sbPage), "value-changed",
					  G_CALLBACK (AP_UnixDialog_Goto__onPageChanged), static_cast <gpointer>(this)); 

#if GTK_CHECK_VERSION(4, 0, 0)
	s_goto_connect_focus_enter(m_sbLine, G_CALLBACK(AP_UnixDialog_Goto__onFocusLineEnter), static_cast<gpointer>(this));
#else
	g_signal_connect (GTK_SPIN_BUTTON (m_sbLine), "focus-in-event", 
					  G_CALLBACK (AP_UnixDialog_Goto__onFocusLine), static_cast <gpointer>(this)); 
#endif
	m_iLineConnect = g_signal_connect (GTK_SPIN_BUTTON (m_sbLine), "value-changed",
					  G_CALLBACK (AP_UnixDialog_Goto__onLineChanged), static_cast <gpointer>(this)); 

#if GTK_CHECK_VERSION(4, 0, 0)
	s_goto_connect_focus_enter(m_lvBookmarks, G_CALLBACK(AP_UnixDialog_Goto__onFocusBookmarksEnter), static_cast<gpointer>(this));
	g_signal_connect (m_lvBookmarks, "activate",
					  G_CALLBACK (AP_UnixDialog_Goto__onBookmarkActivated), static_cast <gpointer>(this));
#else
	g_signal_connect (GTK_TREE_VIEW (m_lvBookmarks), "focus-in-event", 
					  G_CALLBACK (AP_UnixDialog_Goto__onFocusBookmarks), static_cast <gpointer>(this)); 
	g_signal_connect (GTK_TREE_VIEW (m_lvBookmarks), "row-activated", 
					  G_CALLBACK (AP_UnixDialog_Goto__onBookmarkDblClicked), static_cast <gpointer>(this));
#endif

	g_signal_connect (GTK_BUTTON (m_btJump), "clicked", 
					  G_CALLBACK (AP_UnixDialog_Goto__onJumpClicked), static_cast <gpointer>(this));
	g_signal_connect (GTK_BUTTON (m_btPrev), "clicked", 
					  G_CALLBACK (AP_UnixDialog_Goto__onPrevClicked), static_cast <gpointer>(this));
	g_signal_connect (GTK_BUTTON (m_btNext), "clicked", 
					  G_CALLBACK (AP_UnixDialog_Goto__onNextClicked), static_cast <gpointer>(this));

	abi_gtk_dialog_connect_response(m_wDialog,
					  G_CALLBACK (AP_UnixDialog_Goto__onDialogResponse), static_cast <gpointer>(this));
#if GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect (m_wDialog, "close-request",
					  G_CALLBACK (AP_UnixDialog_Goto__onCloseRequest), static_cast <gpointer>(this));
#else
	g_signal_connect (m_wDialog, "delete-event",
					  G_CALLBACK (AP_UnixDialog_Goto__onDeleteWindow), static_cast <gpointer>(this));
#endif

	g_object_unref(G_OBJECT(builder));
}

/*!
* Update dialog's data.
*/
void 
AP_UnixDialog_Goto::_updateWindow ()
{
	UT_DEBUGMSG (("ROB: _updateWindow () #bookmarks='%d', mapped='%d'\n", getExistingBookmarksCount(), gtk_widget_get_mapped(m_wDialog)));

	ConstructWindowName ();
	gtk_window_set_title (GTK_WINDOW (m_wDialog), m_WindowName);

	// position: pages and lines
	updatePosition();

	// bookmarks, detaching model for faster updates
#if GTK_CHECK_VERSION(4, 0, 0)
	goto_string_column_clear(m_lvBookmarks);
	UT_uint32 numBookmarks = getExistingBookmarksCount();
	for (UT_uint32 i = 0; i < numBookmarks; i++) {
		const std::string & name = getNthExistingBookmark(i);
		UT_DEBUGMSG (("    ROB: '%s'\n", name.c_str()));
		goto_string_column_append(m_lvBookmarks, name.c_str());
	}
#else
	GtkTreeModel *model = gtk_tree_view_get_model (GTK_TREE_VIEW (m_lvBookmarks));
	g_object_ref (G_OBJECT (model));
	gtk_tree_view_set_model (GTK_TREE_VIEW (m_lvBookmarks), nullptr);
	gtk_list_store_clear (GTK_LIST_STORE (model));

	GtkTreeIter iter;
	UT_uint32 numBookmarks = getExistingBookmarksCount();
	for (UT_uint32 i = 0; i < numBookmarks; i++) {

		gtk_list_store_append (GTK_LIST_STORE (model), &iter);
		const std::string & name = getNthExistingBookmark(i);
		UT_DEBUGMSG (("    ROB: '%s'\n", name.c_str()));
		gtk_list_store_set (GTK_LIST_STORE (model), &iter, 
							COLUMN_NAME, name.c_str(), /* 
							COLUMN_PAGE, "0", 
							COLUMN_NUMBER, 0, */
							-1);
	}
	gtk_tree_view_set_model (GTK_TREE_VIEW (m_lvBookmarks), model);
	g_object_unref (G_OBJECT (model));
#endif

    updateXMLIDList( m_lvXMLIDs );
    updateAnnotationList( m_lvAnno );
	updateDocCount ();
}


void
AP_UnixDialog_Goto::updateXMLIDList( GtkWidget* w )
{
#if GTK_CHECK_VERSION(4, 0, 0)
	goto_string_column_clear(w);
	if (PD_DocumentRDFHandle rdf = getRDF())
	{
		std::set<std::string> xmlids;
		rdf->getAllIDs(xmlids);
		UT_DEBUGMSG (("MIQ: xmlids.sz:%lu\n", (long unsigned)xmlids.size() ));
		for (std::set<std::string>::iterator xiter = xmlids.begin(); xiter != xmlids.end(); ++xiter)
		{
			UT_DEBUGMSG (("    MIQ: '%s'\n", xiter->c_str()));
			goto_string_column_append(w, xiter->c_str());
		}
	}
#else
	// detaching model for faster updates
	GtkTreeModel *model = gtk_tree_view_get_model (GTK_TREE_VIEW (w));
	g_object_ref (G_OBJECT (model));
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), nullptr);
	gtk_list_store_clear (GTK_LIST_STORE (model));

    if( PD_DocumentRDFHandle rdf = getRDF() )
    {
        GtkTreeIter iter;
        std::set< std::string > xmlids;
        rdf->getAllIDs( xmlids );
        UT_DEBUGMSG (("MIQ: xmlids.sz:%lu\n", (long unsigned)xmlids.size() ));

        for( std::set< std::string >::iterator xiter = xmlids.begin();
             xiter != xmlids.end(); ++xiter )
        {
            gtk_list_store_append (GTK_LIST_STORE (model), &iter);
            std::string name = *xiter;
            UT_DEBUGMSG (("    MIQ: '%s'\n", name.c_str()));
            gtk_list_store_set (GTK_LIST_STORE (model), &iter, 
                                COLUMN_NAME, name.c_str(), -1);
        }
    }
    
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), model);
	g_object_unref (G_OBJECT (model));
#endif
}


void
AP_UnixDialog_Goto::updateAnnotationList( GtkWidget* w )
{
#if GTK_CHECK_VERSION(4, 0, 0)
	GListStore *store = goto_anno_store(w);
	if (!store)
		return;
	g_list_store_remove_all(store);
	FV_View* pView = getView();
	UT_uint32 max = pView->countAnnotations();
	for (UT_uint32 i = 0; i < max; ++i)
	{
		std::string title  = pView->getAnnotationTitle(i);
		std::string author = pView->getAnnotationAuthor(i);
		UT_DEBUGMSG (("    MIQ: '%s'\n", tostr(static_cast<long>(i)).c_str()));
		AbiGotoAnnoRow *row = abi_goto_anno_row_new(static_cast<int>(i), title.c_str(), author.c_str());
		g_list_store_append(store, row);
		g_object_unref(row);
	}
#else
	// detaching model for faster updates
	GtkTreeModel *model = gtk_tree_view_get_model (GTK_TREE_VIEW (w));
	g_object_ref (G_OBJECT (model));
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), nullptr);
	gtk_list_store_clear (GTK_LIST_STORE (model));

    GtkTreeIter iter;
    FV_View* pView = getView();
	UT_uint32 max = pView->countAnnotations();
    for( UT_uint32 i=0; i<max; ++i )
    {
        gtk_list_store_append (GTK_LIST_STORE (model), &iter);
        std::string name   = tostr(i);
        std::string title  = pView->getAnnotationTitle(i);
        std::string author = pView->getAnnotationAuthor(i);
        
        UT_DEBUGMSG (("    MIQ: '%s'\n", name.c_str()));
        gtk_list_store_set (GTK_LIST_STORE (model), &iter, 
                            COLUMN_ANNO_ID,     i,
                            COLUMN_ANNO_TITLE,  title.c_str(),
                            COLUMN_ANNO_AUTHOR, author.c_str(),
                            -1);
    }
    
	gtk_tree_view_set_model (GTK_TREE_VIEW (w), model);
	g_object_unref (G_OBJECT (model));
#endif
}



void 
AP_UnixDialog_Goto::runModeless (XAP_Frame * pFrame)
{
	UT_DEBUGMSG (("ROB: runModeless ()\n"));
	_constructWindow (pFrame);
	UT_ASSERT (m_wDialog);
	_updateWindow ();
	abiSetupModelessDialog(m_wDialog, pFrame, this, GTK_RESPONSE_CLOSE);
	abi_gtk_widget_show_all (m_wDialog);
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_Goto::notifyActiveFrame (XAP_Frame * /*pFrame*/)
{
	UT_DEBUGMSG (("ROB: notifyActiveFrame ()\n"));
	UT_ASSERT (m_wDialog);

	_updateWindow ();
	/* default to page */
	m_JumpTarget = AP_JUMPTARGET_PAGE;
}

void 
AP_UnixDialog_Goto::activate (void)
{
	UT_ASSERT (m_wDialog);
	UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::activate ()\n"));
	_updateWindow ();
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_Goto::destroy ()
{
	UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::destroy ()\n"));
	modeless_cleanup ();
	if (m_wDialog) {
		abi_gtk_widget_destroy(m_wDialog); // TOPLEVEL
		m_wDialog = nullptr;
	}
}

/**
* Try to select the bookmark before the current one.
* If none is selected the last in the list is picked.
* Wraps around.
*/
void
AP_UnixDialog_Goto::_selectPrevBookmark () 
{
	UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::_selectPrevBookmark ()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	goto_column_select_prev(m_lvBookmarks);
#else
    selectPrev(GTK_TREE_VIEW (m_lvBookmarks));
#endif
}

/**
* Try to select the bookmark after the current one.
* If none is selected the first in the list is picked.
* Wraps around.
*/
void
AP_UnixDialog_Goto::_selectNextBookmark () 
{
	UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::_selectNextBookmark ()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	goto_column_select_next(m_lvBookmarks);
#else
    selectNext(GTK_TREE_VIEW (m_lvBookmarks));
#endif
}


/*!
* Get the label of the currently selected bookmark in the list.
*/
std::string
AP_UnixDialog_Goto::_getSelectedBookmarkLabel () 
{
	UT_DEBUGMSG (("ROB: AP_UnixDialog_Goto::_getSelectedBookmarkLabel ()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	return goto_string_column_selected(m_lvBookmarks);
#else
    std::string ret = getSelectedText( GTK_TREE_VIEW (m_lvBookmarks), COLUMN_NAME );
	return ret;
#endif
}

std::string
AP_UnixDialog_Goto::_getSelectedXMLIDLabel()
{
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_Goto::_getSelectedXMLIDLabel ()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	return goto_string_column_selected(m_lvXMLIDs);
#else
    std::string ret = getSelectedText( GTK_TREE_VIEW (m_lvXMLIDs), COLUMN_NAME );
	return ret;
#endif
}

std::string
AP_UnixDialog_Goto::_getSelectedAnnotationLabel()
{
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_Goto::_getSelectedAnnotationLabel ()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	return goto_anno_selected_label(m_lvAnno);
#else
    std::string ret = tostr(getSelectedUInt( GTK_TREE_VIEW (m_lvAnno), COLUMN_ANNO_ID ));
	return ret;
#endif
}

