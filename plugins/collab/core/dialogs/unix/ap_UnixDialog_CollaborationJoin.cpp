/* Copyright (C) 2006-2008 by Marc Maurer <uwog@uwog.net>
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

#include "xap_App.h"
#include "ap_UnixApp.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixDialogHelper.h"
#include "ut_string_class.h"
#include <xp/AbiCollabSessionManager.h>
#include <account/xp/Event.h>
#include <account/xp/AccountEvent.h>

#include "ap_UnixDialog_CollaborationJoin.h"

enum: uint8_t
{
	DESCRIPTION_COLUMN = 0,
	DOCHANDLE_COLUMN,
	HANDLER_COLUMN,
	BUDDY_COLUMN,
	VISIBLE_COLUMN,
	NUM_COLUMNS
};

#if GTK_CHECK_VERSION(4, 0, 0)

typedef struct _AbiBuddyRow AbiBuddyRow;
typedef struct _AbiBuddyRowClass AbiBuddyRowClass;

struct _AbiBuddyRow {
	GObject parent_instance;
	char *description;
	DocHandle *doc_handle;
	guint handler_idx;
	guint buddy_idx;
	gboolean visible;
	GListStore *children;
};

struct _AbiBuddyRowClass {
	GObjectClass parent_class;
};

static void abi_buddy_row_init(AbiBuddyRow *self);
static void abi_buddy_row_class_init(AbiBuddyRowClass *klass);

G_DEFINE_TYPE(AbiBuddyRow, abi_buddy_row, G_TYPE_OBJECT)

#define ABI_BUDDY_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_buddy_row_get_type(), AbiBuddyRow))

static void abi_buddy_row_finalize(GObject *object)
{
	AbiBuddyRow *self = ABI_BUDDY_ROW(object);
	g_free(self->description);
	g_clear_object(&self->children);
	G_OBJECT_CLASS(abi_buddy_row_parent_class)->finalize(object);
}

static void abi_buddy_row_class_init(AbiBuddyRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_buddy_row_finalize;
}

static void abi_buddy_row_init(AbiBuddyRow *self)
{
	self->description = nullptr;
	self->doc_handle = nullptr;
	self->handler_idx = 0;
	self->buddy_idx = 0;
	self->visible = FALSE;
	self->children = nullptr;
}

static AbiBuddyRow *abi_buddy_row_new(const char *description, DocHandle *doc_handle,
	guint handler_idx, guint buddy_idx, gboolean visible)
{
	AbiBuddyRow *self = ABI_BUDDY_ROW(g_object_new(abi_buddy_row_get_type(), nullptr));
	self->description = g_strdup(description ? description : "");
	self->doc_handle = doc_handle;
	self->handler_idx = handler_idx;
	self->buddy_idx = buddy_idx;
	self->visible = visible;
	return self;
}

static GListModel *abi_buddy_children(gpointer item, gpointer)
{
	AbiBuddyRow *row = ABI_BUDDY_ROW(item);
	if (!row->children || g_list_model_get_n_items(G_LIST_MODEL(row->children)) == 0)
		return nullptr;
	return G_LIST_MODEL(g_object_ref(row->children));
}

static void abi_buddy_insert_sorted(GListStore *store, AbiBuddyRow *row)
{
	guint n = g_list_model_get_n_items(G_LIST_MODEL(store));
	guint pos = n;
	for (guint i = 0; i < n; i++) {
		AbiBuddyRow *other = ABI_BUDDY_ROW(g_list_model_get_item(G_LIST_MODEL(store), i));
		const int cmp = g_utf8_collate(row->description ? row->description : "",
			other->description ? other->description : "");
		g_object_unref(other);
		if (cmp < 0) {
			pos = i;
			break;
		}
	}
	g_list_store_insert(store, pos, row);
}

static void abi_buddy_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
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

static void abi_buddy_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(gtk_list_item_get_item(item));
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (!list_row || !expander)
		return;
	gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), list_row);
	const guint depth = gtk_tree_list_row_get_depth(list_row);
	gtk_widget_set_margin_start(expander, static_cast<int>(depth) * 16);
	AbiBuddyRow *row = ABI_BUDDY_ROW(gtk_tree_list_row_get_item(list_row));
	GtkWidget *label = gtk_tree_expander_get_child(GTK_TREE_EXPANDER(expander));
	if (label && row)
		gtk_label_set_text(GTK_LABEL(label), row->description ? row->description : "");
	if (row)
		g_object_unref(row);
}

static void abi_buddy_unbind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (expander)
		gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), nullptr);
}

static AbiBuddyRow *abi_buddy_selected(GtkWidget *view)
{
	if (!view)
		return nullptr;
	GtkSelectionModel *selection = gtk_list_view_get_model(GTK_LIST_VIEW(view));
	if (!selection)
		return nullptr;
	const guint pos = gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(selection));
	if (pos == GTK_INVALID_LIST_POSITION)
		return nullptr;
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(g_list_model_get_item(G_LIST_MODEL(selection), pos));
	if (!list_row)
		return nullptr;
	AbiBuddyRow *row = ABI_BUDDY_ROW(gtk_tree_list_row_get_item(list_row));
	g_object_unref(list_row);
	return row;
}

static void abi_buddy_selection_changed(GtkSelectionModel *, guint, guint, gpointer data)
{
	auto *dlg = static_cast<AP_UnixDialog_CollaborationJoin *>(data);
	dlg->eventSelectionChanged();
}

static GtkWidget *abi_buddy_list_take(GtkWidget *tree_view, GtkSelectionModel *selection, GtkListItemFactory *factory)
{
	GtkWidget *list = gtk_list_view_new(selection, factory);
	gtk_widget_set_hexpand(list, TRUE);
	gtk_widget_set_vexpand(list, TRUE);
	gtk_widget_set_visible(list, TRUE);
	GtkWidget *parent = gtk_widget_get_parent(tree_view);
	if (parent && GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), list);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget *previous = gtk_widget_get_prev_sibling(tree_view);
		gtk_box_remove(GTK_BOX(parent), tree_view);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), list, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), list);
	}
	return list;
}

#endif

static void s_add_buddy_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationJoin * dlg)
{
	dlg->eventAddBuddy();
}

static void s_refresh_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationJoin * dlg)
{
	dlg->eventRefresh();
}

static void s_open_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationJoin * dlg)
{
	dlg->eventOpen();
}

#if !GTK_CHECK_VERSION(4, 0, 0)
static void s_selection_changed(GtkTreeView *treeview, AP_UnixDialog_CollaborationJoin * dlg)
{
	UT_return_if_fail(treeview && dlg);
	dlg->eventSelectionChanged(treeview);
}
#endif

XAP_Dialog * AP_UnixDialog_CollaborationJoin::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return static_cast<XAP_Dialog *>(new AP_UnixDialog_CollaborationJoin(pFactory, id));
}
pt2Constructor ap_Dialog_CollaborationJoin_Constructor = &AP_UnixDialog_CollaborationJoin::static_constructor;

AP_UnixDialog_CollaborationJoin::AP_UnixDialog_CollaborationJoin(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationJoin(pDlgFactory, id),
	m_wWindowMain(NULL),
	m_wAddBuddy(NULL),
	m_wModel(NULL),
	m_wBuddyTree(NULL),
	m_wOpen(NULL)
{
}

void AP_UnixDialog_CollaborationJoin::runModal(XAP_Frame * pFrame)
{
	UT_return_if_fail(pFrame);
	
    // Build the dialog's window
	m_wWindowMain = _constructWindow();
	UT_return_if_fail(m_wWindowMain);

	_populateWindowData();

	// refresh the contents, just to be up to date
	eventRefresh();
	
	switch ( abiRunModalDialog(m_wWindowMain,
								 pFrame, this, GTK_RESPONSE_CANCEL, false ) )
	{
		case GTK_RESPONSE_OK:
			m_answer = AP_Dialog_CollaborationJoin::a_OPEN;
			break;		
		case GTK_RESPONSE_CANCEL:
			m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
			break;
		default:
			m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
			break;
	}

	abiDestroyWidget(m_wWindowMain);
}

/*****************************************************************/
GtkWidget * AP_UnixDialog_CollaborationJoin::_constructWindow(void)
{
	GtkWidget* window;
	//const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	
	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilder("ap_UnixDialog_CollaborationJoin.ui");
	
	// Update our member variables with the important widgets that 
	// might need to be queried or altered later
	window = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_CollaborationJoin"));
	m_wAddBuddy = GTK_WIDGET(gtk_builder_get_object(builder, "btAddBuddy"));
	m_wRefresh = GTK_WIDGET(gtk_builder_get_object(builder, "btRefresh"));
	m_wBuddyTree = GTK_WIDGET(gtk_builder_get_object(builder, "tvBuddies"));
	m_wOpen = GTK_WIDGET(gtk_builder_get_object(builder, "btOpen"));
	
	_refreshAccounts();
	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	gtk_widget_set_sensitive(m_wAddBuddy, pManager->getAccounts().size() != 0); // TODO: fix this
	gtk_widget_set_sensitive(m_wRefresh, true);	
	gtk_widget_set_sensitive(m_wOpen, false);

	// set the dialog title
	// TODO
	
	// localize the strings in our dialog, and set tags for some widgets
	// TODO

	// connect our signals
	g_signal_connect(G_OBJECT(m_wAddBuddy),
							"clicked",
							G_CALLBACK(s_add_buddy_clicked),
							static_cast<gpointer>(this));

	g_signal_connect(G_OBJECT(m_wRefresh),
							"clicked",
							G_CALLBACK(s_refresh_clicked),
							static_cast<gpointer>(this));
	
	g_signal_connect(G_OBJECT(m_wOpen),
							"clicked",
							G_CALLBACK(s_open_clicked),
							static_cast<gpointer>(this));	
#if !GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect_after(G_OBJECT(m_wBuddyTree),
							"cursor-changed",
							G_CALLBACK(s_selection_changed),
							static_cast<gpointer>(this));
#endif

	g_object_unref(G_OBJECT(builder));
	return window;
}

void AP_UnixDialog_CollaborationJoin::_populateWindowData()
{
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(abi_buddy_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(abi_buddy_bind), nullptr);
	g_signal_connect(factory, "unbind", G_CALLBACK(abi_buddy_unbind), nullptr);
	GtkSingleSelection *selection = gtk_single_selection_new(nullptr);
	gtk_single_selection_set_autoselect(selection, FALSE);
	gtk_single_selection_set_can_unselect(selection, TRUE);
	m_wBuddyTree = abi_buddy_list_take(m_wBuddyTree, GTK_SELECTION_MODEL(selection), factory);
	g_signal_connect(gtk_list_view_get_model(GTK_LIST_VIEW(m_wBuddyTree)),
		"selection-changed", G_CALLBACK(abi_buddy_selection_changed), static_cast<gpointer>(this));
	_setModel(_constructModel());
	abi_gtk_widget_show_all(m_wBuddyTree);
	return;
#else
	GtkTreeSelection *sel;
	_setModel(_constructModel());
	
	// get the current selection
	sel = gtk_tree_view_get_selection (GTK_TREE_VIEW (m_wBuddyTree));
	gtk_tree_selection_set_mode (sel, GTK_SELECTION_BROWSE);
	//gtk_tree_selection_set_select_function (sel, tree_select_filter, NULL, NULL);
	
	
	GtkCellRenderer *renderer = gtk_cell_renderer_text_new ();
	/*gint col_offset =*/ gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (m_wBuddyTree), 
									   -1,	"Buddy", 
									   renderer, 
									   "text", DESCRIPTION_COLUMN,
									   (void*)NULL);
	
	abi_gtk_widget_show_all(m_wBuddyTree);
#endif
}

#if GTK_CHECK_VERSION(4, 0, 0)
GListStore* AP_UnixDialog_CollaborationJoin::_constructModel()
{
	GListStore *root = g_list_store_new(abi_buddy_row_get_type());
	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	const std::vector<AccountHandler*>& accounts = pManager->getAccounts();

	for (UT_uint32 i = 0; i < accounts.size(); i++)
	{
		UT_continue_if_fail(accounts[i]);
		if (!accounts[i]->isOnline())
			continue;

		for (UT_uint32 j = 0; j < accounts[i]->getBuddies().size(); j++)
		{
			BuddyPtr pBuddy = accounts[i]->getBuddies()[j];
			UT_continue_if_fail(pBuddy);
			const DocTreeItem* docTreeItems = pBuddy->getDocTreeItems();
			if (!docTreeItems)
				continue;

			AbiBuddyRow *parent = abi_buddy_row_new(pBuddy->getDescription().utf8_str(), nullptr, 0, 0, FALSE);
			parent->children = g_list_store_new(abi_buddy_row_get_type());
			for (const DocTreeItem* item = docTreeItems; item; item = item->m_next)
			{
				UT_continue_if_fail(item->m_docHandle);
				AbiBuddyRow *child = abi_buddy_row_new(
					item->m_docHandle ? item->m_docHandle->getName().utf8_str() : "null",
					item->m_docHandle, i, j, TRUE);
				abi_buddy_insert_sorted(parent->children, child);
				g_object_unref(child);
			}
			abi_buddy_insert_sorted(root, parent);
			g_object_unref(parent);
		}
	}
	return root;
}

void AP_UnixDialog_CollaborationJoin::_setModel(GListStore* model)
{
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_list_view_get_model(GTK_LIST_VIEW(m_wBuddyTree)));
	GtkTreeListModel *tree = gtk_tree_list_model_new(G_LIST_MODEL(g_object_ref(model)),
		FALSE, FALSE, abi_buddy_children, nullptr, nullptr);
	gtk_single_selection_set_model(selection, G_LIST_MODEL(tree));
	g_object_unref(tree);
	g_clear_object(&m_wModel);
	m_wModel = model;
	abi_gtk_widget_show_all(m_wBuddyTree);
}
#else
GtkTreeStore* AP_UnixDialog_CollaborationJoin::_constructModel()
{
	GtkTreeIter iter;
	GtkTreeStore* model = gtk_tree_store_new (NUM_COLUMNS, G_TYPE_STRING, G_TYPE_POINTER, G_TYPE_UINT, G_TYPE_UINT, G_TYPE_BOOLEAN);

	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	const std::vector<AccountHandler*>& accounts = pManager->getAccounts();

	for (UT_uint32 i = 0; i < accounts.size(); i++)
	{
		UT_continue_if_fail(accounts[i]);
		if (!accounts[i]->isOnline())
			continue;

		UT_DEBUGMSG(("Getting buddies for account: %s of type %s\n", 
				accounts[i]->getDescription().utf8_str(), 
				accounts[i]->getDisplayType().utf8_str()
			));
			
		// add all buddies belonging to this account
		for (UT_uint32 j = 0; j < accounts[i]->getBuddies().size(); j++)
		{
			BuddyPtr pBuddy = accounts[i]->getBuddies()[j];
			UT_continue_if_fail(pBuddy);

			const DocTreeItem* docTreeItems = pBuddy->getDocTreeItems();
			// let's skip buddies that have no document shared
			if (!docTreeItems)
				continue;

			gtk_tree_store_append (model, &iter, NULL);
			gtk_tree_store_set (model, &iter, 
					DESCRIPTION_COLUMN, pBuddy->getDescription().utf8_str(), 
					DOCHANDLE_COLUMN, 0, /* dochandle */
					HANDLER_COLUMN, 0, /* account handler */
					BUDDY_COLUMN, 0, /* buddy */
					VISIBLE_COLUMN, false, /* visibility */
					-1);
					
			// add all documents for this buddy
			GtkTreeIter child_iter;
			for (const DocTreeItem* item = docTreeItems; item; item = item->m_next)
			{
				UT_continue_if_fail(item->m_docHandle);
				UT_DEBUGMSG(("DocHandle document name: %s\n", item->m_docHandle->getName().utf8_str()));
				
				// TODO: handle the DocTreeItem type
				gtk_tree_store_append (model, &child_iter, &iter);
				gtk_tree_store_set (model, &child_iter, 
						DESCRIPTION_COLUMN, (item->m_docHandle ? item->m_docHandle->getName().utf8_str() : "null"),
						DOCHANDLE_COLUMN, item->m_docHandle,
						HANDLER_COLUMN, i,
						BUDDY_COLUMN, j,
						VISIBLE_COLUMN, true,
						-1);
			}
		}
	}
	return model;
}

void AP_UnixDialog_CollaborationJoin::_setModel(GtkTreeStore* model)
{
	m_wModel = model;

	gtk_tree_view_set_model(GTK_TREE_VIEW (m_wBuddyTree), GTK_TREE_MODEL(m_wModel));
	if (m_wModel)
	{
		// sort on the buddy name
		gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE (m_wModel), DESCRIPTION_COLUMN, GTK_SORT_ASCENDING);
		// GtkTreeView holds its own reference; release our initial ref to avoid leaking on refresh/destroy
		g_object_unref(G_OBJECT(m_wModel));
	}

	abi_gtk_widget_show_all(m_wBuddyTree);
}
#endif

void AP_UnixDialog_CollaborationJoin::_refreshWindow()
{
	_setModel(_constructModel());
}

void AP_UnixDialog_CollaborationJoin::_enableBuddyAddition(bool bEnabled)
{
	gtk_widget_set_sensitive(m_wAddBuddy, bEnabled);
}

void AP_UnixDialog_CollaborationJoin::eventAddBuddy()
{
	_eventAddBuddy();
	
	// Update the dialog
	// We should only refresh a view, not reload then entire contents
	_setModel(_constructModel());
}

void AP_UnixDialog_CollaborationJoin::eventRefresh()
{
	// TODO: we really should refresh the buddies here as well, 
	// as they could pop up automatically as well (for example with a 
	// avahi backend)
	_refreshAllDocHandlesAsync();
}

void AP_UnixDialog_CollaborationJoin::eventOpen()
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationJoin::eventOpen()\n"));
#if GTK_CHECK_VERSION(4, 0, 0)
	AbiBuddyRow *row = abi_buddy_selected(m_wBuddyTree);
	if (!row || !row->doc_handle)
	{
		if (row)
			g_object_unref(row);
		m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
		return;
	}
	DocHandle *doc_handle = row->doc_handle;
	const guint handler_idx = row->handler_idx;
	const guint buddy_idx = row->buddy_idx;
	g_object_unref(row);

	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	const std::vector<AccountHandler*>& accounts = pManager->getAccounts();
	if (handler_idx >= accounts.size() || buddy_idx >= accounts[handler_idx]->getBuddies().size())
	{
		UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
		m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
		return;
	}
	m_answer = AP_Dialog_CollaborationJoin::a_OPEN;
	m_pBuddy = accounts[handler_idx]->getBuddies()[buddy_idx];
	m_pDocHandle = doc_handle;
	UT_DEBUGMSG(("Got a document we can connect to for buddy %s!\n", m_pBuddy->getDescriptor(false).utf8_str()));
	return;
#else
	GtkTreeSelection * selection;
	GtkTreeIter iter;
	GtkTreeModel * model;	
	
	selection = gtk_tree_view_get_selection( GTK_TREE_VIEW(m_wBuddyTree) );
	if (!selection || !gtk_tree_selection_get_selected (selection, &model, &iter))
	{
		m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
		return;
	}
	
	// see if we selected a row that has a document that we can still join
	
	// get the row data
	gpointer doc_handle = nullptr;
	guint handler_idx = 0;	
	guint buddy_idx = 0;	

	gtk_tree_model_get (model, &iter, DOCHANDLE_COLUMN, &doc_handle, -1);
	gtk_tree_model_get (model, &iter, HANDLER_COLUMN, &handler_idx, -1);	
	gtk_tree_model_get (model, &iter, BUDDY_COLUMN, &buddy_idx, -1);
	
	if (!doc_handle)
	{
		UT_DEBUGMSG(("Not a document we can join\n"));
		m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
		return;
	}

	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	const std::vector<AccountHandler*>& accounts = pManager->getAccounts();
	if (handler_idx >= accounts.size() || buddy_idx >= accounts[handler_idx]->getBuddies().size())
	{
		UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
		m_answer = AP_Dialog_CollaborationJoin::a_CANCEL;
		return;
	}
	
	m_answer = AP_Dialog_CollaborationJoin::a_OPEN;
	m_pBuddy = accounts[handler_idx]->getBuddies()[buddy_idx];
	m_pDocHandle = reinterpret_cast<DocHandle*>(doc_handle);
	UT_DEBUGMSG(("Got a document we can connect to for buddy %s!\n", m_pBuddy->getDescriptor(false).utf8_str()));
#endif
}

#if GTK_CHECK_VERSION(4, 0, 0)
void AP_UnixDialog_CollaborationJoin::eventSelectionChanged()
{
	AbiBuddyRow *row = abi_buddy_selected(m_wBuddyTree);
	const bool can_open = row && row->doc_handle;
	if (row)
		g_object_unref(row);
	gtk_widget_set_sensitive(m_wOpen, can_open);
}
#else
void AP_UnixDialog_CollaborationJoin::eventSelectionChanged(GtkTreeView *treeview)
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationJoin::eventSelectionChanged()\n"));
	
	GtkTreeSelection * selection;
	GtkTreeIter iter;
	GtkTreeModel * model;
	
	selection = gtk_tree_view_get_selection( GTK_TREE_VIEW(treeview) );
	if (!selection || !gtk_tree_selection_get_selected (selection, &model, &iter))
	{
		gtk_widget_set_sensitive(m_wOpen, false);
		return;
	}
	
	// see if we selected a row that has a document that we can still join
	
	// get the row data
	gpointer doc_handle;

	gtk_tree_model_get (model, &iter, DOCHANDLE_COLUMN, &doc_handle, -1);	

	if (!doc_handle)
	{
		UT_DEBUGMSG(("Not a document\n"));
		gtk_widget_set_sensitive(m_wOpen, false);
		return;
	}

	gtk_widget_set_sensitive(m_wOpen, true);
}
#endif

void AP_UnixDialog_CollaborationJoin::_addDocument(BuddyPtr /*pBuddy*/, DocHandle* /*pDocHandle*/)
{
	// TODO: implement this sanely like the Win32 dialog, which does not
	// simply refresh the whole dialog.
	_refreshWindow();
}
