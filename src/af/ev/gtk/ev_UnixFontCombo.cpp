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

#include <gtk/gtk.h>
#include "xap_Gtk4Compat.h"

#include <string.h>

#include "ut_assert.h"
#include "ev_UnixFontCombo.h"
#include "ap_FontMenu.h"
#include "xap_GtkComboBoxHelpers.h"


/* GtkBox around a GtkMenuButton: GTK 4 keeps GtkMenuButton opaque, so it
 * cannot be the parent of a subclass. Popover + GtkListView live on the
 * button. GtkDropDown/GtkStringList cannot paint a non-selectable separator.
 * gtk_single_selection_new consumes its model.
 * gtk_list_view_set_model / set_factory do not. */

struct AbiFontCombo {
	GtkBox parent;
	GtkWidget *button;
	GtkWidget *label;
	GtkWidget *popover;
	GtkWidget *scrolled;
	GtkWidget *list;
	GtkStringList *strings;
	GtkSingleSelection *selection;
	GtkGesture *outside;
	char *active;
	gboolean popup_shown;
};

struct AbiFontComboClass {
	GtkBoxClass parent_class;
};

enum {
	FONT_COMBO_CHANGED,
	FONT_COMBO_POPUP_OPENED,
	FONT_COMBO_PRELIGHT,
	FONT_COMBO_POPUP_CLOSED,
	FONT_COMBO_LAST_SIGNAL
};

enum {
	PROP_0,
	PROP_POPUP_SHOWN
};

static guint font_combo_signals[FONT_COMBO_LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE (AbiFontCombo, abi_font_combo, GTK_TYPE_BOX)

static AbiFontCombo *
abi_font_combo_from_widget (GtkWidget *widget)
{
	if (!widget || !G_TYPE_CHECK_INSTANCE_TYPE (widget, abi_font_combo_get_type ()))
		return nullptr;
	return G_TYPE_CHECK_INSTANCE_CAST (widget, abi_font_combo_get_type (), AbiFontCombo);
}

static void font_combo_drop_outside (AbiFontCombo *self);
static void font_combo_ensure_outside (AbiFontCombo *self);

static void
font_row_enter (GtkEventControllerMotion *motion,
		double /*x*/,
		double /*y*/,
		gpointer data)
{
	AbiFontCombo *self = static_cast<AbiFontCombo *> (data);
	GtkWidget *box;
	const gchar *text;

	if (!self || !self->popup_shown)
		return;
	box = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (motion));
	text = static_cast<const gchar *> (g_object_get_data (G_OBJECT (box), "abi-font-name"));
	if (!text || !*text || AP_fontMenuIsSeparator (text))
		return;
	g_signal_emit (self, font_combo_signals[FONT_COMBO_PRELIGHT], 0, text);
}

static void
font_setup (GtkSignalListItemFactory *,
	    GtkListItem *item,
	    gpointer data)
{
	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new (nullptr);
	GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
	GtkEventController *motion = gtk_event_controller_motion_new ();

	gtk_label_set_xalign (GTK_LABEL (label), 0.0f);
	gtk_widget_set_margin_start (label, 6);
	gtk_widget_set_margin_end (label, 6);
	gtk_widget_set_margin_top (label, 2);
	gtk_widget_set_margin_bottom (label, 2);
	gtk_box_append (GTK_BOX (box), label);

	gtk_widget_set_margin_start (sep, 6);
	gtk_widget_set_margin_end (sep, 6);
	gtk_widget_set_margin_top (sep, 4);
	gtk_widget_set_margin_bottom (sep, 4);
	gtk_widget_set_hexpand (sep, TRUE);
	gtk_widget_set_visible (sep, FALSE);
	gtk_box_append (GTK_BOX (box), sep);

	g_signal_connect (motion, "enter", G_CALLBACK (font_row_enter), data);
	gtk_widget_add_controller (box, motion);
	gtk_list_item_set_child (item, box);
}

static void
font_bind (GtkSignalListItemFactory *,
	   GtkListItem *item,
	   gpointer)
{
	GtkStringObject *obj = GTK_STRING_OBJECT (gtk_list_item_get_item (item));
	const char *text = (obj && GTK_IS_STRING_OBJECT (obj)) ? gtk_string_object_get_string (obj) : "";
	gboolean separator = AP_fontMenuIsSeparator (text);
	gboolean selectable = text && *text && !separator;
	GtkWidget *box = gtk_list_item_get_child (item);
	GtkWidget *label = box ? gtk_widget_get_first_child (box) : nullptr;
	GtkWidget *sep = label ? gtk_widget_get_next_sibling (label) : nullptr;

	if (label) {
		gtk_widget_set_visible (label, !separator);
		if (!separator)
			gtk_label_set_text (GTK_LABEL (label), text ? text : "");
	}
	if (sep)
		gtk_widget_set_visible (sep, separator);
	gtk_list_item_set_selectable (item, selectable);
	gtk_list_item_set_activatable (item, selectable);
	if (box) {
		if (separator || !text || !*text)
			g_object_set_data (G_OBJECT (box), "abi-font-name", nullptr);
		else
			g_object_set_data_full (G_OBJECT (box), "abi-font-name", g_strdup (text), g_free);
	}
}

static void
font_unbind (GtkSignalListItemFactory *,
	     GtkListItem *item,
	     gpointer)
{
	GtkWidget *box = gtk_list_item_get_child (item);
	if (box)
		g_object_set_data (G_OBJECT (box), "abi-font-name", nullptr);
}

static void
font_list_activate (GtkListView *,
		    guint position,
		    gpointer data)
{
	AbiFontCombo *self = static_cast<AbiFontCombo *> (data);
	const char *text;

	if (!self || !self->strings || position == GTK_INVALID_LIST_POSITION)
		return;
	if (position >= g_list_model_get_n_items (G_LIST_MODEL (self->strings)))
		return;
	text = gtk_string_list_get_string (self->strings, position);
	if (!text || AP_fontMenuIsSeparator (text))
		return;

	gtk_single_selection_set_selected (self->selection, position);
	g_free (self->active);
	self->active = g_strdup (text);
	gtk_label_set_text (GTK_LABEL (self->label), text);
	g_signal_emit (self, font_combo_signals[FONT_COMBO_CHANGED], 0);
	gtk_menu_button_popdown (GTK_MENU_BUTTON (self->button));
}

static gboolean
font_idle_popdown (gpointer data)
{
	AbiFontCombo *self = static_cast<AbiFontCombo *> (data);
	if (self && self->popup_shown)
		gtk_menu_button_popdown (GTK_MENU_BUTTON (self->button));
	return G_SOURCE_REMOVE;
}

static void
font_root_pressed (GtkGestureClick *gesture,
		   int /*n_press*/,
		   double x,
		   double y,
		   gpointer data)
{
	AbiFontCombo *self = static_cast<AbiFontCombo *> (data);
	GtkWidget *root;
	GtkWidget *picked;

	if (!self || !self->popup_shown) {
		gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_DENIED);
		return;
	}
	root = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	picked = root ? gtk_widget_pick (root, x, y, GTK_PICK_DEFAULT) : nullptr;
	if (picked && (picked == GTK_WIDGET (self) || gtk_widget_is_ancestor (picked, GTK_WIDGET (self)))) {
		gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_DENIED);
		return;
	}
	gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
	g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, font_idle_popdown, g_object_ref (self), g_object_unref);
}

static void
font_combo_drop_outside (AbiFontCombo *self)
{
	GtkGesture *gesture;
	GtkWidget *root;

	if (!self || !self->outside)
		return;
	gesture = self->outside;
	g_object_remove_weak_pointer (G_OBJECT (gesture), (gpointer *) &self->outside);
	self->outside = nullptr;
	root = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	if (root)
		gtk_widget_remove_controller (root, GTK_EVENT_CONTROLLER (gesture));
}

static void
font_combo_ensure_outside (AbiFontCombo *self)
{
	GtkWidget *root;
	GtkGesture *gesture;

	if (!self)
		return;
	root = GTK_WIDGET (gtk_widget_get_root (GTK_WIDGET (self)));
	if (!root)
		return;
	if (self->outside) {
		GtkWidget *current = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (self->outside));
		if (current == root)
			return;
		font_combo_drop_outside (self);
	}
	gesture = gtk_gesture_click_new ();
	gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (gesture), GTK_PHASE_CAPTURE);
	gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
	g_signal_connect (gesture, "pressed", G_CALLBACK (font_root_pressed), self);
	gtk_widget_add_controller (root, GTK_EVENT_CONTROLLER (gesture));
	self->outside = gesture;
	g_object_add_weak_pointer (G_OBJECT (gesture), (gpointer *) &self->outside);
}

static gboolean
font_key_pressed (GtkEventControllerKey *,
		  guint keyval,
		  guint /*keycode*/,
		  GdkModifierType /*state*/,
		  gpointer data)
{
	if (keyval != GDK_KEY_Escape)
		return FALSE;
	gtk_menu_button_popdown (GTK_MENU_BUTTON (static_cast<AbiFontCombo *> (data)->button));
	return TRUE;
}

static void
font_popover_closed (GtkPopover *,
		     AbiFontCombo *self)
{
	if (!self || !self->popup_shown)
		return;
	self->popup_shown = FALSE;
	font_combo_drop_outside (self);
	g_object_notify (G_OBJECT (self), "popup-shown");
	g_signal_emit (self, font_combo_signals[FONT_COMBO_POPUP_CLOSED], 0);
}

static void
font_popover_show (GtkWidget *,
		   AbiFontCombo *self)
{
	GdkRectangle area;
	graphene_point_t in = { 0, 0 };
	graphene_point_t out = { 0, 0 };
	GtkWidget *root;

	if (!self || self->popup_shown)
		return;
	self->popup_shown = TRUE;

	area.x = -1;
	area.y = 0;
	area.width = gtk_widget_get_width (GTK_WIDGET (self));
	area.height = gtk_widget_get_height (GTK_WIDGET (self));
	root = GTK_WIDGET (gtk_widget_get_root (GTK_WIDGET (self)));
	if (root && gtk_widget_compute_point (GTK_WIDGET (self), root, &in, &out)) {
		area.x = static_cast<int> (out.x) + area.width;
		area.y = static_cast<int> (out.y);
	}
	g_signal_emit (self, font_combo_signals[FONT_COMBO_POPUP_OPENED], 0, &area);
	g_object_notify (G_OBJECT (self), "popup-shown");

	if (self->scrolled) {
		int width = gtk_widget_get_width (GTK_WIDGET (self));
		if (width < 180)
			width = 180;
		gtk_scrolled_window_set_min_content_width (GTK_SCROLLED_WINDOW (self->scrolled), width);
	}
	font_combo_ensure_outside (self);
}

static void
font_popover_map (GtkWidget *,
		  AbiFontCombo *self)
{
	guint pos;

	if (!self || !self->list)
		return;
	gtk_widget_grab_focus (self->list);
	if (!self->selection)
		return;
	pos = gtk_single_selection_get_selected (self->selection);
	if (pos != GTK_INVALID_LIST_POSITION)
		gtk_list_view_scroll_to (GTK_LIST_VIEW (self->list), pos, GTK_LIST_SCROLL_NONE, nullptr);
}

static void
abi_font_combo_get_property (GObject *object,
			     guint prop_id,
			     GValue *value,
			     GParamSpec *pspec)
{
	AbiFontCombo *self = G_TYPE_CHECK_INSTANCE_CAST (object, abi_font_combo_get_type (), AbiFontCombo);

	switch (prop_id) {
	case PROP_POPUP_SHOWN:
		g_value_set_boolean (value, self->popup_shown);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
abi_font_combo_dispose (GObject *object)
{
	AbiFontCombo *self = G_TYPE_CHECK_INSTANCE_CAST (object, abi_font_combo_get_type (), AbiFontCombo);

	font_combo_drop_outside (self);
	g_clear_pointer (&self->active, g_free);
	self->strings = nullptr;
	self->selection = nullptr;
	G_OBJECT_CLASS (abi_font_combo_parent_class)->dispose (object);
}

static void
abi_font_combo_class_init (AbiFontComboClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	gobject_class->get_property = abi_font_combo_get_property;
	gobject_class->dispose = abi_font_combo_dispose;

	g_object_class_install_property (gobject_class, PROP_POPUP_SHOWN,
		g_param_spec_boolean ("popup-shown",
				      nullptr, nullptr,
				      FALSE,
				      G_PARAM_READABLE));

	font_combo_signals[FONT_COMBO_CHANGED] =
		g_signal_new ("changed",
			G_TYPE_FROM_CLASS (klass),
			G_SIGNAL_RUN_LAST,
			0, nullptr, nullptr, nullptr,
			G_TYPE_NONE, 0);

	font_combo_signals[FONT_COMBO_POPUP_OPENED] =
		g_signal_new ("popup-opened",
			G_TYPE_FROM_CLASS (klass),
			G_SIGNAL_RUN_LAST,
			0, nullptr, nullptr,
			g_cclosure_marshal_VOID__POINTER,
			G_TYPE_NONE, 1,
			G_TYPE_POINTER);

	font_combo_signals[FONT_COMBO_PRELIGHT] =
		g_signal_new ("prelight",
			G_TYPE_FROM_CLASS (klass),
			G_SIGNAL_RUN_LAST,
			0, nullptr, nullptr,
			g_cclosure_marshal_VOID__POINTER,
			G_TYPE_NONE, 1,
			G_TYPE_POINTER);

	font_combo_signals[FONT_COMBO_POPUP_CLOSED] =
		g_signal_new ("popup-closed",
			G_TYPE_FROM_CLASS (klass),
			G_SIGNAL_RUN_LAST,
			0, nullptr, nullptr,
			g_cclosure_marshal_VOID__VOID,
			G_TYPE_NONE, 0);
}

static void
abi_font_combo_init (AbiFontCombo *self)
{
	GtkStringList *strings;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;
	GtkEventController *keys;

	self->active = nullptr;
	self->outside = nullptr;
	self->popup_shown = FALSE;

	self->button = gtk_menu_button_new ();
	gtk_widget_set_hexpand (self->button, TRUE);
	gtk_widget_set_vexpand (self->button, FALSE);
	gtk_widget_set_valign (self->button, GTK_ALIGN_CENTER);
	gtk_widget_set_vexpand (GTK_WIDGET (self), FALSE);
	gtk_widget_set_valign (GTK_WIDGET (self), GTK_ALIGN_CENTER);
	self->label = gtk_label_new ("");
	gtk_label_set_xalign (GTK_LABEL (self->label), 0.0f);
	gtk_label_set_ellipsize (GTK_LABEL (self->label), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars (GTK_LABEL (self->label), 22);
	gtk_widget_set_hexpand (self->label, TRUE);
	gtk_menu_button_set_always_show_arrow (GTK_MENU_BUTTON (self->button), TRUE);
	gtk_menu_button_set_child (GTK_MENU_BUTTON (self->button), self->label);
	gtk_box_append (GTK_BOX (self), self->button);
	gtk_widget_set_size_request (GTK_WIDGET (self), 160, -1);

	strings = gtk_string_list_new (nullptr);
	selection = gtk_single_selection_new (G_LIST_MODEL (strings));
	gtk_single_selection_set_autoselect (selection, FALSE);
	gtk_single_selection_set_can_unselect (selection, TRUE);
	self->strings = strings;
	self->selection = selection;

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup", G_CALLBACK (font_setup), self);
	g_signal_connect (factory, "bind", G_CALLBACK (font_bind), nullptr);
	g_signal_connect (factory, "unbind", G_CALLBACK (font_unbind), nullptr);

	self->list = gtk_list_view_new (nullptr, nullptr);
	gtk_list_view_set_factory (GTK_LIST_VIEW (self->list), factory);
	gtk_list_view_set_model (GTK_LIST_VIEW (self->list), GTK_SELECTION_MODEL (selection));
	gtk_list_view_set_single_click_activate (GTK_LIST_VIEW (self->list), TRUE);
	g_signal_connect (self->list, "activate", G_CALLBACK (font_list_activate), self);
	g_object_unref (factory);
	g_object_unref (selection);

	self->scrolled = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (self->scrolled),
					GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (self->scrolled), self->list);
	gtk_scrolled_window_set_min_content_width (GTK_SCROLLED_WINDOW (self->scrolled), 180);
	gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (self->scrolled), 480);
	gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (self->scrolled), TRUE);

	self->popover = gtk_popover_new ();
	gtk_widget_set_visible (self->popover, FALSE);
	/* No seat grab: the preview window takes focus and would dismiss the popover. */
	gtk_popover_set_autohide (GTK_POPOVER (self->popover), FALSE);
	gtk_popover_set_child (GTK_POPOVER (self->popover), self->scrolled);
	gtk_menu_button_set_popover (GTK_MENU_BUTTON (self->button), self->popover);
	g_signal_connect (self->popover, "show", G_CALLBACK (font_popover_show), self);
	g_signal_connect (self->popover, "map", G_CALLBACK (font_popover_map), self);
	g_signal_connect (self->popover, "closed", G_CALLBACK (font_popover_closed), self);

	keys = gtk_event_controller_key_new ();
	g_signal_connect (keys, "key-pressed", G_CALLBACK (font_key_pressed), self);
	gtk_widget_add_controller (self->popover, keys);
}

gboolean
abi_font_combo_is (GtkWidget *widget)
{
	return abi_font_combo_from_widget (widget) != nullptr;
}

GtkWidget *
abi_font_combo_new (void)
{
	return GTK_WIDGET (g_object_new (abi_font_combo_get_type (), nullptr));
}

static void
font_combo_clear_active (AbiFontCombo *self)
{
	if (!self)
		return;
	if (self->selection)
		gtk_single_selection_set_selected (self->selection, GTK_INVALID_LIST_POSITION);
	g_clear_pointer (&self->active, g_free);
	if (self->label)
		gtk_label_set_text (GTK_LABEL (self->label), "");
}

gchar *
abi_font_combo_get_active_text (GtkWidget *widget)
{
	AbiFontCombo *self = abi_font_combo_from_widget (widget);
	if (!self || !self->active || AP_fontMenuIsSeparator (self->active))
		return nullptr;
	return g_strdup (self->active);
}

gboolean
abi_font_combo_set_active_text (GtkWidget *widget, const gchar *text)
{
	AbiFontCombo *self = abi_font_combo_from_widget (widget);
	guint n;
	guint i;

	if (!self)
		return FALSE;
	if (!text || !*text || AP_fontMenuIsSeparator (text)) {
		font_combo_clear_active (self);
		return FALSE;
	}
	if (!self->strings)
		return FALSE;
	n = g_list_model_get_n_items (G_LIST_MODEL (self->strings));
	for (i = 0; i < n; ++i) {
		const char *item = gtk_string_list_get_string (self->strings, i);
		if (item && strcmp (item, text) == 0 && !AP_fontMenuIsSeparator (item)) {
			gtk_single_selection_set_selected (self->selection, i);
			g_free (self->active);
			self->active = g_strdup (text);
			gtk_label_set_text (GTK_LABEL (self->label), text);
			return TRUE;
		}
	}
	return FALSE;
}

void
abi_font_combo_insert_font (GtkWidget *widget, const gchar *font, gboolean select)
{
	AbiFontCombo *self = abi_font_combo_from_widget (widget);
	if (!self || !self->strings || !font)
		return;
	gtk_string_list_append (self->strings, font);
	if (select && !AP_fontMenuIsSeparator (font))
		abi_font_combo_set_active_text (widget, font);
}

void
abi_font_combo_set_fonts (GtkWidget *widget, const gchar **fonts)
{
	AbiFontCombo *self = abi_font_combo_from_widget (widget);
	guint existing;
	guint count;
	guint i;
	const char **add;

	if (!self || !self->strings)
		return;

	font_combo_clear_active (self);
	existing = g_list_model_get_n_items (G_LIST_MODEL (self->strings));
	if (!fonts) {
		if (existing > 0)
			gtk_string_list_splice (self->strings, 0, existing, nullptr);
		return;
	}

	count = 0;
	for (const gchar **font = fonts; *font; ++font)
		++count;
	add = g_new (const char *, count + 1);
	for (i = 0; i < count; ++i)
		add[i] = fonts[i];
	add[count] = nullptr;
	gtk_string_list_splice (self->strings, 0, existing, add);
	g_free (add);
}

