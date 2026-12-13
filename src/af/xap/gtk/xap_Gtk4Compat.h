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

/* GtkCheckButton n'hérite plus de GtkButton en GTK 4 : les libellés
 * passent par gtk_check_button_set_label. En GTK 3, le bouton suffit. */
static inline void abi_gtk_set_buttonish_use_underline(GtkWidget * widget, gboolean use)
{
	if (!widget)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_CHECK_BUTTON(widget))
	{
		gtk_check_button_set_use_underline(GTK_CHECK_BUTTON(widget), use);
		return;
	}
#endif
	if (GTK_IS_BUTTON(widget))
		gtk_button_set_use_underline(GTK_BUTTON(widget), use);
}

static inline void abi_gtk_set_buttonish_label(GtkWidget * widget, const char * label)
{
	if (!widget)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_CHECK_BUTTON(widget))
	{
		gtk_check_button_set_label(GTK_CHECK_BUTTON(widget), label ? label : "");
		return;
	}
#endif
	if (GTK_IS_BUTTON(widget))
		gtk_button_set_label(GTK_BUTTON(widget), label ? label : "");
}

static inline const char * abi_gtk_get_buttonish_label(GtkWidget * widget)
{
	if (!widget)
		return nullptr;
#if GTK_CHECK_VERSION(4, 0, 0)
	if (GTK_IS_CHECK_BUTTON(widget))
		return gtk_check_button_get_label(GTK_CHECK_BUTTON(widget));
#endif
	if (GTK_IS_BUTTON(widget))
		return gtk_button_get_label(GTK_BUTTON(widget));
	return nullptr;
}

/* border-width a disparu en GTK 4 : la marge intérieure devient une marge du widget. */
static inline void abi_gtk_set_border_margin(GtkWidget * widget, int px)
{
	if (!widget || px < 0)
		return;
#if GTK_CHECK_VERSION(4, 0, 0)
	gtk_widget_set_margin_top(widget, px);
	gtk_widget_set_margin_bottom(widget, px);
	gtk_widget_set_margin_start(widget, px);
	gtk_widget_set_margin_end(widget, px);
#else
	g_object_set(G_OBJECT(widget), "border-width", px, nullptr);
#endif
}

#if GTK_CHECK_VERSION(4, 0, 0)

using AtkRole = GtkAccessibleRole;
#ifndef ATK_ROLE_DIALOG
#define ATK_ROLE_DIALOG GTK_ACCESSIBLE_ROLE_DIALOG
#endif
#ifndef ATK_ROLE_ALERT
#define ATK_ROLE_ALERT GTK_ACCESSIBLE_ROLE_ALERT
#endif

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

static inline GtkWidget * abi_gtk_widget_get_toplevel(GtkWidget * widget)
{
	return widget ? GTK_WIDGET(gtk_widget_get_root(widget)) : nullptr;
}

static inline GtkWidget * abi_gtk_button_get_child(GtkWidget * button)
{
	if (!button)
		return nullptr;
	if (GTK_IS_BUTTON(button))
		return gtk_button_get_child(GTK_BUTTON(button));
	return gtk_widget_get_first_child(button);
}

GtkWidget * abi_gtk_combo_text_get_entry(GtkWidget * combo);

static inline GtkWidget * abi_gtk_combo_box_get_child(GtkWidget * combo)
{
	if (!combo)
		return nullptr;
	GtkWidget * entry = abi_gtk_combo_text_get_entry(combo);
	if (entry)
		return entry;
	if (GTK_IS_COMBO_BOX(combo))
		return gtk_combo_box_get_child(GTK_COMBO_BOX(combo));
	return nullptr;
}

static inline GtkWidget * abi_gtk_image_new_from_icon_name(const char * icon_name)
{
	return gtk_image_new_from_icon_name(icon_name);
}

static inline void abi_gtk_button_set_icon_widget(GtkWidget * btn, GtkWidget * icon)
{
	gtk_button_set_has_frame(GTK_BUTTON(btn), FALSE);
	gtk_button_set_child(GTK_BUTTON(btn), icon);
}

static inline GtkWidget * abi_gtk_scrolled_window_new(void)
{
	return gtk_scrolled_window_new();
}

static inline void abi_gtk_scrolled_window_set_child(GtkWidget * sw, GtkWidget * child)
{
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), child);
}

static inline void abi_gtk_frame_set_child(GtkWidget * frame, GtkWidget * child)
{
	gtk_frame_set_child(GTK_FRAME(frame), child);
}

static inline void abi_gtk_widget_get_allocation(GtkWidget * widget, GtkAllocation * alloc)
{
	alloc->x = 0;
	alloc->y = 0;
	alloc->width = 0;
	alloc->height = 0;
	if (!widget)
		return;
	alloc->width = gtk_widget_get_width(widget);
	alloc->height = gtk_widget_get_height(widget);
	GtkWidget * parent = gtk_widget_get_parent(widget);
	graphene_point_t in = { 0, 0 };
	graphene_point_t out = { 0, 0 };
	if (parent && gtk_widget_compute_point(widget, parent, &in, &out))
	{
		alloc->x = static_cast<int>(out.x);
		alloc->y = static_cast<int>(out.y);
	}
}

static inline void abi_gtk_box_reorder_child(GtkBox * box, GtkWidget * child, int position)
{
	GtkWidget * prev = nullptr;
	GtkWidget * iter = gtk_widget_get_first_child(GTK_WIDGET(box));
	int index = 0;
	while (iter && index < position)
	{
		if (iter != child)
		{
			prev = iter;
			index++;
		}
		iter = gtk_widget_get_next_sibling(iter);
	}
	gtk_box_reorder_child_after(box, child, prev);
}

static inline GtkWidget * abi_gtk_image_new_from_icon_name_button(const char * icon_name)
{
	return gtk_image_new_from_icon_name(icon_name);
}

static inline void abi_gtk_button_set_image(GtkWidget * button, GtkWidget * image)
{
	GtkWidget * label = gtk_button_get_child(GTK_BUTTON(button));
	if (label)
		g_object_ref(label);
	if (label)
		gtk_widget_unparent(label);
	GtkWidget * box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_box_append(GTK_BOX(box), image);
	if (label)
	{
		gtk_box_append(GTK_BOX(box), label);
		g_object_unref(label);
	}
	gtk_button_set_child(GTK_BUTTON(button), box);
}

static inline GtkWidget * abi_gtk_radio_button_new(GtkWidget * group_member, const char * label)
{
	GtkWidget * button = gtk_check_button_new_with_label(label ? label : "");
	if (group_member)
		gtk_check_button_set_group(GTK_CHECK_BUTTON(button), GTK_CHECK_BUTTON(group_member));
	return button;
}

static inline gboolean abi_gtk_is_toggle(GtkWidget * widget)
{
	return widget && (GTK_IS_CHECK_BUTTON(widget) || GTK_IS_TOGGLE_BUTTON(widget));
}

static inline void abi_gtk_toggle_set_active(GtkWidget * widget, gboolean active)
{
	if (!widget)
		return;
	if (GTK_IS_CHECK_BUTTON(widget))
		gtk_check_button_set_active(GTK_CHECK_BUTTON(widget), active);
	else if (GTK_IS_TOGGLE_BUTTON(widget))
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(widget), active);
}

static inline gboolean abi_gtk_toggle_get_active(GtkWidget * widget)
{
	if (!widget)
		return FALSE;
	if (GTK_IS_CHECK_BUTTON(widget))
		return gtk_check_button_get_active(GTK_CHECK_BUTTON(widget));
	if (GTK_IS_TOGGLE_BUTTON(widget))
		return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));
	return FALSE;
}

static inline void abi_gtk_widget_unparent(GtkWidget * child)
{
	if (child)
		gtk_widget_unparent(child);
}

static inline gint abi_gtk_dialog_run(GtkDialog * dialog)
{
	struct DialogRunData {
		GMainLoop * loop;
		gint response;
	} data = { g_main_loop_new(nullptr, FALSE), GTK_RESPONSE_NONE };

	auto on_response = +[](GtkDialog *, gint response_id, gpointer user_data) {
		auto * d = static_cast<DialogRunData *>(user_data);
		d->response = response_id;
		if (g_main_loop_is_running(d->loop))
			g_main_loop_quit(d->loop);
	};
	auto on_close = +[](GtkWindow *, gpointer user_data) -> gboolean {
		auto * d = static_cast<DialogRunData *>(user_data);
		d->response = GTK_RESPONSE_DELETE_EVENT;
		if (g_main_loop_is_running(d->loop))
			g_main_loop_quit(d->loop);
		return TRUE;
	};

	gulong sig_resp = g_signal_connect(dialog, "response", G_CALLBACK(on_response), &data);
	gulong sig_close = g_signal_connect(dialog, "close-request", G_CALLBACK(on_close), &data);
	gtk_window_present(GTK_WINDOW(dialog));
	g_main_loop_run(data.loop);
	g_signal_handler_disconnect(dialog, sig_resp);
	g_signal_handler_disconnect(dialog, sig_close);
	g_main_loop_unref(data.loop);
	return data.response;
}

static inline void abi_gtk_color_button_get_rgba(GtkWidget * btn, GdkRGBA * rgba)
{
	if (!btn || !rgba)
		return;
#if GTK_CHECK_VERSION(4, 10, 0)
	if (GTK_IS_COLOR_DIALOG_BUTTON(btn))
	{
		const GdkRGBA * c = gtk_color_dialog_button_get_rgba(GTK_COLOR_DIALOG_BUTTON(btn));
		if (c)
			*rgba = *c;
	}
#else
	gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(btn), rgba);
#endif
}

static inline void abi_gtk_color_button_set_rgba(GtkWidget * btn, const GdkRGBA * rgba)
{
	if (!btn || !rgba)
		return;
#if GTK_CHECK_VERSION(4, 10, 0)
	if (GTK_IS_COLOR_DIALOG_BUTTON(btn))
		gtk_color_dialog_button_set_rgba(GTK_COLOR_DIALOG_BUTTON(btn), rgba);
#else
	gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(btn), rgba);
#endif
}

static inline void abi_gtk4_begin_file_drag(GtkWidget * widget,
                                            const char * filePath,
                                            const void * extraData,
                                            gsize extraLen,
                                            const char * extraMime,
                                            double x,
                                            double y)
{
	if (!widget || !filePath)
		return;
	GtkNative * native = gtk_widget_get_native(widget);
	if (!native)
		return;
	GdkSurface * surface = gtk_native_get_surface(native);
	GdkDisplay * display = gtk_widget_get_display(widget);
	GdkSeat * seat = display ? gdk_display_get_default_seat(display) : nullptr;
	GdkDevice * pointer = seat ? gdk_seat_get_pointer(seat) : nullptr;
	if (!surface || !pointer)
		return;

	GFile * file = g_file_new_for_path(filePath);
	GdkContentProvider * uriProvider = gdk_content_provider_new_typed(G_TYPE_FILE, file);
	g_object_unref(file);

	GdkContentProvider * provider = uriProvider;
	if (extraData && extraLen > 0 && extraMime)
	{
		GBytes * bytes = g_bytes_new(extraData, extraLen);
		GdkContentProvider * extraProvider = gdk_content_provider_new_for_bytes(extraMime, bytes);
		g_bytes_unref(bytes);
		GdkContentProvider * providers[2] = { extraProvider, uriProvider };
		provider = gdk_content_provider_new_union(providers, 2);
	}

	GdkDrag * drag = gdk_drag_begin(surface, pointer, provider, GDK_ACTION_COPY, x, y);
	if (drag)
		g_object_unref(drag);
	g_object_unref(provider);
}

static inline void abi_gtk_window_dialog_response(GtkWidget * dialog, gint response_id)
{
	if (!dialog)
		return;
	g_object_set_data(G_OBJECT(dialog), "abi-response", GINT_TO_POINTER(response_id));
	GMainLoop * loop = static_cast<GMainLoop *>(g_object_get_data(G_OBJECT(dialog), "abi-run-loop"));
	if (loop && g_main_loop_is_running(loop))
		g_main_loop_quit(loop);
	using RespCb = void (*)(GtkWidget *, gint, gpointer);
	auto cb = reinterpret_cast<RespCb>(g_object_get_data(G_OBJECT(dialog), "abi-response-cb"));
	if (cb)
	{
		gpointer ud = g_object_get_data(G_OBJECT(dialog), "abi-response-ud");
		cb(dialog, response_id, ud);
	}
}

static inline void abi_gtk_window_dialog_connect_response(GtkWidget * dialog,
                                                          void (*callback)(GtkWidget *, gint, gpointer),
                                                          gpointer user_data)
{
	if (!dialog || !callback)
		return;
	g_object_set_data(G_OBJECT(dialog), "abi-response-cb", reinterpret_cast<gpointer>(callback));
	g_object_set_data(G_OBJECT(dialog), "abi-response-ud", user_data);
	auto on_close = +[](GtkWindow * w, gpointer) -> gboolean {
		abi_gtk_window_dialog_response(GTK_WIDGET(w), GTK_RESPONSE_DELETE_EVENT);
		return TRUE;
	};
	g_signal_connect(dialog, "close-request", G_CALLBACK(on_close), nullptr);
}

#if GTK_CHECK_VERSION(4, 10, 0)
static inline void abi_gtk_alert_ok(GtkWindow * parent, const char * message, const char * button_label)
{
	GtkAlertDialog * alert = gtk_alert_dialog_new("%s", message ? message : "");
	gtk_alert_dialog_set_modal(alert, TRUE);
	const char * labels[2] = { (button_label && *button_label) ? button_label : "OK", nullptr };
	gtk_alert_dialog_set_buttons(alert, labels);
	gtk_alert_dialog_set_default_button(alert, 0);
	gtk_alert_dialog_set_cancel_button(alert, 0);
	GMainLoop * loop = g_main_loop_new(nullptr, FALSE);
	auto on_done = +[](GObject * source, GAsyncResult * res, gpointer ud) {
		(void)gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, nullptr);
		auto * l = static_cast<GMainLoop *>(ud);
		if (l && g_main_loop_is_running(l))
			g_main_loop_quit(l);
	};
	gtk_alert_dialog_choose(alert, parent, nullptr, on_done, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
	g_object_unref(alert);
}
#endif

static inline GtkWidget * abi_gtk_window_dialog_new(const char * title, GtkWindow * parent, bool modal)
{
	GtkWidget * win = gtk_window_new();
	if (title)
		gtk_window_set_title(GTK_WINDOW(win), title);
	if (parent)
	{
		gtk_window_set_transient_for(GTK_WINDOW(win), parent);
		gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
	}
	if (modal)
		gtk_window_set_modal(GTK_WINDOW(win), TRUE);

	GtkWidget * root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_margin_top(root, 12);
	gtk_widget_set_margin_bottom(root, 12);
	gtk_widget_set_margin_start(root, 12);
	gtk_widget_set_margin_end(root, 12);
	gtk_window_set_child(GTK_WINDOW(win), root);

	GtkWidget * content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_hexpand(content, TRUE);
	gtk_widget_set_vexpand(content, TRUE);
	gtk_box_append(GTK_BOX(root), content);

	GtkWidget * actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign(actions, GTK_ALIGN_END);
	gtk_box_append(GTK_BOX(root), actions);

	g_object_set_data(G_OBJECT(win), "abi-content-area", content);
	g_object_set_data(G_OBJECT(win), "abi-action-area", actions);
	g_object_set_data(G_OBJECT(win), "abi-response", GINT_TO_POINTER(GTK_RESPONSE_NONE));
	return win;
}

static inline GtkWidget * abi_gtk_window_dialog_get_content_area(GtkWidget * dialog)
{
	if (!dialog)
		return nullptr;
	return GTK_WIDGET(g_object_get_data(G_OBJECT(dialog), "abi-content-area"));
}

static inline GtkWidget * abi_gtk_window_dialog_add_button(GtkWidget * dialog, const char * label, gint response_id)
{
	if (!dialog)
		return nullptr;
	GtkWidget * actions = GTK_WIDGET(g_object_get_data(G_OBJECT(dialog), "abi-action-area"));
	if (!actions)
		return nullptr;
	GtkWidget * btn = gtk_button_new_with_mnemonic(label ? label : "");
	g_object_set_data(G_OBJECT(btn), "abi-dialog", dialog);
	g_object_set_data(G_OBJECT(btn), "abi-response-id", GINT_TO_POINTER(response_id));
	auto on_clicked = +[](GtkButton * b, gpointer) {
		GtkWidget * dlg = GTK_WIDGET(g_object_get_data(G_OBJECT(b), "abi-dialog"));
		const gint resp = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "abi-response-id"));
		abi_gtk_window_dialog_response(dlg, resp);
	};
	g_signal_connect(btn, "clicked", G_CALLBACK(on_clicked), nullptr);
	if (response_id == GTK_RESPONSE_ACCEPT || response_id == GTK_RESPONSE_OK)
		gtk_widget_add_css_class(btn, "suggested-action");
	gtk_box_append(GTK_BOX(actions), btn);
	return btn;
}

static inline gint abi_gtk_window_dialog_run(GtkWidget * dialog)
{
	if (!dialog)
		return GTK_RESPONSE_NONE;
	GMainLoop * loop = g_main_loop_new(nullptr, FALSE);
	g_object_set_data(G_OBJECT(dialog), "abi-run-loop", loop);
	g_object_set_data(G_OBJECT(dialog), "abi-response", GINT_TO_POINTER(GTK_RESPONSE_NONE));

	auto on_close = +[](GtkWindow * w, gpointer) -> gboolean {
		abi_gtk_window_dialog_response(GTK_WIDGET(w), GTK_RESPONSE_DELETE_EVENT);
		return TRUE;
	};
	const gulong sig_close = g_signal_connect(dialog, "close-request", G_CALLBACK(on_close), nullptr);
	gtk_window_present(GTK_WINDOW(dialog));
	g_main_loop_run(loop);
	g_signal_handler_disconnect(dialog, sig_close);
	g_object_set_data(G_OBJECT(dialog), "abi-run-loop", nullptr);
	g_main_loop_unref(loop);
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(dialog), "abi-response"));
}

static inline gboolean abi_gtk_is_window_dialog(GtkWidget * dialog)
{
	return dialog && g_object_get_data(G_OBJECT(dialog), "abi-content-area") != nullptr;
}

static inline GtkWidget * abi_gtk_dialog_get_content_area(GtkWidget * dialog)
{
	if (!dialog)
		return nullptr;
	if (abi_gtk_is_window_dialog(dialog))
		return abi_gtk_window_dialog_get_content_area(dialog);
	return gtk_dialog_get_content_area(GTK_DIALOG(dialog));
}

static inline GtkWidget * abi_gtk_dialog_add_button(GtkWidget * dialog, const char * label, gint response_id)
{
	if (!dialog)
		return nullptr;
	if (abi_gtk_is_window_dialog(dialog))
		return abi_gtk_window_dialog_add_button(dialog, label, response_id);
	return gtk_dialog_add_button(GTK_DIALOG(dialog), label ? label : "", response_id);
}

static inline void abi_gtk_dialog_response(GtkWidget * dialog, gint response_id)
{
	if (!dialog)
		return;
	if (abi_gtk_is_window_dialog(dialog))
	{
		abi_gtk_window_dialog_response(dialog, response_id);
		return;
	}
	gtk_dialog_response(GTK_DIALOG(dialog), response_id);
}

static inline void abi_gtk_dialog_set_default_response(GtkWidget * dialog, gint response_id)
{
	if (!dialog)
		return;
	if (abi_gtk_is_window_dialog(dialog))
	{
		GtkWidget * actions = GTK_WIDGET(g_object_get_data(G_OBJECT(dialog), "abi-action-area"));
		if (actions)
		{
			for (GtkWidget * child = gtk_widget_get_first_child(actions);
			     child != nullptr;
			     child = gtk_widget_get_next_sibling(child))
			{
				if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "abi-response-id")) == response_id)
				{
					gtk_window_set_default_widget(GTK_WINDOW(dialog), child);
					break;
				}
			}
		}
		return;
	}
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), response_id);
}

static inline void abi_gtk_dialog_set_response_sensitive(GtkWidget * dialog, gint response_id, gboolean sensitive)
{
	if (!dialog)
		return;
	if (abi_gtk_is_window_dialog(dialog))
	{
		GtkWidget * actions = GTK_WIDGET(g_object_get_data(G_OBJECT(dialog), "abi-action-area"));
		if (actions)
		{
			for (GtkWidget * child = gtk_widget_get_first_child(actions);
			     child != nullptr;
			     child = gtk_widget_get_next_sibling(child))
			{
				if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(child), "abi-response-id")) == response_id)
					gtk_widget_set_sensitive(child, sensitive);
			}
		}
		return;
	}
	gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), response_id, sensitive);
}

static inline gint abi_gtk_dialog_run_widget(GtkWidget * dialog)
{
	if (!dialog)
		return GTK_RESPONSE_NONE;
	if (abi_gtk_is_window_dialog(dialog))
		return abi_gtk_window_dialog_run(dialog);
	return abi_gtk_dialog_run(GTK_DIALOG(dialog));
}

static inline void abi_gtk_dialog_connect_response(GtkWidget * dialog, GCallback callback, gpointer user_data)
{
	if (!dialog || !callback)
		return;
	if (abi_gtk_is_window_dialog(dialog))
	{
		abi_gtk_window_dialog_connect_response(
			dialog,
			reinterpret_cast<void (*)(GtkWidget *, gint, gpointer)>(callback),
			user_data);
		return;
	}
	g_signal_connect(G_OBJECT(dialog), "response", callback, user_data);
}

static inline GtkWidget * abi_gtk_dropdown_new(void)
{
	GtkStringList * list = gtk_string_list_new(nullptr);
	return gtk_drop_down_new(G_LIST_MODEL(list), nullptr);
}

static inline GtkStringList * abi_gtk_dropdown_ensure_list(GtkWidget * w)
{
	if (!w || !GTK_IS_DROP_DOWN(w))
		return nullptr;
	GListModel * model = gtk_drop_down_get_model(GTK_DROP_DOWN(w));
	if (model && GTK_IS_STRING_LIST(model))
		return GTK_STRING_LIST(model);
	GtkStringList * list = gtk_string_list_new(nullptr);
	gtk_drop_down_set_model(GTK_DROP_DOWN(w), G_LIST_MODEL(list));
	g_object_unref(list);
	return GTK_STRING_LIST(gtk_drop_down_get_model(GTK_DROP_DOWN(w)));
}

static inline void abi_gtk_dropdown_append(GtkWidget * w, const char * text)
{
	GtkStringList * list = abi_gtk_dropdown_ensure_list(w);
	if (list)
		gtk_string_list_append(list, text ? text : "");
}

static inline void abi_gtk_dropdown_append_id(GtkWidget * w, const char * id, const char * text)
{
	abi_gtk_dropdown_append(w, text);
	if (!w)
		return;
	GPtrArray * ids = static_cast<GPtrArray *>(g_object_get_data(G_OBJECT(w), "abi-dropdown-ids"));
	if (!ids)
	{
		ids = g_ptr_array_new_with_free_func(g_free);
		g_object_set_data_full(G_OBJECT(w), "abi-dropdown-ids", ids,
		                       reinterpret_cast<GDestroyNotify>(g_ptr_array_unref));
	}
	g_ptr_array_add(ids, g_strdup(id ? id : ""));
}

static inline void abi_gtk_dropdown_remove_all(GtkWidget * w)
{
	if (!w || !GTK_IS_DROP_DOWN(w))
		return;
	GtkStringList * list = gtk_string_list_new(nullptr);
	gtk_drop_down_set_model(GTK_DROP_DOWN(w), G_LIST_MODEL(list));
	g_object_unref(list);
	g_object_set_data(G_OBJECT(w), "abi-dropdown-ids", nullptr);
}

static inline gint abi_gtk_dropdown_get_active(GtkWidget * w)
{
	if (!w)
		return -1;
	if (GTK_IS_DROP_DOWN(w))
	{
		const guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(w));
		return (sel == GTK_INVALID_LIST_POSITION) ? -1 : static_cast<gint>(sel);
	}
	return gtk_combo_box_get_active(GTK_COMBO_BOX(w));
}

static inline void abi_gtk_dropdown_set_active(GtkWidget * w, gint index)
{
	if (!w)
		return;
	if (GTK_IS_DROP_DOWN(w))
	{
		gtk_drop_down_set_selected(GTK_DROP_DOWN(w),
		                           index < 0 ? GTK_INVALID_LIST_POSITION : static_cast<guint>(index));
		return;
	}
	gtk_combo_box_set_active(GTK_COMBO_BOX(w), index);
}

static inline gchar * abi_gtk_dropdown_get_active_text(GtkWidget * w)
{
	if (!w || !GTK_IS_DROP_DOWN(w))
		return nullptr;
	GObject * item = G_OBJECT(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(w)));
	if (item && GTK_IS_STRING_OBJECT(item))
		return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
	return nullptr;
}

static inline const char * abi_gtk_dropdown_get_active_id(GtkWidget * w)
{
	if (!w || !GTK_IS_DROP_DOWN(w))
		return nullptr;
	const gint idx = abi_gtk_dropdown_get_active(w);
	if (idx < 0)
		return nullptr;
	GPtrArray * ids = static_cast<GPtrArray *>(g_object_get_data(G_OBJECT(w), "abi-dropdown-ids"));
	if (ids && static_cast<guint>(idx) < ids->len)
		return static_cast<const char *>(g_ptr_array_index(ids, static_cast<guint>(idx)));
	GObject * item = G_OBJECT(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(w)));
	if (item && GTK_IS_STRING_OBJECT(item))
		return gtk_string_object_get_string(GTK_STRING_OBJECT(item));
	return nullptr;
}

static inline gboolean abi_gtk_dropdown_set_active_id(GtkWidget * w, const char * id)
{
	if (!w || !GTK_IS_DROP_DOWN(w) || !id)
		return FALSE;
	GPtrArray * ids = static_cast<GPtrArray *>(g_object_get_data(G_OBJECT(w), "abi-dropdown-ids"));
	if (ids)
	{
		for (guint i = 0; i < ids->len; ++i)
		{
			if (g_strcmp0(static_cast<const char *>(g_ptr_array_index(ids, i)), id) == 0)
			{
				gtk_drop_down_set_selected(GTK_DROP_DOWN(w), i);
				return TRUE;
			}
		}
	}
	return FALSE;
}

static inline gulong abi_gtk_dropdown_connect_changed(GtkWidget * w,
                                                      GCallback callback,
                                                      gpointer user_data)
{
	if (!w || !callback)
		return 0;
	if (!GTK_IS_DROP_DOWN(w))
		return g_signal_connect(G_OBJECT(w), "changed", callback, user_data);
	struct DropDownCbData {
		void (*cb)(GtkWidget *, gpointer);
		gpointer ud;
	};
	auto * d = new DropDownCbData{ reinterpret_cast<void (*)(GtkWidget *, gpointer)>(callback), user_data };
	auto on_notify = +[](GObject * obj, GParamSpec *, gpointer data) {
		auto * dd = static_cast<DropDownCbData *>(data);
		dd->cb(GTK_WIDGET(obj), dd->ud);
	};
	auto destroy_data = +[](gpointer data, GClosure *) {
		delete static_cast<DropDownCbData *>(data);
	};
	return g_signal_connect_data(w, "notify::selected", G_CALLBACK(on_notify), d, destroy_data, GConnectFlags(0));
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

static inline GtkWidget * abi_gtk_widget_get_toplevel(GtkWidget * widget)
{
	return widget ? gtk_widget_get_toplevel(widget) : nullptr;
}

static inline GtkWidget * abi_gtk_button_get_child(GtkWidget * button)
{
	return button ? gtk_bin_get_child(GTK_BIN(button)) : nullptr;
}

GtkWidget * abi_gtk_combo_text_get_entry(GtkWidget * combo);

static inline GtkWidget * abi_gtk_combo_box_get_child(GtkWidget * combo)
{
	if (!combo)
		return nullptr;
	GtkWidget * entry = abi_gtk_combo_text_get_entry(combo);
	if (entry)
		return entry;
	if (GTK_IS_COMBO_BOX(combo))
		return gtk_bin_get_child(GTK_BIN(combo));
	return nullptr;
}

static inline GtkWidget * abi_gtk_image_new_from_icon_name(const char * icon_name)
{
	return gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_LARGE_TOOLBAR);
}

static inline void abi_gtk_button_set_icon_widget(GtkWidget * btn, GtkWidget * icon)
{
	gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
	gtk_button_set_image(GTK_BUTTON(btn), icon);
}

static inline GtkWidget * abi_gtk_scrolled_window_new(void)
{
	return gtk_scrolled_window_new(nullptr, nullptr);
}

static inline void abi_gtk_scrolled_window_set_child(GtkWidget * sw, GtkWidget * child)
{
	gtk_container_add(GTK_CONTAINER(sw), child);
}

static inline void abi_gtk_frame_set_child(GtkWidget * frame, GtkWidget * child)
{
	gtk_container_add(GTK_CONTAINER(frame), child);
}

static inline void abi_gtk_widget_get_allocation(GtkWidget * widget, GtkAllocation * alloc)
{
	gtk_widget_get_allocation(widget, alloc);
}

static inline void abi_gtk_box_reorder_child(GtkBox * box, GtkWidget * child, int position)
{
	gtk_box_reorder_child(box, child, position);
}

static inline GtkWidget * abi_gtk_image_new_from_icon_name_button(const char * icon_name)
{
	return gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_BUTTON);
}

static inline void abi_gtk_button_set_image(GtkWidget * button, GtkWidget * image)
{
	gtk_button_set_image(GTK_BUTTON(button), image);
}

static inline GtkWidget * abi_gtk_radio_button_new(GtkWidget * group_member, const char * label)
{
	GSList * group = nullptr;
	if (group_member)
		group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(group_member));
	return gtk_radio_button_new_with_label(group, label);
}

static inline gboolean abi_gtk_is_toggle(GtkWidget * widget)
{
	return widget && GTK_IS_TOGGLE_BUTTON(widget);
}

static inline void abi_gtk_toggle_set_active(GtkWidget * widget, gboolean active)
{
	if (widget)
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(widget), active);
}

static inline gboolean abi_gtk_toggle_get_active(GtkWidget * widget)
{
	return widget ? gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget)) : FALSE;
}

static inline void abi_gtk_widget_unparent(GtkWidget * child)
{
	if (child && gtk_widget_get_parent(child))
		gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(child)), child);
}

static inline gint abi_gtk_dialog_run(GtkDialog * dialog)
{
	return gtk_dialog_run(dialog);
}

static inline void abi_gtk_color_button_get_rgba(GtkWidget * btn, GdkRGBA * rgba)
{
	if (btn && rgba)
		gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(btn), rgba);
}

static inline void abi_gtk_color_button_set_rgba(GtkWidget * btn, const GdkRGBA * rgba)
{
	if (btn && rgba)
		gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(btn), rgba);
}

static inline GtkWidget * abi_gtk_window_dialog_new(const char * title, GtkWindow * parent, bool modal)
{
	GtkWidget * dlg = gtk_dialog_new();
	if (title)
		gtk_window_set_title(GTK_WINDOW(dlg), title);
	if (parent)
	{
		gtk_window_set_transient_for(GTK_WINDOW(dlg), parent);
		gtk_window_set_destroy_with_parent(GTK_WINDOW(dlg), TRUE);
	}
	if (modal)
		gtk_window_set_modal(GTK_WINDOW(dlg), TRUE);
	return dlg;
}

static inline GtkWidget * abi_gtk_window_dialog_get_content_area(GtkWidget * dialog)
{
	return dialog ? gtk_dialog_get_content_area(GTK_DIALOG(dialog)) : nullptr;
}

static inline GtkWidget * abi_gtk_window_dialog_add_button(GtkWidget * dialog, const char * label, gint response_id)
{
	return dialog ? gtk_dialog_add_button(GTK_DIALOG(dialog), label ? label : "", response_id) : nullptr;
}

static inline void abi_gtk_window_dialog_response(GtkWidget * dialog, gint response_id)
{
	if (dialog)
		gtk_dialog_response(GTK_DIALOG(dialog), response_id);
}

static inline void abi_gtk_window_dialog_connect_response(GtkWidget * dialog,
                                                          void (*callback)(GtkWidget *, gint, gpointer),
                                                          gpointer user_data)
{
	if (dialog && callback)
		g_signal_connect(G_OBJECT(dialog), "response", G_CALLBACK(callback), user_data);
}

static inline gint abi_gtk_window_dialog_run(GtkWidget * dialog)
{
	return dialog ? gtk_dialog_run(GTK_DIALOG(dialog)) : GTK_RESPONSE_NONE;
}

static inline GtkWidget * abi_gtk_dialog_get_content_area(GtkWidget * dialog)
{
	return dialog ? gtk_dialog_get_content_area(GTK_DIALOG(dialog)) : nullptr;
}

static inline GtkWidget * abi_gtk_dialog_add_button(GtkWidget * dialog, const char * label, gint response_id)
{
	return dialog ? gtk_dialog_add_button(GTK_DIALOG(dialog), label ? label : "", response_id) : nullptr;
}

static inline void abi_gtk_dialog_response(GtkWidget * dialog, gint response_id)
{
	if (dialog)
		gtk_dialog_response(GTK_DIALOG(dialog), response_id);
}

static inline void abi_gtk_dialog_set_default_response(GtkWidget * dialog, gint response_id)
{
	if (dialog)
		gtk_dialog_set_default_response(GTK_DIALOG(dialog), response_id);
}

static inline void abi_gtk_dialog_set_response_sensitive(GtkWidget * dialog, gint response_id, gboolean sensitive)
{
	if (dialog)
		gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), response_id, sensitive);
}

static inline gint abi_gtk_dialog_run_widget(GtkWidget * dialog)
{
	return dialog ? gtk_dialog_run(GTK_DIALOG(dialog)) : GTK_RESPONSE_NONE;
}

static inline void abi_gtk_dialog_connect_response(GtkWidget * dialog, GCallback callback, gpointer user_data)
{
	if (dialog && callback)
		g_signal_connect(G_OBJECT(dialog), "response", callback, user_data);
}

static inline GtkWidget * abi_gtk_dropdown_new(void)
{
	return gtk_combo_box_text_new();
}

static inline void abi_gtk_dropdown_append(GtkWidget * w, const char * text)
{
	if (w)
		gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(w), text ? text : "");
}

static inline void abi_gtk_dropdown_append_id(GtkWidget * w, const char * id, const char * text)
{
	if (w)
		gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(w), id, text ? text : "");
}

static inline void abi_gtk_dropdown_remove_all(GtkWidget * w)
{
	if (w)
		gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(w));
}

static inline gint abi_gtk_dropdown_get_active(GtkWidget * w)
{
	return w ? gtk_combo_box_get_active(GTK_COMBO_BOX(w)) : -1;
}

static inline void abi_gtk_dropdown_set_active(GtkWidget * w, gint index)
{
	if (w)
		gtk_combo_box_set_active(GTK_COMBO_BOX(w), index);
}

static inline gchar * abi_gtk_dropdown_get_active_text(GtkWidget * w)
{
	return w ? gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(w)) : nullptr;
}

static inline const char * abi_gtk_dropdown_get_active_id(GtkWidget * w)
{
	return w ? gtk_combo_box_get_active_id(GTK_COMBO_BOX(w)) : nullptr;
}

static inline gboolean abi_gtk_dropdown_set_active_id(GtkWidget * w, const char * id)
{
	return (w && id) ? gtk_combo_box_set_active_id(GTK_COMBO_BOX(w), id) : FALSE;
}

static inline gulong abi_gtk_dropdown_connect_changed(GtkWidget * w,
                                                      GCallback callback,
                                                      gpointer user_data)
{
	return (w && callback) ? g_signal_connect(G_OBJECT(w), "changed", callback, user_data) : 0;
}

#endif /* GTK_CHECK_VERSION(4, 0, 0) */

#endif /* XAP_GTK4_COMPAT_H */
