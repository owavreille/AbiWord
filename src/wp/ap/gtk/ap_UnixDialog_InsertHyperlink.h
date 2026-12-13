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

#include <vector>
#include <string>

#include <gtk/gtk.h>

#include "ap_Dialog_InsertHyperlink.h"

class XAP_UnixFrame;

/*****************************************************************/

class AP_UnixDialog_InsertHyperlink: public AP_Dialog_InsertHyperlink
{
public:
	AP_UnixDialog_InsertHyperlink(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_UnixDialog_InsertHyperlink(void);

	virtual void runModal(XAP_Frame * pFrame) override;

	static XAP_Dialog *		static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);

	void event_OK(void);
	void event_Cancel(void);
	void setRow(gint row) {m_iRow = row;}

	GtkWidget * m_entry;
	std::vector<std::string> m_pBookmarks;

 protected:
	virtual GtkWidget *		_constructWindow(void);
	void _constructWindowContents (GtkWidget * container);
	void					_connectSignals (void);

	GtkWidget * m_windowMain;

 private:

	enum ResponseId: int8_t
        {
	    BUTTON_OK = GTK_RESPONSE_OK,
	    BUTTON_CANCEL = GTK_RESPONSE_CANCEL
        };

#if GTK_CHECK_VERSION(4, 0, 0)
	static void s_blist_selected(GtkSelectionModel * selection,
								 guint position,
								 guint n_items,
								 AP_UnixDialog_InsertHyperlink * me);
#endif

	GtkWidget * m_clist;
	GtkWidget * m_swindow;
	GtkWidget * m_titleEntry;
	gint		m_iRow;

};
