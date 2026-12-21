/*
 *  Copyright (C) 2005 Robert Staudinger
 *
 *  This software is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU Library General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU Library General Public License for more details.
 *
 *  You should have received a copy of the GNU Library General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#ifndef ABI_FONT_COMBO_H
#define ABI_FONT_COMBO_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

gboolean abi_font_combo_is (GtkWidget *widget);
#define ABI_IS_FONT_COMBO(obj) (abi_font_combo_is (GTK_WIDGET (obj)))

GtkWidget * 	abi_font_combo_new (void);
void		abi_font_combo_insert_font (GtkWidget *self, const gchar *font, gboolean select);
void		abi_font_combo_set_fonts (GtkWidget *self, const gchar **fonts);
gchar *		abi_font_combo_get_active_text (GtkWidget *self);
gboolean	abi_font_combo_set_active_text (GtkWidget *self, const gchar *text);

G_END_DECLS

#endif /* ABI_FONT_COMBO_H */
