/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource Program Utilities
 * Copyright (C) 1998-2000 AbiSource, Inc.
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

/*
 * Port to Maemo Development Platform 
 * Author: INdT - Renato Araujo <renato.filho@indt.org.br>
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#include <string>

#include <glib.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>

#include <gdk/gdkkeysyms.h>
#ifdef HAVE_GOFFICE
#include <goffice/gtk/goffice-gtk.h>
#endif

#include "ut_debugmsg.h"
#include "ut_assert.h"
#include "ut_string.h"
#include "ut_std_string.h"
#include "xav_View.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"
#include "xap_App.h"
#include "xap_UnixDialogHelper.h"
#include "xap_GtkComboBoxHelpers.h"
#include "xap_Dialog.h"
#include "xap_Strings.h"

/*****************************************************************/
/*****************************************************************/

#if GTK_CHECK_VERSION(4, 0, 0)
static void focus_in_cb(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_Frame * pFrame = static_cast<XAP_Frame *>(g_object_get_data(G_OBJECT(widget), "frame"));
	if (pFrame && pFrame->getCurrentView())
		pFrame->getCurrentView()->focusChange(AV_FOCUS_NEARBY);
}

static void focus_out_cb(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_Frame * pFrame = static_cast<XAP_Frame *>(g_object_get_data(G_OBJECT(widget), "frame"));
	if (!pFrame)
		return;
	AV_View * pView = pFrame->getCurrentView();
	if (pView)
		pView->focusChange(AV_FOCUS_NONE);
}

static void focus_out_modeless_widget(GtkWidget * widget)
{
	XAP_App * pApp = static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
	if (!pApp)
		return;
	XAP_Frame * pFrame = pApp->getLastFocussedFrame();
	if (!pFrame) {
		UT_uint32 nframes = pApp->getFrameCount();
		if (nframes > 0 && nframes < 10)
			pFrame = pApp->getFrame(0);
		else
			return;
	}
	if (!pFrame)
		return;
	AV_View * pView = pFrame->getCurrentView();
	UT_ASSERT_HARMLESS(pView);
	if (pView)
		pView->focusChange(AV_FOCUS_NONE);
}

static void focus_out_modeless_cb(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	focus_out_modeless_widget(gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl)));
}

static void focus_in_modeless_cb(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_App * pApp = static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
	if (!pApp)
		return;
	XAP_Frame * pFrame = pApp->getLastFocussedFrame();
	if (!pFrame) {
		UT_uint32 nframes = pApp->getFrameCount();
		if (nframes > 0 && nframes < 10)
			pFrame = pApp->getFrame(0);
		else
			return;
	}
	if (!pFrame)
		return;
	AV_View * pView = pFrame->getCurrentView();
	if (pView)
		pView->focusChange(AV_FOCUS_MODELESS);
}

static void focus_in_modeless_other_cb(GtkEventControllerFocus * ctrl, gpointer user_data)
{
	auto * other_function = static_cast<std::function<gboolean(int)> *>(user_data);
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_App * pApp = static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
	if (!pApp)
		return;
	XAP_Frame * pFrame = pApp->getLastFocussedFrame();
	if (!pFrame) {
		UT_uint32 nframes = pApp->getFrameCount();
		if (nframes > 0 && nframes < 10)
			pFrame = pApp->getFrame(0);
		else
			return;
	}
	if (!pFrame)
		return;
	AV_View * pView = pFrame->getCurrentView();
	if (pView) {
		pView->focusChange(AV_FOCUS_MODELESS);
		if (other_function)
			(*other_function)(0);
	}
}
#else
static gboolean focus_in_event(GtkWidget *widget,GdkEvent */*event*/,gpointer /*user_data*/)
{
      XAP_Frame *pFrame=static_cast<XAP_Frame *>(g_object_get_data(G_OBJECT(widget), "frame"));
	  if (pFrame && pFrame->getCurrentView())
		  pFrame->getCurrentView()->focusChange(AV_FOCUS_NEARBY);
      return FALSE;
}

static gboolean destroy_event(GtkWidget * /*widget*/ ,GdkEvent */*event*/,gpointer /*user_data*/)
{
      return FALSE;
}

static gboolean focus_out_event(GtkWidget *widget,GdkEvent */*event*/,gpointer /*user_data*/)
{
      XAP_Frame *pFrame=static_cast<XAP_Frame *>(g_object_get_data(G_OBJECT(widget), "frame"));
      if(pFrame == nullptr) return FALSE;
      AV_View * pView = pFrame->getCurrentView();
      if(pView!= nullptr)
      {
	     pView->focusChange(AV_FOCUS_NONE);
      }
      return FALSE;
}

static gboolean focus_out_event_Modeless(GtkWidget *widget,GdkEvent */*event*/,gpointer /*user_data*/)
{
      XAP_App *pApp = static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
      XAP_Frame *pFrame = pApp->getLastFocussedFrame();
      if(pFrame ==static_cast<XAP_Frame *>(nullptr)) {
          UT_uint32 nframes =  pApp->getFrameCount();
          if(nframes > 0 && nframes < 10) {
              pFrame = pApp->getFrame(0);
          } else {
              return FALSE;
          }
      }
      if(pFrame == static_cast<XAP_Frame *>(nullptr)) return FALSE;
      AV_View * pView = pFrame->getCurrentView();
      UT_ASSERT_HARMLESS(pView);
      if(pView!= nullptr)
      {
	     pView->focusChange(AV_FOCUS_NONE);
      }
      return FALSE;
}


static gboolean focus_in_event_Modeless(GtkWidget *widget,GdkEvent */*event*/,gpointer /*user_data*/)
{
      XAP_App *pApp=static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
      XAP_Frame *pFrame= pApp->getLastFocussedFrame();
      if(pFrame ==static_cast<XAP_Frame *>(nullptr))
      {
             UT_uint32 nframes =  pApp->getFrameCount();
             if(nframes > 0 && nframes < 10)
	     {     
	            pFrame = pApp->getFrame(0);
	     }
             else
	     {
	            return FALSE;
	      }
      }
      if(pFrame == static_cast<XAP_Frame *>(nullptr)) return FALSE;
      AV_View * pView = pFrame->getCurrentView();
      if(pView!= nullptr)
      {
            pView->focusChange(AV_FOCUS_MODELESS);
      }
      return FALSE;
}


static gboolean focus_in_event_ModelessOther(GtkWidget *widget,GdkEvent */*event*/,
                                             std::function<gboolean(int)> *other_function)
{
      XAP_App *pApp = static_cast<XAP_App *>(g_object_get_data(G_OBJECT(widget), "pApp"));
      XAP_Frame *pFrame = pApp->getLastFocussedFrame();
      if (pFrame == nullptr) {
          UT_uint32 nframes =  pApp->getFrameCount();
          if (nframes > 0 && nframes < 10) {
              pFrame = pApp->getFrame(0);
          } else {
              return FALSE;
	      }
      }
      if (pFrame == nullptr) {
          return FALSE;
      }
      AV_View * pView = pFrame->getCurrentView();
      if(pView!= nullptr) {
            pView->focusChange(AV_FOCUS_MODELESS);
            (*other_function)(0);
      }
      return FALSE;
}
#endif

/*****************************************************************/

#if GTK_CHECK_VERSION(4, 0, 0)
static void abi_gtk_localize_stock_button(GtkWidget * button)
{
	if (!button || !GTK_IS_BUTTON(button))
		return;
	const char * lbl = gtk_button_get_label(GTK_BUTTON(button));
	if (!lbl || !*lbl)
		return;
	const XAP_App * pApp = XAP_App::getApp();
	if (!pApp)
		return;
	const XAP_StringSet * pSS = pApp->getStringSet();
	if (!pSS)
		return;

	struct StockLabelMap {
		const char * stockLabel;
		XAP_String_Id id;
	};
	static const StockLabelMap kMap[] = {
		{ "_Cancel", XAP_STRING_ID_DLG_Cancel },
		{ "_OK",     XAP_STRING_ID_DLG_OK },
		{ "_Close",  XAP_STRING_ID_DLG_Close },
		{ "_Apply",  XAP_STRING_ID_DLG_Apply },
		{ "_Open",   XAP_STRING_ID_DLG_Open },
		{ "_Save",   XAP_STRING_ID_DLG_Save },
		{ "_Delete", XAP_STRING_ID_DLG_Delete },
		{ "_Yes",    XAP_STRING_ID_DLG_MB_Yes },
		{ "_No",     XAP_STRING_ID_DLG_MB_No },
		{ "_Help",   XAP_STRING_ID_DLG_HelpButton },
	};
	for (const auto & entry : kMap)
	{
		if (g_strcmp0(lbl, entry.stockLabel) == 0)
		{
			std::string localized;
			if (pSS->getValueUTF8(entry.id, localized) && !localized.empty())
			{
				gtk_button_set_use_underline(GTK_BUTTON(button), TRUE);
				gtk_button_set_label(GTK_BUTTON(button), convertMnemonics(localized).c_str());
			}
			return;
		}
	}
}

static void abi_gtk_wire_window_subtree(GtkWidget * win, GtkWidget * node)
{
	if (!node)
		return;
	if (GTK_IS_BUTTON(node))
		abi_gtk_localize_stock_button(node);
	const char * wname = gtk_widget_get_name(node);
	if (wname)
	{
		if (g_strcmp0(wname, "abi-content-area") == 0)
			g_object_set_data(G_OBJECT(win), "abi-content-area", node);
		else if (g_strcmp0(wname, "abi-action-area") == 0)
			g_object_set_data(G_OBJECT(win), "abi-action-area", node);
		else if (GTK_IS_BUTTON(node) &&
		         (g_str_has_prefix(wname, "abi-resp:") || g_str_has_prefix(wname, "abi-resp-default:")))
		{
			const bool isDefault = g_str_has_prefix(wname, "abi-resp-default:");
			const char * idStr = wname + (isDefault ? 17 : 9);
			const gint resp = static_cast<gint>(g_ascii_strtoll(idStr, nullptr, 10));
			g_object_set_data(G_OBJECT(node), "abi-dialog", win);
			g_object_set_data(G_OBJECT(node), "abi-response-id", GINT_TO_POINTER(resp));
			auto on_clicked = +[](GtkButton * b, gpointer) {
				GtkWidget * dlg = GTK_WIDGET(g_object_get_data(G_OBJECT(b), "abi-dialog"));
				const gint r = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "abi-response-id"));
				abi_gtk_window_dialog_response(dlg, r);
			};
			g_signal_connect(node, "clicked", G_CALLBACK(on_clicked), nullptr);
			if (isDefault)
				gtk_window_set_default_widget(GTK_WINDOW(win), node);
		}
	}
	for (GtkWidget * child = gtk_widget_get_first_child(node);
	     child != nullptr;
	     child = gtk_widget_get_next_sibling(child))
	{
		abi_gtk_wire_window_subtree(win, child);
	}
}

static void abi_gtk_builder_wire_window_dialogs(GtkBuilder * builder)
{
	if (!builder)
		return;
	GSList * objects = gtk_builder_get_objects(builder);
	for (GSList * l = objects; l != nullptr; l = l->next)
	{
		if (GTK_IS_WINDOW(l->data))
		{
			GtkWidget * win = GTK_WIDGET(l->data);
			abi_gtk_wire_window_subtree(win, gtk_window_get_child(GTK_WINDOW(win)));
		}
	}
	g_slist_free(objects);
}
#endif

GtkBuilder * newDialogBuilder(const char * name)
{
    UT_ASSERT(name);
	abi_gtk_combo_text_register();
	std::string ui_path = static_cast<XAP_UnixApp*>(XAP_App::getApp())->getAbiSuiteAppUIDir() + "/" + name;

	// load the dialog from the UI file
	GtkBuilder* builder = gtk_builder_new_from_file(ui_path.c_str());
#if GTK_CHECK_VERSION(4, 0, 0)
	abi_gtk_builder_wire_window_dialogs(builder);
#endif
	return builder;
}

GtkBuilder* newDialogBuilderFromResource(const char* name)
{
    UT_ASSERT(name);
	abi_gtk_combo_text_register();
	std::string ui_path = std::string("/com/abisource/AbiWord/") + name;

	// load the dialog from the UI file
	GtkBuilder* builder = gtk_builder_new_from_resource(ui_path.c_str());
#if GTK_CHECK_VERSION(4, 0, 0)
	abi_gtk_builder_wire_window_dialogs(builder);
#endif
	return builder;
}

#if GTK_CHECK_VERSION(4, 0, 0)

static GtkStringList * abi_string_list_of(GtkWidget * list_view)
{
	GtkSelectionModel * selection = gtk_list_view_get_model(GTK_LIST_VIEW(list_view));
	if (!selection || !GTK_IS_SINGLE_SELECTION(selection))
		return nullptr;
	GListModel * model = gtk_single_selection_get_model(GTK_SINGLE_SELECTION(selection));
	if (!model || !GTK_IS_STRING_LIST(model))
		return nullptr;
	return GTK_STRING_LIST(model);
}

static void abi_string_list_setup(GtkSignalListItemFactory *, GtkListItem * item, gpointer)
{
	GtkWidget * label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_item_set_child(item, label);
}

static void abi_string_list_bind(GtkSignalListItemFactory *, GtkListItem * item, gpointer)
{
	GtkStringObject * text = GTK_STRING_OBJECT(gtk_list_item_get_item(item));
	GtkWidget * label = gtk_list_item_get_child(item);
	if (label && text)
		gtk_label_set_text(GTK_LABEL(label), gtk_string_object_get_string(text));
}

/* gtk_single_selection_new() consomme le GtkStringList (GTK 4.18).
 * gtk_list_view_set_factory() et gtk_list_view_set_model() non. */
static void abi_string_list_view_install(GtkListView * list)
{
	GtkStringList * strings = gtk_string_list_new(nullptr);
	GtkSingleSelection * selection = gtk_single_selection_new(G_LIST_MODEL(strings));
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);

	GtkListItemFactory * factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(abi_string_list_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(abi_string_list_bind), nullptr);
	gtk_list_view_set_factory(list, factory);
	gtk_list_view_set_model(list, GTK_SELECTION_MODEL(selection));
	g_object_unref(factory);
	g_object_unref(selection);
}

GtkWidget * abi_gtk_string_list_view_take(GtkWidget * tree_view)
{
	if (!tree_view)
		return nullptr;
	if (GTK_IS_LIST_VIEW(tree_view)) {
		if (gtk_list_view_get_model(GTK_LIST_VIEW(tree_view)))
			return tree_view;
		abi_string_list_view_install(GTK_LIST_VIEW(tree_view));
		return tree_view;
	}

	GtkWidget * list = gtk_list_view_new(nullptr, nullptr);
	gtk_widget_set_hexpand(list, TRUE);
	gtk_widget_set_vexpand(list, TRUE);
	gtk_widget_set_visible(list, TRUE);
	abi_string_list_view_install(GTK_LIST_VIEW(list));

	GtkWidget * parent = gtk_widget_get_parent(tree_view);
	if (GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), list);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget * previous = gtk_widget_get_prev_sibling(tree_view);
		gtk_box_remove(GTK_BOX(parent), tree_view);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), list, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), list);
	}
	return list;
}

GtkSelectionModel * abi_gtk_string_list_view_selection(GtkWidget * list_view)
{
	if (!list_view || !GTK_IS_LIST_VIEW(list_view))
		return nullptr;
	return gtk_list_view_get_model(GTK_LIST_VIEW(list_view));
}

void abi_gtk_string_list_view_clear(GtkWidget * list_view)
{
	GtkStringList * strings = list_view ? abi_string_list_of(list_view) : nullptr;
	if (!strings)
		return;
	guint count = g_list_model_get_n_items(G_LIST_MODEL(strings));
	if (count)
		gtk_string_list_splice(strings, 0, count, nullptr);
}

void abi_gtk_string_list_view_append(GtkWidget * list_view, const char * text)
{
	GtkStringList * strings = list_view ? abi_string_list_of(list_view) : nullptr;
	if (strings)
		gtk_string_list_append(strings, text ? text : "");
}

guint abi_gtk_string_list_view_get_n_items(GtkWidget * list_view)
{
	GtkStringList * strings = list_view ? abi_string_list_of(list_view) : nullptr;
	return strings ? g_list_model_get_n_items(G_LIST_MODEL(strings)) : 0;
}

const char * abi_gtk_string_list_view_get_text(GtkWidget * list_view, guint index)
{
	GtkStringList * strings = list_view ? abi_string_list_of(list_view) : nullptr;
	if (!strings || index >= g_list_model_get_n_items(G_LIST_MODEL(strings)))
		return nullptr;
	return gtk_string_list_get_string(strings, index);
}

gint abi_gtk_string_list_view_get_selected(GtkWidget * list_view)
{
	GtkSelectionModel * selection = abi_gtk_string_list_view_selection(list_view);
	if (!selection || !GTK_IS_SINGLE_SELECTION(selection))
		return -1;
	guint pos = gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(selection));
	if (pos == GTK_INVALID_LIST_POSITION)
		return -1;
	return static_cast<gint>(pos);
}

const char * abi_gtk_string_list_view_get_selected_text(GtkWidget * list_view)
{
	gint index = abi_gtk_string_list_view_get_selected(list_view);
	if (index < 0)
		return nullptr;
	return abi_gtk_string_list_view_get_text(list_view, static_cast<guint>(index));
}

void abi_gtk_string_list_view_select(GtkWidget * list_view, gint index)
{
	GtkSelectionModel * selection = abi_gtk_string_list_view_selection(list_view);
	if (!selection || !GTK_IS_SINGLE_SELECTION(selection))
		return;
	if (index < 0) {
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(selection), GTK_INVALID_LIST_POSITION);
		return;
	}
	guint pos = static_cast<guint>(index);
	gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(selection), pos);
	gtk_list_view_scroll_to(GTK_LIST_VIEW(list_view), pos, GTK_LIST_SCROLL_FOCUS, nullptr);
}

/* 40 couleurs standard de GOffice (8 colonnes), canal alpha retiré. */
static const guint s_abi_palette[] = {
	0x000000, 0x993300, 0x333300, 0x003300, 0x003366, 0x000080, 0x333399, 0x333333,
	0x800000, 0xff6600, 0x808000, 0x008000, 0x008080, 0x0000ff, 0x666699, 0x808080,
	0xff0000, 0xff9900, 0x99cc00, 0x339966, 0x33cccc, 0x3366ff, 0x800080, 0x969696,
	0xff00ff, 0xffcc00, 0xffff00, 0x00ff00, 0x00ffff, 0x00ccff, 0x993366, 0xc0c0c0,
	0xff99cc, 0xffcc99, 0xffff99, 0xccffcc, 0xccffff, 0x99ccff, 0xcc99ff, 0xffffff
};

static const guint s_abi_palette_columns = 8;

struct AbiColorPalette
{
	GtkBox parent;
	GdkRGBA color;
	GtkWidget *grid;
	GtkWidget *preview;
};

struct AbiColorPaletteClass
{
	GtkBoxClass parent_class;
};

static guint s_palette_color_activated = 0;

static void abi_color_palette_init(AbiColorPalette * self);
static void abi_color_palette_class_init(AbiColorPaletteClass * klass);

G_DEFINE_TYPE(AbiColorPalette, abi_color_palette, GTK_TYPE_BOX)

static AbiColorPalette * abi_color_palette_cast(GtkWidget * widget)
{
	if (!widget || !G_TYPE_CHECK_INSTANCE_TYPE(widget, abi_color_palette_get_type()))
		return nullptr;
	return reinterpret_cast<AbiColorPalette *>(widget);
}

static guint abi_color_palette_rgb_of(const GdkRGBA * rgba)
{
	if (!rgba)
		return 0;
	return (static_cast<guint>(rgba->red * 255.0 + 0.5) << 16)
		| (static_cast<guint>(rgba->green * 255.0 + 0.5) << 8)
		| static_cast<guint>(rgba->blue * 255.0 + 0.5);
}

static void abi_color_palette_redraw(AbiColorPalette * self)
{
	if (!self)
		return;
	if (self->preview)
		gtk_widget_queue_draw(self->preview);
	if (!self->grid)
		return;
	for (GtkWidget * child = gtk_widget_get_first_child(self->grid);
	     child != nullptr;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget * swatch = GTK_IS_BUTTON(child) ? gtk_button_get_child(GTK_BUTTON(child)) : nullptr;
		if (swatch)
			gtk_widget_queue_draw(swatch);
	}
}

static void abi_color_palette_apply(AbiColorPalette * self, const GdkRGBA * rgba, gboolean notify)
{
	if (!self || !rgba)
		return;
	self->color = *rgba;
	abi_color_palette_redraw(self);
	if (notify && s_palette_color_activated)
		g_signal_emit(self, s_palette_color_activated, 0, &self->color);
}

static void abi_palette_paint_swatch(GtkDrawingArea * area, cairo_t * cr, int width, int height, gpointer user_data)
{
	AbiColorPalette * self = static_cast<AbiColorPalette *>(user_data);
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(area), "abi-rgb"));
	cairo_set_source_rgb(cr,
		((rgb >> 16) & 0xff) / 255.0,
		((rgb >> 8) & 0xff) / 255.0,
		(rgb & 0xff) / 255.0);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_fill(cr);

	gboolean selected = self
		&& self->color.alpha > 0.5f
		&& abi_color_palette_rgb_of(&self->color) == rgb;
	if (selected) {
		cairo_set_source_rgb(cr, 0.10, 0.45, 0.95);
		cairo_set_line_width(cr, 3.0);
	} else {
		cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
		cairo_set_line_width(cr, 1.0);
	}
	cairo_rectangle(cr, 1.5, 1.5, width - 3.0, height - 3.0);
	cairo_stroke(cr);
}

static void abi_palette_paint_current(GtkDrawingArea *, cairo_t * cr, int width, int height, gpointer user_data)
{
	AbiColorPalette * self = static_cast<AbiColorPalette *>(user_data);
	if (!self)
		return;
	if (self->color.alpha <= 0.5f) {
		cairo_set_source_rgb(cr, 0.92, 0.92, 0.92);
		cairo_rectangle(cr, 0, 0, width, height);
		cairo_fill(cr);
		cairo_set_source_rgb(cr, 0.55, 0.55, 0.55);
		cairo_set_line_width(cr, 1.0);
		cairo_move_to(cr, 1, height - 1);
		cairo_line_to(cr, width - 1, 1);
		cairo_stroke(cr);
		return;
	}
	cairo_set_source_rgb(cr, self->color.red, self->color.green, self->color.blue);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
	cairo_set_line_width(cr, 1.0);
	cairo_rectangle(cr, 0.5, 0.5, width - 1.0, height - 1.0);
	cairo_stroke(cr);
}

static void abi_palette_swatch_clicked(GtkButton * button, gpointer data)
{
	AbiColorPalette * self = static_cast<AbiColorPalette *>(data);
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button), "abi-rgb"));
	GdkRGBA rgba = {
		static_cast<float>(((rgb >> 16) & 0xff) / 255.0),
		static_cast<float>(((rgb >> 8) & 0xff) / 255.0),
		static_cast<float>((rgb & 0xff) / 255.0),
		1.0f
	};
	abi_color_palette_apply(self, &rgba, TRUE);
}

struct AbiPalettePick
{
	AbiColorPalette * palette;
	GtkColorDialog * dialog;
};

static void abi_palette_pick_gone(gpointer data, GObject * /*gone*/)
{
	static_cast<AbiPalettePick *>(data)->palette = nullptr;
}

static void abi_palette_custom_done(GObject * source, GAsyncResult * result, gpointer data)
{
	AbiPalettePick * pick = static_cast<AbiPalettePick *>(data);
	GdkRGBA * chosen = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(source), result, nullptr);
	if (chosen && pick->palette) {
		GdkRGBA color = {
			static_cast<float>(chosen->red),
			static_cast<float>(chosen->green),
			static_cast<float>(chosen->blue),
			1.0f
		};
		abi_color_palette_apply(pick->palette, &color, TRUE);
	}
	if (chosen)
		gdk_rgba_free(chosen);
	if (pick->palette)
		g_object_weak_unref(G_OBJECT(pick->palette), abi_palette_pick_gone, pick);
	g_object_unref(pick->dialog);
	g_free(pick);
}

static void abi_palette_custom_clicked(GtkButton * button, gpointer data)
{
	AbiColorPalette * self = static_cast<AbiColorPalette *>(data);
	if (!self)
		return;
	GtkColorDialog * dialog = gtk_color_dialog_new();
	gtk_color_dialog_set_modal(dialog, TRUE);
	gtk_color_dialog_set_with_alpha(dialog, FALSE);
	const char * title = gtk_button_get_label(button);
	if (title && *title)
		gtk_color_dialog_set_title(dialog, title);
	GdkRGBA rgba = {
		static_cast<float>(self->color.red),
		static_cast<float>(self->color.green),
		static_cast<float>(self->color.blue),
		1.0f
	};
	GtkWidget * root = GTK_WIDGET(gtk_widget_get_root(GTK_WIDGET(self)));
	GtkWindow * parent = (root && GTK_IS_WINDOW(root)) ? GTK_WINDOW(root) : nullptr;
	AbiPalettePick * pick = g_new0(AbiPalettePick, 1);
	pick->palette = self;
	pick->dialog = dialog;
	g_object_weak_ref(G_OBJECT(self), abi_palette_pick_gone, pick);
	gtk_color_dialog_choose_rgba(dialog, parent, &rgba, nullptr, abi_palette_custom_done, pick);
}

static GtkWidget * abi_color_palette_swatch(AbiColorPalette * self, guint rgb)
{
	GtkWidget * swatch = gtk_drawing_area_new();
	g_object_set_data(G_OBJECT(swatch), "abi-rgb", GUINT_TO_POINTER(rgb));
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(swatch), abi_palette_paint_swatch, self, nullptr);
	gtk_widget_set_hexpand(swatch, TRUE);
	gtk_widget_set_vexpand(swatch, TRUE);

	GtkWidget * button = gtk_button_new();
	gtk_widget_add_css_class(button, "flat");
	gtk_widget_set_hexpand(button, TRUE);
	gtk_widget_set_vexpand(button, TRUE);
	gtk_widget_set_size_request(button, 36, 28);
	gtk_button_set_child(GTK_BUTTON(button), swatch);
	g_object_set_data(G_OBJECT(button), "abi-rgb", GUINT_TO_POINTER(rgb));
	g_signal_connect(button, "clicked", G_CALLBACK(abi_palette_swatch_clicked), self);
	return button;
}

static void abi_color_palette_class_init(AbiColorPaletteClass * klass)
{
	s_palette_color_activated = g_signal_new("color-activated",
		G_TYPE_FROM_CLASS(klass),
		G_SIGNAL_RUN_FIRST,
		0, nullptr, nullptr, nullptr,
		G_TYPE_NONE, 1, G_TYPE_POINTER);
}

static void abi_color_palette_init(AbiColorPalette * self)
{
	self->color.red = 0.f;
	self->color.green = 0.f;
	self->color.blue = 0.f;
	self->color.alpha = 1.f;
	self->grid = nullptr;
	self->preview = nullptr;

	gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_VERTICAL);
	gtk_box_set_spacing(GTK_BOX(self), 8);
	gtk_widget_set_halign(GTK_WIDGET(self), GTK_ALIGN_FILL);
	gtk_widget_set_valign(GTK_WIDGET(self), GTK_ALIGN_FILL);
	gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
	gtk_widget_set_vexpand(GTK_WIDGET(self), TRUE);
	gtk_widget_set_visible(GTK_WIDGET(self), TRUE);

	self->grid = gtk_grid_new();
	gtk_widget_set_hexpand(self->grid, TRUE);
	gtk_widget_set_vexpand(self->grid, TRUE);
	gtk_widget_set_size_request(self->grid, 320, 180);
	gtk_grid_set_row_spacing(GTK_GRID(self->grid), 4);
	gtk_grid_set_column_spacing(GTK_GRID(self->grid), 4);
	gtk_grid_set_row_homogeneous(GTK_GRID(self->grid), TRUE);
	gtk_grid_set_column_homogeneous(GTK_GRID(self->grid), TRUE);
	for (guint i = 0; i < G_N_ELEMENTS(s_abi_palette); ++i)
		gtk_grid_attach(GTK_GRID(self->grid),
			abi_color_palette_swatch(self, s_abi_palette[i]),
			static_cast<int>(i % s_abi_palette_columns),
			static_cast<int>(i / s_abi_palette_columns),
			1, 1);
	gtk_box_append(GTK_BOX(self), self->grid);

	self->preview = gtk_drawing_area_new();
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(self->preview), abi_palette_paint_current, self, nullptr);
	gtk_widget_set_size_request(self->preview, 36, 28);
	gtk_widget_set_valign(self->preview, GTK_ALIGN_CENTER);

	std::string custom;
	const char * custom_label = "Color";
	XAP_App * app = XAP_App::getApp();
	const XAP_StringSet * pSS = app ? app->getStringSet() : nullptr;
	if (pSS) {
		pSS->getValueUTF8(XAP_STRING_ID_DLG_UP_Color, custom);
		if (!custom.empty())
			custom_label = custom.c_str();
	}
	GtkWidget * custom_button = gtk_button_new_with_label(custom_label);
	gtk_widget_set_hexpand(custom_button, TRUE);
	g_signal_connect(custom_button, "clicked", G_CALLBACK(abi_palette_custom_clicked), self);

	GtkWidget * row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_hexpand(row, TRUE);
	gtk_box_append(GTK_BOX(row), self->preview);
	gtk_box_append(GTK_BOX(row), custom_button);
	gtk_box_append(GTK_BOX(self), row);
}

static void abi_color_palette_copy_margins(GtkWidget * from, GtkWidget * to)
{
	if (!from || !to)
		return;
	gtk_widget_set_margin_top(to, gtk_widget_get_margin_top(from));
	gtk_widget_set_margin_bottom(to, gtk_widget_get_margin_bottom(from));
	gtk_widget_set_margin_start(to, gtk_widget_get_margin_start(from));
	gtk_widget_set_margin_end(to, gtk_widget_get_margin_end(from));
}

GtkWidget * abi_color_palette_new(void)
{
	return GTK_WIDGET(g_object_new(abi_color_palette_get_type(), nullptr));
}

GtkWidget * abi_color_palette_take(GtkWidget * chooser)
{
	if (!chooser)
		return nullptr;
	if (abi_color_palette_cast(chooser))
		return chooser;

	GtkWidget * palette = abi_color_palette_new();
	abi_color_palette_copy_margins(chooser, palette);

	GtkWidget * parent = gtk_widget_get_parent(chooser);
	if (GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), palette);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget * previous = gtk_widget_get_prev_sibling(chooser);
		gtk_box_remove(GTK_BOX(parent), chooser);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), palette, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), palette);
	} else
		UT_DEBUGMSG(("abi_color_palette_take: parent inattendu\n"));
	return palette;
}

void abi_color_palette_get_rgba(GtkWidget * palette, GdkRGBA * rgba)
{
	if (!rgba)
		return;
	AbiColorPalette * self = abi_color_palette_cast(palette);
	if (!self) {
		rgba->red = 0.f;
		rgba->green = 0.f;
		rgba->blue = 0.f;
		rgba->alpha = 1.f;
		return;
	}
	*rgba = self->color;
}

void abi_color_palette_set_rgba(GtkWidget * palette, const GdkRGBA * rgba)
{
	abi_color_palette_apply(abi_color_palette_cast(palette), rgba, FALSE);
}

#endif


/*****************************************************************/

void connectFocus(GtkWidget *widget,const XAP_Frame *frame)
{
      g_object_set_data(G_OBJECT(widget), "frame",
					  const_cast<void *>(static_cast<const void *>(frame)));
#if GTK_CHECK_VERSION(4, 0, 0)
      GtkEventController * ctrl = gtk_event_controller_focus_new();
      g_signal_connect(ctrl, "enter", G_CALLBACK(focus_in_cb), nullptr);
      g_signal_connect(ctrl, "leave", G_CALLBACK(focus_out_cb), nullptr);
      gtk_widget_add_controller(widget, ctrl);
#else
      g_signal_connect(G_OBJECT(widget), "focus_in_event",
					 G_CALLBACK(focus_in_event), nullptr);
      g_signal_connect(G_OBJECT(widget), "focus_out_event",
					 G_CALLBACK(focus_out_event), nullptr);
      g_signal_connect(G_OBJECT(widget), "destroy",
					 G_CALLBACK(destroy_event), nullptr);
#endif
}

void connectFocusModelessOther(GtkWidget *widget,const XAP_App * pApp,
                               std::function<gboolean(int)> *other_function)
{
      g_object_set_data(G_OBJECT(widget), "pApp",
					  const_cast<void *>(static_cast<const void *>(pApp)));
#if GTK_CHECK_VERSION(4, 0, 0)
      GtkEventController * ctrl = gtk_event_controller_focus_new();
      g_signal_connect(ctrl, "enter", G_CALLBACK(focus_in_modeless_other_cb),
                       (gpointer) other_function);
      g_signal_connect(ctrl, "leave", G_CALLBACK(focus_out_modeless_cb), nullptr);
      gtk_widget_add_controller(widget, ctrl);
      g_signal_connect(G_OBJECT(widget), "destroy",
                       G_CALLBACK(focus_out_modeless_widget), nullptr);
#else
      g_signal_connect(G_OBJECT(widget), "focus_in_event",
					 G_CALLBACK(focus_in_event_ModelessOther),
					 (gpointer) other_function); // leave as C-style cast
      g_signal_connect(G_OBJECT(widget), "focus_out_event",
					 G_CALLBACK(focus_out_event_Modeless), nullptr);
      g_signal_connect(G_OBJECT(widget), "destroy",
					 G_CALLBACK(focus_out_event_Modeless), nullptr);
#endif
}


void connectFocusModeless(GtkWidget *widget,const XAP_App * pApp)
{
      g_object_set_data(G_OBJECT(widget), "pApp",
					  const_cast<void *>(static_cast<const void *>(pApp)));
#if GTK_CHECK_VERSION(4, 0, 0)
      GtkEventController * ctrl = gtk_event_controller_focus_new();
      g_signal_connect(ctrl, "enter", G_CALLBACK(focus_in_modeless_cb), nullptr);
      g_signal_connect(ctrl, "leave", G_CALLBACK(focus_out_modeless_cb), nullptr);
      gtk_widget_add_controller(widget, ctrl);
#else
      g_signal_connect(G_OBJECT(widget), "focus_in_event",
					 G_CALLBACK(focus_in_event_Modeless), nullptr);
      g_signal_connect(G_OBJECT(widget), "focus_out_event",
					 G_CALLBACK(focus_out_event_Modeless), nullptr);
      g_signal_connect(G_OBJECT(widget), "destroy",
		       G_CALLBACK(destroy_event), nullptr);
#endif
}


bool isTransientWindow(GtkWindow *window,GtkWindow *parent)
{
  GtkWindow *transient;
  if(window)
	{
	  while((transient=gtk_window_get_transient_for(window)))
		{
		  window=transient;
		  if(window==parent)
			return true;
		}
	}
  return false;
}

/****************************************************************/
/****************************************************************/

// in ap_editmethods.cpp
extern bool helpLocalizeAndOpenURL(const char* pathBeforeLang, const char* pathAfterLang, const char *remoteURLbase);

static void sDoHelp ( XAP_Dialog * pDlg )
{
	// should always be valid, but just in case...
	if (!pDlg)
		return;

	// open the url
	if ( pDlg->getHelpUrl().size () > 0 )
    {
		helpLocalizeAndOpenURL ("help", pDlg->getHelpUrl().c_str(), nullptr );
    }
	else
    {
		// TODO: warn no help on this topic
		UT_DEBUGMSG(("NO HELP FOR THIS TOPIC!!\n"));
    }
}

#if GTK_CHECK_VERSION(4, 0, 0)
static gboolean dialog_keypress_cb(GtkEventControllerKey * ctrl,
                                   guint keyval,
                                   guint /*keycode*/,
                                   GdkModifierType /*state*/,
                                   XAP_Dialog * pDlg)
{
	if (keyval == GDK_KEY_F1 || keyval == GDK_KEY_Help)
	{
		sDoHelp(pDlg);
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape)
	{
		GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
		if (abi_gtk_is_window_dialog(w))
		{
			abi_gtk_window_dialog_response(w, GTK_RESPONSE_DELETE_EVENT);
			return TRUE;
		}
	}
	return FALSE;
}
#else
/*!
 * Catch F1 keypress over a dialog and open up the help file, if any
 */
static gint modal_keypress_cb ( GtkWidget * /*wid*/, GdkEventKey * event, 
								XAP_Dialog * pDlg )
{
	guint ev_keyval = 0;
	gdk_event_get_keyval((GdkEvent*)event, &ev_keyval);
	// propagate keypress up if not F1
	if (ev_keyval == GDK_KEY_F1 || ev_keyval == GDK_KEY_Help)
	{
		sDoHelp( pDlg ) ;

		// stop F1 propegation
		return TRUE ;
	}
	
	return FALSE ;		
}

/*!
 * Catch F1 keypress over a dialog and open up the help file, if any
 */
static gint nonmodal_keypress_cb ( GtkWidget * /*wid*/, GdkEventKey * event,
								   XAP_Dialog * pDlg )
{
	guint ev_keyval = 0;
	gdk_event_get_keyval((GdkEvent*)event, &ev_keyval);
	// propagate keypress up if not F1
	if (ev_keyval == GDK_KEY_F1 || ev_keyval == GDK_KEY_Help)
	{
		sDoHelp( pDlg ) ;
		return TRUE ;
	}

	return FALSE ;
}
#endif

static void help_button_cb (GObject * /*button*/, XAP_Dialog * pDlg)
{
    if (pDlg) {
        sDoHelp (pDlg);
    }
}

static void sAddHelpButton (GtkWidget * me, XAP_Dialog * pDlg)
{
  // prevent help button from being added twice
    gint has_button = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (me), "has-help-button"));

    if (has_button)
        return;

    if (pDlg && pDlg->getHelpUrl().size () > 0) {

        std::string s;
        const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
        pSS->getValueUTF8(XAP_STRING_ID_DLG_HelpButton, s);

        GtkWidget * button = abi_gtk_dialog_add_button(me,
                                                       convertMnemonics(s).c_str(),
                                                       GTK_RESPONSE_HELP);
        g_signal_connect (G_OBJECT (button), "clicked",
                          G_CALLBACK(help_button_cb), pDlg);
        g_object_set_data (G_OBJECT (me), "has-help-button", GINT_TO_POINTER (1));
    }
}

/*!
 * Centers a dialog, makes it transient, sets up the right window icon
 */
void centerDialog(GtkWidget * parent, GtkWidget * child, bool set_transient_for)
{
	UT_return_if_fail(parent);
	UT_return_if_fail(child);

#ifdef HAVE_GOFFICE
	if (GTK_IS_DIALOG(child))
	  go_dialog_guess_alternative_button_order(GTK_DIALOG(child));
#endif
	if (!GTK_IS_WINDOW(parent))
		parent = abi_gtk_widget_get_toplevel(parent);
	xxx_UT_DEBUGMSG(("center IS WIDGET_TOP_LEVL %d \n",(GTK_WIDGET_TOPLEVEL(parent))));
	xxx_UT_DEBUGMSG(("center IS WIDGET WINDOW %d \n",(GTK_IS_WINDOW(parent))));
	xxx_UT_DEBUGMSG(("center child IS WIDGET WINDOW %d \n",(GTK_IS_WINDOW(child))));
	if (set_transient_for && parent && GTK_IS_WINDOW(parent) && GTK_IS_WINDOW(child))
	  gtk_window_set_transient_for(GTK_WINDOW(child),
				       GTK_WINDOW(parent));

#if !GTK_CHECK_VERSION(4, 0, 0)
	if (parent && GTK_IS_WINDOW(parent) && GTK_IS_WINDOW(child))
	{
		GdkPixbuf * icon = gtk_window_get_icon(GTK_WINDOW(parent));
		if (nullptr != icon)
		{
			gtk_window_set_icon(GTK_WINDOW(child), icon);
		}
	}
#endif
}

void abiSetupModalDialog(GtkWidget * dialog, XAP_Frame *pFrame, XAP_Dialog * pDlg, gint defaultResponse)
{
	GtkWidget *popup = dialog;
	abi_gtk_dialog_set_default_response (popup, defaultResponse);
	gtk_window_set_modal (GTK_WINDOW(popup), TRUE);

	// To center the dialog, we need the frame of its parent.
	if (pFrame)
	{
		XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(pFrame->getFrameImpl());
		GtkWidget * parentWindow = pUnixFrameImpl->getTopLevelWindow();
		if (GTK_IS_WINDOW(parentWindow) != TRUE)
			parentWindow  = gtk_widget_get_parent(parentWindow);
		centerDialog (parentWindow, GTK_WIDGET(popup));
	}
	connectFocus (GTK_WIDGET(popup), pFrame);

	// connect F1 to the help subsystem
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkEventController * keyCtrl = gtk_event_controller_key_new();
	g_signal_connect(keyCtrl, "key-pressed", G_CALLBACK(dialog_keypress_cb), pDlg);
	gtk_widget_add_controller(popup, keyCtrl);
#else
	g_signal_connect (G_OBJECT(popup), "key-press-event",
					  G_CALLBACK(modal_keypress_cb), pDlg);
#endif

	// set the default response
	sAddHelpButton (popup, pDlg);

	// show the window
	gtk_widget_set_visible(GTK_WIDGET (popup), TRUE);
}

gint abiRunModalDialog(GtkWidget * me, bool destroyDialog, AtkRole role)
{
#if !GTK_CHECK_VERSION(4, 0, 0)
	atk_object_set_role (gtk_widget_get_accessible (GTK_WIDGET (me)), role);
#else
	(void)role;
#endif

    // now run the dialog
    gint result = GTK_RESPONSE_NONE;
    while((result = abi_gtk_dialog_run_widget ( me )) == GTK_RESPONSE_HELP) {

    }

    // destroy the dialog
    if ( destroyDialog ) {
        abiDestroyWidget ( GTK_WIDGET ( me ) );
    }

    return result ;
}

/*!
 * Runs the dialog \me as a modal dialog
 * 1) Connect focus to toplevel frame
 * 2) Centers dialog over toplevel window
 * 3) Connects F1 to help system
 * 4) Makes dialog modal
 * 5) Sets the default button to defaultResponse, sets ESC to close
 * 6) Returns value of gtk_dialog_run(me)
 * 7) If \destroyDialog is true, destroys the dialog, else you have to call abiDestroyWidget()
 */
gint abiRunModalDialog(GtkWidget * me, XAP_Frame *pFrame, XAP_Dialog * pDlg,
					   gint defaultResponse, bool destroyDialog, AtkRole role)
{
  abiSetupModalDialog(me, pFrame, pDlg, defaultResponse);
  gint ret = abiRunModalDialog(me, destroyDialog, role);
  if( pDlg )
  {
      pDlg->maybeReallowPopupPreviewBubbles();
  }
  return ret;
}

/*!
 * Sets up the dialog \me as a modeless dialog
 * 1) Connect focus to toplevel frame
 * 2) Centers dialog over toplevel window
 * 3) Makes the App remember this modeless dialog
 * 4) Connects F1 to help system
 * 5) Makes dialog non-modal (modeless)
 * 
6) Sets the default button to defaultResponse, sets ESC to close
 */
void abiSetupModelessDialog(GtkWidget * me, XAP_Frame * pFrame, XAP_Dialog * pDlg,
							gint defaultResponse, bool abi_modeless, AtkRole /*role*/ )
{
	if (abi_modeless)
	{
		// remember the modeless id
		XAP_App::getApp()->rememberModelessId( pDlg->getDialogId(), static_cast<XAP_Dialog_Modeless *>(pDlg));

		// connect focus to our parent frame
		connectFocusModeless(GTK_WIDGET(me), XAP_App::getApp());
	}

	// To center the dialog, we need the frame of its parent.
	if (pFrame)
	{
		XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(pFrame->getFrameImpl());
		GtkWidget * parentWindow = abi_gtk_widget_get_toplevel (pUnixFrameImpl->getTopLevelWindow());
		centerDialog(parentWindow, GTK_WIDGET(me), true);
	}
	
	// connect F1 to the help subsystem
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkEventController * keyCtrl = gtk_event_controller_key_new();
	g_signal_connect(keyCtrl, "key-pressed", G_CALLBACK(dialog_keypress_cb), pDlg);
	gtk_widget_add_controller(GTK_WIDGET(me), keyCtrl);
#else
	g_signal_connect (G_OBJECT(me), "key-press-event",
					  G_CALLBACK(nonmodal_keypress_cb), pDlg);
#endif
	
	// set the default response
	abi_gtk_dialog_set_default_response ( me, defaultResponse ) ;
	sAddHelpButton (me, pDlg);

	// and mark it as modeless
	gtk_window_set_modal ( GTK_WINDOW(me), FALSE ) ;
#if !GTK_CHECK_VERSION(4, 0, 0)
	// FIXME: shouldn't we pass role here?
	atk_object_set_role (gtk_widget_get_accessible (GTK_WIDGET (me)), ATK_ROLE_ALERT);
#endif

    pDlg->maybeClosePopupPreviewBubbles();
        
	// show the window
	gtk_widget_set_visible(GTK_WIDGET(me), TRUE) ;
}

/*!
 * Create a new dialog window (GtkWindow on GTK 4, GtkDialog on GTK 3)
 */
GtkWidget * abiDialogNew(const char * role, gboolean resizable)
{
#if GTK_CHECK_VERSION(4, 0, 0)
  GtkWidget * dlg = abi_gtk_window_dialog_new(nullptr, nullptr, false);
  (void)role;
#elif GTK_CHECK_VERSION(3, 12, 0)
  GtkWidget * dlg = GTK_WIDGET(g_object_new(GTK_TYPE_DIALOG,
                                            "use-header-bar", TRUE,
                                            nullptr));
  if ( role )
    gtk_window_set_role ( GTK_WINDOW(dlg), role ) ;
#else
  GtkWidget * dlg = gtk_dialog_new();
  if ( role )
    gtk_window_set_role ( GTK_WINDOW(dlg), role ) ;
#endif
  gtk_window_set_resizable ( GTK_WINDOW(dlg), resizable ) ;
  GtkWidget * content = abi_gtk_dialog_get_content_area(dlg);
  XAP_gtk_widget_set_margin(content, 12);
  gtk_box_set_spacing ( GTK_BOX(content), 6 ) ;
  return dlg ;
}

#if !GTK_CHECK_VERSION(4, 10, 0)
GtkWidget * abiMessageDialogNew(GtkWindow * parent, GtkDialogFlags flags,
	GtkMessageType type, GtkButtonsType buttons, const char * text)
{
#if GTK_CHECK_VERSION(3, 12, 0)
  return GTK_WIDGET(g_object_new(GTK_TYPE_MESSAGE_DIALOG,
                                 "use-header-bar", TRUE,
                                 "message-type", type,
                                 "buttons", buttons,
                                 "text", text ? text : "",
                                 "modal", (flags & GTK_DIALOG_MODAL) != 0,
                                 "destroy-with-parent", (flags & GTK_DIALOG_DESTROY_WITH_PARENT) != 0,
                                 "transient-for", parent,
                                 nullptr));
#else
  return gtk_message_dialog_new(parent, flags, type, buttons, "%s", text ? text : "");
#endif
}
#endif

/*!
 * Create a new GtkDialog with this title
 */
GtkWidget * abiDialogNew(const char * role, gboolean resizable, const char * title, ...)
{
    GtkWidget * dlg = abiDialogNew(role, resizable);

    if(title && *title)
    {
        std::string titleStr;

        va_list args;
        va_start (args, title);
        titleStr = UT_std_string_vprintf(titleStr, title, args);
        va_end (args);

        // create the title
        gtk_window_set_title(GTK_WINDOW(dlg), titleStr.c_str()) ;
    }

    return dlg ;
}

/*!
 * Set the title of a gtk dialog
 */
void abiDialogSetTitle(GtkWidget * dlg, const char * title, ...)
{
  if ( title != nullptr && strlen ( title ) )
  {
    UT_String titleStr ( "" ) ;

    va_list args;
    va_start (args, title);
    UT_String_vprintf (titleStr, title, args);
    va_end (args);

    // create the title
    gtk_window_set_title ( GTK_WINDOW(dlg), titleStr.c_str() ) ;
  }
}

/*!
 * Add this locale-sensitive button to the dialog and
 * make it sensitive
 */
GtkWidget* abiAddButton(GtkWidget * me, std::string label,
			gint response_id)
{
	UT_return_val_if_fail(me, nullptr);

	// label is UTF-8.
	GtkWidget * wid = abi_gtk_dialog_add_button(me, convertMnemonics(label).c_str(),
                                                response_id);
	abi_gtk_dialog_set_response_sensitive(me, response_id, TRUE);

	return wid ;
}

/*!
 * Calls gtk_widget_destroy on \me if \me is non-null
 * and GTK_IS_WIDGET(me)
 */
void abiDestroyWidget(GtkWidget * me)
{
    if (me) {
#if GTK_CHECK_VERSION(4, 0, 0)
        abi_gtk_widget_destroy(me);
#else
        if (GTK_IS_WINDOW(me)) {
            abi_gtk_widget_destroy(me); // TOPLEVEL
        } else if (GTK_IS_WIDGET(me)) {
            gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(me)), me);
        }
#endif
    }
}

/*!
 * Localizes a label given the string id
 */
void localizeLabel(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	gchar * unixstr = nullptr;	// used for conversions
	std::string s;
	pSS->getValueUTF8(id,s);
	UT_XML_cloneNoAmpersands(unixstr, s.c_str());
	gtk_label_set_text (GTK_LABEL(widget), unixstr);
	FREEP(unixstr);	
}

void convertMnemonics(gchar * s)
{
	UT_return_if_fail(s);

	for (UT_uint32 i = 0; s[i] != 0; i++) 
	{
		if ( s[i] == '&' ) {
			if (i > 0 && s[i-1] == '\\')
			{
				s[i-1] = '&';
				memmove( &s[i], &s[i+1], strlen(&s[i+1]) + 1);
				i--;
				}
			else
				s[i] = '_';
		}
	}
}


// probably much slower....
std::string & convertMnemonics(std::string & s)
{
	for (UT_uint32 i = 0; s[i] != 0; i++) 
	{
		if ( s[i] == '&' ) {
			if (i > 0 && s[i-1] == '\\')
			{
				s[i-1] = '&';
                s.erase(i);
				i--;
            }
			else
				s[i] = '_';
		}
	}

    return s;
}

/*!
 * Localizes the label of a widget given the string id
 * Ampersands will be converted to underscores/mnemonics
 */
void localizeLabelUnderline(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	std::string s;
	pSS->getValueUTF8(id,s);
	gchar * newlbl = g_strdup(s.c_str());
	UT_ASSERT(newlbl);
	convertMnemonics(newlbl);
	gtk_label_set_text_with_mnemonic (GTK_LABEL(widget), newlbl);
	FREEP(newlbl);	
}

/*!
 * Localizes the label of a widget given the string id
 * It formats the label using the current label of the widget as a format
 * string. The current label is assumed to be something like
 * "<span size="larger">%s</span>".
 */
void localizeLabelMarkup(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	gchar * unixstr = nullptr;	// used for conversions
	std::string s;
	pSS->getValueUTF8(id,s);
	UT_XML_cloneNoAmpersands(unixstr, s.c_str());
	std::string markupStr = UT_std_string_sprintf(gtk_label_get_label (GTK_LABEL(widget)), unixstr);
	gtk_label_set_markup (GTK_LABEL(widget), markupStr.c_str());
	FREEP(unixstr);	
}

/*!
 * Localizes a button given the string id
 */
void localizeButton(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	gchar * unixstr = nullptr;	// used for conversions
	std::string s;
	pSS->getValueUTF8(id,s);
	UT_XML_cloneNoAmpersands(unixstr, s.c_str());
	abi_gtk_set_buttonish_label(widget, unixstr);
	FREEP(unixstr);	
}

/*!
 * Localizes a button given the string id
 * Ampersands will be converted to underscores/mnemonics
 */
void localizeButtonUnderline(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	std::string s;
	pSS->getValueUTF8(id,s);
	gchar * newlbl = g_strdup(s.c_str());
	UT_ASSERT(newlbl);
	convertMnemonics(newlbl);
	abi_gtk_set_buttonish_use_underline(widget, TRUE);
	abi_gtk_set_buttonish_label(widget, newlbl);
	FREEP(newlbl);	
}

/*!
 * Localizes a button given the string id
 * It formats its label using the current button label as a format
 * string. It is assumed to be something like
 * "<span size="larger">%s</span>".
 * Note that in addition to doing markup, ampersands will be converted
 * to underscores/mnemonic since this makes sense for buttons
 */
void localizeButtonMarkup(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
	std::string s;
	pSS->getValueUTF8(id,s);
	gchar * newlbl = g_strdup(s.c_str());
	UT_ASSERT(newlbl);
	convertMnemonics(newlbl);
	const char * current = abi_gtk_get_buttonish_label(widget);
	std::string markupStr = UT_std_string_sprintf(current ? current : "%s", newlbl);
	abi_gtk_set_buttonish_use_underline(widget, TRUE);
	abi_gtk_set_buttonish_label(widget, markupStr.c_str());

	// by default, they don't like markup, so we teach them
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_CHECK_BUTTON(widget))
	{
		for (GtkWidget * child = gtk_widget_get_first_child(widget); child; child = gtk_widget_get_next_sibling(child))
		{
			if (GTK_IS_LABEL(child))
				gtk_label_set_use_markup(GTK_LABEL(child), TRUE);
		}
	}
	else
#endif
	{
		GtkWidget * button_child = abi_gtk_button_get_child (widget);
		if (GTK_IS_LABEL (button_child))
			gtk_label_set_use_markup (GTK_LABEL(button_child), TRUE);
	}

	FREEP(newlbl);	
}

/*!
 * Localizes the label of a Menu Item widget given the string id
 */
void localizeMenuItem(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	(void)widget;
	(void)pSS;
	(void)id;
#else
	gchar *unixstr = nullptr;
	std::string s;
	pSS->getValueUTF8(id, s);
	UT_XML_cloneConvAmpersands(unixstr, s.c_str());
	gtk_menu_item_set_label(GTK_MENU_ITEM(widget), unixstr);
	FREEP(unixstr);
#endif
}

/*!
 * Sets the label of "widget" to "str".
 * It formats the label using the current label of the widget as a format string. The
 * current label is assumed to be something like "<span size="larger">%s</span>".
 */
void setLabelMarkup(GtkWidget * widget, const gchar * str)
{
	std::string markupStr = UT_std_string_sprintf(gtk_label_get_label (GTK_LABEL(widget)), str);
	gtk_label_set_markup (GTK_LABEL(widget), markupStr.c_str());
}

/*!
 * This is a small message box for startup warnings and/or
 * errors.  Please do NOT use this for normal system execution
 * user messages; use the XAP_UnixDialog_MessageBox class for that.
 * We can't use that here because there is no parent frame, etc.
 */
void messageBoxOK(const char * message)
{
#if GTK_CHECK_VERSION(4, 10, 0)
	abi_gtk_alert_ok(nullptr, message, "OK");
#else
	GtkWidget * msg = abiMessageDialogNew(nullptr, GTK_DIALOG_MODAL,
					      GTK_MESSAGE_INFO, GTK_BUTTONS_OK, message);

	gtk_window_set_title(GTK_WINDOW(msg), "AbiWord");
#if !GTK_CHECK_VERSION(4, 0, 0)
	gtk_window_set_role(GTK_WINDOW(msg), "message dialog");
#endif

	gtk_widget_set_visible(msg, TRUE) ;
	abi_gtk_dialog_run ( GTK_DIALOG(msg) ) ;
	abi_gtk_widget_destroy ( msg ) ; // TOPLEVEL
#endif
}

/****************************************************************/
/****************************************************************/

static void activate_button( GtkEntry * /*entry*/, gpointer user_data )
{
//    UT_DEBUGMSG(("activate_button() ud:%x\n", user_data ));

    GtkWidget* w = GTK_WIDGET(user_data);
    gtk_widget_activate(w);
}

/**
 * When the source widget gets the activate signal, sent activate to the button.
 * This allows GtkEntry widgets to explicitly close the dialog with the OK button
 * when the user presses return while leaving the default dialog action to be CANCEL.
 */
void abiSetActivateOnWidgetToActivateButton( GtkWidget* source, GtkWidget* button )
{
    g_signal_connect( G_OBJECT( source ), "activate",
                      G_CALLBACK(activate_button), button );
}

