/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t -*- */

/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2024 Hubert Figuière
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

#ifndef XAP_UNIXDIALOG_FILEOPENSAVEAS_H
#define XAP_UNIXDIALOG_FILEOPENSAVEAS_H
#include <gtk/gtk.h>
#include "xap_Dlg_FileOpenSaveAs.h"
#include "xap_Strings.h"
#include "ut_vector.h"
#include <gdk-pixbuf/gdk-pixbuf.h>

class XAP_Frame;
class UT_ByteBuf;
/*****************************************************************/

class XAP_UnixDialog_FileOpenSaveAs : public XAP_Dialog_FileOpenSaveAs
{
public:
	XAP_UnixDialog_FileOpenSaveAs(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~XAP_UnixDialog_FileOpenSaveAs(void);

	virtual void			runModal(XAP_Frame * pFrame) override;

	static XAP_Dialog *		static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);
	gint previewPicture ();
#if GTK_CHECK_VERSION(4, 10, 0)
	/* Called from the insert-picture list while GTK 4 paints the preview. */
	void notePreviewSelection(const char * uri);
	void notePreviewCairo(cairo_t * cr);
#endif

	void fileTypeChanged(GtkWidget * w);
	void onDeleteCancel (void);

protected:
	GdkPixbuf *            pixbufForByteBuf (UT_ByteBuf * pBB);

#if !GTK_CHECK_VERSION(4, 10, 0)
	bool					_run_main_loop(XAP_Frame * pFrame,
										  GtkWidget * filetypes_pulldown);
#endif
	void 					_notifyError_OKOnly(XAP_Frame * pFrame,
												XAP_String_Id sid);
	void 					_notifyError_OKOnly(XAP_Frame * pFrame,
												XAP_String_Id sid,
												const char * sz1);
	bool 				_askOverwrite_YesNo(XAP_Frame * pFrame,
												const char * fileName);

#if !GTK_CHECK_VERSION(4, 10, 0)
	GtkFileChooser * m_FC;
#endif
	GtkWidget * m_preview;
private:
	bool				m_bSave;
protected:
	XAP_Frame *			m_pFrame;
	std::string			m_finalPathnameCandidate;
private:
	GtkWidget *         m_wFileTypes_PullDown;
#if GTK_CHECK_VERSION(4, 10, 0)
	void _runInsertPictureDialog(GtkWidget * parent,
				     const std::string & szTitle,
				     const std::string & szFileTypeLabel);
	std::string m_previewUri;
	cairo_t * m_previewCr = nullptr;
#endif

};

#endif /* XAP_UNIXDIALOG_FILEOPENSAVEAS_H */
