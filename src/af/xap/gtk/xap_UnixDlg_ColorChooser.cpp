/* AbiWord
 * Copyright (C) 2013-2016 Hubert Figuiere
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


#include "xap_UnixDlg_ColorChooser.h"
#include "xap_Gtk4Compat.h"


struct AbiColorDialogState
{
	GMainLoop * loop;
	GdkRGBA result;
	bool accepted;
	bool done;
};

static void s_abi_color_dialog_done(GObject * source, GAsyncResult * res, gpointer user_data)
{
	AbiColorDialogState * state = static_cast<AbiColorDialogState *>(user_data);
	GdkRGBA * chosen = gtk_color_dialog_choose_rgba_finish(GTK_COLOR_DIALOG(source), res, nullptr);
	if (chosen)
	{
		state->result = *chosen;
		state->accepted = true;
		gdk_rgba_free(chosen);
	}
	state->done = true;
	if (state->loop && g_main_loop_is_running(state->loop))
		g_main_loop_quit(state->loop);
}

std::unique_ptr<UT_RGBColor> XAP_UnixDlg_RunColorChooser(GtkWindow* parent,
                                                         GtkWidget* colorbtn)
{
	GdkRGBA initialColor = { 0.0f, 0.0f, 0.0f, 1.0f };
	abi_gtk_color_button_get_rgba(colorbtn, &initialColor);

	GtkColorDialog * dialog = gtk_color_dialog_new();
	AbiColorDialogState state = { g_main_loop_new(nullptr, FALSE), initialColor, false, false };
	gtk_color_dialog_choose_rgba(dialog, parent, &initialColor, nullptr,
	                             s_abi_color_dialog_done, &state);
	if (!state.done)
		g_main_loop_run(state.loop);
	g_main_loop_unref(state.loop);
	g_object_unref(dialog);

	UT_RGBColor * rgb = nullptr;
	if (state.accepted)
	{
		abi_gtk_color_button_set_rgba(colorbtn, &state.result);
		rgb = UT_UnixGdkRGBAToRGBColor(state.result);
	}
	return std::unique_ptr<UT_RGBColor>(rgb);
}
