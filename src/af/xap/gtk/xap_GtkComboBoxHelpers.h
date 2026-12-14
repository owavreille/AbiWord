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

#pragma once

#include <gtk/gtk.h>

#include "ut_vector.h"
#include <string>

void XAP_makeGtkComboBoxText(GtkWidget * combo, GType secondaryType);
void XAP_makeGtkComboBoxText2(GtkWidget * combo, GType secondaryType,
							  GType tertiaryType);
void XAP_populateComboBoxWithIndex(GtkWidget * combo,
								   const UT_GenericVector<const char*> & vec);

void XAP_appendComboBoxText(GtkWidget* combo, const char* text);
void XAP_appendComboBoxTextAndInt(GtkWidget * combo, const char * text, int value);
void XAP_appendComboBoxTextAndString(GtkWidget * combo, const char * text,
									 const char * value);
void XAP_appendComboBoxTextAndStringString(GtkWidget * combo,
										   const char * text,
										   const char * value1,
										   const char * value2);
void XAP_appendComboBoxTextAndIntString(GtkWidget * combo,
										   const char * text,
										   int value1,
										   const char * value2);
int  XAP_comboBoxGetActiveInt(GtkWidget * combo);
std::string XAP_comboBoxGetActiveText(GtkWidget * combo);
std::string XAP_comboBoxGetActiveStringCol(GtkWidget * combo, int col);

/** set the active item based on a column value
 * @param combo the combobox
 * @param col the column
 * @param value the value to look for
 * @return true if set, false if not found.
 */
bool XAP_comboBoxSetActiveFromIntCol(GtkWidget * combo,
									 int col, int value);

/* Liste simple, ou liste avec saisie. Sur GTK 4 la liste est un
 * GtkDropDown et la saisie un widget propre ; sur GTK 3, GtkComboBoxText. */
GtkWidget * abi_gtk_combo_text_new(gboolean with_entry);
void abi_gtk_combo_text_append(GtkWidget * combo, const char * text);
void abi_gtk_combo_text_remove_all(GtkWidget * combo);
void abi_gtk_combo_text_remove(GtkWidget * combo, int index);
gint abi_gtk_combo_text_get_active(GtkWidget * combo);
void abi_gtk_combo_text_set_active(GtkWidget * combo, gint index);
gchar * abi_gtk_combo_text_get_active_text(GtkWidget * combo);
gboolean abi_gtk_combo_text_set_active_text(GtkWidget * combo, const char * text);
GtkWidget * abi_gtk_combo_text_get_entry(GtkWidget * combo);
void abi_gtk_combo_text_register(void);

#if !GTK_CHECK_VERSION(4, 0, 0)
inline void XAP_makeGtkComboBoxText(GtkComboBox * combo, GType secondaryType)
{ XAP_makeGtkComboBoxText(GTK_WIDGET(combo), secondaryType); }
inline void XAP_makeGtkComboBoxText2(GtkComboBox * combo, GType secondaryType, GType tertiaryType)
{ XAP_makeGtkComboBoxText2(GTK_WIDGET(combo), secondaryType, tertiaryType); }
inline void XAP_populateComboBoxWithIndex(GtkComboBox * combo, const UT_GenericVector<const char*> & vec)
{ XAP_populateComboBoxWithIndex(GTK_WIDGET(combo), vec); }
inline void XAP_appendComboBoxText(GtkComboBox * combo, const char * text)
{ XAP_appendComboBoxText(GTK_WIDGET(combo), text); }
inline void XAP_appendComboBoxTextAndInt(GtkComboBox * combo, const char * text, int value)
{ XAP_appendComboBoxTextAndInt(GTK_WIDGET(combo), text, value); }
inline void XAP_appendComboBoxTextAndString(GtkComboBox * combo, const char * text, const char * value)
{ XAP_appendComboBoxTextAndString(GTK_WIDGET(combo), text, value); }
inline void XAP_appendComboBoxTextAndStringString(GtkComboBox * combo, const char * text, const char * v1, const char * v2)
{ XAP_appendComboBoxTextAndStringString(GTK_WIDGET(combo), text, v1, v2); }
inline void XAP_appendComboBoxTextAndIntString(GtkComboBox * combo, const char * text, int v1, const char * v2)
{ XAP_appendComboBoxTextAndIntString(GTK_WIDGET(combo), text, v1, v2); }
inline int XAP_comboBoxGetActiveInt(GtkComboBox * combo)
{ return XAP_comboBoxGetActiveInt(GTK_WIDGET(combo)); }
inline std::string XAP_comboBoxGetActiveText(GtkComboBox * combo)
{ return XAP_comboBoxGetActiveText(GTK_WIDGET(combo)); }
inline bool XAP_comboBoxSetActiveFromIntCol(GtkComboBox * combo, int col, int value)
{ return XAP_comboBoxSetActiveFromIntCol(GTK_WIDGET(combo), col, value); }
#endif
