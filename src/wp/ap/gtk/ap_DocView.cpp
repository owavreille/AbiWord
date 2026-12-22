/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* The AbiWord Document view Widget 
 *
 * Copyright (C) 2007 Michael Gorse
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

#include <string.h>
#include <glib/gi18n.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap_DocView.h"
//#include "at_DocView.h"
#include "ut_debugmsg.h"

#include <gsf/gsf.h>

#include "fv_View.h"
#include "pd_Document.h"
#include "pf_Frag.h"
#include "pf_Frag_Strux.h"
#include "pf_Frag_Text.h"
#include "pt_PieceTable.h"
#include "xap_App.h"
#include "xap_Frame.h"
#include "xap_Strings.h"
#include "xap_UnixFrameImpl.h"

#include <string>

// our parent class
// static GtkDrawingAreaClass * parent_class = 0;

/**************************************************************************/
/**************************************************************************/

#define GET_CLASS(instance) G_TYPE_INSTANCE_GET_CLASS (instance, AP_DOCVIEW_TYPE, ApDocViewClass)

static const gsize kMaxAccessibleBytes = 4u * 1024u * 1024u;

struct AbiDocViewA11y
{
	gchar * text;
	guint caret;
	guint sel_start;
	guint sel_length;
	gboolean has_sel;
	guint sync_idle_id;
	pt_PieceTable * last_piece;
	UT_uint32 last_undo_pos;
	UT_uint32 last_redo_pos;
	UT_uint32 last_xid;
	PT_DocPosition last_doc_end;
	PT_DocPosition last_caret_pos;
	PT_DocPosition last_sel_left;
	PT_DocPosition last_sel_right;
	gboolean last_has_sel;
	gboolean synced_once;
};

static GQuark
abi_docview_a11y_quark(void)
{
	static GQuark quark = 0;
	if (!quark)
		quark = g_quark_from_static_string("abi-docview-a11y");
	return quark;
}

static void
abi_docview_a11y_free(gpointer data)
{
	AbiDocViewA11y * state = static_cast<AbiDocViewA11y *>(data);
	if (!state)
		return;
	if (state->sync_idle_id != 0)
	{
		g_source_remove(state->sync_idle_id);
		state->sync_idle_id = 0;
	}
	g_free(state->text);
	g_free(state);
}

static FV_View *
abi_docview_view(GtkWidget * widget)
{
	XAP_UnixFrameImpl * impl = static_cast<XAP_UnixFrameImpl *>(
		g_object_get_data(G_OBJECT(widget), "user_data"));
	if (!impl || !impl->getFrame())
		return nullptr;
	return static_cast<FV_View *>(impl->getFrame()->getCurrentView());
}

static pt_PieceTable *
abi_docview_piece_table(GtkWidget * widget)
{
	FV_View * view = abi_docview_view(widget);
	PD_Document * doc = view ? view->getDocument() : nullptr;
	return doc ? doc->getPieceTable() : nullptr;
}

static std::string
abi_docview_extract_text(pt_PieceTable * piece)
{
	std::string utf8;
	if (!piece)
		return utf8;

	bool started = false;
	for (pf_Frag * frag = piece->getFragments().getFirst();
		 frag && utf8.size() < kMaxAccessibleBytes;
		 frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
			if (started && kind == PTX_Block)
				utf8.push_back('\n');
		}
		else if (frag->getType() == pf_Frag::PFT_Text)
		{
			utf8 += static_cast<const pf_Frag_Text *>(frag)->toString();
			started = true;
		}
	}
	if (utf8.size() > kMaxAccessibleBytes) {
		size_t cut = kMaxAccessibleBytes;
		while (cut > 0 && (static_cast<unsigned char>(utf8[cut]) & 0xC0u) == 0x80u)
			--cut;
		utf8.resize(cut);
	}
	return utf8;
}

static guint
abi_docview_offset_for_pos(pt_PieceTable * piece, PT_DocPosition pos)
{
	guint offset = 0;
	bool started = false;
	if (!piece)
		return 0;

	for (pf_Frag * frag = piece->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		const PT_DocPosition start = frag->getPos();
		const PT_DocPosition end = start + frag->getLength();
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
			if (started && kind == PTX_Block)
			{
				if (pos <= start)
					return offset;
				++offset;
			}
			continue;
		}
		if (frag->getType() != pf_Frag::PFT_Text)
		{
			if (pos < end && pos >= start)
				return offset;
			continue;
		}
		if (pos <= start)
			return offset;
		if (pos < end)
			return offset + static_cast<guint>(pos - start);
		offset += frag->getLength();
		started = true;
	}
	return offset;
}

static GBytes *
abi_docview_slice_bytes(const char * utf8, guint start, guint end)
{
	if (!utf8)
		utf8 = "";
	const glong nchars = g_utf8_strlen(utf8, -1);
	if (end == G_MAXUINT || end > static_cast<guint>(nchars))
		end = static_cast<guint>(nchars);
	if (start > end)
		start = end;
	const char * from = g_utf8_offset_to_pointer(utf8, static_cast<glong>(start));
	const char * to = g_utf8_offset_to_pointer(utf8, static_cast<glong>(end));
	return g_bytes_new(from, static_cast<gsize>(to - from));
}

static void
abi_docview_range_for_granularity(const char * utf8, guint offset,
								  GtkAccessibleTextGranularity granularity,
								  guint * start, guint * end)
{
	const guint nchars = utf8 ? static_cast<guint>(g_utf8_strlen(utf8, -1)) : 0;
	if (offset > nchars)
		offset = nchars;

	guint from = offset;
	guint to = offset;
	if (!utf8 || nchars == 0)
	{
		if (start)
			*start = 0;
		if (end)
			*end = 0;
		return;
	}

	if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER)
	{
		to = (offset < nchars) ? offset + 1 : offset;
	}
	else if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD)
	{
		const char * pAt = g_utf8_offset_to_pointer(utf8, static_cast<glong>(offset));
		const char * pBack = pAt;
		while (from > 0)
		{
			const char * prev = g_utf8_prev_char(pBack);
			if (g_unichar_isspace(g_utf8_get_char(prev)))
				break;
			pBack = prev;
			--from;
		}
		const char * pFwd = pAt;
		while (to < nchars)
		{
			if (g_unichar_isspace(g_utf8_get_char(pFwd)))
				break;
			pFwd = g_utf8_next_char(pFwd);
			++to;
		}
	}
	else
	{
		const char * pAt = g_utf8_offset_to_pointer(utf8, static_cast<glong>(offset));
		const char * pBack = pAt;
		while (from > 0)
		{
			const char * prev = g_utf8_prev_char(pBack);
			if (g_utf8_get_char(prev) == '\n')
				break;
			pBack = prev;
			--from;
		}
		const char * pFwd = pAt;
		while (to < nchars)
		{
			const gunichar ch = g_utf8_get_char(pFwd);
			pFwd = g_utf8_next_char(pFwd);
			++to;
			if (ch == '\n')
				break;
		}
	}

	if (start)
		*start = from;
	if (end)
		*end = to;
}

static GBytes *
ap_docview_accessible_get_contents(GtkAccessibleText * self, unsigned int start, unsigned int end)
{
	const std::string utf8 = abi_docview_extract_text(abi_docview_piece_table(GTK_WIDGET(self)));
	return abi_docview_slice_bytes(utf8.c_str(), start, end);
}

static GBytes *
ap_docview_accessible_get_contents_at(GtkAccessibleText * self, unsigned int offset,
									  GtkAccessibleTextGranularity granularity,
									  unsigned int * start, unsigned int * end)
{
	const std::string utf8 = abi_docview_extract_text(abi_docview_piece_table(GTK_WIDGET(self)));
	guint from = 0;
	guint to = 0;
	abi_docview_range_for_granularity(utf8.c_str(), offset, granularity, &from, &to);
	if (start)
		*start = from;
	if (end)
		*end = to;
	return abi_docview_slice_bytes(utf8.c_str(), from, to);
}

static unsigned int
ap_docview_accessible_get_caret_position(GtkAccessibleText * self)
{
	FV_View * view = abi_docview_view(GTK_WIDGET(self));
	pt_PieceTable * piece = abi_docview_piece_table(GTK_WIDGET(self));
	if (!view || !piece)
		return 0;
	return abi_docview_offset_for_pos(piece, view->getPoint());
}

static gboolean
ap_docview_accessible_get_selection(GtkAccessibleText * self, gsize * n_ranges,
									GtkAccessibleTextRange ** ranges)
{
	FV_View * view = abi_docview_view(GTK_WIDGET(self));
	pt_PieceTable * piece = abi_docview_piece_table(GTK_WIDGET(self));
	if (!view || !piece || view->isSelectionEmpty())
	{
		if (n_ranges)
			*n_ranges = 0;
		if (ranges)
			*ranges = nullptr;
		return FALSE;
	}

	const guint start = abi_docview_offset_for_pos(piece, view->getSelectionLeftAnchor());
	const guint end = abi_docview_offset_for_pos(piece, view->getSelectionRightAnchor());
	GtkAccessibleTextRange * range = g_new0(GtkAccessibleTextRange, 1);
	range->start = start;
	range->length = (end > start) ? (end - start) : 0;
	if (n_ranges)
		*n_ranges = 1;
	if (ranges)
		*ranges = range;
	else
		g_free(range);
	return TRUE;
}

static gboolean
ap_docview_accessible_get_attributes(GtkAccessibleText * /*self*/, unsigned int /*offset*/,
									 gsize * n_ranges, GtkAccessibleTextRange ** ranges,
									 char *** attribute_names, char *** attribute_values)
{
	if (n_ranges)
		*n_ranges = 0;
	if (ranges)
		*ranges = nullptr;
	if (attribute_names)
		*attribute_names = nullptr;
	if (attribute_values)
		*attribute_values = nullptr;
	return FALSE;
}

static void
ap_docview_accessible_get_default_attributes(GtkAccessibleText * /*self*/,
											 char *** attribute_names,
											 char *** attribute_values)
{
	if (attribute_names)
		*attribute_names = nullptr;
	if (attribute_values)
		*attribute_values = nullptr;
}

static void
ap_DocView_accessible_text_init(GtkAccessibleTextInterface * iface, gpointer)
{
	iface->get_contents = ap_docview_accessible_get_contents;
	iface->get_contents_at = ap_docview_accessible_get_contents_at;
	iface->get_caret_position = ap_docview_accessible_get_caret_position;
	iface->get_selection = ap_docview_accessible_get_selection;
	iface->get_attributes = ap_docview_accessible_get_attributes;
	iface->get_default_attributes = ap_docview_accessible_get_default_attributes;
}

static void
ap_DocView_size_allocate(GtkWidget * widget, int width, int height, int baseline)
{
	GtkWidgetClass * parent_class = GTK_WIDGET_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(widget)));
	if (parent_class && parent_class->size_allocate)
		parent_class->size_allocate(widget, width, height, baseline);
	for (GtkWidget * child = gtk_widget_get_first_child(widget);
	     child != nullptr;
	     child = gtk_widget_get_next_sibling(child))
	{
		if (GTK_IS_POPOVER(child))
			gtk_popover_present(GTK_POPOVER(child));
	}
}

static void
ap_DocView_class_init(GtkWidgetClass *widget_class, gpointer)
{
#ifdef LOGFILE
	fprintf(getlogfile(),"ap_DocView class init \n");
#endif
	widget_class->size_allocate = ap_DocView_size_allocate;
	gtk_widget_class_set_accessible_role(widget_class, GTK_ACCESSIBLE_ROLE_TEXT_BOX);
}

static void
ap_DocView_instance_init(GTypeInstance * instance, gpointer)
{
	g_object_set_qdata_full(G_OBJECT(instance), abi_docview_a11y_quark(),
							g_new0(AbiDocViewA11y, 1), abi_docview_a11y_free);
}

GSF_CLASS_FULL(ApDocView, ap_DocView,
			   nullptr, nullptr,
			   ap_DocView_class_init, nullptr,
			   ap_DocView_instance_init,
			   GTK_TYPE_DRAWING_AREA, 0,
			   GSF_INTERFACE(ap_DocView_accessible_text_init, GTK_TYPE_ACCESSIBLE_TEXT))

/**
 * ap_DocView_new
 *
 * Creates a new ApDocView widget
 */
extern "C" GtkWidget *
ap_DocView_new (void)
{
	ApDocView * abi;
	UT_DEBUGMSG(("Constructing ApDocView \n"));
	abi = static_cast<ApDocView *>(g_object_new (ap_DocView_get_type (), nullptr));

	GtkWidget * widget = GTK_WIDGET (abi);
	gtk_widget_set_focusable(widget, TRUE);

	const XAP_StringSet * strings = XAP_App::getApp() ? XAP_App::getApp()->getStringSet() : nullptr;
	const char * label = strings ? strings->getValue(XAP_STRING_ID_ACCESSIBILITY_Document) : nullptr;
	gtk_accessible_update_property(GTK_ACCESSIBLE(widget),
		GTK_ACCESSIBLE_PROPERTY_LABEL, (label && *label) ? label : "Document",
		-1);
	return widget;
}

static gboolean
abi_docview_sync_accessibility_idle(gpointer data)
{
	GtkWidget * widget = GTK_WIDGET(data);
	if (!widget || !GTK_IS_ACCESSIBLE_TEXT(widget))
		return G_SOURCE_REMOVE;

	AbiDocViewA11y * state = static_cast<AbiDocViewA11y *>(
		g_object_get_qdata(G_OBJECT(widget), abi_docview_a11y_quark()));
	if (!state)
		return G_SOURCE_REMOVE;

	state->sync_idle_id = 0;

	FV_View * view = abi_docview_view(widget);
	PD_Document * doc = view ? view->getDocument() : nullptr;
	pt_PieceTable * piece = doc ? doc->getPieceTable() : nullptr;

	UT_uint32 undo_pos = 0;
	UT_uint32 redo_pos = 0;
	UT_uint32 top_xid = 0;
	PT_DocPosition doc_end = 0;
	if (piece && doc)
	{
		undo_pos = doc->undoCount(true);
		redo_pos = doc->undoCount(false);
		top_xid = piece->getTopXID();
		doc->getBounds(true, doc_end);
	}

	const PT_DocPosition caret_pos = view ? view->getPoint() : 0;
	const gboolean cur_has_sel = (view && piece && !view->isSelectionEmpty()) ? TRUE : FALSE;
	const PT_DocPosition sel_left = cur_has_sel ? view->getSelectionLeftAnchor() : 0;
	const PT_DocPosition sel_right = cur_has_sel ? view->getSelectionRightAnchor() : 0;

	const bool doc_changed = !state->synced_once ||
		state->last_piece != piece ||
		state->last_undo_pos != undo_pos ||
		state->last_redo_pos != redo_pos ||
		state->last_xid != top_xid ||
		state->last_doc_end != doc_end;

	const bool caret_changed = !state->synced_once ||
		doc_changed ||
		state->last_caret_pos != caret_pos;

	const bool sel_changed = !state->synced_once ||
		doc_changed ||
		state->last_has_sel != cur_has_sel ||
		state->last_sel_left != sel_left ||
		state->last_sel_right != sel_right;

	if (!doc_changed && !caret_changed && !sel_changed)
		return G_SOURCE_REMOVE;

	state->synced_once = TRUE;
	state->last_piece = piece;
	state->last_undo_pos = undo_pos;
	state->last_redo_pos = redo_pos;
	state->last_xid = top_xid;
	state->last_doc_end = doc_end;
	state->last_caret_pos = caret_pos;
	state->last_has_sel = cur_has_sel;
	state->last_sel_left = sel_left;
	state->last_sel_right = sel_right;

	if (doc_changed)
	{
		const std::string utf8 = abi_docview_extract_text(piece);
		const guint old_len = state->text ? static_cast<guint>(g_utf8_strlen(state->text, -1)) : 0;
		const guint new_len = static_cast<guint>(g_utf8_strlen(utf8.c_str(), -1));
		const bool text_changed = !state->text || strcmp(state->text, utf8.c_str()) != 0;
		if (text_changed)
		{
			if (old_len > 0)
				gtk_accessible_text_update_contents(GTK_ACCESSIBLE_TEXT(widget),
					GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_REMOVE, 0, old_len);
			g_free(state->text);
			state->text = g_strdup(utf8.c_str());
			if (new_len > 0)
				gtk_accessible_text_update_contents(GTK_ACCESSIBLE_TEXT(widget),
					GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_INSERT, 0, new_len);
		}
	}

	if (caret_changed)
	{
		const guint caret = (view && piece) ? abi_docview_offset_for_pos(piece, caret_pos) : 0;
		if (state->caret != caret)
		{
			state->caret = caret;
			gtk_accessible_text_update_caret_position(GTK_ACCESSIBLE_TEXT(widget));
		}
	}

	if (sel_changed)
	{
		guint sel_start = 0;
		guint sel_length = 0;
		if (cur_has_sel)
		{
			const guint left = abi_docview_offset_for_pos(piece, sel_left);
			const guint right = abi_docview_offset_for_pos(piece, sel_right);
			sel_start = left;
			sel_length = (right > left) ? (right - left) : 0;
		}
		if (state->has_sel != cur_has_sel || state->sel_start != sel_start || state->sel_length != sel_length)
		{
			state->has_sel = cur_has_sel;
			state->sel_start = sel_start;
			state->sel_length = sel_length;
			gtk_accessible_text_update_selection_bound(GTK_ACCESSIBLE_TEXT(widget));
		}
	}

	return G_SOURCE_REMOVE;
}

extern "C" void
ap_DocView_sync_accessibility(GtkWidget * widget)
{
	if (!widget || !GTK_IS_ACCESSIBLE_TEXT(widget))
		return;

	AbiDocViewA11y * state = static_cast<AbiDocViewA11y *>(
		g_object_get_qdata(G_OBJECT(widget), abi_docview_a11y_quark()));
	if (!state)
		return;

	if (state->sync_idle_id == 0)
	{
		state->sync_idle_id = g_idle_add_full(
			G_PRIORITY_LOW, abi_docview_sync_accessibility_idle, widget, nullptr);
	}
}
