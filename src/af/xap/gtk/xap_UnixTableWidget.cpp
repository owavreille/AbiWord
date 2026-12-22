/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/*
 * xap_TableWidget.cpp
 * Copyright 2002 Joaquin Cuenca Abela
 * Copyright 2016-2025 Hubert Figuière
 *
 * Authors:
 *   Joaquin Cuenca Abela (e98cuenc@yahoo.com)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License, version 2, as published by the Free Software Foundation.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301 USA.
 */

#include <stdio.h>
#include <stdlib.h>

#include <algorithm>

#include <gtk/gtk.h>

#include "xap_GtkUtils.h"
#include "xap_Gtk4Compat.h"
#include "xap_GtkStyle.h"
#include "xap_UnixTableWidget.h"
#include "ut_debugmsg.h"
#include "ut_assert.h"

/* NONE:UINT,UINT (/dev/stdin:1) */
static void
g_cclosure_user_marshal_VOID__UINT_UINT (GClosure     *closure,
                                         GValue       * /*return_value*/,
                                         guint         n_param_values,
                                         const GValue *param_values,
                                         gpointer      /*invocation_hint*/,
                                         gpointer      marshal_data)
{
  typedef void (*GMarshalFunc_VOID__UINT_UINT) (gpointer     data1,
                                                guint        arg_1,
                                                guint        arg_2,
                                                gpointer     data2);
  GMarshalFunc_VOID__UINT_UINT callback;
  GCClosure *cc = (GCClosure*) closure;
  gpointer data1, data2;

  UT_return_if_fail (n_param_values == 3);
  UT_DEBUGMSG(("IN AbiTable g_cclose_.. \n"));
  if (G_CCLOSURE_SWAP_DATA (closure))
    {
      data1 = closure->data;
      data2 = g_value_get_pointer (param_values + 0);
    }
  else
    {
      data1 = g_value_get_pointer (param_values + 0);
      data2 = closure->data;
    }
  callback = (GMarshalFunc_VOID__UINT_UINT) (marshal_data ? marshal_data : cc->callback);
  UT_DEBUGMSG(("Calling callback marshell data %p cc %p \n",callback,cc));

  callback (data1,
            g_value_get_uint (param_values + 1),
            g_value_get_uint (param_values + 2),
            data2);
}

enum: uint8_t
{
	SELECTED,
	LAST_SIGNAL
};

static gint abi_table_signals [LAST_SIGNAL] = { 0 };

static GtkWidgetClass *abi_table_parent_class;

/* ------------------- now the guts of AbiTable ---------------------- */

static const guint cell_width = 24;
static const guint cell_height = 24;
static const guint cell_spacing = 4;
static const guint init_rows = 0;
static const guint init_cols = 0;

static inline void
cells_to_pixels(guint cols, guint rows, guint* w, guint* h)
{
	UT_return_if_fail(w);
	UT_return_if_fail(h);

	*w = cell_width * cols + cell_spacing * (cols + 1);
	*h = cell_height * rows + cell_spacing * (rows + 1);
}

static inline void
pixels_to_cells(guint w, guint h, guint* cols, guint* rows)
{
	UT_return_if_fail(cols);
	UT_return_if_fail(rows);

	*cols = w / (cell_width + cell_spacing) + 1;
	*rows = h / (cell_height + cell_spacing) + 1;
}

static void
abi_table_resize(AbiTable* table)
{
	guint width;
	guint height;
	char* text;
	GtkRequisition size;

	UT_return_if_fail(table);

	if (table->selected_rows == 0 && table->selected_cols == 0)
		text = g_strdup(table->szCancel);
	else
	{
		text = g_strdup_printf("%d x %d %s", table->selected_rows, table->selected_cols, table->szTable);
	}
	cells_to_pixels(table->total_cols, table->total_rows, &width, &height);
	gtk_widget_get_preferred_size(GTK_WIDGET(table->window_label), &size, nullptr);

	gtk_label_set_text(table->window_label, text);
	gtk_widget_set_size_request(GTK_WIDGET(table->area), width + 1, height);
	gtk_widget_set_size_request(table->window, width + 1, height + size.height);

	g_free(text);
}

extern "C" void
abi_table_set_selected (AbiTable* abi_table, guint rows, guint cols)
{
	UT_return_if_fail (abi_table);

	abi_table->selected_rows = rows;
	abi_table->selected_cols = cols;

	abi_table_resize(abi_table);
}

extern "C" void
abi_table_get_selected (const AbiTable* abi_table, guint* rows, guint* cols)
{
	UT_return_if_fail (abi_table);

	if (rows)
		*rows = abi_table->selected_rows;

	if (cols)
		*cols = abi_table->selected_cols;
}

extern "C" void
abi_table_set_max_size (AbiTable* abi_table, guint rows, guint cols)
{
	UT_return_if_fail (abi_table);

	abi_table->total_rows = rows;
	abi_table->total_cols = cols;

	abi_table_resize(abi_table);
}


extern "C" void
abi_table_set_labels(AbiTable* abi_table, const gchar * szTable, const gchar * szCancel)
{
	if(abi_table->szTable)
		g_free(abi_table->szTable);
	abi_table->szTable = g_strdup(szTable);	
	if(abi_table->szCancel)
		g_free(abi_table->szCancel);
	abi_table->szCancel = g_strdup(szCancel);	
}

extern "C" void
abi_table_get_max_size (const AbiTable* abi_table, guint* rows, guint* cols)
{
	UT_return_if_fail (abi_table);

	if (rows)
		*rows = abi_table->total_rows;

	if (cols)
		*cols = abi_table->total_cols;
}

static gboolean
on_drawing_area_event (GtkWidget *area, cairo_t *cr, gpointer user_data)
{
	AbiTable* table = static_cast<AbiTable*>(user_data);

	if (!table) {
		return TRUE;
	}

	guint i;
	guint j;
	guint selected_rows = table->selected_rows;
	guint selected_cols = table->selected_cols;
	guint x;
	guint y;

	(void)area;
	for (i = 0; i < table->total_rows; ++i) {
		for (j = 0; j < table->total_cols; ++j) {
			cells_to_pixels(j, i, &x, &y);
			if (i < selected_rows && j < selected_cols) {
				cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
			} else {
				cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
			}
			cairo_rectangle(cr, x + 1, y + 1, cell_width - 1, cell_height - 1);
			cairo_fill(cr);

			cairo_set_source_rgb(cr, 0.55, 0.55, 0.55);
			cairo_set_line_width(cr, 1.0);
			cairo_rectangle(cr, x + 0.5, y + 0.5, cell_width - 1, cell_height - 1);
			cairo_stroke(cr);
		}
	}

	return TRUE;
}

static inline guint
my_max(guint a, guint b)
{
	return a < b ? b : a;
}


static void
restart_widget (AbiTable *table)
{
	table->selected_cols = init_cols;
	table->selected_rows = init_rows;
	table->total_cols = my_max(init_cols + 1, 5);
	table->total_rows = my_max(init_rows + 1, 6);
	gtk_popover_popdown(GTK_POPOVER(table->window));
}

/*
 * Fires signal "selected", and reset and hide the widget
 */
static void
emit_selected (AbiTable *table)
{
	gtk_popover_popdown(GTK_POPOVER(table->window));

	while (g_main_context_pending(nullptr)) {
		g_main_context_iteration(nullptr, false);
	}

	if (table->selected_rows > 0 && table->selected_cols > 0)
		g_signal_emit (G_OBJECT (table),
			       abi_table_signals [SELECTED], 0,
			       table->selected_rows, table->selected_cols);

	restart_widget(table);
}

static void
on_motion_gtk4 (GtkEventControllerMotion *, double x, double y, gpointer user_data)
{
	AbiTable* table = static_cast<AbiTable*>(user_data);
	guint selected_cols;
	guint selected_rows;

	if (x < 0.0 || y < 0.0)
		return;

	pixels_to_cells(static_cast<guint>(x), static_cast<guint>(y), &selected_cols, &selected_rows);
	if ((selected_cols != table->selected_cols) || (selected_rows != table->selected_rows))
	{
		table->selected_cols = selected_cols;
		table->selected_rows = selected_rows;
		if (table->selected_rows <= 0 || table->selected_cols <= 0)
			table->selected_rows = table->selected_cols = 0;
		table->total_rows = my_max(table->selected_rows + 1, 3);
		table->total_cols = my_max(table->selected_cols + 1, 3);
		abi_table_resize(table);
		gtk_widget_queue_draw(GTK_WIDGET(table->area));
	}
}

static void
on_leave_gtk4 (GtkEventControllerMotion *, gpointer user_data)
{
	AbiTable* table = static_cast<AbiTable*>(user_data);
	table->selected_rows = 0;
	table->selected_cols = 0;
	table->total_rows = my_max(table->selected_rows + 1, 3);
	table->total_cols = my_max(table->selected_cols + 1, 3);
	abi_table_resize(table);
	gtk_widget_queue_draw(GTK_WIDGET(table->area));
}

static void
on_released_gtk4 (GtkGestureClick *, int, double, double, gpointer user_data)
{
	emit_selected(static_cast<AbiTable*>(user_data));
}

static gboolean
on_key_gtk4 (GtkEventControllerKey *, guint keyval, guint, GdkModifierType, gpointer user_data)
{
	AbiTable* table = static_cast<AbiTable*>(user_data);
	gboolean grew = FALSE;

	switch (keyval)
	{
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		if (table->selected_rows > 0)
			--table->selected_rows;
		break;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		grew = TRUE;
		++table->selected_rows;
		break;
	case GDK_KEY_Left:
	case GDK_KEY_KP_Left:
		if (table->selected_cols > 0)
			--table->selected_cols;
		break;
	case GDK_KEY_Right:
	case GDK_KEY_KP_Right:
		grew = TRUE;
		++table->selected_cols;
		break;
	case GDK_KEY_Escape:
		restart_widget(table);
		return TRUE;
	case GDK_KEY_KP_Space:
	case GDK_KEY_KP_Enter:
	case GDK_KEY_space:
	case GDK_KEY_3270_Enter:
	case GDK_KEY_ISO_Enter:
	case GDK_KEY_Return:
		emit_selected(table);
		return TRUE;
	}

	if (table->selected_rows == 0 || table->selected_cols == 0)
		table->selected_rows = table->selected_cols = (grew ? 1 : 0);

	table->total_rows = my_max(table->selected_rows + 1, 3);
	table->total_cols = my_max(table->selected_cols + 1, 3);
	abi_table_resize(table);
	gtk_widget_queue_draw(GTK_WIDGET(table->area));
	return TRUE;
}

static void
on_pressed_gtk4 (GtkButton *, gpointer user_data)
{
	AbiTable* table = static_cast<AbiTable*>(user_data);
	gtk_popover_popup(GTK_POPOVER(table->window));
}

void abi_table_set_icon(AbiTable* abi_table,GtkWidget * gtkImageIcon)
{
	if(!GTK_IS_IMAGE(G_OBJECT(gtkImageIcon)))
	   return;
	g_object_unref (G_OBJECT (abi_table->icon));
	abi_table->icon = gtkImageIcon;
}

/* ------------------- and now the GObject part ---------------------- */

static void
abi_table_size_allocate (GtkWidget *widget, int width, int height, int baseline)
{
	AbiTable *self = ABITABLE_WIDGET(widget);
	abi_table_parent_class->size_allocate(widget, width, height, baseline);
	if (self->window && GTK_IS_POPOVER(self->window))
		gtk_popover_present(GTK_POPOVER(self->window));
}

static void
abi_table_dispose (GObject *instance)
{
	AbiTable* self = ABITABLE_WIDGET(instance);

	if (self->window) {
		g_clear_pointer(&self->window, gtk_widget_unparent);
	}

	if(self->szTable) {
		g_free(self->szTable);
		self->szTable = nullptr;
	}
	if(self->szCancel) {
		g_free(self->szCancel);
		self->szCancel = nullptr;
	}


	G_OBJECT_CLASS (abi_table_parent_class)->dispose (instance);
}

static void
abi_table_class_init (AbiTableClass *klass, gpointer)
{
	GtkWidgetClass *object_class = reinterpret_cast<GtkWidgetClass*>(klass);

	G_OBJECT_CLASS(object_class)->dispose = abi_table_dispose;
	object_class->size_allocate = abi_table_size_allocate;

	abi_table_parent_class = static_cast<GtkWidgetClass *>(g_type_class_peek (GTK_TYPE_BUTTON));
	abi_table_signals [SELECTED] =
		g_signal_new ("selected",
			      G_OBJECT_CLASS_TYPE (object_class),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (AbiTableClass, selected),
			      nullptr, nullptr,
			      g_cclosure_user_marshal_VOID__UINT_UINT,
			      G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
}

static void
abi_table_init (AbiTable* table, gpointer)
{
	char* text = g_strdup_printf("%d x %d ", init_rows, init_cols);


	table->button_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

	table->window_vbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
	table->area = GTK_DRAWING_AREA(gtk_drawing_area_new());
	table->handlers = nullptr;
	table->window_label = GTK_LABEL(gtk_label_new(text));
	g_free(text);
	table->szTable = nullptr;
	table->szCancel = nullptr;
	table->pos_x = 0;
	table->pos_y = 0;
	table->selected_rows = init_rows;
	table->selected_cols = init_cols;
	table->total_rows = my_max(init_rows + 1, 5);
	table->total_cols = my_max(init_cols + 1, 6);

	table->window = gtk_popover_new();
	gtk_widget_set_parent(table->window, GTK_WIDGET(table));
	gtk_popover_set_child(GTK_POPOVER(table->window), GTK_WIDGET(table->window_vbox));
	gtk_widget_set_vexpand(GTK_WIDGET(table->area), TRUE);
	gtk_box_append(table->window_vbox, GTK_WIDGET(table->area));
	gtk_box_append(table->window_vbox, GTK_WIDGET(table->window_label));
	gtk_drawing_area_set_draw_func(table->area,
		+[](GtkDrawingArea * area, cairo_t * cr, int, int, gpointer user_data) {
			on_drawing_area_event(GTK_WIDGET(area), cr, user_data);
		}, table, nullptr);
	GtkEventController * motion = gtk_event_controller_motion_new();
	g_signal_connect(motion, "motion", G_CALLBACK(on_motion_gtk4), table);
	g_signal_connect(motion, "leave", G_CALLBACK(on_leave_gtk4), table);
	gtk_widget_add_controller(GTK_WIDGET(table->area), motion);
	GtkGesture * click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 0);
	g_signal_connect(click, "released", G_CALLBACK(on_released_gtk4), table);
	gtk_widget_add_controller(GTK_WIDGET(table->area), GTK_EVENT_CONTROLLER(click));
	GtkEventController * key = gtk_event_controller_key_new();
	g_signal_connect(key, "key-pressed", G_CALLBACK(on_key_gtk4), table);
	gtk_widget_add_controller(table->window, key);
	table->icon = gtk_image_new_from_icon_name("tb_insert_table");
	gtk_image_set_pixel_size(GTK_IMAGE(table->icon), 24);
	gtk_box_append(GTK_BOX(table->button_box), table->icon);
	gtk_button_set_child(GTK_BUTTON(table), table->button_box);
	g_signal_connect(G_OBJECT(table), "clicked", G_CALLBACK(on_pressed_gtk4), table);
	abi_table_resize(table);
}


 GType
abi_table_get_type (void)
{
	static GType type = 0;

	if (!type)
	{
		static const GTypeInfo info =
			{
				sizeof (AbiTableClass),
				nullptr,		/* base_init */
				nullptr,		/* base_finalize */
				reinterpret_cast<GClassInitFunc>(abi_table_class_init),
				nullptr,		/* class_finalize */
				nullptr,		/* class_data */
				sizeof (AbiTable),
				0,		/* n_preallocs */
				reinterpret_cast<GInstanceInitFunc>(abi_table_init),
				nullptr
			};

		type = g_type_register_static (GTK_TYPE_BUTTON, "AbiTable", &info, static_cast<GTypeFlags>(0));
	}

	return type;
}

 GtkWidget*
abi_table_new (void)
{
	UT_DEBUGMSG(("COnstructing ABITABLE widget \n"));
	return GTK_WIDGET (g_object_new (abi_table_get_type (), nullptr));
}

