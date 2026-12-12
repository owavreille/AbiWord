/* AbiWord
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * Couche de compatibilité incrémentale GTK 3.24 <-> GTK 4.10+.
 * Permet de migrer progressivement les 373 fichiers GTK sans casser
 * la compilation GTK 3 de référence.
 */

#ifndef XAP_GTK4_COMPAT_H
#define XAP_GTK4_COMPAT_H

#include <gtk/gtk.h>

#if GTK_CHECK_VERSION(4, 0, 0)

static inline void abi_gtk_box_append(GtkBox * box, GtkWidget * child, gboolean expand, gboolean fill)
{
	if (expand || fill)
	{
		if (gtk_orientable_get_orientation(GTK_ORIENTABLE(box)) == GTK_ORIENTATION_HORIZONTAL)
			gtk_widget_set_hexpand(child, TRUE);
		else
			gtk_widget_set_vexpand(child, TRUE);
	}
	gtk_box_append(box, child);
}

static inline void abi_gtk_box_prepend(GtkBox * box, GtkWidget * child)
{
	gtk_box_prepend(box, child);
}

static inline void abi_gtk_widget_show_all(GtkWidget * widget)
{
	if (widget)
		gtk_widget_set_visible(widget, TRUE);
}

static inline void abi_gtk_widget_destroy(GtkWidget * widget)
{
	if (!widget)
		return;
	if (GTK_IS_WINDOW(widget))
		gtk_window_destroy(GTK_WINDOW(widget));
	else
		gtk_widget_unparent(widget);
}

static inline const char * abi_gtk_entry_get_text(GtkWidget * entry)
{
	return gtk_editable_get_text(GTK_EDITABLE(entry));
}

static inline void abi_gtk_entry_set_text(GtkWidget * entry, const char * text)
{
	gtk_editable_set_text(GTK_EDITABLE(entry), text ? text : "");
}

static inline int abi_gtk_widget_get_width(GtkWidget * widget)
{
	return gtk_widget_get_width(widget);
}

static inline int abi_gtk_widget_get_height(GtkWidget * widget)
{
	return gtk_widget_get_height(widget);
}

#else /* GTK 3 */

static inline void abi_gtk_box_append(GtkBox * box, GtkWidget * child, gboolean expand, gboolean fill)
{
	gtk_box_pack_start(box, child, expand, fill, 0);
}

static inline void abi_gtk_box_prepend(GtkBox * box, GtkWidget * child)
{
	gtk_box_pack_start(box, child, FALSE, FALSE, 0);
	gtk_box_reorder_child(box, child, 0);
}

static inline void abi_gtk_widget_show_all(GtkWidget * widget)
{
	if (widget)
		gtk_widget_show_all(widget);
}

static inline void abi_gtk_widget_destroy(GtkWidget * widget)
{
	if (widget)
		gtk_widget_destroy(widget);
}

static inline const char * abi_gtk_entry_get_text(GtkWidget * entry)
{
	return gtk_entry_get_text(GTK_ENTRY(entry));
}

static inline void abi_gtk_entry_set_text(GtkWidget * entry, const char * text)
{
	gtk_entry_set_text(GTK_ENTRY(entry), text ? text : "");
}

static inline int abi_gtk_widget_get_width(GtkWidget * widget)
{
	return gtk_widget_get_allocated_width(widget);
}

static inline int abi_gtk_widget_get_height(GtkWidget * widget)
{
	return gtk_widget_get_allocated_height(widget);
}

#endif /* GTK_CHECK_VERSION(4, 0, 0) */

#endif /* XAP_GTK4_COMPAT_H */
