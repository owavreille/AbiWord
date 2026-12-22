/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:t -*- */
/* AbiWord
 * Copyright (C) 2003 Dom Lachowicz
 * Copyright (C) 2004 Martin Sevior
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
#include <string.h>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "pt_PieceTable.h"

#include "xap_UnixDialogHelper.h"

#include "xap_App.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_UnixDialog_Stylist.h"


typedef struct _AbiStylistRow AbiStylistRow;
typedef struct _AbiStylistRowClass AbiStylistRowClass;

struct _AbiStylistRow {
	GObject parent_instance;
	char *name;
	int row;
	int col;
	GListStore *children;
};

struct _AbiStylistRowClass {
	GObjectClass parent_class;
};

static void abi_stylist_row_init(AbiStylistRow *self);
static void abi_stylist_row_class_init(AbiStylistRowClass *klass);

G_DEFINE_TYPE(AbiStylistRow, abi_stylist_row, G_TYPE_OBJECT)

#define ABI_STYLIST_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_stylist_row_get_type(), AbiStylistRow))

static void abi_stylist_row_finalize(GObject *object)
{
	AbiStylistRow *self = ABI_STYLIST_ROW(object);
	g_free(self->name);
	g_clear_object(&self->children);
	G_OBJECT_CLASS(abi_stylist_row_parent_class)->finalize(object);
}

static void abi_stylist_row_class_init(AbiStylistRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_stylist_row_finalize;
}

static void abi_stylist_row_init(AbiStylistRow *self)
{
	self->name = nullptr;
	self->row = 0;
	self->col = 0;
	self->children = nullptr;
}

static AbiStylistRow *abi_stylist_row_new(const char *name, int row, int col)
{
	AbiStylistRow *self = ABI_STYLIST_ROW(g_object_new(abi_stylist_row_get_type(), nullptr));
	self->name = g_strdup(name ? name : "");
	self->row = row;
	self->col = col;
	return self;
}

static GListModel *abi_stylist_children(gpointer item, gpointer)
{
	AbiStylistRow *row = ABI_STYLIST_ROW(item);
	if (!row->children || g_list_model_get_n_items(G_LIST_MODEL(row->children)) == 0)
		return nullptr;
	return G_LIST_MODEL(g_object_ref(row->children));
}

static void abi_stylist_insert_sorted(GListStore *store, AbiStylistRow *row)
{
	guint n = g_list_model_get_n_items(G_LIST_MODEL(store));
	guint pos = n;
	for (guint i = 0; i < n; i++) {
		AbiStylistRow *other = ABI_STYLIST_ROW(g_list_model_get_item(G_LIST_MODEL(store), i));
		const int cmp = g_utf8_collate(row->name ? row->name : "", other->name ? other->name : "");
		g_object_unref(other);
		if (cmp < 0) {
			pos = i;
			break;
		}
	}
	g_list_store_insert(store, pos, row);
}

static void abi_stylist_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *expander = gtk_tree_expander_new();
	gtk_tree_expander_set_indent_for_depth(GTK_TREE_EXPANDER(expander), FALSE);
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_tree_expander_set_child(GTK_TREE_EXPANDER(expander), label);
	gtk_list_item_set_child(item, expander);
}

static void abi_stylist_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(gtk_list_item_get_item(item));
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (!list_row || !expander)
		return;
	gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), list_row);
	const guint depth = gtk_tree_list_row_get_depth(list_row);
	gtk_widget_set_margin_start(expander, static_cast<int>(depth) * 16);
	AbiStylistRow *style = ABI_STYLIST_ROW(gtk_tree_list_row_get_item(list_row));
	GtkWidget *label = gtk_tree_expander_get_child(GTK_TREE_EXPANDER(expander));
	if (label && style)
		gtk_label_set_text(GTK_LABEL(label), style->name ? style->name : "");
	if (style)
		g_object_unref(style);
}

static void abi_stylist_unbind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (expander)
		gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), nullptr);
}

static AbiStylistRow *abi_stylist_row_at(GtkSelectionModel *model, guint position)
{
	if (!model || position == GTK_INVALID_LIST_POSITION)
		return nullptr;
	if (position >= g_list_model_get_n_items(G_LIST_MODEL(model)))
		return nullptr;
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(g_list_model_get_item(G_LIST_MODEL(model), position));
	if (!list_row)
		return nullptr;
	if (gtk_tree_list_row_get_depth(list_row) == 0) {
		g_object_unref(list_row);
		return nullptr;
	}
	AbiStylistRow *style = ABI_STYLIST_ROW(gtk_tree_list_row_get_item(list_row));
	g_object_unref(list_row);
	return style;
}

static void abi_stylist_selection_changed(GtkSelectionModel *model, guint, guint, gpointer data)
{
	static bool in_select = false;
	if (in_select)
		return;
	auto *dlg = static_cast<AP_UnixDialog_Stylist *>(data);
	guint pos = gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(model));
	if (pos == GTK_INVALID_LIST_POSITION)
		return;
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(g_list_model_get_item(G_LIST_MODEL(model), pos));
	if (!list_row)
		return;
	if (gtk_tree_list_row_get_depth(list_row) == 0) {
		g_object_unref(list_row);
		in_select = true;
		gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(model), GTK_INVALID_LIST_POSITION);
		in_select = false;
		return;
	}
	AbiStylistRow *style = ABI_STYLIST_ROW(gtk_tree_list_row_get_item(list_row));
	const int row = style->row;
	const int col = style->col;
	g_object_unref(style);
	g_object_unref(list_row);
	dlg->styleClicked(row, col);
}

static void abi_stylist_activated(GtkListView *view, guint position, gpointer data)
{
	auto *dlg = static_cast<AP_UnixDialog_Stylist *>(data);
	GtkSelectionModel *model = gtk_list_view_get_model(view);
	AbiStylistRow *style = abi_stylist_row_at(model, position);
	if (style) {
		dlg->styleClicked(style->row, style->col);
		g_object_unref(style);
	}
	dlg->event_Apply();
}


static void s_destroy_clicked(GtkWidget * /*wid*/, AP_UnixDialog_Stylist * me )
{
   me->event_Close();
}

static void s_response_triggered(GtkWidget * widget, gint resp, AP_UnixDialog_Stylist * dlg)
{
	UT_return_if_fail(widget && dlg);
	
	if ( resp == GTK_RESPONSE_APPLY )
	  dlg->event_Apply();
	else if ( resp == GTK_RESPONSE_CLOSE )
	  abiDestroyWidget(widget);
}

XAP_Dialog * AP_UnixDialog_Stylist::static_constructor(XAP_DialogFactory * pFactory,
														  XAP_Dialog_Id id)
{
	return new AP_UnixDialog_Stylist(pFactory,id);
}

AP_UnixDialog_Stylist::AP_UnixDialog_Stylist(XAP_DialogFactory * pDlgFactory,
												   XAP_Dialog_Id id)
	: AP_Dialog_Stylist(pDlgFactory,id), 
	  m_wStyleList(nullptr),
	  m_wModel(nullptr),
	  m_wStyleListContainer(nullptr)
{
}

AP_UnixDialog_Stylist::~AP_UnixDialog_Stylist(void)
{
}

void AP_UnixDialog_Stylist::event_Close(void)
{
	destroy();
}

void AP_UnixDialog_Stylist::setStyleInGUI(void)
{
	std::string sLocCurStyle;
	std::string sCurStyle = getCurStyle();

	if((getStyleTree() == nullptr) || (sCurStyle.size() == 0))
		updateDialog();

	if(m_wStyleList == nullptr)
		return;

	if(isStyleTreeChanged())
		_fillTree();

	pt_PieceTable::s_getLocalisedStyleName(sCurStyle.c_str(), sLocCurStyle);

	if (!m_wStyleList || !m_wModel)
		return;
	GtkSelectionModel *selection = gtk_list_view_get_model(GTK_LIST_VIEW(m_wStyleList));
	GtkTreeListModel *tree = GTK_TREE_LIST_MODEL(gtk_single_selection_get_model(GTK_SINGLE_SELECTION(selection)));
	const guint parents = g_list_model_get_n_items(G_LIST_MODEL(m_wModel));
	for (guint i = 0; i < parents; i++) {
		AbiStylistRow *parent = ABI_STYLIST_ROW(g_list_model_get_item(G_LIST_MODEL(m_wModel), i));
		if (!parent->children) {
			g_object_unref(parent);
			continue;
		}
		const guint cn = g_list_model_get_n_items(G_LIST_MODEL(parent->children));
		for (guint j = 0; j < cn; j++) {
			AbiStylistRow *child = ABI_STYLIST_ROW(g_list_model_get_item(G_LIST_MODEL(parent->children), j));
			const bool match = child->name && sLocCurStyle == child->name;
			g_object_unref(child);
			if (!match)
				continue;
			const guint rows = g_list_model_get_n_items(G_LIST_MODEL(tree));
			for (guint p = 0; p < rows; p++) {
				GtkTreeListRow *list_row = gtk_tree_list_model_get_row(tree, p);
				gpointer item = gtk_tree_list_row_get_item(list_row);
				const bool is_parent = item == parent && gtk_tree_list_row_get_depth(list_row) == 0;
				g_object_unref(item);
				if (!is_parent) {
					g_object_unref(list_row);
					continue;
				}
				gtk_tree_list_row_set_expanded(list_row, TRUE);
				const guint pos = gtk_tree_list_row_get_position(list_row) + 1 + j;
				gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(selection), pos);
				gtk_list_view_scroll_to(GTK_LIST_VIEW(m_wStyleList), pos, GTK_LIST_SCROLL_FOCUS, nullptr);
				g_object_unref(list_row);
				g_object_unref(parent);
				setStyleChanged(false);
				return;
			}
		}
		g_object_unref(parent);
	}
	setStyleChanged(false);
	return;
}

void AP_UnixDialog_Stylist::destroy(void)
{
	finalize();
	abi_gtk_widget_destroy(m_windowMain); // TOPLEVEL
	m_windowMain = nullptr;
	g_clear_object(&m_wModel);
	m_wStyleList = nullptr;
}

void AP_UnixDialog_Stylist::activate(void)
{
	UT_ASSERT (m_windowMain);
	XAP_gtk_window_raise(m_windowMain);
}

void AP_UnixDialog_Stylist::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
    UT_ASSERT(m_windowMain);
}

/*!
 * Set the style in the XP layer from the selection in the GUI.
 */
void AP_UnixDialog_Stylist::styleClicked(UT_sint32 row, UT_sint32 col)
{
	std::string sStyle;
	UT_DEBUGMSG(("row %d col %d clicked \n",row,col));

	if((col == 0) && (getStyleTree()->getNumCols(row) == 1))
		return;
	else if(col == 0)
		getStyleTree()->getStyleAtRowCol(sStyle,row,col);
	else
		getStyleTree()->getStyleAtRowCol(sStyle,row,col-1);

	UT_DEBUGMSG(("StyleClicked row %d col %d style %s \n",row,col,sStyle.c_str()));
	setCurStyle(sStyle);
}

void AP_UnixDialog_Stylist::runModeless(XAP_Frame * pFrame)
{
	// Build the window's widgets and arrange them
	GtkWidget * mainWindow = _constructWindow();
	UT_return_if_fail(mainWindow);

	// Populate the window's data items
	_populateWindowData();
	_connectSignals();
	abiSetupModelessDialog(mainWindow,pFrame,this,GTK_RESPONSE_CLOSE);
	startUpdater();
}


void AP_UnixDialog_Stylist::runModal(XAP_Frame * pFrame)
{
	// Build the window's widgets and arrange them
	m_bIsModal = true;
	GtkWidget * mainWindow = _constructWindow();
	UT_return_if_fail(mainWindow);

	// Populate the window's data items
	_populateWindowData();
	_connectSignals();

	switch (abiRunModalDialog(mainWindow, pFrame, this, GTK_RESPONSE_CLOSE,false ))
	{
	case GTK_RESPONSE_CLOSE:
		setStyleValid(false);
		break;
	case GTK_RESPONSE_OK:
		setStyleValid(true);
		break;
	default:
		setStyleValid(false);
		break;
	}
	abiDestroyWidget(mainWindow);
}


GtkWidget * AP_UnixDialog_Stylist::_constructWindow(void)
{
	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_Stylist.ui");

	const XAP_StringSet * pSS = m_pApp->getStringSet ();

	m_windowMain   = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_Stylist"));
	m_wStyleListContainer  = GTK_WIDGET(gtk_builder_get_object(builder, "TreeViewContainer"));

	if(m_bIsModal)
	{
		std::string sOk;
		pSS->getValueUTF8(XAP_STRING_ID_DLG_OK, sOk);
		abi_gtk_dialog_add_button(m_windowMain, sOk.empty() ? "OK" : sOk.c_str(), GTK_RESPONSE_OK);
	}
	else
	{
		std::string sApply;
		pSS->getValueUTF8(XAP_STRING_ID_DLG_Apply, sApply);
		abi_gtk_dialog_add_button(m_windowMain, sApply.empty() ? "Apply" : sApply.c_str(), GTK_RESPONSE_APPLY);
	}

	// set the dialog title
	std::string s;
	pSS->getValueUTF8(AP_STRING_ID_DLG_Stylist_Title,s);
	abiDialogSetTitle(m_windowMain, "%s", s.c_str());

	g_object_unref(G_OBJECT(builder));
	
	return m_windowMain;
}

void  AP_UnixDialog_Stylist::event_Apply(void)
{
	Apply();
}

/*!
 * Fill the GUI tree with the styles as defined in the XP tree.
 */
void  AP_UnixDialog_Stylist::_fillTree(void)
{
	Stylist_tree * pStyleTree = getStyleTree();
	if (pStyleTree == nullptr)
	{
		updateDialog();
		pStyleTree = getStyleTree();
	}
	if (pStyleTree->getNumRows() == 0)
	{
		updateDialog();
		pStyleTree = getStyleTree();
	}
	UT_DEBUGMSG(("Number of rows of styles in document %d \n", pStyleTree->getNumRows()));
	if (m_wStyleList)
	{
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(m_wStyleListContainer), nullptr);
		m_wStyleList = nullptr;
	}
	g_clear_object(&m_wModel);
	m_wModel = g_list_store_new(abi_stylist_row_get_type());

	std::string sTmp, sLoc;
	for (UT_sint32 row = 0; row < pStyleTree->getNumRows(); row++)
	{
		if (!pStyleTree->getNameOfRow(sTmp, row))
		{
			UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
			break;
		}
		if (pStyleTree->getNumCols(row) > 0)
		{
			AbiStylistRow *parent = abi_stylist_row_new(sTmp.c_str(), row, 0);
			parent->children = g_list_store_new(abi_stylist_row_get_type());
			for (UT_sint32 col = 0; col < pStyleTree->getNumCols(row); col++)
			{
				std::string style;
				if (!pStyleTree->getStyleAtRowCol(style, row, col))
				{
					UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
					break;
				}
				pt_PieceTable::s_getLocalisedStyleName(style.c_str(), sLoc);
				AbiStylistRow *child = abi_stylist_row_new(sLoc.c_str(), row, col + 1);
				abi_stylist_insert_sorted(parent->children, child);
				g_object_unref(child);
			}
			g_list_store_append(m_wModel, parent);
			g_object_unref(parent);
		}
		else
		{
			pt_PieceTable::s_getLocalisedStyleName(sTmp.c_str(), sLoc);
			AbiStylistRow *parent = abi_stylist_row_new(sLoc.c_str(), row, 0);
			g_list_store_append(m_wModel, parent);
			g_object_unref(parent);
		}
	}

	GtkTreeListModel *tree = gtk_tree_list_model_new(G_LIST_MODEL(g_object_ref(m_wModel)),
		FALSE, FALSE, abi_stylist_children, nullptr, nullptr);
	GtkSingleSelection *selection = gtk_single_selection_new(nullptr);
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);
	gtk_single_selection_set_model(selection, G_LIST_MODEL(tree));
	g_object_unref(tree);

	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(abi_stylist_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(abi_stylist_bind), nullptr);
	g_signal_connect(factory, "unbind", G_CALLBACK(abi_stylist_unbind), nullptr);
	m_wStyleList = gtk_list_view_new(GTK_SELECTION_MODEL(selection), factory);
	gtk_widget_set_hexpand(m_wStyleList, TRUE);
	gtk_widget_set_vexpand(m_wStyleList, TRUE);
	abi_gtk_scrolled_window_set_child(m_wStyleListContainer, m_wStyleList);
	g_signal_connect(selection, "selection-changed", G_CALLBACK(abi_stylist_selection_changed), static_cast<gpointer>(this));
	g_signal_connect(m_wStyleList, "activate", G_CALLBACK(abi_stylist_activated), static_cast<gpointer>(this));
	abi_gtk_widget_show_all(m_wStyleList);
	setStyleTreeChanged(false);
	return;
}

void  AP_UnixDialog_Stylist::_populateWindowData(void)
{
	_fillTree();
	setStyleInGUI();
}

void  AP_UnixDialog_Stylist::_connectSignals(void)
{
	if (!m_bIsModal)
	{
		connectBasicSignals();

		abi_gtk_dialog_connect_response(m_windowMain, 
						 G_CALLBACK(s_response_triggered), this);
		// the catch-alls
		// Dont use gtk_signal_connect_after for modeless dialogs
		g_signal_connect(G_OBJECT(m_windowMain),
				   "destroy",
				   G_CALLBACK(s_destroy_clicked),
				   (gpointer) this);
	}
}
