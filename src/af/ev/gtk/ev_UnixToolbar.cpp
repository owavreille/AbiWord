/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t; -*- */

/* AbiSource Program Utilities
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2006 Robert Staudinger <robert.staudinger@gmail.com>
 * Copyright (c) 2023 Hubert Figuière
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

#include <string.h>
#include <stdlib.h>

#include <algorithm>
#include <string>
#include <vector>

#include <gtk/gtk.h>
#ifdef HAVE_GOFFICE
#include <goffice/gtk/go-combo-box.h>
#include <goffice/gtk/go-combo-color.h>
#else
typedef guint32 GOColor;
typedef struct _GOComboColor GOComboColor;
typedef void GOColorGroup;
#endif

#include "ap_Features.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ev_UnixToolbar.h"
#include "xap_Types.h"
#include "xap_UnixApp.h"
#include "xap_UnixFrameImpl.h"
#include "ev_Toolbar_Actions.h"
#include "ev_Toolbar_Layouts.h"
#include "ev_Toolbar_Labels.h"
#include "ev_Toolbar_Control.h"
#include "ev_EditEventMapper.h"
#include "xap_UnixTableWidget.h"
#include "ev_UnixToolbar_ViewListener.h"
#include "xav_View.h"
#include "xap_Prefs.h"
#include "fv_View.h"
#include "xap_EncodingManager.h"
#include "xap_UnixDialogHelper.h"
#include "xap_UnixFontPreview.h"
#include "xap_FontPreview.h"
#include "ut_string_class.h"
#include "pt_PieceTable.h"
#include "ap_Toolbar_Id.h"
#include "ap_UnixStockIcons.h"
#include "ev_UnixFontCombo.h"
#include "xap_GtkComboBoxHelpers.h"
#include "ap_FontMenu.h"
#include "xap_GtkUtils.h"
#include "ap_Toolbar_Functions.h"
#include "ut_color.h"
#include "xap_Gtk4Compat.h"

#ifdef ENABLE_MENUBUTTON
#include "ev_UnixMenuBar.h"
#endif

#define TOOLBAR_HSPACING 6
#define TOOLBAR_VSPACING 3

#define PROP_HANDLER_ID "handler-id"

#ifndef UINT_RGBA_R
#ifdef HAVE_GOFFICE
#	define UINT_RGBA_R GO_COLOR_UINT_R
#	define UINT_RGBA_G GO_COLOR_UINT_G
#	define UINT_RGBA_B GO_COLOR_UINT_B
#else
#	define UINT_RGBA_R(x) (((guint)(x) >> 24) & 0xff)
#	define UINT_RGBA_G(x) (((guint)(x) >> 16) & 0xff)
#	define UINT_RGBA_B(x) (((guint)(x) >> 8) & 0xff)
#endif
#endif

class _wd;

#if GTK_CHECK_VERSION(4, 0, 0)
static void
toolbar_help_enter(GtkEventControllerMotion * ctrl, double /*x*/, double /*y*/, gpointer /*unused*/)
{
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	const char * text = static_cast<const char *>(g_object_get_data(G_OBJECT(widget), "abi-help"));
	GtkWidget * top = widget ? GTK_WIDGET(gtk_widget_get_root(widget)) : nullptr;
	XAP_UnixFrameImpl * impl = top ? static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(top), "user_data")) : nullptr;
	if (impl && impl->getFrame() && text)
		impl->getFrame()->setStatusMessage(text);
}

static void
toolbar_help_leave(GtkEventControllerMotion * ctrl, gpointer /*unused*/)
{
	GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	GtkWidget * top = widget ? GTK_WIDGET(gtk_widget_get_root(widget)) : nullptr;
	XAP_UnixFrameImpl * impl = top ? static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(top), "user_data")) : nullptr;
	if (impl && impl->getFrame())
		impl->getFrame()->setStatusMessage("");
}
#endif

/*!
 * Append a widget to the toolbar,
 */
static GtkWidget *
toolbar_append_item (GtkBox *toolbar,
					 GtkWidget  *widget,
					 const char *text,
					 gboolean	 show)
{
	UT_ASSERT(GTK_IS_BOX (toolbar));
	UT_ASSERT(widget != nullptr);

#if GTK_CHECK_VERSION(4, 0, 0)
	// A GTK popup tooltip stays mapped on Broadway and swallows the next click.
	g_object_set_data_full(G_OBJECT(widget), "abi-help", g_strdup(text ? text : ""), g_free);
	GtkEventController * help = gtk_event_controller_motion_new();
	g_signal_connect(help, "enter", G_CALLBACK(toolbar_help_enter), nullptr);
	g_signal_connect(help, "leave", G_CALLBACK(toolbar_help_leave), nullptr);
	gtk_widget_add_controller(widget, help);
	if (text && *text)
		gtk_accessible_update_property(GTK_ACCESSIBLE(widget),
			GTK_ACCESSIBLE_PROPERTY_LABEL, text, -1);
#else
	gtk_widget_set_tooltip_text(widget, text);
	if (text && *text)
	{
		AtkObject * accessible = gtk_widget_get_accessible(widget);
		if (accessible)
			atk_object_set_name(accessible, text);
	}
#endif

	abi_gtk_box_append(GTK_BOX(toolbar), widget, FALSE, FALSE);
	if (show) {
		abi_gtk_widget_show_all(widget);
	}

	return widget;
}

/*!
 * Append a GtkButton to the toolbar.
 */
static GtkWidget *
toolbar_append_button (GtkBox 	*toolbar,
					   const gchar	*icon_name,
					   const gchar  *tooltip,
					   GCallback	 handler,
					   gpointer		 data,
					   gulong		*handler_id)
{
	gchar* stock_id = abi_stock_from_toolbar_id(icon_name);
	GtkWidget* icon = abi_gtk_image_new_from_icon_name(stock_id);
	gtk_image_set_pixel_size(GTK_IMAGE(icon), 24);
	GtkWidget* item = gtk_button_new();
	abi_gtk_button_set_icon_widget(item, icon);
	g_free(stock_id);
	stock_id = nullptr;
	*handler_id = g_signal_connect(G_OBJECT(item), "clicked", handler, data);
	gtk_widget_set_can_focus(item, FALSE);
#if GTK_CHECK_VERSION(4, 0, 0)
	gtk_widget_set_focusable(item, FALSE);
#endif

	return toolbar_append_item(toolbar, GTK_WIDGET(item), tooltip, TRUE);
}

/*!
 * Append a GtkToggleButton to the toolbar.
 */
static GtkWidget *
toolbar_append_toggle (GtkBox 	*toolbar,
					   const gchar	*icon_name,
					   const gchar  *tooltip,
					   GCallback	 handler,
					   gpointer		 data,
					   gboolean		 show,
					   gulong		*handler_id)
{
	gchar* stock_id = abi_stock_from_toolbar_id(icon_name);
	GtkWidget* icon = abi_gtk_image_new_from_icon_name(stock_id);
	gtk_image_set_pixel_size(GTK_IMAGE(icon), 24);
	GtkWidget* item = gtk_toggle_button_new();
	abi_gtk_button_set_icon_widget(item, icon);
	g_free (stock_id);
	stock_id = nullptr;
	*handler_id = g_signal_connect (G_OBJECT (item), "toggled", handler, data);
	gtk_widget_set_can_focus(item, FALSE);
#if GTK_CHECK_VERSION(4, 0, 0)
	gtk_widget_set_focusable(item, FALSE);
#endif

	return toolbar_append_item (toolbar, item, tooltip, show);
}

#ifdef ENABLE_MENUBUTTON
static void
menubutton_show_cb (GtkWidget *widget, gpointer data)
{
	g_signal_stop_emission_by_name (G_OBJECT (widget), "show");
	gtk_widget_hide_all (widget);
}

/*!
 * Append a GtkMenuButton to the toolbar.
 */
static GtkWidget *
toolbar_append_menubutton (GtkBox 	*toolbar,
						   GtkWidget    *menu,
						   const gchar	*icon_name, 
						   const gchar	*label, 
						   const gchar  *tooltip,
						   const gchar  *private_text, 
						   GCallback	 handler, 
						   gpointer		 data, 
						   gulong		*handler_id)
{
	GtkWidget *item = gtk_menu_button_new (nullptr, nullptr);
	gtk_menu_button_set_menu (GTK_MENU_BUTTON (item), menu);

	/* We want to hide the button part of the menu button -- to prevent
	 * it from showing again when gtk_widget_show () is called on the
	 * menubutton, we register a callback to the "show" signal, and hide
	 * it if something tries to show it.
	 */
	GtkWidget * button_box = gtk_bin_get_child (GTK_BIN (item));
	if (button_box)
	{
		GList * children =
			gtk_container_get_children (GTK_CONTAINER (button_box));

		if (children && children->data)
		{
			GtkWidget * button = GTK_WIDGET (children->data);
			gtk_widget_hide_all (button);

			g_signal_connect(G_OBJECT (button), "show",
							 G_CALLBACK (menubutton_show_cb), nullptr);

			g_list_free (children);
		}
	}
	
	return (GtkWidget *) toolbar_append_item (toolbar, GTK_WIDGET (item), 
											  tooltip, TRUE);
}
#endif

/*!
 * Append a GtkSeparator to the toolbar.
 */
static void
toolbar_append_separator (GtkBox *toolbar)
{
	GtkWidget* item = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
	gtk_widget_set_margin_start(item, TOOLBAR_HSPACING);
	gtk_widget_set_margin_end(item, TOOLBAR_HSPACING);
	abi_gtk_box_append(toolbar, item, FALSE, FALSE);
	gtk_widget_set_visible(item, TRUE);
}

/*!
 * Set active text in a simple combobox.
 */
static gboolean
combo_box_set_active_text (GtkWidget *combo,
						   const gchar *text,
						   gulong		handler_id)
{
	if (!combo || !text)
		return FALSE;

	g_signal_handler_block (G_OBJECT (combo), handler_id);
	gulong prelight_handler_id = 0;
	if (ABI_IS_FONT_COMBO (combo)) {
		prelight_handler_id = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (combo), PROP_HANDLER_ID));
		if (prelight_handler_id)
			g_signal_handler_block (G_OBJECT (combo), prelight_handler_id);
	}

	gboolean found;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (ABI_IS_FONT_COMBO (combo))
		found = abi_font_combo_set_active_text (combo, text);
	else
		found = abi_gtk_combo_text_set_active_text (combo, text);
#else
	found = abi_gtk_combo_text_set_active_text (combo, text);
#endif
	if (!found && ABI_IS_FONT_COMBO (combo)) {
		abi_font_combo_insert_font (combo, text, TRUE);
		found = TRUE;
	}

	g_signal_handler_unblock (G_OBJECT (combo), handler_id);
	if (prelight_handler_id)
		g_signal_handler_unblock (G_OBJECT (combo), prelight_handler_id);
	return found;
}

class _wd								// a private little class to help
{										// us remember all the widgets that
public:									// we create...
	_wd(EV_UnixToolbar * pUnixToolbar, XAP_Toolbar_Id id, GtkWidget * widget = nullptr)
	{
		m_pUnixToolbar = pUnixToolbar;
		m_id = id;
		m_widget = widget;
		m_blockSignal = false;
		m_handlerId = 0;
	};
	
	~_wd(void)
	{
	};

	static void s_callback(GtkWidget * /* widget */, gpointer user_data)
	{
		// this is a static callback method and does not have a 'this' pointer.
		// map the user_data into an object and dispatch the event.
	
		_wd * wd = static_cast<_wd *>(user_data);
		UT_return_if_fail(wd);
#if !GTK_CHECK_VERSION(4, 0, 0)
		GdkEvent * event = gtk_get_current_event();
		wd->m_pUnixToolbar->setCurrentEvent(event);
#endif
		if (!wd->m_blockSignal)
		{
			wd->m_pUnixToolbar->toolbarEvent(wd, nullptr, 0);
#if GTK_CHECK_VERSION(4, 0, 0)
			// The button itself is not focusable. Put the caret back in
			// the document so the next Enter inserts a paragraph.
			XAP_Frame * pFrame = wd->m_pUnixToolbar->getFrame();
			XAP_UnixFrameImpl * pImpl = pFrame ? static_cast<XAP_UnixFrameImpl *>(pFrame->getFrameImpl()) : nullptr;
			if (pImpl && pImpl->getViewWidget())
				gtk_widget_grab_focus(pImpl->getViewWidget());
#endif
		}
	};

    // XXX I'm sure this doesn't belong here
	static void s_new_table(GtkWidget * /*table*/, int rows, int cols, gpointer* user_data)
	{
		// this is a static callback method and does not have a 'this' pointer.
		// map the user_data into an object and dispatch the event.

		_wd * wd = reinterpret_cast<_wd *>(user_data);
		UT_return_if_fail(wd);
#if !GTK_CHECK_VERSION(4, 0, 0)
		GdkEvent * event = gtk_get_current_event();
		wd->m_pUnixToolbar->setCurrentEvent(event);
#endif
		if (!wd->m_blockSignal && (rows > 0) && (cols > 0))
		{
			FV_View * pView = static_cast<FV_View *>(wd->m_pUnixToolbar->getFrame()->getCurrentView());
			pView->cmdInsertTable(rows, cols, PP_NOPROPS);
		}
	}

	/*!
	 * Only accept numeric input in the toolbar's font size combo.
	 */
	static void s_insert_text_cb (GtkEditable *editable,
								  gchar       *new_text,
								  gint         new_text_length,
								  gint        /* *position */ , 
								  gpointer    /* data */)
	{
		gchar		*iter;
		gunichar	 c;

		iter = new_text;
		while (iter < (new_text + new_text_length)) {
			c = g_utf8_get_char (iter);
			if (!g_unichar_isdigit (c)) {
				g_signal_stop_emission_by_name (G_OBJECT (editable), "insert-text");
				return;
			}
			iter = g_utf8_next_char (iter);
		}
	}

#if GTK_CHECK_VERSION(4, 0, 0)
	static gboolean s_key_pressed_cb(GtkEventControllerKey * ctrl,
	                                 guint keyval,
	                                 guint /*keycode*/,
	                                 GdkModifierType /*state*/,
	                                 _wd * wd)
	{
		if (keyval == GDK_KEY_Return) {
			GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
			s_combo_apply_changes(gtk_widget_get_parent(widget), wd);
		}
		return FALSE;
	}

	static void s_focus_leave_cb(GtkEventControllerFocus * ctrl, _wd * wd)
	{
		GtkWidget * widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
		s_combo_apply_changes(gtk_widget_get_parent(widget), wd);
	}
#else
	/*!
	 * Apply font size upon <return>
	 */
	static gboolean	s_key_press_event_cb (GtkWidget   *widget,
	                                      GdkEventKey *event,
	                                      _wd         *wd)
	{
		GtkComboBox *combo;

		guint ev_keyval = 0;
		gdk_event_get_keyval((GdkEvent*)event, &ev_keyval);
		if (ev_keyval == GDK_KEY_Return) {
			combo = GTK_COMBO_BOX (gtk_widget_get_parent (widget));
			s_combo_apply_changes (GTK_WIDGET (combo), wd);
		}

		return FALSE;
	}

	/*!
	 * Apply changes after editing of the font size is done.
	 */
	static gboolean	s_focus_out_event_cb (GtkWidget     *widget,
										  GdkEventFocus * /*event*/,
										  _wd           *wd)
	{

		GtkComboBox *combo;
		combo = GTK_COMBO_BOX (gtk_widget_get_parent (widget));
		s_combo_apply_changes (GTK_WIDGET (combo), wd);

		return FALSE;
	}
#endif

	static void s_font_prelight(GtkComboBox * combo, const gchar *text, _wd * wd)
	{
		if (AP_fontMenuIsSeparator(text))
			return;

		GtkWidget 	*widget;
		gint 		 x;
		gint 		 y;

		if (wd && 
			wd->m_pUnixToolbar &&
			!wd->m_pUnixToolbar->m_pFontPreview) {

			widget = GTK_WIDGET(combo);
#if GTK_CHECK_VERSION(4, 0, 0)
			x = (wd->m_pUnixToolbar->m_pFontPreviewPositionX > -1)
				? wd->m_pUnixToolbar->m_pFontPreviewPositionX
				: gtk_widget_get_width(widget);
			y = gtk_widget_get_height(widget);
#else
			GtkAllocation alloc;
			abi_gtk_widget_get_allocation(widget, &alloc);
			gdk_window_get_origin(gtk_widget_get_window(widget), &x,&y);
			if (wd->m_pUnixToolbar->m_pFontPreviewPositionX > -1) {
				x = wd->m_pUnixToolbar->m_pFontPreviewPositionX;
			}
			else {
				x += alloc.x + alloc.width;
			}
			y += alloc.y + alloc.height;
#endif
			XAP_Frame * pFrame = static_cast<XAP_Frame *>(wd->m_pUnixToolbar->getFrame());
			wd->m_pUnixToolbar->m_pFontPreview = new XAP_UnixFontPreview(pFrame, x, y);
			UT_DEBUGMSG(("ev_UnixToolbar - building new FontPreview %p \n",wd->m_pUnixToolbar));
		}

		wd->m_pUnixToolbar->m_pFontPreview->setFontFamily(text);
		wd->m_pUnixToolbar->m_pFontPreview->setText(text);
		wd->m_pUnixToolbar->m_pFontPreview->draw();
	};

	static void s_font_popup_shown(GObject * object, GParamSpec * /*pspec*/, _wd * wd)
	{
		gboolean shown = FALSE;
		g_object_get (object, "popup-shown", &shown, nullptr);
		if (!wd || !wd->m_pUnixToolbar || !shown)
			return;
		if (wd->m_blockSignal)
			return;

		gchar * current = nullptr;
#if GTK_CHECK_VERSION(4, 0, 0)
		current = abi_font_combo_get_active_text (GTK_WIDGET (object));
#else
		GtkComboBox * combo = GTK_COMBO_BOX (object);
		GtkTreeIter iter;
		if (gtk_combo_box_get_active_iter (combo, &iter))
			gtk_tree_model_get (gtk_combo_box_get_model (combo), &iter, 0, &current, -1);
#endif

		bool wasBlocked = wd->m_blockSignal;
		wd->m_blockSignal = true;
		g_signal_handler_block (G_OBJECT (object), wd->m_handlerId);
		wd->m_pUnixToolbar->refillFontCombo (GTK_WIDGET (object));
		if (current && !AP_fontMenuIsSeparator (current))
			combo_box_set_active_text (GTK_WIDGET (object), current, wd->m_handlerId);
		g_signal_handler_unblock (G_OBJECT (object), wd->m_handlerId);
		wd->m_blockSignal = wasBlocked;
		g_free (current);
	}

	static void s_font_popup_opened(GtkComboBox * /*combo*/, 
									GdkRectangle *position, _wd * wd)
	{
		if (wd && 
			wd->m_pUnixToolbar) {
				UT_DEBUGMSG(("ev_UnixToolbar - position \n"));
				// TODO check if within screen
				wd->m_pUnixToolbar->m_pFontPreviewPositionX = position->x /*+ position->width*/;
		}
	};

	static void s_font_popup_closed(GtkComboBox * /*combo*/, _wd * wd)
	{
		if (wd && 
			wd->m_pUnixToolbar &&
			wd->m_pUnixToolbar->m_pFontPreview) {
				UT_DEBUGMSG(("ev_UnixToolbar - deleting FontPreview %p \n",wd->m_pUnixToolbar));
			    delete wd->m_pUnixToolbar->m_pFontPreview;
				wd->m_pUnixToolbar->m_pFontPreview = nullptr;
				wd->m_pUnixToolbar->m_pFontPreviewPositionX = -1;
		}
	};

	static void s_combo_changed(GtkWidget * combo, _wd * wd)
	{
		UT_return_if_fail(wd);

		// only act if the widget has been shown and embedded in the toolbar
		if (!wd->m_widget || wd->m_blockSignal) {
			return;
		}

		if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_SIZE) {
			// no updates of the font size while the entry is being edited
			GtkWidget *entry;
			entry = abi_gtk_combo_box_get_child (combo);
			if (entry && gtk_widget_has_focus(entry)) {
				return;
			}
		}

		s_combo_apply_changes (combo, wd);
	}

	/*!
	 * Actually apply changes after a combo has been frobbed.
	 * This is not meant to be used as a signal handler, but rather to 
	 * implement common functionality after the decision has been made 
	 * whether to apply or not.
 	 */
	static void s_combo_apply_changes(GtkWidget * combo, _wd * wd)
	{
		const char *text;
		gchar *buffer;
#if GTK_CHECK_VERSION(4, 0, 0)
		if (ABI_IS_FONT_COMBO (combo))
			buffer = abi_font_combo_get_active_text (combo);
		else
			buffer = abi_gtk_combo_text_get_active_text (combo);
#else
		buffer = abi_gtk_combo_text_get_active_text (combo);
#endif
		if (!buffer)
			return;
		if (ABI_IS_FONT_COMBO (combo) && AP_fontMenuIsSeparator (buffer)) {
			g_free (buffer);
			return;
		}

		if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_FONT) {
			const gchar *font;
			font = XAP_EncodingManager::fontsizes_mapping.lookupByTarget(buffer);
			if (font) {
				g_free (buffer);
				buffer = g_strdup (font);
			}
			if (wd->m_pUnixToolbar->m_pFontPreview) {
				UT_DEBUGMSG(("ev_UnixToolbar - deleting FontPreview %p \n",wd->m_pUnixToolbar));
			    delete wd->m_pUnixToolbar->m_pFontPreview;
				wd->m_pUnixToolbar->m_pFontPreview = nullptr;
				wd->m_pUnixToolbar->m_pFontPreviewPositionX = -1;
			}
		}

		if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE)
			text = pt_PieceTable::s_getUnlocalisedStyleName(buffer);
		else
			text = buffer;

		UT_UCS4String ucsText(text);
		wd->m_pUnixToolbar->toolbarEvent(wd, ucsText.ucs4_str(), ucsText.length());
		g_free (buffer);
	}

	EV_UnixToolbar *	m_pUnixToolbar;
	XAP_Toolbar_Id		m_id;
	GtkWidget *			m_widget;
	bool				m_blockSignal;
	gulong				m_handlerId;
};

#ifdef HAVE_GOFFICE
static void
s_fore_color_changed (GOComboColor 	* /*cc*/, 
					  GOColor 		 color,
					  gboolean 		 /*custom*/, 
					  gboolean 		 /*by_user*/, 
					  gboolean 		 /*is_default*/, 
					  _wd 			*wd)
{
	UT_UTF8String str;

	UT_return_if_fail (wd);
	if (wd->m_blockSignal)
		return;

	str = UT_UTF8String_sprintf ("%02x%02x%02x", 
								 UINT_RGBA_R (color),
								 UINT_RGBA_G (color),
								 UINT_RGBA_B (color));
	wd->m_pUnixToolbar->toolbarEvent(wd, str.ucs4_str().ucs4_str(), str.size());
}

static void
s_back_color_changed (GOComboColor 	* /*cc*/, 
					  GOColor 		 color,
					  gboolean 		 /*custom*/, 
					  gboolean 		 /*by_user*/, 
					  gboolean 		 is_default, 
					  _wd 			*wd)
{
	UT_UTF8String str;

	UT_return_if_fail (wd);
	if (wd->m_blockSignal)
		return;

	if (is_default) {
		str = "transparent";
	} else {
		str = UT_UTF8String_sprintf ("%02x%02x%02x", 
								 UINT_RGBA_R (color),
								 UINT_RGBA_G (color),
								 UINT_RGBA_B (color));
	}

	wd->m_pUnixToolbar->toolbarEvent(wd, str.ucs4_str().ucs4_str(), str.size());
}
#endif

#if GTK_CHECK_VERSION(4, 0, 0)
/* Palette des 40 couleurs standard de GOffice (8 colonnes), sans le canal alpha. */
static const guint s_abi_palette[] = {
	0x000000, 0x993300, 0x333300, 0x003300, 0x003366, 0x000080, 0x333399, 0x333333,
	0x800000, 0xff6600, 0x808000, 0x008000, 0x008080, 0x0000ff, 0x666699, 0x808080,
	0xff0000, 0xff9900, 0x99cc00, 0x339966, 0x33cccc, 0x3366ff, 0x800080, 0x969696,
	0xff00ff, 0xffcc00, 0xffff00, 0x00ff00, 0x00ffff, 0x00ccff, 0x993366, 0xc0c0c0,
	0xff99cc, 0xffcc99, 0xffff99, 0xccffcc, 0xccffff, 0x99ccff, 0xcc99ff, 0xffffff
};

struct AbiColorCombo {
	GtkWidget *button;
	GtkWidget *indicator;
	_wd *wd;
	gboolean is_back;
};

static void s_paint_swatch(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer)
{
	if (g_object_get_data(G_OBJECT(area), "abi-clear")) {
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
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(area), "abi-rgb"));
	cairo_set_source_rgb(cr,
		((rgb >> 16) & 0xff) / 255.0,
		((rgb >> 8) & 0xff) / 255.0,
		(rgb & 0xff) / 255.0);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, 0, 0, 0, 0.35);
	cairo_set_line_width(cr, 1.0);
	cairo_rectangle(cr, 0.5, 0.5, width - 1, height - 1);
	cairo_stroke(cr);
}

static void abi_color_combo_apply(AbiColorCombo *cc, guint rgb, gboolean is_default)
{
	if (!cc || !cc->wd || !cc->wd->m_pUnixToolbar)
		return;
	if (cc->indicator) {
		if (is_default && cc->is_back)
			g_object_set_data(G_OBJECT(cc->indicator), "abi-clear", GINT_TO_POINTER(1));
		else {
			g_object_set_data(G_OBJECT(cc->indicator), "abi-clear", nullptr);
			g_object_set_data(G_OBJECT(cc->indicator), "abi-rgb", GUINT_TO_POINTER(rgb));
		}
		gtk_widget_queue_draw(cc->indicator);
	}
	UT_UTF8String str;
	if (cc->is_back && is_default)
		str = "transparent";
	else
		str = UT_UTF8String_sprintf("%02x%02x%02x",
			(rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
	cc->wd->m_pUnixToolbar->toolbarEvent(cc->wd, str.ucs4_str().ucs4_str(), str.size());
	if (cc->button)
		gtk_menu_button_popdown(GTK_MENU_BUTTON(cc->button));
}

static void s_palette_clicked(GtkButton *button, gpointer data)
{
	AbiColorCombo *cc = static_cast<AbiColorCombo *>(data);
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button), "abi-rgb"));
	abi_color_combo_apply(cc, rgb, FALSE);
}

static void s_swatch_pressed(GtkGestureClick *, gint, gdouble, gdouble, gpointer data)
{
	GtkWidget *swatch = GTK_WIDGET(data);
	AbiColorCombo *cc = static_cast<AbiColorCombo *>(g_object_get_data(G_OBJECT(swatch), "abi-combo"));
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(swatch), "abi-rgb"));
	abi_color_combo_apply(cc, rgb, FALSE);
}

static void s_clear_clicked(GtkButton *, gpointer data)
{
	abi_color_combo_apply(static_cast<AbiColorCombo *>(data), 0, TRUE);
}

struct AbiColorPick {
	AbiColorCombo *cc;
	GtkColorDialog *dialog;
};

static void s_custom_done(GObject *source, GAsyncResult *result, gpointer data)
{
	AbiColorPick *pick = static_cast<AbiColorPick *>(data);
	GdkRGBA *rgba = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(source), result, nullptr);
	if (rgba && pick->cc) {
		guint rgb = (static_cast<guint>(rgba->red * 255.0 + 0.5) << 16)
			| (static_cast<guint>(rgba->green * 255.0 + 0.5) << 8)
			| static_cast<guint>(rgba->blue * 255.0 + 0.5);
		abi_color_combo_apply(pick->cc, rgb, FALSE);
		gdk_rgba_free(rgba);
	}
	g_object_unref(pick->dialog);
	g_free(pick);
}

static void s_custom_clicked(GtkButton *, gpointer data)
{
	AbiColorCombo *cc = static_cast<AbiColorCombo *>(data);
	if (!cc || !cc->button)
		return;
	gtk_menu_button_popdown(GTK_MENU_BUTTON(cc->button));
	GtkColorDialog *dialog = gtk_color_dialog_new();
	gtk_color_dialog_set_modal(dialog, TRUE);
	gtk_color_dialog_set_with_alpha(dialog, FALSE);
	guint rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(cc->indicator), "abi-rgb"));
	GdkRGBA rgba = {
		static_cast<float>(((rgb >> 16) & 0xff) / 255.0),
		static_cast<float>(((rgb >> 8) & 0xff) / 255.0),
		static_cast<float>((rgb & 0xff) / 255.0),
		1.0f
	};
	GtkWidget *root = GTK_WIDGET(gtk_widget_get_root(cc->button));
	GtkWindow *parent = GTK_IS_WINDOW(root) ? GTK_WINDOW(root) : nullptr;
	AbiColorPick *pick = g_new0(AbiColorPick, 1);
	pick->cc = cc;
	pick->dialog = dialog;
	gtk_color_dialog_choose_rgba(dialog, parent, &rgba, nullptr, s_custom_done, pick);
}

static void s_ensure_swatch_css(void)
{
	static bool installed = false;
	if (installed)
		return;
	GdkDisplay *display = gdk_display_get_default();
	if (!display)
		return;
	installed = true;
	GtkCssProvider *provider = gtk_css_provider_new();
	const char *css =
		"button.abi-swatch {\n"
		"  min-width: 16px;\n"
		"  min-height: 16px;\n"
		"  padding: 0;\n"
		"  margin: 0;\n"
		"}\n";
	gtk_css_provider_load_from_string(provider, css);
	gtk_style_context_add_provider_for_display(
		display,
		GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
}

static GtkWidget *s_swatch_button(guint rgb, AbiColorCombo *cc)
{
	s_ensure_swatch_css();
	GtkWidget *swatch = gtk_drawing_area_new();
	g_object_set_data(G_OBJECT(swatch), "abi-rgb", GUINT_TO_POINTER(rgb));
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(swatch), s_paint_swatch, nullptr, nullptr);
	gtk_widget_set_size_request(swatch, 16, 16);
	g_object_set_data(G_OBJECT(swatch), "abi-combo", cc);
	GtkGesture *press = gtk_gesture_click_new();
	// Broadway may deliver the click as button 0. 0 listens for any button.
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(press), 0);
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(press), GTK_PHASE_CAPTURE);
	g_signal_connect(press, "pressed", G_CALLBACK(s_swatch_pressed), swatch);
	gtk_widget_add_controller(swatch, GTK_EVENT_CONTROLLER(press));
	GtkWidget *button = gtk_button_new();
	gtk_widget_add_css_class(button, "flat");
	gtk_widget_add_css_class(button, "abi-swatch");
	gtk_widget_set_size_request(button, 16, 16);
	gtk_button_set_child(GTK_BUTTON(button), swatch);
	g_object_set_data(G_OBJECT(button), "abi-rgb", GUINT_TO_POINTER(rgb));
	g_signal_connect(button, "clicked", G_CALLBACK(s_palette_clicked), cc);
	return button;
}

static GtkWidget *abi_color_combo_new(const char *stock_id, const char *clear_label, gboolean is_back, _wd *wd)
{
	AbiColorCombo *cc = g_new0(AbiColorCombo, 1);
	cc->is_back = is_back;
	cc->wd = wd;

	const char *icon_name = abi_stock_get_gtk_stock_id(stock_id);
	GtkWidget *icon = abi_gtk_image_new_from_icon_name(icon_name);
	gtk_image_set_pixel_size(GTK_IMAGE(icon), 16);

	cc->indicator = gtk_drawing_area_new();
	g_object_set_data(G_OBJECT(cc->indicator), "abi-rgb", GUINT_TO_POINTER(0));
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(cc->indicator), s_paint_swatch, nullptr, nullptr);
	gtk_widget_set_size_request(cc->indicator, 16, 4);
	gtk_widget_set_can_target(cc->indicator, FALSE);

	GtkWidget *face = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
	gtk_widget_set_halign(face, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(face), icon);
	gtk_box_append(GTK_BOX(face), cc->indicator);

	cc->button = gtk_menu_button_new();
	gtk_widget_add_css_class(cc->button, "flat");
	gtk_widget_set_vexpand(cc->button, FALSE);
	gtk_widget_set_valign(cc->button, GTK_ALIGN_CENTER);
	gtk_menu_button_set_always_show_arrow(GTK_MENU_BUTTON(cc->button), TRUE);
	gtk_menu_button_set_child(GTK_MENU_BUTTON(cc->button), face);
	g_object_set_data_full(G_OBJECT(cc->button), "abi-color-combo", cc, g_free);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_margin_start(box, 6);
	gtk_widget_set_margin_end(box, 6);
	gtk_widget_set_margin_top(box, 6);
	gtk_widget_set_margin_bottom(box, 6);

	GtkWidget *clear = gtk_button_new_with_label(clear_label ? clear_label : "");
	g_signal_connect(clear, "clicked", G_CALLBACK(s_clear_clicked), cc);
	gtk_box_append(GTK_BOX(box), clear);

	GtkWidget *grid = gtk_grid_new();
	gtk_grid_set_row_spacing(GTK_GRID(grid), 2);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 2);
	for (guint i = 0; i < G_N_ELEMENTS(s_abi_palette); ++i)
		gtk_grid_attach(GTK_GRID(grid), s_swatch_button(s_abi_palette[i], cc), i % 8, i / 8, 1, 1);
	gtk_box_append(GTK_BOX(box), grid);

	const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet();
	std::string custom;
	if (pSS)
		pSS->getValueUTF8(XAP_STRING_ID_DLG_UP_Color, custom);
	GtkWidget *custom_button = gtk_button_new_with_label(custom.empty() ? "Color" : custom.c_str());
	g_signal_connect(custom_button, "clicked", G_CALLBACK(s_custom_clicked), cc);
	gtk_box_append(GTK_BOX(box), custom_button);

	GtkWidget *popover = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(popover), box);
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(cc->button), popover);
	return cc->button;
}
#endif

EV_UnixToolbar::EV_UnixToolbar(XAP_UnixApp 	*pUnixApp, 
							   XAP_Frame 	*pFrame, 
							   const char 	*szToolbarLayoutName,
							   const char 	*szToolbarLabelSetName)
  : EV_Toolbar(pUnixApp->getEditMethodContainer(),
			   szToolbarLayoutName,
			   szToolbarLabelSetName), 
	m_pFontPreview(nullptr),
	m_pFontPreviewPositionX(-1),
	m_pUnixApp(pUnixApp),
	m_pFrame(pFrame),
	m_pViewListener(nullptr),
	m_eEvent(nullptr),
	m_wToolbar(nullptr),
	m_wClip(nullptr),
	m_wHSizeGroup(nullptr),
	m_wVSizeGroup(nullptr)
{}

GtkWidget * EV_UnixToolbar::_hostWidget(void) const
{
	return m_wClip ? m_wClip : m_wToolbar;
}

EV_UnixToolbar::~EV_UnixToolbar(void)
{
	UT_VECTOR_PURGEALL(_wd *,m_vecToolbarWidgets);
	if(m_wVSizeGroup) {
		g_object_unref(m_wVSizeGroup);
	}
	_releaseListener();
}

GtkBox* EV_UnixToolbar::_getContainer()
{
	return GTK_BOX(static_cast<XAP_UnixFrameImpl *>(m_pFrame->getFrameImpl())->getVBoxWidget());
}

bool EV_UnixToolbar::toolbarEvent(_wd 				* wd,
								  const UT_UCS4Char	* pData,
								  UT_uint32 		  dataLength)

{
	// user selected something from this toolbar.
	// invoke the appropriate function.
	// return true iff handled.

	XAP_Toolbar_Id id = wd->m_id;

	const EV_Toolbar_ActionSet * pToolbarActionSet = m_pUnixApp->getToolbarActionSet();
	UT_return_val_if_fail(pToolbarActionSet, false);

	const EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(id);
	UT_ASSERT(pAction);

	AV_View * pView = m_pFrame->getCurrentView();

	// make sure we ignore presses on "down" group buttons
	if (pAction->getItemType() == EV_TBIT_GroupButton)
	{
		const char * szState = nullptr;
		EV_Toolbar_ItemState tis = pAction->getToolbarItemState(pView,&szState);

		if (EV_TIS_ShouldBeToggled(tis))
		{
			// if this assert fires, you got a click while the button is down
			// if your widget set won't let you prevent this, handle it here

			UT_ASSERT(wd && wd->m_widget);
			
			// Block the signal, throw the button back up/down
			bool wasBlocked = wd->m_blockSignal;
			wd->m_blockSignal = true;
			abi_gtk_toggle_set_active(wd->m_widget,
						     !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(wd->m_widget)));
			wd->m_blockSignal = wasBlocked;

			// can safely ignore this event
			return true;
		}
	}

	const char * szMethodName = pAction->getMethodName();
	if (!szMethodName)
		return false;

	const EV_EditMethodContainer * pEMC = m_pUnixApp->getEditMethodContainer();
	UT_return_val_if_fail(pEMC, false);

	EV_EditMethod * pEM = pEMC->findEditMethodByName(szMethodName);
	UT_ASSERT(pEM);						// make sure it's bound to something

	invokeToolbarMethod(pView,pEM,pData,dataLength);
	return true;
}


/*!
 * This method destroys the container widget here and returns the position in
 * the overall vbox container.
 */
UT_sint32 EV_UnixToolbar::destroy(void)
{
	GtkBox * wBox = _getContainer();
	UT_sint32  pos = 0;
	bool bFound = false;
#if GTK_CHECK_VERSION(4, 0, 0)
	for (GtkWidget * child = gtk_widget_get_first_child(GTK_WIDGET(wBox));
	     !bFound && child;
	     child = gtk_widget_get_next_sibling(child))
	{
		if (child == _hostWidget()) {
			bFound = true;
			break;
		}
		pos++;
	}
#else
	GList *list = nullptr;
	for( list = gtk_container_get_children(GTK_CONTAINER(wBox)); !bFound && list; list = list->next)
	{
		if(GTK_WIDGET (list->data) == _hostWidget())
		{
			bFound = true;
			break;
		}
		pos++;
	}
#endif
	UT_ASSERT(bFound);
	if(!bFound)
	{
		pos = -1;
	}
//
// Now remove the view listener
//
	AV_View * pView = getFrame()->getCurrentView();
	pView->removeListener(m_lid);
	_releaseListener();
//
// Finally destroy the old toolbar widget
//
	if (_hostWidget())
	{
#if GTK_CHECK_VERSION(4, 0, 0)
		gtk_box_remove(wBox, _hostWidget());
#else
		GtkWidget * parent = gtk_widget_get_parent(_hostWidget());
		if (parent)
			gtk_container_remove(GTK_CONTAINER(parent), _hostWidget());
#endif
	}
	m_wClip = nullptr;
	m_wToolbar = nullptr;
	return pos;
}

/*!
 * This method rebuilds the toolbar and places it in the position it previously
 * occupied.
 */
void EV_UnixToolbar::rebuildToolbar(UT_sint32 oldpos)
{
  //
  // Build the toolbar, place it in a handlebox at an arbitary place on the 
  // the frame.
  //
    synthesize();
	GtkBox * wBox = _getContainer();
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkWidget * sibling = nullptr;
	if (oldpos > 0) {
		GtkWidget * child = gtk_widget_get_first_child(GTK_WIDGET(wBox));
		for (UT_sint32 i = 0; child && i < oldpos - 1; ++i)
			child = gtk_widget_get_next_sibling(child);
		sibling = child;
	}
	gtk_box_reorder_child_after(wBox, _hostWidget(), sibling);
#else
	abi_gtk_box_reorder_child(wBox, _hostWidget(), oldpos);
#endif
//
// bind  view listener
//
	AV_View * pView = getFrame()->getCurrentView();
	bindListenerToView(pView);
}

bool EV_UnixToolbar::synthesize(void)
{
	// create a GTK toolbar from the info provided.
	const EV_Toolbar_ActionSet * pToolbarActionSet = m_pUnixApp->getToolbarActionSet();
	UT_ASSERT(pToolbarActionSet);

	XAP_Toolbar_ControlFactory * pFactory = m_pUnixApp->getControlFactory();
	UT_ASSERT(pFactory);

	UT_uint32 nrLabelItemsInLayout = m_pToolbarLayout->getLayoutItemCount();
	UT_ASSERT(nrLabelItemsInLayout > 0);

	m_wToolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	UT_ASSERT(m_wToolbar);
	gtk_widget_set_hexpand(m_wToolbar, FALSE);
	gtk_widget_set_vexpand(m_wToolbar, FALSE);
	gtk_widget_set_halign(m_wToolbar, GTK_ALIGN_START);
	gtk_widget_set_valign(m_wToolbar, GTK_ALIGN_START);
	gtk_widget_set_margin_top(m_wToolbar, TOOLBAR_VSPACING);
	gtk_widget_set_margin_bottom(m_wToolbar, TOOLBAR_VSPACING);
	gtk_widget_set_margin_start(m_wToolbar, TOOLBAR_HSPACING);
	gtk_widget_set_margin_end(m_wToolbar, TOOLBAR_HSPACING);

//	gtk_toolbar_set_tooltips(GTK_TOOLBAR(m_wToolbar), TRUE);
// XXX gtk3 - porting to GtkBox
//	gtk_toolbar_set_show_arrow(GTK_TOOLBAR(m_wToolbar), TRUE);

	//m_wHSizeGroup = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
	m_wVSizeGroup = gtk_size_group_new(GTK_SIZE_GROUP_VERTICAL);

	for (UT_uint32 k=0; (k < nrLabelItemsInLayout); k++)
	{
		EV_Toolbar_LayoutItem * pLayoutItem = m_pToolbarLayout->getLayoutItem(k);
		UT_continue_if_fail(pLayoutItem);

		XAP_Toolbar_Id id = pLayoutItem->getToolbarId();
		EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(id);
		UT_ASSERT(pAction);
		EV_Toolbar_Label * pLabel = m_pToolbarLabelSet->getLabel(id);
		UT_ASSERT(pLabel);

		const char * szToolTip = pLabel->getToolTip();
		if (!szToolTip || !*szToolTip)
			szToolTip = pLabel->getStatusMsg();		

		switch (pLayoutItem->getToolbarLayoutFlags())
		{
		case EV_TLF_Normal:
		{
			_wd * wd = new _wd(this,id);
			UT_ASSERT(wd);

			switch (pAction->getItemType())
			{
			case EV_TBIT_PushButton:
			{
				UT_ASSERT(g_ascii_strcasecmp(pLabel->getIconName(),"NoIcon")!=0);
				if(pAction->getToolbarId() != (XAP_Toolbar_Id)AP_TOOLBAR_ID_INSERT_TABLE)
				{
					wd->m_widget = toolbar_append_button(GTK_BOX(m_wToolbar), pLabel->getIconName(),
														  szToolTip,
														  (GCallback) _wd::s_callback, (gpointer) wd, 
														  &(wd->m_handlerId));
				}
				else
				{
//
// Hardwire the cool insert table widget onto the toolbar
//
					GtkWidget * abi_table = abi_table_new();
					const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
                    std::string sTable;
					pSS->getValueUTF8(XAP_STRING_ID_TB_Rows_x_Cols_Table,sTable);
                    std::string sCancel;
					pSS->getValueUTF8(XAP_STRING_ID_DLG_Cancel,sCancel);

					abi_table_set_labels(ABITABLE_WIDGET(abi_table),sTable.c_str(),sCancel.c_str());
					gtk_widget_set_visible(abi_table, TRUE);
					UT_DEBUGMSG(("SEVIOR: Made insert table widget \n"));
					wd->m_handlerId = g_signal_connect(abi_table, "selected",
													   G_CALLBACK (_wd::s_new_table), 
													   static_cast<gpointer>(wd));

					UT_DEBUGMSG(("SEVIOR: Made connected to callback \n"));
                    std::string s;
					pSS->getValueUTF8(XAP_STRING_ID_TB_InsertNewTable, s);
					toolbar_append_item(GTK_BOX(m_wToolbar), abi_table,
										 s.c_str(), TRUE);
					abi_gtk_widget_show_all(abi_table);
					wd->m_widget = abi_table;
				}
			}
			break;

			case EV_TBIT_ToggleButton:
			case EV_TBIT_GroupButton:
				{
					UT_ASSERT(g_ascii_strcasecmp(pLabel->getIconName(),"NoIcon")!=0);

					gboolean bShow = TRUE;
					wd->m_widget = toolbar_append_toggle(GTK_BOX(m_wToolbar), pLabel->getIconName(),
														  szToolTip,
														  (GCallback) _wd::s_callback, (gpointer) wd, 
														  bShow, &(wd->m_handlerId));
				}
				break;

			case EV_TBIT_EditText:
				break;

			case EV_TBIT_DropDown:
				break;

			case EV_TBIT_ComboBox:
			{
				EV_Toolbar_Control * pControl = pFactory->getControl(this, id);
				UT_ASSERT(pControl);

				GtkWidget *combo;
				if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_SIZE) {
					combo = abi_gtk_combo_text_new(TRUE);
					GtkWidget * entryWidget = abi_gtk_combo_box_get_child(combo);
					g_object_set (G_OBJECT(entryWidget), "can-focus", TRUE, nullptr);
#if GTK_CHECK_VERSION(4, 0, 0)
					gtk_editable_set_width_chars(GTK_EDITABLE(entryWidget), 4);
#else
					gtk_entry_set_width_chars(GTK_ENTRY(entryWidget), 4);
#endif
					g_signal_connect (G_OBJECT (entryWidget), "insert-text", G_CALLBACK (_wd::s_insert_text_cb), nullptr);
#if GTK_CHECK_VERSION(4, 0, 0)
					GtkEventController * focusCtrl = gtk_event_controller_focus_new();
					g_signal_connect(focusCtrl, "leave", G_CALLBACK(_wd::s_focus_leave_cb), (gpointer) wd);
					gtk_widget_add_controller(entryWidget, focusCtrl);
					GtkEventController * keyCtrl = gtk_event_controller_key_new();
					g_signal_connect(keyCtrl, "key-pressed", G_CALLBACK(_wd::s_key_pressed_cb), (gpointer) wd);
					gtk_widget_add_controller(entryWidget, keyCtrl);
#else
					g_signal_connect (G_OBJECT (entryWidget), "focus-out-event", G_CALLBACK (_wd::s_focus_out_event_cb), (gpointer) wd);
					g_signal_connect (G_OBJECT (entryWidget), "key-press-event", G_CALLBACK (_wd::s_key_press_event_cb), (gpointer) wd);
#endif
				}
				else if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_FONT) {
					combo = abi_font_combo_new ();
					gtk_widget_set_name (combo, "AbiFontCombo");
					gulong handler_id = g_signal_connect (G_OBJECT(combo), "prelight", 
												    G_CALLBACK(_wd::s_font_prelight), 
												    wd);
					g_signal_connect (G_OBJECT(combo), "popup-opened", 
									  G_CALLBACK(_wd::s_font_popup_opened), 
									  wd);
					g_signal_connect (G_OBJECT(combo), "popup-closed", 
									  G_CALLBACK(_wd::s_font_popup_closed), 
									  wd);
					g_signal_connect (G_OBJECT(combo), "notify::popup-shown",
									  G_CALLBACK(_wd::s_font_popup_shown),
									  wd);
					g_object_set_data (G_OBJECT (combo), PROP_HANDLER_ID,
									   GUINT_TO_POINTER(handler_id));
					// same size for font and font-size combos
					// gtk_widget_set_size_request (combo, 0, -1);
					// gtk_size_group_add_widget (m_wHSizeGroup, combo);
				}
				else if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_ZOOM) {
					combo = abi_gtk_combo_text_new(FALSE);
					gtk_widget_set_name (combo, "AbiZoomCombo");
				}
				else if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE) {
					combo = abi_gtk_combo_text_new(FALSE);
					gtk_widget_set_name (combo, "AbiStyleCombo");
				}
				else {
					g_assert_not_reached();
				}

				wd->m_handlerId = abi_gtk_dropdown_connect_changed (combo,
													G_CALLBACK(_wd::s_combo_changed),
													wd);

				// populate it (the font combo populates lazily on first popup open)
				if (pControl && !ABI_IS_FONT_COMBO (combo)) {
					pControl->populate();
					const UT_GenericVector<const char*> * v = pControl->getContents();
					UT_ASSERT(v);
					gint items = v->getItemCount();
					for (gint m=0; m < items; m++) {
						const char * sz = v->getNthItem(m);
						std::string sLoc;
						if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE)
						{
							pt_PieceTable::s_getLocalisedStyleName(sz, sLoc);
							sz = sLoc.c_str();
						}
						abi_gtk_combo_text_append (combo, sz);
					}
				}

				gtk_size_group_add_widget (m_wVSizeGroup, combo);
				gtk_widget_set_valign(combo, GTK_ALIGN_CENTER);
				gtk_widget_set_visible(combo, TRUE);
				toolbar_append_item(GTK_BOX(m_wToolbar), combo,
									szToolTip, TRUE);
				wd->m_widget = combo;
				// for now, we never repopulate, so can just toss it
				DELETEP(pControl);
			}
			break;

			case EV_TBIT_ColorFore:
			case EV_TBIT_ColorBack:
			{
				UT_ASSERT (g_ascii_strcasecmp(pLabel->getIconName(),"NoIcon") != 0);

				const bool is_back = pAction->getItemType() != EV_TBIT_ColorFore;
				const gchar *abi_stock_id = is_back ? ABIWORD_COLOR_BACK : ABIWORD_COLOR_FORE;
				XAP_String_Id label_id = is_back ? XAP_STRING_ID_TB_ClearBackground : XAP_STRING_ID_TB_ClearForeground;
				const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
				std::string sClear;
				pSS->getValueUTF8(label_id, sClear);

				GtkWidget *combo = nullptr;
#if GTK_CHECK_VERSION(4, 0, 0)
				combo = abi_color_combo_new(abi_stock_id, sClear.c_str(), is_back, wd);
#elif defined(HAVE_GOFFICE)
				GError *err = nullptr;
				GdkPixbuf *pixbuf = gtk_icon_theme_load_icon(
					gtk_icon_theme_get_default(),
					abi_stock_get_gtk_stock_id(abi_stock_id),
					GTK_ICON_SIZE_LARGE_TOOLBAR,
					GTK_ICON_LOOKUP_USE_BUILTIN,
					&err);
				if (err) {
					UT_DEBUGMSG(("err: %s\n", err->message));
					g_error_free(err);
				}
				UT_ASSERT(pixbuf);
				const gchar *color_group = is_back ? "back_color_group" : "fore_color_group";
				GOColorGroup *cg = go_color_group_fetch(color_group, m_wToolbar);
				combo = go_combo_color_new(pixbuf, sClear.c_str(), 0, cg);
				g_signal_connect(G_OBJECT(combo), "color-changed",
					is_back ? G_CALLBACK(s_back_color_changed) : G_CALLBACK(s_fore_color_changed),
					wd);
				go_combo_box_set_relief(GO_COMBO_BOX(combo), GTK_RELIEF_NONE);
				go_combo_color_set_instant_apply(GO_COMBO_COLOR(combo), TRUE);
				if (pixbuf)
					g_object_unref(G_OBJECT(pixbuf));
#else
				(void)abi_stock_id;
				combo = gtk_button_new_with_label(sClear.c_str());
#endif
				wd->m_widget = combo;
				toolbar_append_item(GTK_BOX(m_wToolbar), combo, szToolTip, TRUE);
			}
			break;
				
			case EV_TBIT_StaticLabel:
				// TODO do these...
				break;
					
			case EV_TBIT_Spacer:
				break;

#ifdef ENABLE_MENUBUTTON
			case EV_TBIT_MenuButton:
			{
				GtkWidget * wMenu = nullptr;
				EV_UnixMenuBar * pBar =
					dynamic_cast<EV_UnixMenuBar*>(m_pFrame->getMainMenu());

				UT_ASSERT_HARMLESS(pBar);
				if (pBar)
				{
					wMenu = pBar->getMenuBar();
				}
				
				wd->m_widget =
					toolbar_append_menubutton (GTK_TOOLBAR (m_wToolbar),
											   wMenu,
											   pLabel->getIconName(),
											   pLabel->getToolbarLabel(),
											   szToolTip,
											   nullptr,
											   nullptr,
											   nullptr,
											   nullptr);

			}
			break;
#endif
			case EV_TBIT_BOGUS:
			default:
				break;
			}
		// add item after bindings to catch widget returned to us
			m_vecToolbarWidgets.addItem(wd);
		}
		break;
			
		case EV_TLF_Spacer:
		{
			// Append to the vector even if spacer, to sync up with refresh
			// which expects each item in the layout to have a place in the
			// vector.
			_wd * wd = new _wd(this,id);
			UT_ASSERT(wd);
			m_vecToolbarWidgets.addItem(wd);

			toolbar_append_separator(GTK_BOX(m_wToolbar));
			break;
		}
		
		default:
			UT_ASSERT(0);
		}
	}

	GtkBox * wBox = _getContainer();

	// show the complete thing
	gtk_widget_set_visible(m_wToolbar, TRUE);

	m_wClip = abi_gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(m_wClip),
		GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(m_wClip), TRUE);
#if !GTK_CHECK_VERSION(4, 0, 0)
	gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(m_wClip), GTK_SHADOW_NONE);
#endif
	gtk_widget_set_hexpand(m_wClip, TRUE);
	gtk_widget_set_vexpand(m_wClip, FALSE);
	abi_gtk_scrolled_window_set_child(m_wClip, m_wToolbar);
	gtk_widget_set_visible(m_wClip, TRUE);

	// put it in the vbox so a narrow window can scroll the row
	abi_gtk_box_append(wBox, m_wClip, TRUE, TRUE);

	setDetachable(getDetachable());

	return true;
}

void EV_UnixToolbar::_releaseListener(void)
{
	if (!m_pViewListener)
		return;
	DELETEP(m_pViewListener);
	m_pViewListener = nullptr;
	m_lid = 0;
}
	
bool EV_UnixToolbar::bindListenerToView(AV_View * pView)
{
	_releaseListener();
	
	m_pViewListener =
		new EV_UnixToolbar_ViewListener(this,pView);
	UT_ASSERT(m_pViewListener);

	bool bResult = pView->addListener(static_cast<AV_Listener *>(m_pViewListener),&m_lid);
	UT_ASSERT(bResult);
	m_pViewListener->setLID(m_lid);
	if(pView->isDocumentPresent())
	{
		repopulateStyles();
		refreshToolbar(pView, AV_CHG_ALL);
	}
	return bResult;
}

bool EV_UnixToolbar::refreshToolbar(AV_View * pView, AV_ChangeMask mask)
{
	// make the toolbar reflect the current state of the document
	// at the current insertion point or selection.

	const EV_Toolbar_ActionSet * pToolbarActionSet = m_pUnixApp->getToolbarActionSet();
	UT_ASSERT(pToolbarActionSet);

	ap_ToolbarFormatCacheBegin(pView);
	
	UT_uint32 nrLabelItemsInLayout = m_pToolbarLayout->getLayoutItemCount();
	for (UT_uint32 k=0; (k < nrLabelItemsInLayout); k++)
	{
		EV_Toolbar_LayoutItem * pLayoutItem = m_pToolbarLayout->getLayoutItem(k);
		UT_continue_if_fail(pLayoutItem);

		XAP_Toolbar_Id id = pLayoutItem->getToolbarId();
		EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(id);
		UT_continue_if_fail(pAction);

		AV_ChangeMask maskOfInterest = pAction->getChangeMaskOfInterest();
		if ((maskOfInterest & mask) == 0)					// if this item doesn't care about
			continue;										// changes of this type, skip it...

		switch (pLayoutItem->getToolbarLayoutFlags())
		{
		case EV_TLF_Normal:
			{
				const char * szState = nullptr;
				std::string sLoc;
				EV_Toolbar_ItemState tis = pAction->getToolbarItemState(pView,&szState);

                if( tis & EV_TIS_Hidden )
                    tis = (EV_Toolbar_ItemState)(tis | EV_TIS_Gray);
                
				switch (pAction->getItemType())
				{
				case EV_TBIT_PushButton:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);

					_wd * wd = m_vecToolbarWidgets.getNthItem(k);
					UT_ASSERT(wd && wd->m_widget);
					gtk_widget_set_sensitive(wd->m_widget, !bGrayed);     					
					gtk_widget_set_visible(wd->m_widget, !EV_TIS_ShouldBeHidden(tis));
				}
				break;
			
				case EV_TBIT_ToggleButton:
				case EV_TBIT_GroupButton:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);
					bool bToggled = EV_TIS_ShouldBeToggled(tis);

					_wd * wd = m_vecToolbarWidgets.getNthItem(k);
					UT_ASSERT(wd && wd->m_widget);
					// Block the signal, throw the toggle event
					bool wasBlocked = wd->m_blockSignal;
					wd->m_blockSignal = true;
					abi_gtk_toggle_set_active(wd->m_widget, bToggled);
					wd->m_blockSignal = wasBlocked;
						
					// Disable/enable toolbar item
					gtk_widget_set_sensitive(wd->m_widget, !bGrayed);				
				}
				break;

				case EV_TBIT_EditText:
					break;
				case EV_TBIT_DropDown:
					break;
				case EV_TBIT_ComboBox:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);
					_wd * wd = m_vecToolbarWidgets.getNthItem(k);

					if (!wd || !wd->m_widget)
					{
						ap_ToolbarFormatCacheEnd();
						return false;
					}

					GtkWidget * combo = wd->m_widget;
					UT_ASSERT(combo);
					// Disable/enable toolbar combo
					gtk_widget_set_sensitive(combo, !bGrayed);

					// Block the signal, set the contents
					bool wasBlocked = wd->m_blockSignal;
					wd->m_blockSignal = true;
					if (!szState) {
#if GTK_CHECK_VERSION(4, 0, 0)
						if (ABI_IS_FONT_COMBO (combo))
							abi_font_combo_set_active_text (combo, nullptr);
						else
							abi_gtk_combo_text_set_active (combo, -1);
#else
						abi_gtk_combo_text_set_active (combo, -1);
#endif
					}
					else if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_SIZE) {
						const char * fsz = XAP_EncodingManager::fontsizes_mapping.lookupBySource(szState);
						gboolean ret = FALSE;
						if (fsz) {
							ret = combo_box_set_active_text(combo, fsz, wd->m_handlerId);
						}
						if (!ret) {
							GtkWidget * entry = abi_gtk_combo_box_get_child(combo);
							if (entry)
								abi_gtk_entry_set_text(entry, szState);
						}
					}
					else if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE) {
#define BUILTIN_INDEX "builtin-index"
						pt_PieceTable::s_getLocalisedStyleName(szState, sLoc);
						szState = sLoc.c_str();
						gint idx = GPOINTER_TO_INT(g_object_steal_data(G_OBJECT(combo), BUILTIN_INDEX));
						if (idx > 0) {
							abi_gtk_combo_text_remove(combo, idx);
						}
						gboolean ret = combo_box_set_active_text(combo, szState, wd->m_handlerId);
						if (!ret) {
							// try again
							repopulateStyles();
							ret = combo_box_set_active_text(combo, szState, wd->m_handlerId);
							if (!ret) {
								// still not, hmm, this seems to be an internal style
								// we'll just display it and remove the entry when the carent moves away
								abi_gtk_combo_text_append (combo, szState);
								combo_box_set_active_text(combo, szState, wd->m_handlerId);
								g_object_set_data (G_OBJECT (combo), BUILTIN_INDEX,
												   GINT_TO_POINTER(abi_gtk_combo_text_get_active(combo)));
							}
						}
#undef BUILTIN_INDEX
					}
					else {
						combo_box_set_active_text(combo, szState, wd->m_handlerId);
					} 
					if (wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_FONT) {
						if (wd->m_pUnixToolbar->m_pFontPreview) {
							UT_DEBUGMSG(("ev_UnixToolbar - deleting FontPreview %p \n",wd->m_pUnixToolbar));
						    delete wd->m_pUnixToolbar->m_pFontPreview;
							wd->m_pUnixToolbar->m_pFontPreview = nullptr;
							wd->m_pUnixToolbar->m_pFontPreviewPositionX = 0;
						}
					}
					wd->m_blockSignal = wasBlocked;					
				}
				break;

                case EV_TBIT_ColorFore:
                case EV_TBIT_ColorBack:
                {
					bool bGrayed = EV_TIS_ShouldBeGray(tis);
					
					_wd * wd = m_vecToolbarWidgets.getNthItem(k);
					UT_ASSERT(wd);
					UT_ASSERT(wd->m_widget);
					gtk_widget_set_sensitive(GTK_WIDGET(wd->m_widget), !bGrayed);   // Disable/enable toolbar item
					if (szState && EV_TIS_ShouldUseString(tis))
					{
#if GTK_CHECK_VERSION(4, 0, 0)
						AbiColorCombo * cc = static_cast<AbiColorCombo *>(g_object_get_data(G_OBJECT(wd->m_widget), "abi-color-combo"));
						if (cc && cc->indicator)
						{
							if (cc->is_back && strcmp(szState, "transparent") == 0)
							{
								g_object_set_data(G_OBJECT(cc->indicator), "abi-clear", GINT_TO_POINTER(1));
							}
							else
							{
								UT_RGBColor rgb;
								if (rgb.setColor(szState))
								{
									guint packed = (static_cast<guint>(rgb.m_red) << 16) | (static_cast<guint>(rgb.m_grn) << 8) | static_cast<guint>(rgb.m_blu);
									g_object_set_data(G_OBJECT(cc->indicator), "abi-clear", nullptr);
									g_object_set_data(G_OBJECT(cc->indicator), "abi-rgb", GUINT_TO_POINTER(packed));
								}
							}
							gtk_widget_queue_draw(cc->indicator);
						}
						gtk_accessible_update_property(GTK_ACCESSIBLE(wd->m_widget),
							GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, szState, -1);
#else
#ifdef HAVE_GOFFICE
						if (wd->m_widget && GO_IS_COMBO_COLOR(wd->m_widget))
						{
							GOComboColor * combo = GO_COMBO_COLOR(wd->m_widget);
							const bool is_back = (pAction->getItemType() == EV_TBIT_ColorBack);
							bool wasBlocked = wd->m_blockSignal;
							wd->m_blockSignal = true;
							if (is_back && strcmp(szState, "transparent") == 0)
							{
								gboolean is_default = FALSE;
								go_combo_color_get_color(combo, &is_default);
								if (!is_default)
									go_combo_color_set_color_to_default(combo);
							}
							else
							{
								UT_RGBColor rgb;
								if (rgb.setColor(szState))
								{
									GOColor color = (static_cast<GOColor>(rgb.m_red) << 24)
										| (static_cast<GOColor>(rgb.m_grn) << 16)
										| (static_cast<GOColor>(rgb.m_blu) << 8)
										| 0xff;
									gboolean is_default = FALSE;
									GOColor current = go_combo_color_get_color(combo, &is_default);
									if (is_default || current != color)
										go_combo_color_set_color(combo, color);
								}
							}
							wd->m_blockSignal = wasBlocked;
						}
#endif
						if (AtkObject * accessible = gtk_widget_get_accessible(wd->m_widget))
							atk_object_set_description(accessible, szState);
#endif
					}
                }
				break;

				case EV_TBIT_StaticLabel:
					break;
				case EV_TBIT_Spacer:
					break;
				case EV_TBIT_BOGUS:
					break;
				default:
					UT_ASSERT(0);
					break;
				}
			}
			break;
			
		case EV_TLF_Spacer:
			break;
			
		default:
			UT_ASSERT(0);
			break;
		}
	}

	ap_ToolbarFormatCacheEnd();
	return true;
}

XAP_UnixApp * EV_UnixToolbar::getApp(void)
{
	return m_pUnixApp;
}

XAP_Frame * EV_UnixToolbar::getFrame(void)
{
	return m_pFrame;
}

void EV_UnixToolbar::show(void)
{
	if (_hostWidget()) {
		gtk_widget_set_visible(_hostWidget(), TRUE);
	}
}

void EV_UnixToolbar::hide(void)
{

	if (_hostWidget()) {
		gtk_widget_set_visible(_hostWidget(), FALSE);
	}
	EV_Toolbar::hide();
}

/*!
 * This method examines the current document and repopulates the Styles
 * Combo box with what is in the document. It returns false if no styles 
 * combo box was found. True if it all worked.
 */
void EV_UnixToolbar::refillFontCombo(GtkWidget * combo)
{
	if (!combo || !ABI_IS_FONT_COMBO (combo))
		return;

	XAP_Toolbar_ControlFactory * pFactory = m_pUnixApp->getControlFactory();
	if (!pFactory)
		return;
	EV_Toolbar_Control * pControl = pFactory->getControl(this, AP_TOOLBAR_ID_FMT_FONT);
	if (!pControl || !pControl->populate())
	{
		DELETEP(pControl);
		return;
	}

	const UT_GenericVector<const char*> * v = pControl->getContents();
	std::vector<const char *> fonts;
	if (v)
	{
		fonts.reserve(static_cast<size_t>(v->getItemCount()) + 1);
		for (UT_sint32 i = 0; i < v->getItemCount(); ++i)
			fonts.push_back(v->getNthItem(i));
	}
	fonts.push_back(nullptr);
	abi_font_combo_set_fonts (combo, fonts.data());
	DELETEP(pControl);
}

bool EV_UnixToolbar::repopulateStyles(void)
{
//
// First off find the Styles combobox in a toolbar somewhere
//
	UT_uint32 count = m_pToolbarLayout->getLayoutItemCount();
	UT_uint32 i =0;
	EV_Toolbar_LayoutItem * pLayoutItem = nullptr;
	XAP_Toolbar_Id id = (XAP_Toolbar_Id)0;
	_wd * wd = nullptr;
	for(i=0; i < count; i++)
	{
		pLayoutItem = m_pToolbarLayout->getLayoutItem(i);
		id = pLayoutItem->getToolbarId();
		wd = m_vecToolbarWidgets.getNthItem(i);
		if(id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE)
			break;
	}
	if(i>=count)
		return false;
//
// GOT IT!
//
	UT_ASSERT(wd->m_id == (XAP_Toolbar_Id)AP_TOOLBAR_ID_FMT_STYLE);
	XAP_Toolbar_ControlFactory * pFactory = m_pUnixApp->getControlFactory();
	UT_return_val_if_fail(pFactory, false);
	EV_Toolbar_Control * pControl = pFactory->getControl(this, id);
	AP_UnixToolbar_StyleCombo * pStyleC = static_cast<AP_UnixToolbar_StyleCombo *>(pControl);
	pStyleC->repopulate();
	GtkWidget * combo = wd->m_widget;
	const UT_GenericVector<const char*> * v = pControl->getContents();
	UT_ASSERT(v);

	bool wasBlocked = wd->m_blockSignal;
	wd->m_blockSignal = true;
	if (wd->m_handlerId)
		g_signal_handler_block(G_OBJECT(combo), wd->m_handlerId);
	abi_gtk_combo_text_remove_all(combo);

	std::vector<std::string> names;
	names.reserve(static_cast<size_t>(v->getItemCount()));
	for (UT_sint32 m = 0; m < v->getItemCount(); ++m) {
		std::string sLoc;
		pt_PieceTable::s_getLocalisedStyleName(v->getNthItem(m), sLoc);
		names.push_back(sLoc);
	}
	std::sort(names.begin(), names.end());
	for (const std::string & name : names)
		abi_gtk_combo_text_append(combo, name.c_str());

	if (wd->m_handlerId)
		g_signal_handler_unblock(G_OBJECT(combo), wd->m_handlerId);
	wd->m_blockSignal = wasBlocked;

//
// Don't need this anymore and we don't like memory leaks in abi
//
	delete pStyleC;
//
// I think we've finished!
//
	return true;
}
