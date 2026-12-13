/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t; -*- */
/* AbiWord
 * Copyright (C) 2005 Martin Sevior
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
#include <stdio.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "xap_UnixDialogHelper.h"
#include "xap_App.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixWidget.h"
#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_UnixDialog_Latex.h"
#include "xap_Dlg_MessageBox.h"
#ifdef HAVE_GO_MATH_EDITOR_NEW
#include <goffice/goffice.h>
#else
#include <pango/pangocairo.h>
#endif

static void s_close_clicked(GtkWidget * /*widget*/,AP_UnixDialog_Latex * dlg)
{
	UT_ASSERT(dlg);
	dlg->event_Close();
}

static void s_destroy_clicked(GtkWidget * /*widget*/,AP_UnixDialog_Latex * dlg)
{
	UT_ASSERT(dlg);
	dlg->event_Close();
}

static void s_insert_clicked(GtkWidget * /*widget*/,AP_UnixDialog_Latex * dlg)
{
	UT_ASSERT(dlg);
	dlg->event_Insert();
}

XAP_Dialog * AP_UnixDialog_Latex::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return new AP_UnixDialog_Latex(pFactory,id);
}

AP_UnixDialog_Latex::AP_UnixDialog_Latex(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
  : AP_Dialog_Latex(pDlgFactory, id),
  m_wClose(nullptr),
  m_wInsert(nullptr),
  m_wText(nullptr)
#ifndef HAVE_GO_MATH_EDITOR_NEW
  , m_wPreview(nullptr)
#endif
{
  UT_DEBUGMSG(("Constructing Latex dialog %p \n",this));
}

AP_UnixDialog_Latex::~AP_UnixDialog_Latex(void)
{
}

void  AP_UnixDialog_Latex::activate(void)
{
	// FIXME move to XP
	UT_ASSERT (m_windowMain);
	
	ConstructWindowName();

	XAP_gtk_window_raise(m_windowMain);
}

void AP_UnixDialog_Latex::runModeless(XAP_Frame * pFrame)
{
	constructDialog();
	UT_return_if_fail(m_windowMain);

	abiSetupModelessDialog(m_windowMain, pFrame, this, 
						   GTK_RESPONSE_CLOSE);
	gtk_widget_set_visible(m_windowMain, TRUE);
}


void AP_UnixDialog_Latex::event_Insert(void)
{
	getLatexFromGUI();
	if (convertLatexToMathML())
	{
		insertIntoDoc();
	}
}

void AP_UnixDialog_Latex::event_Close(void)
{
	destroy();
}

void AP_UnixDialog_Latex::event_WindowDelete(void)
{
	destroy();
}

void AP_UnixDialog_Latex::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
	// FIXME put that in XP code
	UT_ASSERT(m_windowMain);
	ConstructWindowName();
	gtk_window_set_title (GTK_WINDOW(m_windowMain), m_sWindowName.utf8_str());
}

void AP_UnixDialog_Latex::destroy(void)
{
	m_answer = AP_Dialog_Latex::a_CANCEL;	
	modeless_cleanup();
#ifndef HAVE_GO_MATH_EDITOR_NEW
	m_wPreview = nullptr;
#endif
	if (m_windowMain != nullptr)
	{
		abi_gtk_widget_destroy(m_windowMain); // TOPLEVEL
		m_windowMain = nullptr;
	}
}

void AP_UnixDialog_Latex::setLatexInGUI(void)
{
	UT_UTF8String sLatex;
	getLatex(sLatex);
#ifdef HAVE_GO_MATH_EDITOR_NEW
	go_math_editor_set_itex(GO_MATH_EDITOR(m_wText), sLatex.utf8_str());
	go_math_editor_set_inline(GO_MATH_EDITOR(m_wText), m_compact);
#else
	GtkTextBuffer * buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (m_wText));
	gtk_text_buffer_set_text (buffer, sLatex.utf8_str(), -1);
	queueSourcePreview();
#endif
}

bool AP_UnixDialog_Latex::getLatexFromGUI(void)
{
	UT_UTF8String sLatex;

	//
	// Get the chars from the widget
	//
	gchar * sz = nullptr;
#ifdef HAVE_GO_MATH_EDITOR_NEW
	m_compact = go_math_editor_get_inline(GO_MATH_EDITOR(m_wText));
	sz = go_math_editor_get_itex(GO_MATH_EDITOR(m_wText));
#else
	GtkTextBuffer * buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (m_wText));
	GtkTextIter startIter,endIter;
	gtk_text_buffer_get_start_iter  (buffer,&startIter);
	gtk_text_buffer_get_end_iter    (buffer,&endIter);
	sz = gtk_text_buffer_get_text   (buffer,&startIter,&endIter,TRUE);
#endif

	sLatex = sz;
	g_free(sz);
	UT_DEBUGMSG(("LAtex from widget is %s \n",sLatex.utf8_str()));
	setLatex(sLatex);

	return true;
}

#ifndef HAVE_GO_MATH_EDITOR_NEW

/*
 * No MathML typesetter is linked without libgoffice.
 * GR_EmbedManager::render only replays a PNG or SVG snapshot, and
 * convert() returns false. The abimathview plugin is not in this tree,
 * so the preview shows the source as entered.
 */
static void s_latex_buffer_changed(GtkTextBuffer * /*buffer*/, AP_UnixDialog_Latex * dlg)
{
	if (dlg)
		dlg->queueSourcePreview();
}

#if GTK_CHECK_VERSION(4, 0, 0)
static void s_latex_preview_draw(GtkDrawingArea * area, cairo_t * cr, int width, int height, gpointer data)
{
	static_cast<AP_UnixDialog_Latex *>(data)->drawSourcePreview(GTK_WIDGET(area), cr, width, height);
}
#else
static gboolean s_latex_preview_draw(GtkWidget * widget, cairo_t * cr, gpointer data)
{
	GtkAllocation alloc;
	gtk_widget_get_allocation(widget, &alloc);
	static_cast<AP_UnixDialog_Latex *>(data)->drawSourcePreview(widget, cr, alloc.width, alloc.height);
	return FALSE;
}
#endif

void AP_UnixDialog_Latex::queueSourcePreview(void)
{
	if (m_wPreview)
		gtk_widget_queue_draw(m_wPreview);
}

void AP_UnixDialog_Latex::drawSourcePreview(GtkWidget * area, cairo_t * cr, int width, int height)
{
	if (!area || !cr || !m_wText || width <= 2 || height <= 2)
		return;

	GdkRGBA fg = { 0.f, 0.f, 0.f, 1.f };
#if GTK_CHECK_VERSION(4, 0, 0)
	gtk_widget_get_color(area, &fg);
#else
	GtkStyleContext * ctx = gtk_widget_get_style_context(area);
	if (ctx)
		gtk_style_context_get_color(ctx, GTK_STATE_FLAG_NORMAL, &fg);
#endif

	cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.06);
	cairo_rectangle(cr, 0, 0, width, height);
	cairo_fill(cr);
	cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.45);
	cairo_set_line_width(cr, 1.0);
	cairo_rectangle(cr, 0.5, 0.5, width - 1.0, height - 1.0);
	cairo_stroke(cr);

	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(m_wText));
	GtkTextIter startIter, endIter;
	gtk_text_buffer_get_start_iter(buffer, &startIter);
	gtk_text_buffer_get_end_iter(buffer, &endIter);
	gchar * sz = gtk_text_buffer_get_text(buffer, &startIter, &endIter, FALSE);
	if (!sz || !*sz)
	{
		g_free(sz);
		return;
	}

	const int pad = 10;
	int inner = width - 2 * pad;
	if (inner < 1)
		inner = 1;

	PangoLayout * layout = gtk_widget_create_pango_layout(area, sz);
	g_free(sz);
	if (!layout)
		return;

	PangoFontDescription * desc = pango_font_description_from_string("Serif Italic 16");
	if (desc)
	{
		pango_layout_set_font_description(layout, desc);
		pango_font_description_free(desc);
	}
	pango_layout_set_width(layout, inner * PANGO_SCALE);
	pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
	pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);

	int th = 0;
	pango_layout_get_pixel_size(layout, nullptr, &th);
	int avail = height - 2 * pad;
	if (avail < 1)
		avail = 1;
	int y = pad;
	if (avail > th)
		y = pad + (avail - th) / 2;

	cairo_save(cr);
	cairo_rectangle(cr, pad, pad, inner, avail);
	cairo_clip(cr);
	cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, fg.alpha);
	cairo_move_to(cr, pad, y);
	pango_cairo_update_layout(cr, layout);
	pango_cairo_show_layout(cr, layout);
	cairo_restore(cr);
	g_object_unref(layout);
}

#endif

/*****************************************************************/

void AP_UnixDialog_Latex::constructDialog(void)
{	
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();

#ifdef HAVE_GO_MATH_EDITOR_NEW
	m_windowMain = abiDialogNew("latex", TRUE);
	m_wClose = abi_gtk_dialog_add_button(m_windowMain,"Close",0);
	m_wInsert = abi_gtk_dialog_add_button(m_windowMain,"Insert",1);
	m_wText = go_math_editor_new();
	gtk_widget_set_size_request (m_wText, 300, -1);
	abi_gtk_box_append(GTK_BOX(abi_gtk_dialog_get_content_area(m_windowMain)),
	                m_wText, TRUE, TRUE);
#else
	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_Latex.ui");

    // Update our member variables with the important widgets that
    // might need to be queried or altered later
	m_windowMain = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_Latex"));
	m_wClose = GTK_WIDGET(gtk_builder_get_object(builder, "wClose"));
	m_wInsert =  GTK_WIDGET(gtk_builder_get_object(builder, "wInsert"));
	m_wText = GTK_WIDGET(gtk_builder_get_object(builder, "wTextView"));
#endif

	// localize the strings in our dialog, and set tags for some widgets

	localizeButtonUnderline(m_wInsert, pSS, AP_STRING_ID_DLG_InsertButton);

#ifdef HAVE_GO_MATH_EDITOR_NEW
	localizeButtonUnderline(m_wClose, pSS, AP_STRING_ID_DLG_CloseButton);
#else
	localizeLabelMarkup(GTK_WIDGET(gtk_builder_get_object(builder, "lbLatexEquation")), pSS, AP_STRING_ID_DLG_Latex_LatexEquation);

	localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbExample")), pSS, AP_STRING_ID_DLG_Latex_Example);
#endif

	ConstructWindowName();
	gtk_window_set_title (GTK_WINDOW(m_windowMain), m_sWindowName.utf8_str());

	connectBasicSignals();
	g_signal_connect(G_OBJECT(m_windowMain), "destroy",
					   G_CALLBACK(s_destroy_clicked),
					   reinterpret_cast<gpointer>(this));
	g_signal_connect(G_OBJECT(m_wClose), "clicked",
					   G_CALLBACK(s_close_clicked),
					   reinterpret_cast<gpointer>(this));

	g_signal_connect(G_OBJECT(m_wInsert), "clicked",
					   G_CALLBACK(s_insert_clicked),
					   reinterpret_cast<gpointer>(this));

#ifndef HAVE_GO_MATH_EDITOR_NEW
	m_wPreview = GTK_WIDGET(gtk_builder_get_object(builder, "wLatexPreview"));
	if (m_wPreview && m_wText)
	{
#if GTK_CHECK_VERSION(4, 0, 0)
		gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(m_wPreview),
					       s_latex_preview_draw, this, nullptr);
#else
		g_signal_connect(G_OBJECT(m_wPreview), "draw",
				 G_CALLBACK(s_latex_preview_draw),
				 reinterpret_cast<gpointer>(this));
#endif
		GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(m_wText));
		g_signal_connect(G_OBJECT(buffer), "changed",
				 G_CALLBACK(s_latex_buffer_changed),
				 reinterpret_cast<gpointer>(this));
	}
	g_object_unref(G_OBJECT(builder));
#endif
}

