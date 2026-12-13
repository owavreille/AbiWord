/* AbiWord
 * Copyright (C) 2000 AbiSource, Inc.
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
#include "ut_types.h"
#include "ap_Dialog_ListRevisions.h"

class XAP_UnixFrame;

/*****************************************************************/

class AP_UnixDialog_ListRevisions: public AP_Dialog_ListRevisions
{
 public:
	AP_UnixDialog_ListRevisions(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_UnixDialog_ListRevisions(void);

	virtual void runModal(XAP_Frame * pFrame) override;

	static XAP_Dialog *		static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);

 protected:
	enum ResponseId: int8_t
	{
		BUTTON_OK = GTK_RESPONSE_OK,
		BUTTON_CANCEL = GTK_RESPONSE_CANCEL
	};

	virtual GtkWidget * constructWindow () ;

#if !GTK_CHECK_VERSION(4, 0, 0)
	static void select_row_cb(GtkTreeSelection * select,
							   AP_UnixDialog_ListRevisions * me);
	static void row_activated_cb(GtkTreeView *, GtkTreePath *,
								 GtkTreeViewColumn*,
								 AP_UnixDialog_ListRevisions * me);
#endif

	void event_OK () ;
	void event_Cancel () ;

 private:

#if GTK_CHECK_VERSION(4, 0, 0)
	static void selection_changed_cb(GtkSelectionModel * model, guint position,
									 guint n_items, AP_UnixDialog_ListRevisions * me);
	static void row_activated_cb(GtkColumnView * view, guint position,
								 AP_UnixDialog_ListRevisions * me);
#endif

	void constructWindowContents ( GtkWidget * container ) ;

#if !GTK_CHECK_VERSION(4, 0, 0)
	void select_Row (GtkTreeIter iter) ;
#endif
	void unselect_Row () ;

	GtkWidget* m_mainWindow;
#if !GTK_CHECK_VERSION(4, 0, 0)
	GtkListStore* m_treeModel;
#endif

    enum: uint8_t
    {
        COL_REVID = 0,
        COL_DATE_STRING,
        COL_COMMENT,
        COL_DATE_AS_TIMET,
        COL_MAX
    };
};
