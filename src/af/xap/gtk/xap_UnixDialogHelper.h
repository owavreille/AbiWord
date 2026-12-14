/* AbiSource Program Utilities
 * Copyright (C) 1998 AbiSource, Inc.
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
#include <gdk/gdk.h>

#include <functional>

#include "ut_types.h"
#include "xap_Strings.h"
#include "xap_GtkUtils.h"
#include "xap_Gtk4Compat.h"

class XAP_Frame;
class XAP_FrameHelper;
class XAP_App;
class XAP_Dialog;

// An enumerator whose value is zero is a null pointer constant. Passing it
// through an integer parameter keeps the stored tag without that conversion.
static inline gpointer abi_tag_pointer(int value)
{
	return reinterpret_cast<gpointer>(static_cast<gintptr>(value));
}

// This macro sets up stack pointers to be used with the ConvertToUnixString
// macro.
#define SETUP_UNIX_STRING  	gchar * newstr = nullptr;

// This macro is for use in Unix dialogs where the strings are to
// be stripped of ampersands (Windows accelerator characters).
#define	CONVERT_TO_UNIX_STRING(str, id, newstr)		do { \
                                                    FREEP(newstr); \
                                                    std::string _s;           \
                                                    pSS->getValueUTF8(id,_s); \
                                                    UT_XML_cloneNoAmpersands(newstr, _s.c_str()); \
							} while (0);

// This macro is for use in Unix dialogs where the accelerator characters
// strings need to be converted to underscores.
#define	CONVERT_TO_ACC_STRING(str, id, newstr)		do { \
                                                    FREEP(newstr); \
                                                    std::string _s;           \
                                                    pSS->getValueUTF8(id,_s); \
                                                    UT_XML_cloneConvAmpersands(newstr, _s.c_str()); \
							} while (0);


/** load a GtkBuilder for a dialog using the standard path.
 * @param name the filename of the dialog (no path)
 * @return the GtkBuilder or nullptr. The returned object my be freed as usual.
 */
GtkBuilder * newDialogBuilder(const char * name);
GtkBuilder* newDialogBuilderFromResource(const char* name);

#if GTK_CHECK_VERSION(4, 0, 0)
/* Prépare un GtkListView de textes.
 * Un GtkListView qui a déjà un GtkSelectionModel est renvoyé tel quel.
 * Un GtkListView sans modèle reçoit le GtkStringList, la sélection et
 * la factory. Un GtkTreeView, un GtkBox ou un autre widget est remplacé
 * dans son GtkScrolledWindow ou son GtkBox parent. */
GtkWidget * abi_gtk_string_list_view_take(GtkWidget * tree_view);
GtkSelectionModel * abi_gtk_string_list_view_selection(GtkWidget * list_view);
void abi_gtk_string_list_view_clear(GtkWidget * list_view);
void abi_gtk_string_list_view_append(GtkWidget * list_view, const char * text);
guint abi_gtk_string_list_view_get_n_items(GtkWidget * list_view);
const char * abi_gtk_string_list_view_get_text(GtkWidget * list_view, guint index);
gint abi_gtk_string_list_view_get_selected(GtkWidget * list_view);
const char * abi_gtk_string_list_view_get_selected_text(GtkWidget * list_view);
void abi_gtk_string_list_view_select(GtkWidget * list_view, gint index);

/* Palette pleine page (8×5 couleurs GOffice, sans alpha) plus une couleur
 * personnalisée via GtkColorDialog. Le signal « color-activated » a la
 * même signature que GtkColorChooser (widget, GdkRGBA *, user_data) et
 * n'est émis que pour un choix de l'utilisateur. set_rgba ne l'émet pas. */
GtkWidget * abi_color_palette_new(void);
GtkWidget * abi_color_palette_take(GtkWidget * chooser);
void abi_color_palette_get_rgba(GtkWidget * palette, GdkRGBA * rgba);
void abi_color_palette_set_rgba(GtkWidget * palette, const GdkRGBA * rgba);
#endif
void connectFocus(GtkWidget *widget,const XAP_Frame *frame);
void connectFocusModeless(GtkWidget *widget,const XAP_App *pApp);
void connectFocusModelessOther(GtkWidget *widget, const XAP_App *pApp,
                               std::function<gboolean(int)> *other_function);
bool isTransientWindow(GtkWindow *window,GtkWindow *parent);

// This is a very thin message box; only use it for startup errors
// or places where you can't use the message box class (like when
// you don't have a frame yet).
void messageBoxOK(const char * message);

// Centers a GTK window inside a parent window
void centerDialog(GtkWidget * parent, GtkWidget * child, bool set_transient_for = true);

void abiSetupModalDialog(GtkWidget * me, XAP_Frame *pFrame, XAP_Dialog * pDlg, gint dfl_id);
gint abiRunModalDialog(GtkWidget * me, bool destroyDialog, AtkRole role = ATK_ROLE_DIALOG);
gint abiRunModalDialog(GtkWidget * me, XAP_Frame *pFrame, XAP_Dialog * pDlg, gint dfl_id, bool destroyDialog, AtkRole role = ATK_ROLE_DIALOG);
void abiSetupModelessDialog(GtkWidget * me, XAP_Frame * pFrame, XAP_Dialog * pDlg, gint dfl_id, bool abi_modeless = true, AtkRole role = ATK_ROLE_DIALOG);
void abiDestroyWidget(GtkWidget * me);

GtkWidget* abiAddButton(GtkWidget * me, std::string label, gint response_id);

#if !GTK_CHECK_VERSION(4, 0, 0)
inline void abiSetupModalDialog(GtkDialog * me, XAP_Frame *pFrame, XAP_Dialog * pDlg, gint dfl_id)
{ abiSetupModalDialog(GTK_WIDGET(me), pFrame, pDlg, dfl_id); }
inline gint abiRunModalDialog(GtkDialog * me, bool destroyDialog, AtkRole role = ATK_ROLE_DIALOG)
{ return abiRunModalDialog(GTK_WIDGET(me), destroyDialog, role); }
inline gint abiRunModalDialog(GtkDialog * me, XAP_Frame *pFrame, XAP_Dialog * pDlg, gint dfl_id, bool destroyDialog, AtkRole role = ATK_ROLE_DIALOG)
{ return abiRunModalDialog(GTK_WIDGET(me), pFrame, pDlg, dfl_id, destroyDialog, role); }
inline void abiSetupModelessDialog(GtkDialog * me, XAP_Frame * pFrame, XAP_Dialog * pDlg, gint dfl_id, bool abi_modeless = true, AtkRole role = ATK_ROLE_DIALOG)
{ abiSetupModelessDialog(GTK_WIDGET(me), pFrame, pDlg, dfl_id, abi_modeless, role); }
inline GtkWidget* abiAddButton(GtkDialog * me, std::string label, gint response_id)
{ return abiAddButton(GTK_WIDGET(me), std::move(label), response_id); }
#endif

GtkWidget * abiDialogNew(const char * role, gboolean resizable = FALSE);
GtkWidget * abiDialogNew(const char * role, gboolean resizable, const char * title, ...);
#if !GTK_CHECK_VERSION(4, 10, 0)
GtkWidget * abiMessageDialogNew(GtkWindow * parent, GtkDialogFlags flags,
	GtkMessageType type, GtkButtonsType buttons, const char * text);
#endif

void abiDialogSetTitle(GtkWidget * dlg, const char * title, ...)
    ABI_PRINTF_FORMAT(2,3);

void convertMnemonics(gchar * s);
std::string & convertMnemonics(std::string & s);

void localizeLabel(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeLabelUnderline(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeLabelMarkup(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeButton(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeButtonUnderline(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeButtonMarkup(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void localizeMenuItem(GtkWidget * widget, const XAP_StringSet * pSS, XAP_String_Id id);
void setLabelMarkup(GtkWidget * widget, const gchar * str);

void abiSetActivateOnWidgetToActivateButton( GtkWidget* source, GtkWidget* button );

