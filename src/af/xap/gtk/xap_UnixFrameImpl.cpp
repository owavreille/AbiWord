/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:t -*- */
/* AbiSource Application Framework
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2002 William Lachance
 * Copyright (C) 2019-2026 Hubert Figuière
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

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <dlfcn.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>
#include <vector>

#include "ap_Features.h"
#include "ut_string.h"
#include "ut_types.h"
#include "ut_assert.h"
#include "ut_files.h"
#include "ut_misc.h"
#include "ut_sleep.h"
#include "xap_ViewListener.h"
#include "xap_UnixApp.h"
#include "xap_UnixFrameImpl.h"
#include "xap_Frame.h"
#include "ev_UnixKeyboard.h"
#include "ev_UnixMouse.h"
#include "ev_UnixMenuBar.h"
#include "ev_UnixMenuPopup.h"
#include "ev_UnixToolbar.h"
#include "ev_EditMethod.h"
#include "xav_View.h"
#include "fv_View.h"
#include "fv_FrameEdit.h"
#include "fl_DocLayout.h"
#include "xad_Document.h"
#include "gr_CairoGraphics.h"
#include "gr_UnixCairoGraphics.h"
#include "xap_UnixDialogHelper.h"
#include "ap_DocView.h"
#include "xap_UnixClipboard.h"
#include "xap_Strings.h"
#include "xap_Prefs.h"
#include "ap_FrameData.h"
#include "ap_UnixFrame.h"
#include "ev_Mouse.h"

#include "ie_types.h"
#include "ie_imp.h"
#include "ie_impGraphic.h"
#include "fg_Graphic.h"
#include "xap_Gtk4Compat.h"

enum: uint8_t {
	TARGET_DOCUMENT, // 0, to sync with gtk_drag_dest_add_text_target's default info value
 	TARGET_IMAGE,
	TARGET_URI_LIST,
	TARGET_URL,
	TARGET_UNKNOWN
};


static int s_mapMimeToUriType (const char * uri)
{
	if (!uri || !strlen(uri))
		return TARGET_UNKNOWN;

	gchar *mimeType = UT_go_get_mime_type (uri);
	if (!mimeType)
		return TARGET_UNKNOWN;

	if (g_ascii_strcasecmp (mimeType, "application/octet-stream") == 0) {
		g_free (mimeType);
		mimeType = nullptr;
		std::string suffix = UT_pathSuffix(uri);
		if (!suffix.empty()) {
			const gchar *mt = IE_Imp::getMimeTypeForSuffix(suffix.c_str());
			if (!mt)
				mt = IE_ImpGraphic::getMimeTypeForSuffix(suffix.c_str());
			if (mt)
				mimeType = g_strdup(mt);
		}
		if (!mimeType)
			return TARGET_UNKNOWN;
	}

	UT_DEBUGMSG(("DOM: mimeType %s dropped into AbiWord(%s)\n", mimeType, uri));

	bool isImage = (g_ascii_strncasecmp(mimeType, "image/", 6) == 0);
	if (!isImage) {
		const std::vector<std::string> &images = IE_ImpGraphic::getSupportedMimeTypes();
		for (const std::string &mt : images) {
			if (!g_ascii_strcasecmp(mimeType, mt.c_str())) {
				isImage = true;
				break;
			}
		}
	}

	int target = TARGET_UNKNOWN;
	if (isImage)
		target = TARGET_IMAGE;
	else if (g_ascii_strcasecmp(mimeType, "text/x-vcard") == 0
			 || IE_Imp::fileTypeForMimetype(mimeType) != IEFT_Unknown)
		target = TARGET_DOCUMENT;

	g_free (mimeType);
	return target;
}

static void
s_loadImage (const UT_UTF8String & file, FV_View * pView, XAP_Frame * pF, gint x, gint y)
{
	FG_ConstGraphicPtr pFG;
	UT_Error error = IE_ImpGraphic::loadGraphic(file.utf8_str(), 0, pFG);
	if (error != UT_OK || !pFG)
		{
			UT_DEBUGMSG(("Dom: could not import graphic (%s)\n", file.utf8_str()));
			return;
		}
	UT_sint32 xoff = static_cast<AP_UnixFrame*>(pF)->getDocumentAreaXoff();
	UT_sint32 yoff = static_cast<AP_UnixFrame*>(pF)->getDocumentAreaYoff();
	UT_sint32 mouseX = x - xoff;
	UT_sint32 mouseY = y - yoff;
	UT_DEBUGMSG(("x %d xoff %d y %d yoff %d ",y,xoff,y,yoff));
	if(pView && pView->getGraphics())
		mouseX = pView->getGraphics()->tlu(mouseX);
	if(pView && pView->getGraphics())
		mouseY = pView->getGraphics()->tlu(mouseY);
#ifdef DEBUG
	double xInch = (double) mouseX/1440.;
	double yInch = (double) mouseY/1440.;
#endif

	UT_DEBUGMSG(("Insert Image at logical (x,y) %d %d \n",mouseX,mouseY));

	UT_DEBUGMSG(("Insert Image at x %f in y %f in \n",xInch,yInch));
	pView->cmdInsertPositionedGraphic(pFG,mouseX,mouseY);
}

static void
s_loadImage (const UT_ConstByteBufPtr & bytes, FV_View * pView, XAP_Frame * pF, gint x, gint y)
{
	FG_ConstGraphicPtr pFG;
	UT_Error error = IE_ImpGraphic::loadGraphic(bytes, 0, pFG);
	if (error != UT_OK || !pFG)
		{
			UT_DEBUGMSG(("JK: could not import graphic from data buffer\n"));
			return;
		}
	UT_sint32 xoff = static_cast<AP_UnixFrame*>(pF)->getDocumentAreaXoff();
	UT_sint32 yoff = static_cast<AP_UnixFrame*>(pF)->getDocumentAreaYoff();
	UT_sint32 mouseX = x - xoff;
	UT_sint32 mouseY = y - yoff;
	UT_DEBUGMSG(("x %d newX %d y %d newY %d ",y,xoff,y,yoff));
	if(pView && pView->getGraphics())
		mouseX = pView->getGraphics()->tlu(mouseX);
	if(pView && pView->getGraphics())
		mouseY = pView->getGraphics()->tlu(mouseY);

	pView->cmdInsertPositionedGraphic(pFG,mouseX,mouseY);
}

static void
s_loadDocument (const UT_UTF8String & file, XAP_Frame * pFrame)
{
	XAP_Frame * pNewFrame = nullptr;
	if (pFrame->isDirty() || pFrame->getFilename() ||
		(pFrame->getViewNumber() > 0))
		pNewFrame = XAP_App::getApp()->newFrame ();
	else
		pNewFrame = pFrame;


	UT_Error error = pNewFrame->loadDocument(file.utf8_str(), 0 /* IEFT_Unknown */);
	if (error)
		{
			// TODO: warn user that we couldn't open that file
			// TODO: we crash if we just delete this without putting something
			// TODO: in it, so let's go ahead and open an untitled document
			// TODO: for now.
			UT_DEBUGMSG(("DOM: couldn't load document %s\n", file.utf8_str()));
			pNewFrame->loadDocument((const char *)nullptr, 0 /* IEFT_Unknown */);
		}
}

static void s_pasteFile(const UT_UTF8String & file, XAP_Frame * pFrame)
{
	    if(!pFrame)
			return;
	    XAP_App * pApp = XAP_App::getApp();
	    PD_Document * newDoc = new PD_Document();
	    UT_Error err = newDoc->readFromFile(file.utf8_str(), IEFT_Unknown);
	    if ( err != UT_OK )
		{
			UNREFP(newDoc);
			return;
		}
		FV_View * pView = static_cast<FV_View *>(pFrame->getCurrentView());
		// we'll share the same graphics context, which won't matter because
		// we only use it to get font metrics and stuff and not actually draw
		GR_Graphics *pGraphics = pView->getGraphics();
	    // create a new layout and view object for the doc
	    FL_DocLayout *pDocLayout = new FL_DocLayout(newDoc,pGraphics);
	    FV_View copyView(pApp, nullptr, pDocLayout);

	    pDocLayout->setView (&copyView);
	    pDocLayout->fillLayouts();

	    copyView.cmdSelect(0, 0, FV_DOCPOS_BOD, FV_DOCPOS_EOD); // select all the contents of the new doc
	    copyView.cmdCopy(); // copy the contents of the new document
	    pView->cmdPaste ( true ); // paste the contents into the existing document honoring the formatting

	    DELETEP(pDocLayout);
	    UNREFP(newDoc);
	    return ;
}

static void
s_loadUri (XAP_Frame * pFrame, const char * uri,gint x, gint y)
{
	FV_View * pView  = static_cast<FV_View*>(pFrame->getCurrentView ());

	int type = s_mapMimeToUriType (uri);
	if (type == TARGET_UNKNOWN)
		{
			UT_DEBUGMSG(("DOM: unknown uri type: %s\n", uri));
			return;
		}

	if (type == TARGET_IMAGE)
		{
			s_loadImage (uri, pView,pFrame,x,y);
			return;
		}
	else
		{
			if(pFrame)
			{
				AP_FrameData *pFrameData = static_cast<AP_FrameData *>(pFrame->getFrameData());
				if(pFrameData && pFrameData->m_bIsWidget)
				{
					s_pasteFile(uri,pFrame);
				}
				else if(pFrame->isDirty() || pFrame->getFilename())
				{
					s_pasteFile(uri,pFrame);
				}
				else
				{
					s_loadDocument (uri, pFrame);
				}
			}
		}
}

static void
s_loadUriList (XAP_Frame * pFrame,  const char * uriList,gint x, gint y)
{
	gchar ** uris = g_uri_list_extract_uris(uriList);
	gchar ** uriIter = uris;

	while (uriIter && *uriIter) {
		s_loadUri(pFrame,*uriIter,x,y);
		uriIter++;
	}
	g_strfreev(uris);
}

static void
s_pasteText (XAP_Frame * pFrame, const char * target_name,
			 const unsigned char * data, UT_uint32 data_length)
{
	FV_View   * pView  = static_cast<FV_View*>(pFrame->getCurrentView ());
	PD_Document * pDoc = pView->getDocument ();

	IEFileType file_type = IEFT_Unknown;

	file_type = IE_Imp::fileTypeForMimetype (target_name);
	if (file_type == IEFT_Unknown)
		file_type = IE_Imp::fileTypeForContents (reinterpret_cast<const char *>(data), data_length);

	if (file_type != IEFT_Unknown)
		{
			IE_Imp * importer = nullptr;

			if (UT_OK == IE_Imp::constructImporter (pDoc, file_type, &importer) && importer)
				{
					PD_DocumentRange dr(pDoc, pView->getPoint(), pView->getPoint());
					importer->pasteFromBuffer(&dr, data, data_length);

					delete importer;
				}
		}
}

static gboolean
s_gtk4_drop(GtkDropTarget *, const GValue *value, double x, double y, gpointer data)
{
	XAP_UnixFrameImpl *impl = static_cast<XAP_UnixFrameImpl *>(data);
	if (!impl || !value)
		return FALSE;
	XAP_Frame *frame = impl->getFrame();
	if (!frame)
		return FALSE;

	const gint ix = static_cast<gint>(x);
	const gint iy = static_cast<gint>(y);

	if (G_VALUE_HOLDS(value, GDK_TYPE_FILE_LIST)) {
		GdkFileList *list = static_cast<GdkFileList *>(g_value_get_boxed(value));
		GSList *files = list ? gdk_file_list_get_files(list) : nullptr;
		bool any = false;
		for (GSList *item = files; item; item = item->next) {
			gchar *uri = g_file_get_uri(G_FILE(item->data));
			if (!uri)
				continue;
			s_loadUri(frame, uri, ix, iy);
			g_free(uri);
			any = true;
		}
		g_slist_free(files);
		return any ? TRUE : FALSE;
	}

	if (G_VALUE_HOLDS(value, G_TYPE_FILE)) {
		GFile *file = G_FILE(g_value_get_object(value));
		gchar *uri = file ? g_file_get_uri(file) : nullptr;
		if (!uri)
			return FALSE;
		s_loadUri(frame, uri, ix, iy);
		g_free(uri);
		return TRUE;
	}

	if (G_VALUE_HOLDS(value, GDK_TYPE_TEXTURE)) {
		GdkTexture *texture = GDK_TEXTURE(g_value_get_object(value));
		GBytes *png = texture ? gdk_texture_save_to_png_bytes(texture) : nullptr;
		if (!png)
			return FALSE;
		gsize len = 0;
		const guint8 *raw = static_cast<const guint8 *>(g_bytes_get_data(png, &len));
		if (raw && len > 0) {
			UT_ByteBufPtr bytes(new UT_ByteBuf(static_cast<UT_uint32>(len)));
			bytes->append(raw, static_cast<UT_uint32>(len));
			FV_View *view = static_cast<FV_View *>(frame->getCurrentView());
			s_loadImage(bytes, view, frame, ix, iy);
		}
		g_bytes_unref(png);
		return TRUE;
	}

	if (G_VALUE_HOLDS(value, G_TYPE_STRING)) {
		const char *text = g_value_get_string(value);
		if (!text || !*text)
			return FALSE;
		bool allUris = true;
		bool hasUri = false;
		const char *p = text;
		while (*p) {
			while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
				++p;
			if (!*p)
				break;
			const char *lineEnd = p;
			while (*lineEnd && *lineEnd != '\r' && *lineEnd != '\n')
				++lineEnd;
			if (*p != '#') {
				if (g_str_has_prefix(p, "file:") || g_str_has_prefix(p, "http:") || g_str_has_prefix(p, "https:")) {
					hasUri = true;
				} else {
					allUris = false;
					break;
				}
			}
			p = lineEnd;
		}
		if (hasUri && allUris)
			s_loadUriList(frame, text, ix, iy);
		else
			s_pasteText(frame, "text/plain",
						reinterpret_cast<const unsigned char *>(text),
						static_cast<UT_uint32>(strlen(text)));
		return TRUE;
	}

	return FALSE;
}


void XAP_UnixFrameImpl::dragText()
{
#if 0
	UT_DEBUGMSG(("DOM: XAP_UnixFrameImpl::dragText()\n"));

	// todo: this requires an extra click in the target application. find a way to make that not suck

	XAP_UnixClipboard *clipboard = static_cast<XAP_UnixApp *>(XAP_App::getApp())->getClipboard();

	GtkTargetList *target_list = gtk_target_list_new (clipboard->getTargets(), clipboard->getNumTargets());

	GdkDragContext *context = gtk_drag_begin (m_wTopLevelWindow,
											  target_list,
											  GDK_ACTION_COPY,
											  1,
											  nullptr);

	gtk_target_list_unref (target_list);
#endif
}

XAP_UnixFrameImpl::XAP_UnixFrameImpl(XAP_Frame *pFrame) :
	XAP_FrameImpl(pFrame),
	m_imContext(nullptr),
	m_wTopLevelWindow(nullptr),
	m_pUnixMenu(nullptr),
	need_im_reset (false),
	m_bDoZoomUpdate(false),
	m_iNewX(0),
	m_iNewY(0),
	m_iNewWidth(0),
	m_iNewHeight(0),
	m_iZoomUpdateID(0),
	m_iAbiRepaintID(0),
	m_iVScrollIdleID(0),
	m_iPendingVScroll(0),
	m_pUnixPopup(nullptr),
	m_dialogFactory(XAP_App::getApp(), pFrame),
	m_iPreeditLen (0),
	m_iPreeditStart (0)
{
}

XAP_UnixFrameImpl::~XAP_UnixFrameImpl()
{
	if (m_iZoomUpdateID) {
		g_source_remove(m_iZoomUpdateID);
		m_iZoomUpdateID = 0;
	}

	// only delete the things we created...
	if (m_iAbiRepaintID)
	{
		g_source_remove(m_iAbiRepaintID);
		m_iAbiRepaintID = 0;
	}

	if (m_iVScrollIdleID)
	{
		g_source_remove(m_iVScrollIdleID);
		m_iVScrollIdleID = 0;
	}

	DELETEP(m_pUnixMenu);
	DELETEP(m_pUnixPopup);

	// detach and unref the input method context
	if (m_imContext) {
		g_signal_handlers_disconnect_by_data(m_imContext, this);
		gtk_im_context_set_client_widget(m_imContext, nullptr);
		g_clear_object(&m_imContext);
	}
}



void XAP_UnixFrameImpl::focusIMIn ()
{
	need_im_reset = true;
	gtk_im_context_focus_in(getIMContext());
	gtk_im_context_reset (getIMContext());
}

void XAP_UnixFrameImpl::focusIMOut ()
{
	need_im_reset = true;
	gtk_im_context_focus_out(getIMContext());
}

void XAP_UnixFrameImpl::resetIMContext()
{
  if (need_im_reset)
    {
      need_im_reset = false;
      gtk_im_context_reset (getIMContext());
    }
}

void XAP_UnixFrameImpl::_fe::focus_enter(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pFrameImpl);

	XAP_Frame* pFrame = pFrameImpl->getFrame();
	g_object_set_data(G_OBJECT(w), "toplevelWindowFocus", GINT_TO_POINTER(TRUE));
	if (pFrame->getCurrentView()) {
		pFrame->getCurrentView()->focusChange(AV_FOCUS_HERE);
	}
	pFrameImpl->focusIMIn();
}

void XAP_UnixFrameImpl::_fe::focus_leave(GtkEventControllerFocus * ctrl, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pFrameImpl);

	XAP_Frame* pFrame = pFrameImpl->getFrame();
	g_object_set_data(G_OBJECT(w), "toplevelWindowFocus", GINT_TO_POINTER(FALSE));
	if (pFrame->getCurrentView()) {
		pFrame->getCurrentView()->focusChange(AV_FOCUS_NONE);
	}
	pFrameImpl->focusIMOut();
}

void XAP_UnixFrameImpl::_fe::gesture_pressed(GtkGestureClick * gesture, gint n_press, gdouble x, gdouble y, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pUnixFrameImpl);

	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(gesture));
	if (ev)
		pUnixFrameImpl->setTimeOfLastEvent(gdk_event_get_time(ev));

	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	EV_UnixMouse * pUnixMouse = static_cast<EV_UnixMouse *>(pFrame->getMouse());
	pUnixFrameImpl->resetIMContext();
	gtk_widget_grab_focus(w);

	if (pView && pUnixMouse) {
		GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
		guint button = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture));
		GdkDevice * dev = gtk_event_controller_get_current_event_device(GTK_EVENT_CONTROLLER(gesture));
		bool isTouch = (dev && gdk_device_get_source(dev) == GDK_SOURCE_TOUCHSCREEN);
		pUnixMouse->mouseClick(pView, button, n_press, x, y, state, isTouch);
	}
}

void XAP_UnixFrameImpl::_fe::gesture_released(GtkGestureClick * gesture, gint /*n_press*/, gdouble x, gdouble y, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pUnixFrameImpl);

	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(gesture));
	if (ev)
		pUnixFrameImpl->setTimeOfLastEvent(gdk_event_get_time(ev));

	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	EV_UnixMouse * pUnixMouse = static_cast<EV_UnixMouse *>(pFrame->getMouse());

	if (pView && pUnixMouse) {
		GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
		guint button = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture));
		pUnixMouse->mouseUp(pView, button, x, y, state);
	}
}

/*!
 * Background zoom updater. It updates the view zoom level after all configure
 * events have been processed. This is
 */
gint XAP_UnixFrameImpl::_fe::do_ZoomUpdate(gpointer /* XAP_UnixFrameImpl * */ p)
{
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(p);
	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	FV_View * pView = static_cast<FV_View *>(pFrame->getCurrentView());
	UT_sint32 prevWidth = 0;
	UT_sint32 prevHeight = 0;
	UT_sint32 iNewWidth = 0;
	UT_sint32 iNewHeight = 0;
	if(pView)
	{
		prevWidth = pView->getGraphics()->tdu(pView->getWindowWidth());
		prevHeight = pView->getGraphics()->tdu(pView->getWindowHeight());
		iNewWidth = pUnixFrameImpl->m_iNewWidth;
		iNewHeight = pUnixFrameImpl->m_iNewHeight;
		xxx_UT_DEBUGMSG(("OldWidth %d NewWidth %d \n",prevWidth,iNewWidth));
	}
	if(!pView || pFrame->isFrameLocked() ||
	   ((pUnixFrameImpl->m_bDoZoomUpdate) && (prevWidth == iNewWidth) && (prevHeight == iNewHeight)))
	{
		pUnixFrameImpl->m_iZoomUpdateID = 0;
		pUnixFrameImpl->m_bDoZoomUpdate = false;
		if(pView && !pFrame->isFrameLocked())
		{
				GR_Graphics * pGr = pView->getGraphics ();
				UT_Rect rClip;
				rClip.left = pGr->tlu(0);
				UT_sint32 iHeight = abs(iNewHeight - prevHeight);
				rClip.top = pGr->tlu(iNewHeight - iHeight);
				rClip.width = pGr->tlu(iNewWidth)+1;
				rClip.height = pGr->tlu(iHeight)+1;
				xxx_UT_DEBUGMSG(("Drawing in zoom at x %d y %d height %d width %d \n",rClip.left,rClip.top,rClip.height,rClip.width));
				pView->setWindowSize(iNewWidth, iNewHeight);
				if(!pView->isConfigureChanged())
				{
						pView->queueDraw(&rClip);
				}
				else
				{
						pView->queueDraw();
						pView->setConfigure(false);
				}
		}
		if(pView)
		{
			pView->setWindowSize(iNewWidth, iNewHeight);
		}
		//
		// Come back later when we have a view
		//
   		if(!pView)
			return TRUE;
		return FALSE;
	}
	if(!pView || pFrame->isFrameLocked() ||
	   ((prevWidth == iNewWidth) && (pFrame->getZoomType() != XAP_Frame::z_WHOLEPAGE)))
	{
		xxx_UT_DEBUGMSG(("Abandoning zoom widths are equal \n"));
		pUnixFrameImpl->m_iZoomUpdateID = 0;
		pUnixFrameImpl->m_bDoZoomUpdate = false;
		if(pView && !pFrame->isFrameLocked())
		{
				GR_Graphics * pGr = pView->getGraphics ();
				UT_Rect rClip;
				rClip.left = pGr->tlu(0);
				UT_sint32 iHeight = abs(iNewHeight - prevHeight);
				rClip.top = pGr->tlu(iNewHeight - iHeight);
				rClip.width = pGr->tlu(iNewWidth)+1;
				rClip.height = pGr->tlu(iHeight)+1;
				xxx_UT_DEBUGMSG(("Drawing in zoom at x %d y %d height %d width %d \n",rClip.left,rClip.top,rClip.height,rClip.width));
				pView->setWindowSize(iNewWidth, iNewHeight);
				if(!pView->isConfigureChanged())
				{
						pView->queueDraw(&rClip);
				}
				else
				{
						pView->queueDraw();
						pView->setConfigure(false);
				}
		}
		if(pView)
			pView->setWindowSize(iNewWidth, iNewHeight);
		//
		// Come back later when we have a view
		//
   		if(!pView)
			return TRUE;
		return FALSE;
	}

	pUnixFrameImpl->m_bDoZoomUpdate = true;
	UT_sint32 iLoop = 0;
	do
	{
		// currently, we blow away the old view.  This will change, rendering
		// the loop superfluous.
		pView = static_cast<FV_View *>(pFrame->getCurrentView());

		if(!pView)
		{
			pUnixFrameImpl->m_iZoomUpdateID = 0;
			pUnixFrameImpl->m_bDoZoomUpdate = false;
			return FALSE;
		}

		// oops, we're not ready yet.
		if (pView->isLayoutFilling())
		{
			pUnixFrameImpl->m_iZoomUpdateID = 0;
			pUnixFrameImpl->m_bDoZoomUpdate = false;
			return FALSE;
		}

		iNewWidth = pUnixFrameImpl->m_iNewWidth;
		iNewHeight = pUnixFrameImpl->m_iNewHeight;
		//
		// In web mode we reflow the text to changed page set at the
		// current zoom.
		//
		if((pView->getViewMode() == VIEW_WEB) && (abs(iNewWidth -prevWidth) > 2) && (prevWidth > 10) && (iNewWidth > 10))
		{
			pView->setWindowSize(iNewWidth, iNewHeight);
			pView->reflowWebPageToWindow();
			pView->updateScreen(false);
			//
			// We're done. No more calls needed
			//
			pUnixFrameImpl->m_iZoomUpdateID = 0;
			pUnixFrameImpl->m_bDoZoomUpdate = false;
			return FALSE;
		}
		//
		// If we are here in view_web we just return
		//
		pView->setWindowSize(iNewWidth, iNewHeight);
		if(pView->getViewMode() == VIEW_WEB)
		{
			pUnixFrameImpl->m_iZoomUpdateID = 0;
			pUnixFrameImpl->m_bDoZoomUpdate = false;
			return FALSE;
		}
		pFrame->quickZoom(); // was update zoom
		iLoop++;
	}
	while(((iNewWidth != pUnixFrameImpl->m_iNewWidth) || (iNewHeight != pUnixFrameImpl->m_iNewHeight)) 
		&& (iLoop < 10));

	pUnixFrameImpl->m_iZoomUpdateID = 0;
	pUnixFrameImpl->m_bDoZoomUpdate = false;
	return FALSE;
}

void XAP_UnixFrameImpl::_fe::resize_cb(GtkDrawingArea * area, int width, int height, gpointer /*user_data*/)
{
	GtkWidget * w = GTK_WIDGET(area);
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pUnixFrameImpl);
	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	if (pView) {
		if (pUnixFrameImpl->m_iNewWidth == width && pUnixFrameImpl->m_iNewHeight == height)
			return;
		pUnixFrameImpl->m_iNewWidth = width;
		pUnixFrameImpl->m_iNewHeight = height;

		XAP_App * pApp = XAP_App::getApp();
		UT_sint32 x = 0, y = 0;
		UT_uint32 old_w = 0, old_h = 0, flags = 0;
		pApp->getGeometry(&x, &y, &old_w, &old_h, &flags);
		if (pFrame->getFrameMode() == XAP_NormalFrame && pUnixFrameImpl->m_wTopLevelWindow) {
			GtkWindow * pWin = GTK_WINDOW(pUnixFrameImpl->m_wTopLevelWindow);
			if (!gtk_window_is_maximized(pWin) && !gtk_window_is_fullscreen(pWin)) {
				int gwidth = gtk_widget_get_width(GTK_WIDGET(pWin));
				int gheight = gtk_widget_get_height(GTK_WIDGET(pWin));
				if (gwidth > 0 && gheight > 0)
					pApp->setGeometry(x, y, gwidth, gheight, flags);
			}
		}
		if (!pUnixFrameImpl->m_bDoZoomUpdate && (pUnixFrameImpl->m_iZoomUpdateID == 0)) {
			pUnixFrameImpl->m_iZoomUpdateID = g_idle_add(reinterpret_cast<GSourceFunc>(do_ZoomUpdate), static_cast<gpointer>(pUnixFrameImpl));
		}
	}
	gtk_widget_grab_focus(w);
}

void XAP_UnixFrameImpl::_fe::motion_cb(GtkEventControllerMotion * ctrl, gdouble x, gdouble y, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pUnixFrameImpl);
	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(ctrl));
	if (ev)
		pUnixFrameImpl->setTimeOfLastEvent(gdk_event_get_time(ev));

	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	EV_UnixMouse * pUnixMouse = static_cast<EV_UnixMouse *>(pFrame->getMouse());
	if (pView && pUnixMouse) {
		GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl));
		pUnixMouse->mouseMotion(pView, x, y, state);
	}
}

gboolean XAP_UnixFrameImpl::_fe::scroll_cb(GtkEventControllerScroll * ctrl, gdouble dx, gdouble dy, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_val_if_fail(pUnixFrameImpl, FALSE);
	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(ctrl));
	if (ev)
		pUnixFrameImpl->setTimeOfLastEvent(gdk_event_get_time(ev));

	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	EV_UnixMouse * pUnixMouse = static_cast<EV_UnixMouse *>(pFrame->getMouse());
	if (pView && pUnixMouse) {
		GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl));
		pUnixMouse->mouseScroll(pView, dx, dy, 0.0, 0.0, state);
		return TRUE;
	}
	return FALSE;
}

void XAP_UnixFrameImpl::_fe::key_released(GtkEventControllerKey * ctrl, guint /*keyval*/, guint /*keycode*/, GdkModifierType /*state*/, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	if (!pUnixFrameImpl)
		return;
	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(ctrl));
	if (ev && gtk_im_context_filter_keypress(pUnixFrameImpl->getIMContext(), ev)) {
		pUnixFrameImpl->queueIMReset();
	}
}

gboolean XAP_UnixFrameImpl::_fe::key_pressed(GtkEventControllerKey * ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer /*user_data*/)
{
	GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_val_if_fail(pUnixFrameImpl, FALSE);

	if (pUnixFrameImpl->getIMContext()) {
		if (XAP_Frame * pF = pUnixFrameImpl->getFrame()) {
			if (FV_View * pV = static_cast<FV_View *>(pF->getCurrentView())) {
				if (GR_Graphics * pG = pV->getGraphics()) {
					if (GR_Caret * pCaret = pG->getNthCaret(0)) {
						UT_sint32 cx = 0, cy = 0;
						if (pCaret->getCoords(cx, cy)) {
							GdkRectangle area = {
								static_cast<int>(pG->tdu(cx)),
								static_cast<int>(pG->tdu(cy)),
								1,
								20
							};
							gtk_im_context_set_cursor_location(pUnixFrameImpl->getIMContext(), &area);
						}
					}
				}
			}
		}
	}

	GdkEvent * ev = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(ctrl));
	if (ev && gtk_im_context_filter_keypress(pUnixFrameImpl->getIMContext(), ev)) {
		pUnixFrameImpl->queueIMReset();
		if ((state & GDK_ALT_MASK) || (state & GDK_SUPER_MASK) || (state & GDK_META_MASK))
			return FALSE;
		return TRUE;
	}

	if (ev)
		pUnixFrameImpl->setTimeOfLastEvent(gdk_event_get_time(ev));

	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();
	ev_UnixKeyboard * pUnixKeyboard = static_cast<ev_UnixKeyboard *>(pFrame->getKeyboard());
	if (pView && pUnixKeyboard)
	{
		int group = 0;
		if (ev)
			group = static_cast<int>(gdk_key_event_get_layout(ev));
		pUnixKeyboard->keyPressEvent(pView, keyval, keycode, group, state);
	}

	switch (keyval) {
	case GDK_KEY_Tab:
	case GDK_KEY_ISO_Left_Tab:
	case GDK_KEY_Left:
	case GDK_KEY_Up:
	case GDK_KEY_Right:
	case GDK_KEY_Down:
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
	case GDK_KEY_ISO_Enter:
	case GDK_KEY_BackSpace:
	case GDK_KEY_Delete:
	case GDK_KEY_KP_Delete:
		return TRUE;
	default:
		break;
	}
	return FALSE;
}

gboolean XAP_UnixFrameImpl::_fe::close_request(GtkWindow * win, gpointer /*user_data*/)
{
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(win), "user_data"));
	UT_return_val_if_fail(pUnixFrameImpl, FALSE);
	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	XAP_App * pApp = XAP_App::getApp();
	UT_return_val_if_fail(pApp, FALSE);

	const EV_EditMethodContainer * pEMC = pApp->getEditMethodContainer();
	UT_return_val_if_fail(pEMC, FALSE);

	const EV_EditMethod * pEM = pEMC->findEditMethodByName("closeWindowX");
	UT_ASSERT_HARMLESS(pEM);
	if (pEM && pEM->Fn(pFrame->getCurrentView(), nullptr)) {
		return FALSE;
	}
	return TRUE;
}

void XAP_UnixFrameImpl::_fe::draw_func(GtkDrawingArea * area, cairo_t * cr, int width, int height, gpointer /*user_data*/)
{
	GtkWidget * w = GTK_WIDGET(area);
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	if (!pUnixFrameImpl)
		return;
	FV_View * pView = static_cast<FV_View *>(pUnixFrameImpl->getFrame()->getCurrentView());
	if (pView) {
		GR_UnixCairoGraphics * pGr = static_cast<GR_UnixCairoGraphics*>(pView->getGraphics());
		if (pGr->getPaintCount() > 0) {
			pGr->markDirtyAll();
			gtk_widget_queue_draw(w);
			return;
		}
		const int scale = gtk_widget_get_scale_factor(w);
		cairo_surface_t * backing = pGr->ensureBackingStore(width, height, scale);
		if (backing) {
			UT_Rect dirtyPx;
			if (pGr->consumeDirtyRect(width, height, dirtyPx)) {
				cairo_t * bcr = cairo_create(backing);
				cairo_rectangle(bcr, dirtyPx.left, dirtyPx.top, dirtyPx.width, dirtyPx.height);
				cairo_clip(bcr);
				UT_Rect rClip(pGr->tlu(dirtyPx.left), pGr->tlu(dirtyPx.top),
				              pGr->tlu(dirtyPx.width), pGr->tlu(dirtyPx.height));
				pGr->setCairo(bcr);
				pGr->setClipRect(&rClip);
				pView->drawImmediate(&rClip);
				pGr->setClipRect(nullptr);
				pGr->setCairo(nullptr);
				cairo_destroy(bcr);
			}
			cairo_set_source_surface(cr, backing, 0, 0);
			cairo_paint(cr);
		}
		ap_DocView_sync_accessibility(w);
	}
}

void XAP_UnixFrameImpl::_fe::vScrollChanged(GtkAdjustment * w, gpointer /*data*/)
{
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	UT_return_if_fail(pUnixFrameImpl);
	pUnixFrameImpl->m_iPendingVScroll = static_cast<UT_sint32>(gtk_adjustment_get_value(w));
	if (pUnixFrameImpl->m_iVScrollIdleID != 0)
		return;
	auto actualScroll = +[](gpointer data) -> gboolean {
		auto * pImpl = static_cast<XAP_UnixFrameImpl *>(data);
		pImpl->m_iVScrollIdleID = 0;
		if (XAP_Frame * pFrame = pImpl->getFrame()) {
			if (AV_View * pView = pFrame->getCurrentView())
				pView->sendVerticalScrollEvent(pImpl->m_iPendingVScroll);
		}
		return G_SOURCE_REMOVE;
	};
	pUnixFrameImpl->m_iVScrollIdleID = g_idle_add(actualScroll, pUnixFrameImpl);
}

void XAP_UnixFrameImpl::_fe::hScrollChanged(GtkAdjustment * w, gpointer /*data*/)
{
	XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(g_object_get_data(G_OBJECT(w), "user_data"));
	XAP_Frame* pFrame = pUnixFrameImpl->getFrame();
	AV_View * pView = pFrame->getCurrentView();

	if (pView)
		pView->sendHorizontalScrollEvent(static_cast<UT_sint32>(gtk_adjustment_get_value(w)));
}

void XAP_UnixFrameImpl::_fe::destroy(GtkWidget * /*widget*/, gpointer /*data*/)
{
}

/*****************************************************************/

void XAP_UnixFrameImpl::_nullUpdate() const
{
//   	for (UT_uint32 i = 0; (i < 5) && gtk_events_pending(); i++)
//		gtk_main_iteration ();
}

void XAP_UnixFrameImpl::_initialize()
{
	UT_DEBUGMSG (("XAP_UnixFrameImpl::_initialize()\n"));

    	// get a handle to our keyboard binding mechanism
 	// and to our mouse binding mechanism.
 	EV_EditEventMapper * pEEM = XAP_App::getApp()->getEditEventMapper();
 	UT_ASSERT(pEEM);

	m_pKeyboard = new ev_UnixKeyboard(pEEM);
	UT_ASSERT(m_pKeyboard);

	m_pMouse = new EV_UnixMouse(pEEM);
	UT_ASSERT(m_pMouse);
}

void XAP_UnixFrameImpl::_setCursor(GR_Graphics::Cursor c)
{
//	if (m_cursor == c)
//		return;
//	m_cursor = c;
	FV_View * pView = static_cast<FV_View *>(getFrame()->getCurrentView());
	if(pView)
	{
		GR_Graphics * pG = pView->getGraphics();
		if(pG && pG->queryProperties( GR_Graphics::DGP_PAPER))
			return;
	}
	if(getTopLevelWindow() == nullptr || (m_iFrameMode != XAP_NormalFrame))
		return;

	const char* cursor_name = GR_UnixCairoGraphics::_getCursor(c);
	xxx_UT_DEBUGMSG(("Set cursor number in Frame %d to %s\n", c, cursor_name));
	gtk_widget_set_cursor_from_name(getTopLevelWindow(), cursor_name);
	if (getVBoxWidget())
		gtk_widget_set_cursor_from_name(getVBoxWidget(), cursor_name);
	if (m_wSunkenBox)
		gtk_widget_set_cursor_from_name(m_wSunkenBox, cursor_name);
	if (m_wStatusBar)
		gtk_widget_set_cursor_from_name(m_wStatusBar, cursor_name);
}

UT_sint32 XAP_UnixFrameImpl::_setInputMode(const char * szName)
{
	UT_sint32 result = XAP_App::getApp()->setInputMode(szName);
	if (result == 1)
	{
		// if it actually changed we need to update keyboard and mouse

		EV_EditEventMapper * pEEM = XAP_App::getApp()->getEditEventMapper();
		UT_ASSERT(pEEM);

		m_pKeyboard->setEditEventMap(pEEM);
		m_pMouse->setEditEventMap(pEEM);
	}

	return result;
}

GtkWidget * XAP_UnixFrameImpl::getTopLevelWindow(void) const
{
	return m_wTopLevelWindow;
}

GtkWidget * XAP_UnixFrameImpl::getVBoxWidget(void) const
{
	return m_wVBox;
}

XAP_DialogFactory * XAP_UnixFrameImpl::_getDialogFactory(void)
{
	return &m_dialogFactory;
}

GtkWidget *  XAP_UnixFrameImpl::_createInternalWindow (void)
{
	return gtk_application_window_new(static_cast<XAP_UnixApp*>(XAP_App::getApp())->getGtkApp());
}

// TODO: split me up into smaller pieces/subfunctions
void XAP_UnixFrameImpl::_createTopLevelWindow(void)
{
	// create a top-level window for us.

	if(m_iFrameMode == XAP_NormalFrame)
	{
		m_wTopLevelWindow = _createInternalWindow ();
		gtk_window_set_title(GTK_WINDOW(m_wTopLevelWindow),
				     XAP_App::getApp()->getApplicationTitleForTitleBar());
		gtk_window_set_resizable(GTK_WINDOW(m_wTopLevelWindow), TRUE);

		g_object_set_data(G_OBJECT(m_wTopLevelWindow), "ic_attr", nullptr);
		g_object_set_data(G_OBJECT(m_wTopLevelWindow), "ic", nullptr);

	}
	g_object_set_data(G_OBJECT(m_wTopLevelWindow), "toplevelWindow",
						m_wTopLevelWindow);
	g_object_set_data(G_OBJECT(m_wTopLevelWindow), "toplevelWindowFocus",
						GINT_TO_POINTER(FALSE));
	g_object_set_data(G_OBJECT(m_wTopLevelWindow), "user_data", this);

	_setGeometry ();

	g_signal_connect(G_OBJECT(m_wTopLevelWindow), "close-request",
					 G_CALLBACK(_fe::close_request), nullptr);
	g_signal_connect(G_OBJECT(m_wTopLevelWindow), "destroy",
					 G_CALLBACK(_fe::destroy), nullptr);

	GType dropTypes[] = { GDK_TYPE_FILE_LIST, G_TYPE_FILE, G_TYPE_STRING, GDK_TYPE_TEXTURE };
	GtkDropTarget *drop = gtk_drop_target_new(GDK_TYPE_FILE_LIST, GDK_ACTION_COPY);
	gtk_drop_target_set_gtypes(drop, dropTypes, G_N_ELEMENTS(dropTypes));
	g_signal_connect(drop, "drop", G_CALLBACK(s_gtk4_drop), this);
	gtk_widget_add_controller(m_wTopLevelWindow, GTK_EVENT_CONTROLLER(drop));

	// create a VBox inside it.
	m_wVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	g_object_set_data(G_OBJECT(m_wTopLevelWindow), "vbox", m_wVBox);
	g_object_set_data(G_OBJECT(m_wVBox), "user_data", this);
	gtk_window_set_child(GTK_WINDOW(m_wTopLevelWindow), m_wVBox);

	if (m_iFrameMode != XAP_NoMenusWindowLess) {
		// synthesize a menu from the info in our base class.
		m_pUnixMenu = new EV_UnixMenuBar(static_cast<XAP_UnixApp*>(XAP_App::getApp()), getFrame(), m_szMenuLayoutName,
										 m_szMenuLabelSetName);
		UT_return_if_fail(m_pUnixMenu);
		UT_DebugOnly<bool> bResult;
		bResult = m_pUnixMenu->synthesizeMenuBar();
		UT_ASSERT(bResult);
	}

	// create a toolbar instance for each toolbar listed in our base class.
	// TODO for some reason, the toolbar functions require the TLW to be
	// TODO realized (they reference m_wTopLevelWindow->window) before we call them.

	if(m_iFrameMode == XAP_NormalFrame)
		gtk_widget_realize(m_wTopLevelWindow);

	_createIMContext(m_wTopLevelWindow);

	/* If refactoring the toolbars code, please make sure that toolbars
	 * are created AFTER the main menu bar has been synthesized, otherwise
	 * the embedded build will stop working
	 */
	if(m_iFrameMode == XAP_NormalFrame)
		_createToolbars();

	// Let the app-specific frame code create the contents of
	// the child area of the window (between the toolbars and
	// the status bar).
	m_wSunkenBox = _createDocumentWindow();
	abi_gtk_box_append(GTK_BOX(m_wVBox), m_wSunkenBox, TRUE, TRUE);
	gtk_widget_set_visible(m_wSunkenBox, TRUE);

	if (m_imContext && getViewWidget())
		gtk_im_context_set_client_widget(m_imContext, getViewWidget());

	// Create statusLet the app-specific frame code create the status bar
	// if it wants to.  we will put it below the document
	// window (a peer with toolbars and the overall sunkenbox)
	// so that it will appear outside of the scrollbars.
	m_wStatusBar = nullptr;

#ifdef ENABLE_STATUSBAR
	if(m_iFrameMode == XAP_NormalFrame)
		m_wStatusBar = _createStatusBarWindow();
#endif

	if (m_wStatusBar)
	{
		gtk_widget_set_visible(m_wStatusBar, TRUE);
		abi_gtk_box_append(GTK_BOX(m_wVBox), m_wStatusBar, FALSE, FALSE);
	}

	gtk_widget_set_visible(m_wVBox, TRUE);

	// set the icon
	if(m_iFrameMode == XAP_NormalFrame)
		_setWindowIcon();
}

void XAP_UnixFrameImpl::_createIMContext(GtkWidget *w)
{
	m_imContext = gtk_im_multicontext_new();

	gtk_im_context_set_use_preedit (m_imContext, TRUE);

	gtk_im_context_set_client_widget(m_imContext, w);

	g_signal_connect(G_OBJECT(m_imContext), "commit",
					 G_CALLBACK(_imCommit_cb), this);
	g_signal_connect (m_imContext, "preedit_start",
					  G_CALLBACK (_imPreeditStart_cb), this);
	g_signal_connect (m_imContext, "preedit_changed",
					  G_CALLBACK (_imPreeditChanged_cb), this);
	g_signal_connect (m_imContext, "preedit_end",
					  G_CALLBACK (_imPreeditEnd_cb), this);
	g_signal_connect (m_imContext, "retrieve_surrounding",
					  G_CALLBACK (_imRetrieveSurrounding_cb), this);
	g_signal_connect (m_imContext, "delete_surrounding",
					  G_CALLBACK (_imDeleteSurrounding_cb), this);
}

void XAP_UnixFrameImpl::_imPreeditStart_cb (GtkIMContext * /*context*/,
											gpointer data)
{
	XAP_UnixFrameImpl * pImpl = static_cast<XAP_UnixFrameImpl*>(data);
	if (!pImpl || !pImpl->getFrame())
		return;
	FV_View * pView =
		static_cast<FV_View*>(pImpl->getFrame()->getCurrentView ());
	if (!pView)
		return;

	pImpl->m_iPreeditStart = pView->getInsPoint ();
	pImpl->m_iPreeditLen = 0;

	UT_DEBUGMSG(("@@@@ Preedit Started, pos %d\n", pView->getInsPoint ()));
}

void XAP_UnixFrameImpl::_imPreeditEnd_cb (GtkIMContext * /*context*/,
										  gpointer data)
{
	XAP_UnixFrameImpl * pImpl = static_cast<XAP_UnixFrameImpl*>(data);
	if (!pImpl || !pImpl->getFrame())
		return;
	FV_View * pView =
		static_cast<FV_View*>(pImpl->getFrame()->getCurrentView ());

	UT_DEBUGMSG(("@@@@ Preedit Ended\n"));

	if (pView && pImpl->m_iPreeditLen)
		{
			// Anything that might have been entered as part of pre-edit
			// needs to be nuked.
			UT_DEBUGMSG(("@@@@@ deleting preedit from %d, len %d\n",
						 pImpl->m_iPreeditStart,
						 pImpl->m_iPreeditLen));
			pView->moveInsPtTo (pImpl->m_iPreeditStart);
			pView->cmdCharDelete (true, pImpl->m_iPreeditLen);

			pImpl->m_iPreeditLen = 0;
		}
	else if (!pView)
		{
			pImpl->m_iPreeditLen = 0;
		}

	pImpl->m_iPreeditStart = 0;
}

void XAP_UnixFrameImpl::_imPreeditChanged_cb (GtkIMContext *context,
											  gpointer data)
{
	gchar *text = nullptr;
	size_t len = 0;
	gint   pos;

	XAP_UnixFrameImpl * pImpl = static_cast<XAP_UnixFrameImpl*>(data);
	if (!pImpl)
		return;
	XAP_Frame* pFrame = pImpl->getFrame();
	if (!pFrame)
		return;
	FV_View * pView = static_cast<FV_View*>(pFrame->getCurrentView ());
	ev_UnixKeyboard * pUnixKeyboard =
		static_cast<ev_UnixKeyboard *>(pFrame->getKeyboard());
	if (!pView || !pUnixKeyboard)
		return;

	// delete previous pre-edit, if there is one
	if (pImpl->m_iPreeditLen)
		{
			UT_DEBUGMSG(("deleting preedit from %d, len %d\n",
						 pImpl->m_iPreeditStart,
						 pImpl->m_iPreeditLen));
			pView->moveInsPtTo (pImpl->m_iPreeditStart);
			pView->cmdCharDelete (true, pImpl->m_iPreeditLen);

			pImpl->m_iPreeditLen = 0;
			pImpl->m_iPreeditStart = 0;
		}

	// fetch the updated pre-edit string.
	gtk_im_context_get_preedit_string (context, &text, nullptr, &pos);

	if (!text)
		return;

	len = strlen(text);
	if (len > 0) {
		pImpl->m_iPreeditStart = pView->getInsPoint ();
		pImpl->m_iPreeditLen   = g_utf8_strlen (text, -1);

		pUnixKeyboard->charDataEvent(pView, static_cast<EV_EditBits>(0),
									 text, len);
		UT_DEBUGMSG(("@@@@ Preedit Changed, text %s, len %ld (utf8 chars %d)\n",
					 text, len, pImpl->m_iPreeditLen));
	}
	g_free(text);
}

gint XAP_UnixFrameImpl::_imRetrieveSurrounding_cb (GtkIMContext *context,
												   gpointer data)
{
	XAP_UnixFrameImpl * pImpl = static_cast<XAP_UnixFrameImpl*>(data);
	if (!pImpl || !pImpl->getFrame())
		return FALSE;
	FV_View * pView =
		static_cast<FV_View*>(pImpl->getFrame()->getCurrentView ());
	if (!pView)
		return FALSE;

	PT_DocPosition begin_p, end_p, here;

	begin_p = pView->mapDocPosSimple (FV_DOCPOS_BOB);
	end_p = pView->mapDocPosSimple (FV_DOCPOS_EOB);
	here = pView->getInsPoint ();

	// here can be 0, in that case it's likely out of bounds
	// so we tree it as nothing to do, otherwise it's likely to crash.
	if (here < begin_p) {
		return TRUE;
	}

	UT_UCS4Char * text = nullptr;
	if (end_p > begin_p)
		text = pView->getTextBetweenPos (begin_p, end_p);

	if (!text)
		return TRUE;

	UT_UTF8String utf (text);
	DELETEPV(text);

	const char * raw = utf.utf8_str();
	const glong utfChars = g_utf8_strlen(raw, static_cast<gssize>(utf.byteLength()));
	const glong rawOffset = static_cast<glong>(here - begin_p);
	const glong clampedOffset = (rawOffset < 0) ? 0 : (rawOffset > utfChars ? utfChars : rawOffset);
	const gint cursorIndex = static_cast<gint>(
		g_utf8_offset_to_pointer(raw, clampedOffset) - raw);
	gtk_im_context_set_surrounding_with_selection (context,
												   raw,
												   utf.byteLength (),
												   cursorIndex,
												   cursorIndex);

	return TRUE;
}

gint XAP_UnixFrameImpl::_imDeleteSurrounding_cb (GtkIMContext * /*slave*/,
												 gint offset, gint n_chars,
												 gpointer data)
{
	xxx_UT_DEBUGMSG(("Delete Surrounding\n"));
	XAP_UnixFrameImpl * pImpl = static_cast<XAP_UnixFrameImpl*>(data);
	if (!pImpl || !pImpl->getFrame())
		return FALSE;
	FV_View * pView =
		static_cast<FV_View*>(pImpl->getFrame()->getCurrentView ());
	if (!pView || n_chars <= 0)
		return FALSE;

	PT_DocPosition insPt = pView->getInsPoint ();
	if (static_cast<gint64>(insPt) + static_cast<gint64>(offset) < 0)
		return TRUE;

	pView->moveInsPtTo (static_cast<PT_DocPosition>(static_cast<gint64>(insPt) + static_cast<gint64>(offset)));
	pView->cmdCharDelete (true, static_cast<UT_uint32>(n_chars));

	return TRUE;
}

// Actual keyboard commit should be done here.
void XAP_UnixFrameImpl::_imCommit_cb(GtkIMContext *imc,
									 const gchar *text, gpointer data)
{
	XAP_UnixFrameImpl * impl = static_cast<XAP_UnixFrameImpl*>(data);
	if (impl)
		impl->_imCommit (imc, text);
}

// Actual keyboard commit should be done here.
void XAP_UnixFrameImpl::_imCommit(GtkIMContext * /*imc*/, const gchar * text)
{
	XAP_Frame* pFrame = getFrame();
	if (!pFrame || !text)
		return;
	FV_View * pView = static_cast<FV_View*>(pFrame->getCurrentView ());
	ev_UnixKeyboard * pUnixKeyboard =
		static_cast<ev_UnixKeyboard *>(pFrame->getKeyboard());
	if (!pView || !pUnixKeyboard)
		return;

	if (m_iPreeditLen)
		{
			/* delete previous pre-edit */
			UT_DEBUGMSG(("deleting preedit from %d, len %d\n",
						 m_iPreeditStart,
						 m_iPreeditLen));
			pView->moveInsPtTo (m_iPreeditStart);
			pView->cmdCharDelete (true, m_iPreeditLen);

			m_iPreeditLen = 0;
			m_iPreeditStart = 0;
		}

	pUnixKeyboard->charDataEvent(pView, static_cast<EV_EditBits>(0),
								 text, strlen(text));

	xxx_UT_DEBUGMSG(("<<<<<<<<_imCommit: text %s, len %d\n", text, strlen(text)));
}

GtkIMContext * XAP_UnixFrameImpl::getIMContext()
{
	return m_imContext;
}

struct AbiWindowPlace {
	gint x;
	gint y;
};

static void s_move_x11_window(GtkWidget *window, gint x, gint y)
{
#ifdef GDK_WINDOWING_X11
	GtkNative *native = gtk_widget_get_native(window);
	GdkSurface *surface = native ? gtk_native_get_surface(native) : nullptr;
	if (!surface || !GDK_IS_X11_SURFACE(surface))
		return;
	using MoveFn = int (*)(void *, unsigned long, int, int);
	using FlushFn = int (*)(void *);
	MoveFn moveFn = reinterpret_cast<MoveFn>(dlsym(RTLD_DEFAULT, "XMoveWindow"));
	FlushFn flushFn = reinterpret_cast<FlushFn>(dlsym(RTLD_DEFAULT, "XFlush"));
	if (!moveFn)
		return;
	void *display = gdk_x11_display_get_xdisplay(gdk_surface_get_display(surface));
	unsigned long xid = gdk_x11_surface_get_xid(surface);
	moveFn(display, xid, x, y);
	if (flushFn)
		flushFn(display);
#else
	(void)window;
	(void)x;
	(void)y;
#endif
}

static void s_place_on_map(GtkWidget *window, gpointer)
{
	AbiWindowPlace *place = static_cast<AbiWindowPlace *>(g_object_get_data(G_OBJECT(window), "abi-place"));
	if (!place)
		return;
	s_move_x11_window(window, place->x, place->y);
	g_object_set_data(G_OBJECT(window), "abi-place", nullptr);
}

void XAP_UnixFrameImpl::_setGeometry ()
{
	UT_sint32 app_x = 0;
	UT_sint32 app_y = 0;
	UT_uint32 app_w = 0;
	UT_uint32 app_h = 0;
	UT_uint32 app_f = 0;

	XAP_UnixApp * pApp = static_cast<XAP_UnixApp*>(XAP_App::getApp ());
	pApp->getGeometry (&app_x, &app_y, &app_w, &app_h, &app_f);
	// (ignore app_x, app_y & app_f since the WM will set them for us just fine)

	// This is now done with --geometry parsing.
	if (app_w == 0 || app_w > USHRT_MAX) app_w = 760;
        if (app_h == 0 || app_h > USHRT_MAX) app_h = 520;

	UT_DEBUGMSG(("xap_UnixFrameImpl: app-width=%lu, app-height=%lu\n",
				 static_cast<unsigned long>(app_w),static_cast<unsigned long>(app_h)));

	// set geometry hints as the user requested
	gint user_x = 0;
	gint user_y = 0;
	UT_uint32 uuser_w = static_cast<UT_uint32>(app_w);
	UT_uint32 uuser_h = static_cast<UT_uint32>(app_h);
	UT_uint32 user_f = 0;

	pApp->getWinGeometry (&user_x, &user_y, &uuser_w, &uuser_h, &user_f);
	// to avoid bad signedess warnings
	gint user_w = static_cast<gint>(uuser_w);
	gint user_h = static_cast<gint>(uuser_h);

	UT_DEBUGMSG(("xap_UnixFrameImpl: user-width=%u, user-height=%u\n",
				 static_cast<unsigned>(user_w),static_cast<unsigned>(user_h)));

	// Get fall-back defaults from preferences
	UT_sint32 pref_x = 0;
	UT_sint32 pref_y = 0;
	UT_uint32 pref_w = static_cast<UT_uint32>(app_w);
	UT_uint32 pref_h = static_cast<UT_uint32>(app_h);
	UT_uint32 pref_f = 0;

	pApp->getPrefs()->getGeometry (&pref_x, &pref_y, &pref_w, &pref_h, &pref_f);

	UT_DEBUGMSG(("xap_UnixFrameImpl: pref-width=%lu, pref-height=%lu\n",
				 static_cast<unsigned long>(pref_w),static_cast<unsigned long>(pref_h)));

	if (!(user_f & XAP_UnixApp::GEOMETRY_FLAG_SIZE))
		if (pref_f & PREF_FLAG_GEOMETRY_SIZE)
			{
				user_w = static_cast<guint>(pref_w);
				user_h = static_cast<guint>(pref_h);
				user_f |= XAP_UnixApp::GEOMETRY_FLAG_SIZE;
			}
	if (!(user_f & XAP_UnixApp::GEOMETRY_FLAG_POS))
		if (pref_f & PREF_FLAG_GEOMETRY_POS)
			{
				user_x = static_cast<gint>(pref_x);
				user_y = static_cast<gint>(pref_y);
				user_f |= XAP_UnixApp::GEOMETRY_FLAG_POS;
			}

	UT_DEBUGMSG(("xap_UnixFrameImpl: user-x=%d, user-y=%d\n",
				 static_cast<int>(user_x),static_cast<int>(user_y)));

	if (!(user_f & XAP_UnixApp::GEOMETRY_FLAG_SIZE))
		{
			user_w = static_cast<guint>(app_w);
			user_h = static_cast<guint>(app_h);
		}

	if (user_w > USHRT_MAX)
		user_w = app_w;
        if (user_h > USHRT_MAX)
		user_h = app_h;

	if(getFrame()->getFrameMode() == XAP_NormalFrame)
	{
		gtk_widget_set_size_request(m_wTopLevelWindow, 100, 100);
		if (GdkDisplay* display = gdk_display_get_default()) {
			GListModel * monitors = gdk_display_get_monitors(display);
			if (monitors && g_list_model_get_n_items(monitors) > 0) {
				GdkMonitor * monitor = GDK_MONITOR(g_list_model_get_item(monitors, 0));
				if (monitor) {
					GdkRectangle geometry;
					gdk_monitor_get_geometry(monitor, &geometry);
					user_w = (user_w < geometry.width ? user_w : geometry.width);
					user_h = (user_h < geometry.height ? user_h : geometry.height);
					g_object_unref(monitor);
				}
			}
		}
		gtk_window_set_default_size (GTK_WINDOW(m_wTopLevelWindow), user_w, user_h);
	}

	// Because we're clever, we only honor this flag when we
	// are the first (well, only) top level frame available.
	// This is so the user's window manager can find better
	// places for new windows, instead of having our windows
	// pile upon each other.

	if (pApp->getFrameCount () <= 1)
		if (user_f & XAP_UnixApp::GEOMETRY_FLAG_POS)
			{
				AbiWindowPlace *place = g_new(AbiWindowPlace, 1);
				place->x = user_x;
				place->y = user_y;
				g_object_set_data_full(G_OBJECT(m_wTopLevelWindow), "abi-place", place, g_free);
				g_signal_connect(m_wTopLevelWindow, "map", G_CALLBACK(s_place_on_map), nullptr);
			}

	// Remember geometry settings for next time
	pApp->getPrefs()->setGeometry (user_x, user_y, user_w, user_h, user_f);

}

/*!
 * This code is used by the dynamic menu API to rebuild the menus after a
 * a change in the menu structure.
 */
void XAP_UnixFrameImpl::_rebuildMenus(void)
{
	// no menu? then nothing to rebuild!
	if (!m_pUnixMenu) return;

	// destroy old menu
	m_pUnixMenu->destroy();
	DELETEP(m_pUnixMenu);

	// build new one.
	m_pUnixMenu = new EV_UnixMenuBar(static_cast<XAP_UnixApp*>(XAP_App::getApp()), getFrame(),
					 m_szMenuLayoutName,
					 m_szMenuLabelSetName);
	UT_return_if_fail(m_pUnixMenu);
	UT_DebugOnly<bool> bResult = m_pUnixMenu->rebuildMenuBar();
	UT_ASSERT_HARMLESS(bResult);
}

/*!
 * This code is used by the dynamic toolbar API to rebuild a toolbar after a
 * a change in the toolbar structure.
 */
void XAP_UnixFrameImpl::_rebuildToolbar(UT_uint32 ibar)
{
	XAP_Frame*	pFrame = getFrame();
	// Destroy the old toolbar
	EV_Toolbar * pToolbar = static_cast<EV_Toolbar *>(m_vecToolbars.getNthItem(ibar));
	const char * szTBName = reinterpret_cast<const char *>(m_vecToolbarLayoutNames.getNthItem(ibar));
	EV_UnixToolbar * pUTB = static_cast<EV_UnixToolbar *>(pToolbar);
	UT_sint32 oldpos = pUTB->destroy();

	// Delete the old class
	delete pToolbar;
	if(oldpos < 0) {
		return;
	}

	// Build a new one.
	pToolbar = _newToolbar(pFrame, szTBName,
			       static_cast<const char *>(m_szToolbarLabelSetName));
	static_cast<EV_UnixToolbar *>(pToolbar)->rebuildToolbar(oldpos);
	m_vecToolbars.setNthItem(ibar, pToolbar, nullptr);
	// Refill the framedata pointers

	pFrame->refillToolbarsInFrameData();
	pFrame->repopulateCombos();
}

bool XAP_UnixFrameImpl::_close()
{
	abi_gtk_widget_destroy(m_wTopLevelWindow); // TOPLEVEL
	m_wTopLevelWindow = nullptr;
	return true;
}

bool XAP_UnixFrameImpl::_raise()
{
	UT_ASSERT(m_wTopLevelWindow);
	if (GTK_IS_WINDOW (m_wTopLevelWindow))
		gtk_window_present(GTK_WINDOW (m_wTopLevelWindow));
	return true;
}

bool XAP_UnixFrameImpl::_show()
{
	if(m_wTopLevelWindow) {
		gtk_widget_set_visible(m_wTopLevelWindow, TRUE);
	}

	return true;
}

bool XAP_UnixFrameImpl::_updateTitle()
{
	if (!XAP_FrameImpl::_updateTitle() || (m_wTopLevelWindow== nullptr) || (m_iFrameMode != XAP_NormalFrame))
	{
		// no relevant change, so skip it
		return false;
	}

	if(getFrame()->getFrameMode() == XAP_NormalFrame)
	{
		if (GTK_IS_WINDOW (m_wTopLevelWindow))
			{
				gtk_window_set_title(GTK_WINDOW(m_wTopLevelWindow), getFrame()->getTitle().c_str());
			}
	}
	return true;
}

bool XAP_UnixFrameImpl::_runModalContextMenu(AV_View * pView, const char * szMenuName,
											 UT_sint32 x, UT_sint32 y)
{
	XAP_Frame*	pFrame = getFrame();
	bool bResult = true;

	UT_ASSERT_HARMLESS(!m_pUnixPopup);

	// WL_REFACTOR: we DON'T want to do this
	m_pUnixPopup = new EV_UnixMenuPopup(static_cast<XAP_UnixApp*>(XAP_App::getApp()),
										pFrame, szMenuName, m_szMenuLabelSetName);

	if (m_pUnixPopup && m_pUnixPopup->synthesizeMenuPopup())
	{
		m_pUnixPopup->refreshMenu(pView);
		GtkWidget * popover = m_pUnixPopup->getMenuHandle();
		GtkWidget * anchor = getViewWidget() ? getViewWidget() : m_wTopLevelWindow;
		if (popover && anchor && GTK_IS_POPOVER(popover))
		{
			if (pView && pView->getGraphics())
			{
				x = pView->getGraphics()->tdu(x);
				y = pView->getGraphics()->tdu(y);
			}
			gtk_widget_set_parent(popover, anchor);
			GdkRectangle rect = { static_cast<int>(x), static_cast<int>(y), 1, 1 };
			gtk_popover_set_pointing_to(GTK_POPOVER(popover), &rect);
			gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
			gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_BOTTOM);

			struct PopupLoopState {
				GMainLoop * loop;
				gboolean done;
			} state = { g_main_loop_new(nullptr, FALSE), FALSE };
			auto on_closed = +[](GtkWidget *, gpointer user_data) {
				auto * st = static_cast<PopupLoopState *>(user_data);
				st->done = TRUE;
				if (g_main_loop_is_running(st->loop))
					g_main_loop_quit(st->loop);
			};
			g_object_ref(popover);
			gulong sigClosed = g_signal_connect(popover, "closed", G_CALLBACK(on_closed), &state);
			gulong sigDestroy = g_signal_connect(popover, "destroy", G_CALLBACK(on_closed), &state);
			gtk_popover_popup(GTK_POPOVER(popover));
			if (!state.done)
				g_main_loop_run(state.loop);
			if (g_signal_handler_is_connected(popover, sigClosed))
				g_signal_handler_disconnect(popover, sigClosed);
			if (g_signal_handler_is_connected(popover, sigDestroy))
				g_signal_handler_disconnect(popover, sigDestroy);
			g_main_loop_unref(state.loop);
			if (gtk_widget_get_parent(popover))
				gtk_widget_unparent(popover);
			g_object_unref(popover);
		}
	}

	if (pFrame && pFrame->getCurrentView())
		pFrame->getCurrentView()->focusChange( AV_FOCUS_HERE);

	DELETEP(m_pUnixPopup);
	return bResult;
}

void XAP_UnixFrameImpl::setTimeOfLastEvent(guint32 eventTime)
{
	static_cast<XAP_UnixApp*>(XAP_App::getApp())->setTimeOfLastEvent(eventTime);
}

void XAP_UnixFrameImpl::_queue_resize()
{
	gtk_widget_queue_resize(m_wTopLevelWindow);
}

EV_Menu* XAP_UnixFrameImpl::_getMainMenu()
{
	return m_pUnixMenu;
}

void XAP_UnixFrameImpl::_setFullScreen(bool changeToFullScreen)
{
	if (!GTK_IS_WINDOW(m_wTopLevelWindow)) return;

	if (changeToFullScreen)
		gtk_window_fullscreen (GTK_WINDOW(m_wTopLevelWindow));
	else
		gtk_window_unfullscreen (GTK_WINDOW(m_wTopLevelWindow));
}

EV_Toolbar * XAP_UnixFrameImpl::_newToolbar(XAP_Frame *pFrame,
											const char *szLayout,
											const char *szLanguage)
{
	EV_UnixToolbar *pToolbar = nullptr;
#ifdef HAVE_GCONF
	pToolbar = new EV_GnomeToolbar(static_cast<XAP_UnixApp *>(XAP_App::getApp()), pFrame, szLayout, szLanguage);
#else
	pToolbar = new EV_UnixToolbar(static_cast<XAP_UnixApp *>(XAP_App::getApp()), pFrame, szLayout, szLanguage);
#endif
	return pToolbar;
}
