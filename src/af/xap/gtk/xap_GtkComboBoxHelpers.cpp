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
	if (GTK_IS_DROP_DOWN(combo)) {
		s_reset_dropdown_cols(combo);
		return;
	}
#endif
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
}

void XAP_makeGtkComboBoxText2(GtkWidget * combo, GType secondary,
							  GType tertiary)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		s_reset_dropdown_cols(combo);
		return;
	}
#endif
	GtkListStore * store;
	store = gtk_list_store_new(3, G_TYPE_STRING, secondary, tertiary);
	gtk_combo_box_set_model(GTK_COMBO_BOX(combo), GTK_TREE_MODEL(store));
	
	gtk_cell_layout_clear(GTK_CELL_LAYOUT(combo));
	GtkCellRenderer *cell = GTK_CELL_RENDERER(gtk_cell_renderer_text_new());
	gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(combo), cell, TRUE);
	gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(combo), cell,
								   "text", 0, nullptr);
}

void XAP_populateComboBoxWithIndex(GtkWidget * combo, 
								   const UT_GenericVector<const char*> & vec)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		for (UT_sint32 i = 0; i < vec.getItemCount(); i++) {
			XAP_appendComboBoxTextAndInt(combo, vec[i], i);
		}
		return;
	}
#endif
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	GtkTreeIter iter;
	
	for(UT_sint32 i = 0; i < vec.getItemCount(); i++) {
		gtk_list_store_append(store, &iter);
		gtk_list_store_set(store, &iter, 0, vec[i], 1, i, -1);
	}
}

void XAP_appendComboBoxText(GtkWidget* combo, const char* text)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		return;
	}
#endif
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, -1);
}

void XAP_appendComboBoxTextAndInt(GtkWidget * combo, const char * text,
								  int value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GArray * arr = s_ensure_int_col(combo, "abi-col1-int");
		g_array_append_val(arr, value);
		return;
	}
#endif
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, -1);
}

void XAP_appendComboBoxTextAndString(GtkWidget * combo, const char * text,
									 const char * value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		abi_gtk_dropdown_append(combo, text);
		GPtrArray * arr = s_ensure_str_col(combo, "abi-col1-str");
		g_ptr_array_add(arr, g_strdup(value ? value : ""));
		return;
	}
#endif
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, -1);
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
		return;
	}
#endif
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, 2, value2, -1);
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
		return;
	}
#endif
	GtkTreeIter iter;
	GtkListStore *store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(combo)));
	gtk_list_store_append(store, &iter);
	gtk_list_store_set(store, &iter, 0, text, 1, value, 2, value2, -1);
}

int  XAP_comboBoxGetActiveInt(GtkWidget * combo)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		const gint idx = abi_gtk_dropdown_get_active(combo);
		GArray * arr = static_cast<GArray *>(g_object_get_data(G_OBJECT(combo), "abi-col1-int"));
		if (arr && idx >= 0 && static_cast<guint>(idx) < arr->len)
			return g_array_index(arr, int, static_cast<guint>(idx));
		return 0;
	}
#endif
	int value = 0;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, 1, &value, -1);
	}
	return value;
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
#endif
	char* value = nullptr;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, 0, &value, -1);
	}
	std::string res = value ? value : "";
	g_free(value);
	return res;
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
		return "";
	}
#endif
	char* value = nullptr;
	GtkTreeIter iter;
	if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(combo), &iter)) {
		GtkTreeModel *store = gtk_combo_box_get_model(GTK_COMBO_BOX(combo));
		gtk_tree_model_get(store, &iter, col, &value, -1);
	}
	std::string res = value ? value : "";
	g_free(value);
	return res;
}

bool XAP_comboBoxSetActiveFromIntCol(GtkWidget * combo, 
									 int col, int value)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_DROP_DOWN(combo)) {
		(void)col;
		GArray * arr = static_cast<GArray *>(g_object_get_data(G_OBJECT(combo), "abi-col1-int"));
		if (arr) {
			for (guint i = 0; i < arr->len; ++i) {
				if (g_array_index(arr, int, i) == value) {
					abi_gtk_dropdown_set_active(combo, static_cast<gint>(i));
					return true;
				}
			}
		}
		return false;
	}
#endif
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
}
