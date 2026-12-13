/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiWord
 * Copyright (C) 2006 Rob Staudinger <robert.staudinger@gmail.com>
 * Copyright (c) 2020 Hubert Figuière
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

#include <stdlib.h>
#include <time.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"

#include "xap_UnixDialogHelper.h"

#include "xap_App.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "xap_Strings.h"
#include "xap_Dialog_Id.h"
#include "xap_Dlg_ClipArt.h"
#include "xap_UnixDlg_ClipArt.h"

static gint clipartCount = 0;

#if GTK_CHECK_VERSION(4, 0, 0)

typedef struct _AbiClipartRow AbiClipartRow;
typedef struct _AbiClipartRowClass AbiClipartRowClass;

struct _AbiClipartRow {
	GObject parent_instance;
	char *path;
	char *display_name;
	GdkPixbuf *pixbuf;
};

struct _AbiClipartRowClass {
	GObjectClass parent_class;
};

static void abi_clipart_row_init (AbiClipartRow *self);
static void abi_clipart_row_class_init (AbiClipartRowClass *klass);

G_DEFINE_TYPE (AbiClipartRow, abi_clipart_row, G_TYPE_OBJECT)

#define ABI_CLIPART_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), abi_clipart_row_get_type (), AbiClipartRow))

static void
abi_clipart_row_finalize (GObject *object)
{
	AbiClipartRow *self = ABI_CLIPART_ROW (object);
	g_free (self->path);
	g_free (self->display_name);
	g_clear_object (&self->pixbuf);
	G_OBJECT_CLASS (abi_clipart_row_parent_class)->finalize (object);
}

static void
abi_clipart_row_class_init (AbiClipartRowClass *klass)
{
	G_OBJECT_CLASS (klass)->finalize = abi_clipart_row_finalize;
}

static void
abi_clipart_row_init (AbiClipartRow *self)
{
	self->path = nullptr;
	self->display_name = nullptr;
	self->pixbuf = nullptr;
}

static AbiClipartRow *
abi_clipart_row_new (const char *path, const char *display_name, GdkPixbuf *pixbuf)
{
	AbiClipartRow *row = ABI_CLIPART_ROW (g_object_new (abi_clipart_row_get_type (), nullptr));
	row->path = g_strdup (path ? path : "");
	row->display_name = g_strdup (display_name ? display_name : "");
	if (pixbuf)
		row->pixbuf = GDK_PIXBUF (g_object_ref (pixbuf));
	return row;
}

static void
clipart_setup (GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_margin_top (box, 4);
	gtk_widget_set_margin_bottom (box, 4);
	gtk_widget_set_margin_start (box, 4);
	gtk_widget_set_margin_end (box, 4);

	GtkWidget *image = gtk_image_new ();
	gtk_image_set_pixel_size (GTK_IMAGE (image), 48);
	gtk_widget_set_halign (image, GTK_ALIGN_CENTER);

	GtkWidget *label = gtk_label_new (nullptr);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_wrap_mode (GTK_LABEL (label), PANGO_WRAP_WORD_CHAR);
	gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
	gtk_label_set_max_width_chars (GTK_LABEL (label), 16);
	gtk_label_set_xalign (GTK_LABEL (label), 0.5f);
	gtk_widget_set_halign (label, GTK_ALIGN_CENTER);

	gtk_box_append (GTK_BOX (box), image);
	gtk_box_append (GTK_BOX (box), label);
	gtk_list_item_set_child (item, box);
	gtk_list_item_set_activatable (item, TRUE);
	gtk_list_item_set_selectable (item, TRUE);
}

static void
clipart_bind (GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *box = gtk_list_item_get_child (item);
	AbiClipartRow *row = ABI_CLIPART_ROW (gtk_list_item_get_item (item));
	if (!box)
		return;

	GtkWidget *image = gtk_widget_get_first_child (box);
	GtkWidget *label = image ? gtk_widget_get_next_sibling (image) : nullptr;
	if (label)
		gtk_label_set_text (GTK_LABEL (label), (row && row->display_name) ? row->display_name : "");
	if (!image)
		return;

	if (row && row->pixbuf) {
		GdkTexture *texture = gdk_texture_new_for_pixbuf (row->pixbuf);
		gtk_image_set_from_paintable (GTK_IMAGE (image), GDK_PAINTABLE (texture));
		g_object_unref (texture);
	}
	else {
		gtk_image_clear (GTK_IMAGE (image));
	}
}

/**
 * Clipart clicked handler. GtkGridView emits "activate" (GtkListBase).
 */
static void
item_activated (GtkGridView *grid_view,
				guint position,
				XAP_UnixDialog_ClipArt *self)
{
	GtkSelectionModel *model = gtk_grid_view_get_model (grid_view);
	if (model && GTK_IS_SINGLE_SELECTION (model))
		gtk_single_selection_set_selected (GTK_SINGLE_SELECTION (model), position);
	self->onItemActivated ();
}

#else

enum: uint8_t {
  COL_PATH,
  COL_DISPLAY_NAME,
  COL_PIXBUF,
  NUM_COLS
};

/**
 * Create list store for the icon view.
 */
static GtkListStore *
create_store ()
{
	GtkListStore *store;

	store = gtk_list_store_new (NUM_COLS,
								G_TYPE_STRING, 
								G_TYPE_STRING, 
								GDK_TYPE_PIXBUF);

	return store;
}

/**
 * Clipart clicked handler.
 */
static void
item_activated (GtkIconView 			* /*icon_view*/,
				GtkTreePath 			* /*tree_path*/,
				XAP_UnixDialog_ClipArt 	*self)
{
	self->onItemActivated();
}

static
void _free_path(GtkTreePath *path, gpointer)
{
    gtk_tree_path_free(path);
}

#endif /* GTK_CHECK_VERSION(4, 0, 0) */

/**
 * Fill list store.
 */
static gboolean
fill_store (XAP_UnixDialog_ClipArt *self)
{
	gboolean ret = self->fillStore();
	if (!ret) {
		GtkWidget *dlg = self->getDialog ();
		const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet ();
		std::string s;
		pSS->getValueUTF8(XAP_STRING_ID_DLG_CLIPART_Error, s);

#if GTK_CHECK_VERSION(4, 10, 0)
		abi_gtk_alert_ok(GTK_WINDOW(dlg), s.c_str(), "Close");
#else
		GtkWidget *err = abiMessageDialogNew(GTK_WINDOW(dlg), GTK_DIALOG_DESTROY_WITH_PARENT,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, s.c_str());
		abi_gtk_dialog_run (GTK_DIALOG (err));
		abi_gtk_widget_destroy(err); // TOPLEVEL
		err = nullptr;
#endif

		abi_gtk_dialog_response(dlg, GTK_RESPONSE_CANCEL);
	}
	return FALSE;
}

/**
 *
 */
XAP_Dialog * XAP_UnixDialog_ClipArt::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	XAP_UnixDialog_ClipArt * p = new XAP_UnixDialog_ClipArt(pFactory,id);
	return p;
}

/**
 *
 */
XAP_UnixDialog_ClipArt::XAP_UnixDialog_ClipArt(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
  : XAP_Dialog_ClipArt(pDlgFactory, id)
{}

/**
 *
 */
XAP_UnixDialog_ClipArt::~XAP_UnixDialog_ClipArt()
{
	this->dir_path = nullptr;
	this->progress = nullptr;
	this->icon_view = nullptr;
	this->store = nullptr;
}
/**
 *
 */
void XAP_UnixDialog_ClipArt::runModal(XAP_Frame * pFrame)
{
	GtkWidget	*scroll;
#if !GTK_CHECK_VERSION(4, 0, 0)
	GList 		*list;
#endif
	GError		*error;

	std::string s;
	const XAP_StringSet *pSS = m_pApp->getStringSet ();

	UT_ASSERT(pFrame);

	this->dlg = abiDialogNew ("clipart dialog", TRUE, pSS->getValue (XAP_STRING_ID_DLG_CLIPART_Title));
	gtk_window_set_default_size (GTK_WINDOW (this->dlg), 640, 480);
	abiAddButton(this->dlg,
                 pSS->getValue(XAP_STRING_ID_DLG_Cancel),
                 GTK_RESPONSE_CANCEL);
	abiAddButton(this->dlg,
                 pSS->getValue(XAP_STRING_ID_DLG_OK), GTK_RESPONSE_OK);
	connectFocus(GTK_WIDGET(this->dlg), pFrame);

	GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
	abi_gtk_box_append(GTK_BOX (abi_gtk_dialog_get_content_area(this->dlg)), vbox, TRUE, TRUE);

	pSS->getValueUTF8(XAP_STRING_ID_DLG_CLIPART_Loading, s);
	this->progress = gtk_progress_bar_new ();
	gtk_progress_bar_set_text (GTK_PROGRESS_BAR (this->progress), s.c_str());
	abi_gtk_box_append (GTK_BOX (vbox), this->progress, FALSE, FALSE);

#if GTK_CHECK_VERSION(4, 0, 0)
	scroll = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (scroll), TRUE);
#else
	scroll = gtk_scrolled_window_new (nullptr, nullptr);
	gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scroll), GTK_SHADOW_ETCHED_IN);
#endif
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
									GTK_POLICY_AUTOMATIC,
									GTK_POLICY_AUTOMATIC);
	abi_gtk_box_append (GTK_BOX (vbox), scroll, TRUE, TRUE);

#if GTK_CHECK_VERSION(4, 0, 0)
	this->store = g_list_store_new (abi_clipart_row_get_type ());

	GtkSingleSelection *selection = gtk_single_selection_new (G_LIST_MODEL (this->store));
	gtk_single_selection_set_autoselect (selection, FALSE);
	gtk_single_selection_set_can_unselect (selection, TRUE);

	GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup", G_CALLBACK (clipart_setup), nullptr);
	g_signal_connect (factory, "bind", G_CALLBACK (clipart_bind), nullptr);

	/* gtk_single_selection_new() and gtk_grid_view_new() take ownership
	 * (GTK 4.18 drops it with g_clear_object). Do not unref store,
	 * selection, or factory. set_model/set_factory would not take it. */
	this->icon_view = gtk_grid_view_new (GTK_SELECTION_MODEL (selection), factory);
	gtk_grid_view_set_min_columns (GTK_GRID_VIEW (this->icon_view), 1);
	gtk_grid_view_set_max_columns (GTK_GRID_VIEW (this->icon_view), 32);
	gtk_grid_view_set_single_click_activate (GTK_GRID_VIEW (this->icon_view), FALSE);
	gtk_widget_set_hexpand (this->icon_view, TRUE);
	gtk_widget_set_vexpand (this->icon_view, TRUE);
	abi_gtk_scrolled_window_set_child (scroll, this->icon_view);
	g_signal_connect (this->icon_view, "activate", G_CALLBACK (item_activated), (gpointer) this);
#else
	this->store = create_store ();

	this->icon_view = gtk_icon_view_new ();
	gtk_icon_view_set_text_column (GTK_ICON_VIEW (this->icon_view), COL_DISPLAY_NAME);
	gtk_icon_view_set_pixbuf_column (GTK_ICON_VIEW (this->icon_view), COL_PIXBUF);
	gtk_icon_view_set_column_spacing (GTK_ICON_VIEW (this->icon_view), 0);
	gtk_icon_view_set_row_spacing (GTK_ICON_VIEW (this->icon_view), 0);
	gtk_icon_view_set_columns (GTK_ICON_VIEW (this->icon_view), -1);
	abi_gtk_scrolled_window_set_child (scroll, this->icon_view);
	g_signal_connect (this->icon_view, "item_activated", G_CALLBACK (item_activated), (gpointer) this);
	gtk_icon_view_set_model (GTK_ICON_VIEW (this->icon_view),
							 GTK_TREE_MODEL (this->store));
	g_object_unref (G_OBJECT (this->store));
#endif

	abi_gtk_widget_show_all (this->dlg);

	/* Dom says we just use that dir for now and hope for someone to build an openclipart client */
	this->dir_path = getInitialDir ();
	g_idle_add ((GSourceFunc) fill_store, this);

	switch (abiRunModalDialog(this->dlg, pFrame, this, GTK_RESPONSE_CANCEL, false)) {
	case GTK_RESPONSE_OK:
#if GTK_CHECK_VERSION(4, 0, 0)
		{
			GtkSelectionModel *model = gtk_grid_view_get_model (GTK_GRID_VIEW (this->icon_view));
			AbiClipartRow *row = nullptr;
			if (model && GTK_IS_SINGLE_SELECTION (model)) {
				GtkSingleSelection *selected = GTK_SINGLE_SELECTION (model);
				guint position = gtk_single_selection_get_selected (selected);
				if (position != GTK_INVALID_LIST_POSITION)
					row = ABI_CLIPART_ROW (gtk_single_selection_get_selected_item (selected));
			}
			if (row && row->path) {
				error = nullptr;
				gchar *graphicUri = g_filename_to_uri (row->path, nullptr, &error);
				setGraphicName (graphicUri);
				g_free (graphicUri);
				setAnswer (XAP_Dialog_ClipArt::a_OK);
			}
			else if (row) {
				setAnswer (XAP_Dialog_ClipArt::a_CANCEL);
			}
		}
#else
		list = gtk_icon_view_get_selected_items (GTK_ICON_VIEW (this->icon_view));
		if (list && list->data) {
			gchar *graphic = nullptr;
			gchar *graphicUri = nullptr;
			GtkTreePath *treePath;
			GtkTreeIter  iter;
			treePath = (GtkTreePath *) list->data;
			gtk_tree_model_get_iter (GTK_TREE_MODEL (this->store), &iter, treePath);
			gtk_tree_model_get (GTK_TREE_MODEL (this->store), &iter, COL_PATH, &graphic, -1);
			if (graphic) {
				error = nullptr;
				graphicUri = g_filename_to_uri (graphic, nullptr, &error);
				setGraphicName (graphicUri);
				g_free (graphic);
				g_free (graphicUri);
				setAnswer (XAP_Dialog_ClipArt::a_OK);
			}
			else {
				setAnswer (XAP_Dialog_ClipArt::a_CANCEL);
			}
			g_list_foreach (list, (GFunc)_free_path, nullptr);
			g_list_free (list);
		}
#endif
		break;
	default:
		break;
	}

	abiDestroyWidget(this->dlg);
}

/**
 * Fill list store updating progress bar as we go.
 */
gboolean XAP_UnixDialog_ClipArt::fillStore()
{
	GDir 		*dir;
	const gchar *name;
	GdkPixbuf	*pixbuf;
	GError		*error;
#if !GTK_CHECK_VERSION(4, 0, 0)
	GtkTreeIter  iter;
#endif
	gint		 _count;

	if (!g_file_test (this->dir_path, G_FILE_TEST_IS_DIR)) {
		return FALSE;
	}

	error = nullptr;
	dir = g_dir_open (this->dir_path, 0, &error);
	if (error) {
		g_warning ("%s", error->message);
		g_error_free (error);
		return FALSE;
	}

	gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (this->progress), 0.);
	_count = 0;
	name = g_dir_read_name (dir);
	while (name != nullptr) {

		gchar *file_path, *display_name;

		/* We ignore hidden files that start with a '.' */
		if (name[0] == '.') {
			goto next;
		}

		file_path = g_build_filename (this->dir_path, name, nullptr);
		if (g_file_test (file_path, G_FILE_TEST_IS_DIR)) {
			goto next;
		}

		display_name = g_filename_to_utf8 (name, -1, nullptr, nullptr, nullptr);
		error = nullptr;
		pixbuf = gdk_pixbuf_new_from_file_at_size (file_path, 48, 48, &error);
		if (error) {
			g_warning ("%s", error->message);
			g_error_free (error);
			goto next;
		}

#if GTK_CHECK_VERSION(4, 0, 0)
		{
			AbiClipartRow *row = abi_clipart_row_new (file_path, display_name, pixbuf);
			g_list_store_append (this->store, row);
			g_object_unref (row);
		}
#else
		gtk_list_store_append (this->store, &iter);
		gtk_list_store_set (this->store, &iter,
							COL_PATH, file_path,
							COL_DISPLAY_NAME, display_name,
							COL_PIXBUF, pixbuf,
							-1);
#endif
		g_free(file_path);
		file_path = nullptr;
		g_free(display_name);
		display_name = nullptr;
		g_object_unref(G_OBJECT (pixbuf));
		pixbuf = nullptr;

		if (clipartCount) {
			gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (this->progress),
										   _count / clipartCount * 100.);
		}
		else {
			gtk_progress_bar_pulse (GTK_PROGRESS_BAR (this->progress));
		}
		_count++;
		if (_count % 10 == 0) {
			g_main_context_iteration(nullptr, false);
		}
next:
		name = g_dir_read_name (dir);
	}
	clipartCount = _count;

	gtk_widget_set_visible(this->progress, FALSE);

	return TRUE;
}

/**
 * Clipart clicked handler.
 */
void XAP_UnixDialog_ClipArt::onItemActivated()
{
	abi_gtk_dialog_response(this->dlg, GTK_RESPONSE_OK);
}
