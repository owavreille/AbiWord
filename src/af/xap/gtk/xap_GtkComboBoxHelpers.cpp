/* AbiWord
 * Copyright (C) 2009,2012 Hubert Figuiere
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

#include "xap_GtkComboBoxHelpers.h"
#include "xap_Gtk4Compat.h"

#if GTK_CHECK_VERSION(4, 0, 0)
static GArray * s_ensure_int_col(GtkWidget * combo, const char * key)
{
	GArray * arr = static_cast<GArray *>(g_object_get_data(G_OBJECT(combo), key));
	if (!arr) {
		arr = g_array_new(FALSE, FALSE, sizeof(int));
		g_object_set_data_full(G_OBJECT(combo), key, arr,
		                       reinterpret_cast<GDestroyNotify>(g_array_unref));
	}
	return arr;
}

static GPtrArray * s_ensure_str_col(GtkWidget * combo, const char * key)
{
	GPtrArray * arr = static_cast<GPtrArray *>(g_object_get_data(G_OBJECT(combo), key));
	if (!arr) {
		arr = g_ptr_array_new_with_free_func(g_free);
		g_object_set_data_full(G_OBJECT(combo), key, arr,
		                       reinterpret_cast<GDestroyNotify>(g_ptr_array_unref));
	}
	return arr;
}

static void s_reset_dropdown_cols(GtkWidget * combo)
{
	abi_gtk_dropdown_remove_all(combo);
	g_object_set_data(G_OBJECT(combo), "abi-col1-int", nullptr);
	g_object_set_data(G_OBJECT(combo), "abi-col1-str", nullptr);
	g_object_set_data(G_OBJECT(combo), "abi-col2-str", nullptr);
}
#endif

void XAP_makeGtkComboBoxText(GtkWidget * combo, GType secondary)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	(void)secondary;
	if (GTK_IS_DROP_DOWN(combo))
		s_reset_dropdown_cols(combo);
#else
	GtkListStore * store;
	if (secondary != G_TYPE_NONE) {
		store = gtk_list_store_new(2, G_TYPE_STRING, secondary);
	}
	else {
		store = gtk_list_store_new(1, G_TYPE_STRING);
	}
	gtk_combo_box_set_model(GTK_COMBO_BOX(combo), GTK_TREE_MODEL(store));
	
	gtk_cell_layout_clear(GTK_CELL_LAYOUT(combo));
	GtkCellRenderer *cell = GTK_CELL_RENDERER(gtk_cell_renderer_text_new());
	gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(combo), cell, TRUE);
	gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(combo), cell,
								   "text", 0, nullptr);
#endif
}

void XAP_makeGtkComboBoxText2(GtkWidget * combo, GType secondary,
							  GType tertiary)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	(void)secondary;
	(void)tertiary;
	if (GTK_IS_DROP_DOWN(combo))
		s_reset_dropdown_cols(combo);
#else
	GtkListStore * store;
	store = gtk_list_store_new(3, G_TYPE_STRING, secondary, tertiary);
	gtk_combo_box_set_model(GTK_COMBO_BOX(combo), GTK_TREE_MODEL(store));
	
	gtk_cell_layout_clear(GTK_CELL_LAYOUT(combo));
	GtkCellRenderer *cell = GTK_CELL_RENDERER(gtk_cell_renderer_text_new());
	gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(combo), cell, TRUE);
	gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(combo), cell,
								   "text", 0, nullptr);
#endif
}

void XAP_populateComboBoxWithIndex(GtkWidget * combo, 
								   const UT_GenericVector<const char*> & vec)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		for (UT_sint32 i = 0; i < vec.getItemCount(); i++) {
			XAP_appendComboBoxTextAndInt(combo, vec[i], i);
		}
	}
#else
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	GtkTreeIter iter;
	
	for(UT_sint32 i = 0; i < vec.getItemCount(); i++) {
		gtk_list_store_append(store, &iter);
		gtk_list_store_set(store, &iter, 0, vec[i], 1, i, -1);
	}
#endif
}

void XAP_appendComboBoxText(GtkWidget* combo, const char* text)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo))
		abi_gtk_dropdown_append(combo, text);
#else
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, -1);
#endif
}

void XAP_appendComboBoxTextAndInt(GtkWidget * combo, const char * text,
								  int value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GArray * arr = s_ensure_int_col(combo, "abi-col1-int");
		g_array_append_val(arr, value);
	}
#else
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, -1);
#endif
}

void XAP_appendComboBoxTextAndString(GtkWidget * combo, const char * text,
									 const char * value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GPtrArray * arr = s_ensure_str_col(combo, "abi-col1-str");
		g_ptr_array_add(arr, g_strdup(value ? value : ""));
	}
#else
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, -1);
#endif
}

void XAP_appendComboBoxTextAndStringString(GtkWidget * combo, 
										   const char * text,
										   const char * value,
										   const char *value2)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GPtrArray * a1 = s_ensure_str_col(combo, "abi-col1-str");
		GPtrArray * a2 = s_ensure_str_col(combo, "abi-col2-str");
		g_ptr_array_add(a1, g_strdup(value ? value : ""));
		g_ptr_array_add(a2, g_strdup(value2 ? value2 : ""));
	}
#else
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, 2, value2, -1);
#endif
}

void XAP_appendComboBoxTextAndIntString(GtkWidget * combo, 
										const char * text,
										const int value,
										const char *value2)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GArray * a1 = s_ensure_int_col(combo, "abi-col1-int");
		GPtrArray * a2 = s_ensure_str_col(combo, "abi-col2-str");
		int v = value;
		g_array_append_val(a1, v);
		g_ptr_array_add(a2, g_strdup(value2 ? value2 : ""));
	}
#else
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, 2, value2, -1);
#endif
}

int  XAP_comboBoxGetActiveInt(GtkWidget * combo)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		const gint idx = abi_gtk_dropdown_get_active(combo);
		GArray * arr = static_cast<GArray *>(g_object_get_data(G_OBJECT(combo), "abi-col1-int"));
		if (arr && idx >= 0 && static_cast<guint>(idx) < arr->len)
			return g_array_index(arr, int, static_cast<guint>(idx));
	}
	return 0;
#else
	int value = 0;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, 1, &value, -1);
	}
	return value;
#endif
}

std::string XAP_comboBoxGetActiveText(GtkWidget * combo)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		gchar * txt = abi_gtk_dropdown_get_active_text(combo);
		std::string res = txt ? txt : "";
		g_free(txt);
		return res;
	}
	return "";
#else
	char* value = nullptr;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, 0, &value, -1);
	}
	std::string res = value ? value : "";
	g_free(value);
	return res;
#endif
}

std::string XAP_comboBoxGetActiveStringCol(GtkWidget * combo, int col)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		if (col == 0)
			return XAP_comboBoxGetActiveText(combo);
		const gint idx = abi_gtk_dropdown_get_active(combo);
		const char * key = (col == 1) ? "abi-col1-str" : "abi-col2-str";
		GPtrArray * arr = static_cast<GPtrArray *>(g_object_get_data(G_OBJECT(combo), key));
		if (arr && idx >= 0 && static_cast<guint>(idx) < arr->len) {
			const char * s = static_cast<const char *>(g_ptr_array_index(arr, static_cast<guint>(idx)));
			return s ? s : "";
		}
	}
	return "";
#else
	char* value = nullptr;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, col, &value, -1);
	}
	std::string res = value ? value : "";
	g_free(value);
	return res;
#endif
}

bool XAP_comboBoxSetActiveFromIntCol(GtkWidget * combo, 
									 int col, int value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	(void)col;
	if (GTK_IS_DROP_DOWN(combo)) {
		GArray * arr = static_cast<GArray *>(g_object_get_data(G_OBJECT(combo), "abi-col1-int"));
		if (arr) {
			for (guint i = 0; i < arr->len; ++i) {
				if (g_array_index(arr, int, i) == value) {
					abi_gtk_dropdown_set_active(combo, static_cast<gint>(i));
					return true;
				}
			}
		}
	}
	return false;
#else
	GtkTreeIter iter;
	GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
	if(gtk_tree_model_get_iter_first(store, &iter)) {
		do {
			int v;
			gtk_tree_model_get(store, &iter, col, &v, -1);
			if(v == value) {
				gtk_combo_box_set_active_iter(GTK_COMBO_BOX(combo), &iter);
				return true;
			}
		} while(gtk_tree_model_iter_next(store, &iter));
	}
	return false;
#endif
}

#if GTK_CHECK_VERSION(4, 0, 0)

struct AbiEntryCombo
{
	GtkBox parent;
	GtkWidget * entry;
	GtkWidget * list;
	gboolean updating;
};

struct AbiEntryComboClass
{
	GtkBoxClass parent_class;
};

static guint s_entry_combo_changed = 0;

static void abi_entry_combo_init(AbiEntryCombo * self);
static void abi_entry_combo_class_init(AbiEntryComboClass * klass);

G_DEFINE_TYPE(AbiEntryCombo, abi_entry_combo, GTK_TYPE_BOX)

static void abi_entry_combo_emit(AbiEntryCombo * self)
{
	if (self && !self->updating)
		g_signal_emit(self, s_entry_combo_changed, 0);
}

static void abi_entry_combo_entry_changed(GtkEditable *, gpointer data)
{
	abi_entry_combo_emit(static_cast<AbiEntryCombo *>(data));
}

static const char * abi_entry_combo_row_text(GtkWidget * row)
{
	if (!row || !GTK_IS_LIST_BOX_ROW(row))
		return "";
	GtkWidget * child = gtk_list_box_row_get_child(GTK_LIST_BOX_ROW(row));
	if (child && GTK_IS_LABEL(child))
		return gtk_label_get_text(GTK_LABEL(child));
	return "";
}

static void abi_entry_combo_row_activated(GtkListBox *, GtkListBoxRow * row, gpointer data)
{
	AbiEntryCombo * self = static_cast<AbiEntryCombo *>(data);
	if (!self || !self->entry)
		return;
	const char * text = abi_entry_combo_row_text(GTK_WIDGET(row));
	self->updating = TRUE;
	gtk_editable_set_text(GTK_EDITABLE(self->entry), text ? text : "");
	self->updating = FALSE;
	GtkWidget * popover = gtk_widget_get_ancestor(GTK_WIDGET(self->list), GTK_TYPE_POPOVER);
	if (popover)
		gtk_popover_popdown(GTK_POPOVER(popover));
	g_signal_emit(self, s_entry_combo_changed, 0);
}

static void abi_entry_combo_init(AbiEntryCombo * self)
{
	self->updating = FALSE;
	gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_HORIZONTAL);
	self->entry = gtk_entry_new();
	gtk_widget_set_hexpand(self->entry, TRUE);
	gtk_box_append(GTK_BOX(self), self->entry);
	g_signal_connect(self->entry, "changed", G_CALLBACK(abi_entry_combo_entry_changed), self);

	self->list = gtk_list_box_new();
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(self->list), GTK_SELECTION_BROWSE);
	g_signal_connect(self->list, "row-activated", G_CALLBACK(abi_entry_combo_row_activated), self);

	GtkWidget * popover = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(popover), self->list);
	GtkWidget * button = gtk_menu_button_new();
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(button), popover);
	gtk_box_append(GTK_BOX(self), button);
}

static void abi_entry_combo_class_init(AbiEntryComboClass * klass)
{
	s_entry_combo_changed = g_signal_new("changed",
		G_TYPE_FROM_CLASS(klass),
		G_SIGNAL_RUN_LAST,
		0, nullptr, nullptr, nullptr,
		G_TYPE_NONE, 0);
}

static gboolean abi_is_entry_combo(GtkWidget * combo)
{
	return combo && G_TYPE_CHECK_INSTANCE_TYPE(combo, abi_entry_combo_get_type());
}

static GtkWidget * abi_entry_combo_nth(AbiEntryCombo * self, int index)
{
	if (!self || !self->list || index < 0)
		return nullptr;
	int i = 0;
	for (GtkWidget * row = gtk_widget_get_first_child(self->list);
		 row;
		 row = gtk_widget_get_next_sibling(row), ++i)
	{
		if (i == index)
			return row;
	}
	return nullptr;
}

static void abi_entry_combo_append(AbiEntryCombo * self, const char * text)
{
	if (!self || !self->list)
		return;
	GtkWidget * label = gtk_label_new(text ? text : "");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_box_insert(GTK_LIST_BOX(self->list), label, -1);
}

static void abi_entry_combo_clear(AbiEntryCombo * self)
{
	if (!self || !self->list)
		return;
	GtkWidget * row = gtk_widget_get_first_child(self->list);
	while (row)
	{
		GtkWidget * next = gtk_widget_get_next_sibling(row);
		gtk_list_box_remove(GTK_LIST_BOX(self->list), row);
		row = next;
	}
}

#endif

GtkWidget * abi_gtk_combo_text_new(gboolean with_entry)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (with_entry)
		return GTK_WIDGET(g_object_new(abi_entry_combo_get_type(), nullptr));
	return abi_gtk_dropdown_new();
#else
	return with_entry ? gtk_combo_box_text_new_with_entry() : gtk_combo_box_text_new();
#endif
}

void abi_gtk_combo_text_append(GtkWidget * combo, const char * text)
{
	if (!combo)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		abi_entry_combo_append(reinterpret_cast<AbiEntryCombo *>(combo), text);
		return;
	}
	abi_gtk_dropdown_append(combo, text);
#else
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), text ? text : "");
#endif
}

void abi_gtk_combo_text_remove_all(GtkWidget * combo)
{
	if (!combo)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		abi_entry_combo_clear(reinterpret_cast<AbiEntryCombo *>(combo));
		return;
	}
	abi_gtk_dropdown_remove_all(combo);
#else
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
#endif
}

void abi_gtk_combo_text_remove(GtkWidget * combo, int index)
{
	if (!combo || index < 0)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		AbiEntryCombo * self = reinterpret_cast<AbiEntryCombo *>(combo);
		GtkWidget * row = abi_entry_combo_nth(self, index);
		if (row)
			gtk_list_box_remove(GTK_LIST_BOX(self->list), row);
		return;
	}
	if (GTK_IS_DROP_DOWN(combo))
	{
		GtkStringList * list = abi_gtk_dropdown_ensure_list(combo);
		if (list)
			gtk_string_list_remove(list, static_cast<guint>(index));
		return;
	}
#else
	gtk_combo_box_text_remove(GTK_COMBO_BOX_TEXT(combo), index);
#endif
}

gint abi_gtk_combo_text_get_active(GtkWidget * combo)
{
	if (!combo)
		return -1;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		AbiEntryCombo * self = reinterpret_cast<AbiEntryCombo *>(combo);
		const char * current = self->entry ? gtk_editable_get_text(GTK_EDITABLE(self->entry)) : "";
		int i = 0;
		for (GtkWidget * row = gtk_widget_get_first_child(self->list);
			 row;
			 row = gtk_widget_get_next_sibling(row), ++i)
		{
			if (g_strcmp0(abi_entry_combo_row_text(row), current) == 0)
				return i;
		}
		return -1;
	}
	return abi_gtk_dropdown_get_active(combo);
#else
	return gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
#endif
}

void abi_gtk_combo_text_set_active(GtkWidget * combo, gint index)
{
	if (!combo)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		AbiEntryCombo * self = reinterpret_cast<AbiEntryCombo *>(combo);
		if (index < 0)
		{
			if (self->entry)
			{
				self->updating = TRUE;
				gtk_editable_set_text(GTK_EDITABLE(self->entry), "");
				self->updating = FALSE;
			}
			return;
		}
		GtkWidget * row = abi_entry_combo_nth(self, index);
		if (!row || !self->entry)
			return;
		self->updating = TRUE;
		gtk_editable_set_text(GTK_EDITABLE(self->entry), abi_entry_combo_row_text(row));
		self->updating = FALSE;
		gtk_list_box_select_row(GTK_LIST_BOX(self->list), GTK_LIST_BOX_ROW(row));
		return;
	}
	abi_gtk_dropdown_set_active(combo, index);
#else
	gtk_combo_box_set_active(GTK_COMBO_BOX(combo), index);
#endif
}

gchar * abi_gtk_combo_text_get_active_text(GtkWidget * combo)
{
	if (!combo)
		return nullptr;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		AbiEntryCombo * self = reinterpret_cast<AbiEntryCombo *>(combo);
		const char * text = self->entry ? gtk_editable_get_text(GTK_EDITABLE(self->entry)) : "";
		return g_strdup(text ? text : "");
	}
	return abi_gtk_dropdown_get_active_text(combo);
#else
	return gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
#endif
}

gboolean abi_gtk_combo_text_set_active_text(GtkWidget * combo, const char * text)
{
	if (!combo || !text)
		return FALSE;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (abi_is_entry_combo(combo))
	{
		AbiEntryCombo * self = reinterpret_cast<AbiEntryCombo *>(combo);
		int i = 0;
		for (GtkWidget * row = gtk_widget_get_first_child(self->list);
			 row;
			 row = gtk_widget_get_next_sibling(row), ++i)
		{
			if (g_strcmp0(abi_entry_combo_row_text(row), text) == 0)
			{
				abi_gtk_combo_text_set_active(combo, i);
				return TRUE;
			}
		}
		return FALSE;
	}
	if (GTK_IS_DROP_DOWN(combo))
	{
		GtkStringList * list = abi_gtk_dropdown_ensure_list(combo);
		if (!list)
			return FALSE;
		const guint n = g_list_model_get_n_items(G_LIST_MODEL(list));
		for (guint i = 0; i < n; ++i)
		{
			const char * item = gtk_string_list_get_string(list, i);
			if (item && strcmp(item, text) == 0)
			{
				abi_gtk_dropdown_set_active(combo, static_cast<gint>(i));
				return TRUE;
			}
		}
		return FALSE;
	}
	return FALSE;
#else
	GtkTreeModel * model = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
	GtkTreeIter iter;
	if (!model || !gtk_tree_model_get_iter_first(model, &iter))
		return FALSE;
	do {
		gchar * value = nullptr;
		gtk_tree_model_get(model, &iter, 0, &value, -1);
		const gboolean match = value && strcmp(value, text) == 0;
		g_free(value);
		if (match)
		{
			gtk_combo_box_set_active_iter(GTK_COMBO_BOX(combo), &iter);
			return TRUE;
		}
	} while (gtk_tree_model_iter_next(model, &iter));
	return FALSE;
#endif
}

GtkWidget * abi_gtk_combo_text_get_entry(GtkWidget * combo)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (combo && G_TYPE_CHECK_INSTANCE_TYPE(combo, abi_entry_combo_get_type()))
		return reinterpret_cast<AbiEntryCombo *>(combo)->entry;
#else
	(void)combo;
#endif
	return nullptr;
}

void abi_gtk_combo_text_register(void)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	g_type_ensure(abi_entry_combo_get_type());
#endif
}
