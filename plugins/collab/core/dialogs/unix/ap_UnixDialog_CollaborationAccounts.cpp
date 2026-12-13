/* AbiCollab- Code to enable the modification of remote documents.
 * Copyright (C) 2006 by Marc Maurer <uwog@uwog.net>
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

#include "ap_UnixDialog_CollaborationAccounts.h"

enum: uint8_t
{
	ONLINE_COLUMN = 0,
	DESC_COLUMN,
	TYPE_COLUMN,
	HANDLER_COLUMN
};

#if GTK_CHECK_VERSION(4, 0, 0)

typedef struct _AbiAccountRow AbiAccountRow;
typedef struct _AbiAccountRowClass AbiAccountRowClass;

struct _AbiAccountRow {
	GObject parent_instance;
	gboolean online;
	char *description;
	char *type;
	AccountHandler *handler;
};

struct _AbiAccountRowClass {
	GObjectClass parent_class;
};

static void abi_account_row_init(AbiAccountRow *self);
static void abi_account_row_class_init(AbiAccountRowClass *klass);

G_DEFINE_TYPE(AbiAccountRow, abi_account_row, G_TYPE_OBJECT)

#define ABI_ACCOUNT_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_account_row_get_type(), AbiAccountRow))

static void abi_account_row_finalize(GObject *object)
{
	AbiAccountRow *self = ABI_ACCOUNT_ROW(object);
	g_free(self->description);
	g_free(self->type);
	G_OBJECT_CLASS(abi_account_row_parent_class)->finalize(object);
}

static void abi_account_row_class_init(AbiAccountRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_account_row_finalize;
}

static void abi_account_row_init(AbiAccountRow *self)
{
	self->online = FALSE;
	self->description = nullptr;
	self->type = nullptr;
	self->handler = nullptr;
}

static AbiAccountRow *abi_account_row_new(gboolean online, const char *description, const char *type, AccountHandler *handler)
{
	AbiAccountRow *self = ABI_ACCOUNT_ROW(g_object_new(abi_account_row_get_type(), nullptr));
	self->online = online;
	self->description = g_strdup(description ? description : "");
	self->type = g_strdup(type ? type : "");
	self->handler = handler;
	return self;
}

static GtkWidget *abi_account_column_take(GtkWidget *tree_view, GtkSelectionModel *selection)
{
	GtkWidget *view = gtk_column_view_new(selection);
	gtk_widget_set_hexpand(view, TRUE);
	gtk_widget_set_vexpand(view, TRUE);
	gtk_widget_set_visible(view, TRUE);
	gtk_column_view_set_show_column_separators(GTK_COLUMN_VIEW(view), TRUE);
	GtkWidget *parent = gtk_widget_get_parent(tree_view);
	if (parent && GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), view);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget *previous = gtk_widget_get_prev_sibling(tree_view);
		gtk_box_remove(GTK_BOX(parent), tree_view);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), view, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), view);
	}
	return view;
}

static void abi_account_toggled(GtkCheckButton *button, gpointer data)
{
	auto *dlg = static_cast<AP_UnixDialog_CollaborationAccounts *>(data);
	AbiAccountRow *row = ABI_ACCOUNT_ROW(g_object_get_data(G_OBJECT(button), "abi-row"));
	if (!row || !row->handler)
		return;
	const bool online = row->online;
	g_signal_handlers_block_by_func(button, (gpointer)abi_account_toggled, data);
	gtk_check_button_set_active(button, online);
	g_signal_handlers_unblock_by_func(button, (gpointer)abi_account_toggled, data);
	dlg->eventOnline(row->handler, !online);
}

static void abi_account_toggle_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	GtkWidget *check = gtk_check_button_new();
	gtk_widget_set_halign(check, GTK_ALIGN_START);
	g_signal_connect(check, "toggled", G_CALLBACK(abi_account_toggled), data);
	gtk_list_item_set_child(item, check);
}

static void abi_account_toggle_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	AbiAccountRow *row = ABI_ACCOUNT_ROW(gtk_list_item_get_item(item));
	GtkCheckButton *check = GTK_CHECK_BUTTON(gtk_list_item_get_child(item));
	if (!row || !check)
		return;
	g_object_set_data(G_OBJECT(check), "abi-row", row);
	g_signal_handlers_block_by_func(check, (gpointer)abi_account_toggled, data);
	gtk_check_button_set_active(check, row->online);
	g_signal_handlers_unblock_by_func(check, (gpointer)abi_account_toggled, data);
}

static void abi_account_toggle_unbind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *check = gtk_list_item_get_child(item);
	if (check)
		g_object_set_data(G_OBJECT(check), "abi-row", nullptr);
}

static void abi_account_text_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_list_item_set_child(item, label);
}

static void abi_account_text_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	const int col = GPOINTER_TO_INT(data);
	AbiAccountRow *row = ABI_ACCOUNT_ROW(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (!row || !label)
		return;
	const char *text = col == TYPE_COLUMN ? row->type : row->description;
	gtk_label_set_text(GTK_LABEL(label), text ? text : "");
}

static void abi_account_selection_changed(GtkSelectionModel *, guint, guint, gpointer data)
{
	auto *dlg = static_cast<AP_UnixDialog_CollaborationAccounts *>(data);
	dlg->eventSelectAccount();
}

#endif

static void s_add_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationAccounts * dlg)
{
	dlg->eventAdd();
}

static void s_properties_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationAccounts * dlg)
{
	dlg->eventProperties();
}

static void s_delete_clicked(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationAccounts * dlg)
{
	dlg->eventDelete();
}

#if !GTK_CHECK_VERSION(4, 0, 0)
static void s_account_selected(GtkWidget * /*wid*/, AP_UnixDialog_CollaborationAccounts * dlg)
{
	dlg->eventSelectAccount();
}
#endif

#if !GTK_CHECK_VERSION(4, 0, 0)
static void s_online_toggled (GtkCellRendererToggle * /*cell*/,
	      gchar                 *path_str,
	      gpointer               data)
{
	AP_UnixDialog_CollaborationAccounts* pDlg = static_cast<AP_UnixDialog_CollaborationAccounts*>(data);
	
	GtkTreeModel *model = GTK_TREE_MODEL(pDlg->getModel());
	GtkTreePath *path = gtk_tree_path_new_from_string (path_str);
	GtkTreeIter iter;
	
	gboolean online = false;
	gpointer handler = nullptr;

	// get the toggled state
	if (gtk_tree_model_get_iter(model, &iter, path))
	{
		gtk_tree_model_get(model, &iter, ONLINE_COLUMN, &online, -1);
		gtk_tree_model_get(model, &iter, HANDLER_COLUMN, &handler, -1);

		// toggle the value
		// NOTE: don't actually toggle the value here: an async event will come in when we are actually connected!
		//online = !online; 
		//gtk_list_store_set (GTK_LIST_STORE (model), &iter, ONLINE_COLUMN, online, -1);

		// handle the joining/closing of the selected document
		pDlg->eventOnline(reinterpret_cast<AccountHandler*>(handler), !online);
	}
	else
		UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);

	// clean up
	gtk_tree_path_free (path);
}
#endif

XAP_Dialog * AP_UnixDialog_CollaborationAccounts::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return static_cast<XAP_Dialog *>(new AP_UnixDialog_CollaborationAccounts(pFactory, id));
}
pt2Constructor ap_Dialog_CollaborationAccounts_Constructor = &AP_UnixDialog_CollaborationAccounts::static_constructor;

AP_UnixDialog_CollaborationAccounts::AP_UnixDialog_CollaborationAccounts(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationAccounts(pDlgFactory, id),
	m_wWindowMain(NULL),
	m_wAdd(NULL),
	m_wProperties(NULL),
	m_wDelete(NULL),
#if !GTK_CHECK_VERSION(4, 0, 0)
	m_wRenderer(NULL),
	m_wToggleRenderer(NULL),
#endif
	m_wModel(NULL),
	m_wAccountsTree(NULL)
{
}

void AP_UnixDialog_CollaborationAccounts::runModal(XAP_Frame * pFrame)
{
	UT_return_if_fail(pFrame);
	
    // Build the dialog's window
	m_wWindowMain = _constructWindow();
	UT_return_if_fail(m_wWindowMain);

	_populateWindowData();

	switch ( abiRunModalDialog(m_wWindowMain,
								 pFrame, this, GTK_RESPONSE_CLOSE, false ) )
	{
		case GTK_RESPONSE_CLOSE:
			m_answer = AP_Dialog_CollaborationAccounts::a_CLOSE;
			break;
		default:
			m_answer = AP_Dialog_CollaborationAccounts::a_CLOSE;
			break;
	}

	abiDestroyWidget(m_wWindowMain);
}

/*****************************************************************/
GtkWidget * AP_UnixDialog_CollaborationAccounts::_constructWindow(void)
{
	GtkWidget* window;
	//const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	
	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilder("ap_UnixDialog_CollaborationAccounts.ui");
	
	// Update our member variables with the important widgets that 
	// might need to be queried or altered later
	window = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_CollaborationAccounts"));
	m_wAdd = GTK_WIDGET(gtk_builder_get_object(builder, "btAdd"));
	m_wProperties = GTK_WIDGET(gtk_builder_get_object(builder, "btProperties"));
	m_wDelete = GTK_WIDGET(gtk_builder_get_object(builder, "btDelete"));
	m_wAccountsTree = GTK_WIDGET(gtk_builder_get_object(builder, "tvAccounts"));

	// set the dialog title
	// TODO
	
	// localize the strings in our dialog, and set tags for some widgets
	// TODO

	// connect our signals
	g_signal_connect(G_OBJECT(m_wAdd),
							"clicked",
							G_CALLBACK(s_add_clicked),
							static_cast<gpointer>(this));

	g_signal_connect(G_OBJECT(m_wProperties),
							"clicked",
							G_CALLBACK(s_properties_clicked),
							static_cast<gpointer>(this));	
	
	g_signal_connect(G_OBJECT(m_wDelete),
							"clicked",
							G_CALLBACK(s_delete_clicked),
							static_cast<gpointer>(this));	

							
#if !GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect(G_OBJECT(m_wAccountsTree),
							"cursor-changed",
							G_CALLBACK(s_account_selected),
							static_cast<gpointer>(this));
#endif

	g_object_unref (G_OBJECT(builder));
	
	return window;
}

void AP_UnixDialog_CollaborationAccounts::_populateWindowData()
{
#if GTK_CHECK_VERSION(4, 0, 0)
	GtkSingleSelection *selection = gtk_single_selection_new(nullptr);
	gtk_single_selection_set_autoselect(selection, TRUE);
	gtk_single_selection_set_can_unselect(selection, FALSE);
	m_wAccountsTree = abi_account_column_take(m_wAccountsTree, GTK_SELECTION_MODEL(selection));

	GtkListItemFactory *toggle_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(toggle_factory, "setup", G_CALLBACK(abi_account_toggle_setup), this);
	g_signal_connect(toggle_factory, "bind", G_CALLBACK(abi_account_toggle_bind), this);
	g_signal_connect(toggle_factory, "unbind", G_CALLBACK(abi_account_toggle_unbind), nullptr);
	GtkColumnViewColumn *online = gtk_column_view_column_new("Online", toggle_factory);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(m_wAccountsTree), online);
	g_object_unref(online);

	GtkListItemFactory *desc_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(desc_factory, "setup", G_CALLBACK(abi_account_text_setup), nullptr);
	g_signal_connect(desc_factory, "bind", G_CALLBACK(abi_account_text_bind), GINT_TO_POINTER(DESC_COLUMN));
	GtkColumnViewColumn *account = gtk_column_view_column_new("Account", desc_factory);
	gtk_column_view_column_set_resizable(account, TRUE);
	gtk_column_view_column_set_expand(account, TRUE);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(m_wAccountsTree), account);
	g_object_unref(account);

	GtkListItemFactory *type_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(type_factory, "setup", G_CALLBACK(abi_account_text_setup), nullptr);
	g_signal_connect(type_factory, "bind", G_CALLBACK(abi_account_text_bind), GINT_TO_POINTER(TYPE_COLUMN));
	GtkColumnViewColumn *type = gtk_column_view_column_new("Type", type_factory);
	gtk_column_view_column_set_resizable(type, TRUE);
	gtk_column_view_column_set_expand(type, TRUE);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(m_wAccountsTree), type);
	g_object_unref(type);

	g_signal_connect(gtk_column_view_get_model(GTK_COLUMN_VIEW(m_wAccountsTree)),
		"selection-changed", G_CALLBACK(abi_account_selection_changed), static_cast<gpointer>(this));
	_setModel(_constructModel());
	return;
#else
	GtkTreeSelection *sel;
	_setModel(_constructModel());
	
	// get the current selection
	sel = gtk_tree_view_get_selection (GTK_TREE_VIEW (m_wAccountsTree));
	gtk_tree_selection_set_mode (sel, GTK_SELECTION_BROWSE);
	
	m_wRenderer = gtk_cell_renderer_text_new ();
	m_wToggleRenderer = gtk_cell_renderer_toggle_new ();
	g_object_set (m_wToggleRenderer, "xalign", 0.0, NULL);
	g_signal_connect (m_wToggleRenderer, "toggled", G_CALLBACK (s_online_toggled), this);
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (m_wAccountsTree), 
												-1,	"Online", 
												m_wToggleRenderer, "active", 0, (void*)NULL);
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (m_wAccountsTree), 
												-1,
												"Account", 
												m_wRenderer, "text", 1, (void*)NULL);
	gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (m_wAccountsTree), 
												-1,
												"Type", 
												m_wRenderer, "text", 2, (void*)NULL);
	
	gtk_tree_view_expand_all (GTK_TREE_VIEW (m_wAccountsTree));
	abi_gtk_widget_show_all(m_wAccountsTree);
#endif
}

#if GTK_CHECK_VERSION(4, 0, 0)
GListStore* AP_UnixDialog_CollaborationAccounts::_constructModel()
{
	GListStore *model = g_list_store_new(abi_account_row_get_type());
	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	for (UT_uint32 i = 0; i < pManager->getAccounts().size(); i++)
	{
		AccountHandler* pHandler = pManager->getAccounts()[i];
		if (!pHandler)
			continue;
		AbiAccountRow *row = abi_account_row_new(pHandler->isOnline(),
			pHandler->getDescription().utf8_str(),
			pHandler->getDisplayType().utf8_str(),
			pHandler);
		g_list_store_append(model, row);
		g_object_unref(row);
	}
	return model;
}

void AP_UnixDialog_CollaborationAccounts::_setModel(GListStore* model)
{
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(m_wAccountsTree)));
	gtk_single_selection_set_model(selection, G_LIST_MODEL(model));
	g_clear_object(&m_wModel);
	m_wModel = model;
	abi_gtk_widget_show_all(m_wAccountsTree);
	eventSelectAccount();
}
#else
GtkListStore* AP_UnixDialog_CollaborationAccounts::_constructModel()
{
	GtkTreeIter iter;
	GtkListStore* model = gtk_list_store_new (4, G_TYPE_BOOLEAN, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_POINTER);

	AbiCollabSessionManager* pManager = AbiCollabSessionManager::getManager();
	for (UT_uint32 i = 0; i < pManager->getAccounts().size(); i++)
	{
		AccountHandler* pHandler = pManager->getAccounts()[i];
		if (pHandler)
		{
			UT_DEBUGMSG(("Got account: %s of type %s\n", 
					pHandler->getDescription().utf8_str(), 
					pHandler->getDisplayType().utf8_str()
				));
			
			gtk_list_store_append (model, &iter);	
			gtk_list_store_set (model, &iter, 
					ONLINE_COLUMN, pHandler->isOnline(),
					DESC_COLUMN, pHandler->getDescription().utf8_str(), 
					TYPE_COLUMN, pHandler->getDisplayType().utf8_str(), 
					HANDLER_COLUMN, pHandler,
					-1);
		}
	}
	
	return model;
}

void AP_UnixDialog_CollaborationAccounts::_setModel(GtkListStore* model)
{
	if (m_wModel)
	{
		g_object_unref(m_wModel);
	}
	m_wModel = model;
	gtk_tree_view_set_model(GTK_TREE_VIEW (m_wAccountsTree), GTK_TREE_MODEL(m_wModel));
	abi_gtk_widget_show_all(m_wAccountsTree);
	eventSelectAccount();
}
#endif

AccountHandler* AP_UnixDialog_CollaborationAccounts::_getSelectedAccountHandler()
{
#if GTK_CHECK_VERSION(4, 0, 0)
	if (!m_wAccountsTree)
		return nullptr;
	GtkSingleSelection *selection = GTK_SINGLE_SELECTION(gtk_column_view_get_model(GTK_COLUMN_VIEW(m_wAccountsTree)));
	if (!selection)
		return nullptr;
	const guint pos = gtk_single_selection_get_selected(selection);
	if (pos == GTK_INVALID_LIST_POSITION)
		return nullptr;
	AbiAccountRow *row = ABI_ACCOUNT_ROW(g_list_model_get_item(G_LIST_MODEL(selection), pos));
	AccountHandler *handler = row ? row->handler : nullptr;
	if (row)
		g_object_unref(row);
	return handler;
#else
	GtkTreeIter iter;
	GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(m_wAccountsTree));

	bool hasSelection = gtk_tree_selection_get_selected (selection, nullptr, &iter);
	if (!hasSelection)
		return NULL;

	gpointer* ptr_data;
	gtk_tree_model_get(GTK_TREE_MODEL(m_wModel), &iter,
						HANDLER_COLUMN, &ptr_data,
						-1);

	return reinterpret_cast<AccountHandler*>(ptr_data);
#endif
}

void AP_UnixDialog_CollaborationAccounts::eventAdd()
{
	createNewAccount();
	// TODO: only update the dialog when an entry has been added
	_setModel(_constructModel());
}

void AP_UnixDialog_CollaborationAccounts::eventProperties()
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationAccounts::eventProperties()\n"));
	AccountHandler* pHandler = _getSelectedAccountHandler();
	UT_return_if_fail(pHandler);
	createEditAccount(pHandler);

	// refresh the model, since the name of an account might have changed
	_setModel(_constructModel());
}

void AP_UnixDialog_CollaborationAccounts::eventDelete()
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationAccounts::eventDelete()\n"));
	AccountHandler* pHandler = _getSelectedAccountHandler();
	UT_return_if_fail(pHandler);

	// TODO: we should ask for confirmation, as this account handler
	//		 could be in use by serveral AbiCollab Sessions
	UT_DEBUGMSG(("Delete account: %s of type %s\n",
			pHandler->getDescription().utf8_str(),
			pHandler->getDisplayType().utf8_str()
		));

	_deleteAccount(pHandler);

	// for now, recreate the whole model; but we should really just delete
	// the iter we got above
	_setModel(_constructModel());
}

void AP_UnixDialog_CollaborationAccounts::eventSelectAccount()
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationAccounts::eventSelectAccount()\n"));
	AccountHandler* pHandler = _getSelectedAccountHandler();
	gtk_widget_set_sensitive(m_wProperties, pHandler != NULL && pHandler->canEditProperties());
	gtk_widget_set_sensitive(m_wDelete, pHandler != NULL && pHandler->canDelete());
}

void AP_UnixDialog_CollaborationAccounts::eventOnline(AccountHandler* pHandler, bool online)
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationAccounts::eventOnline()\n"));
	UT_return_if_fail(pHandler);
	
	if (online)
	{
		if (!pHandler->isOnline())
			pHandler->connect();
	}
	else
	{
		if (pHandler->isOnline())
			pHandler->disconnect();
	}
}

void AP_UnixDialog_CollaborationAccounts::signal(const Event& event, BuddyPtr /*pSource*/)
{
	UT_DEBUGMSG(("AP_UnixDialog_CollaborationAccounts::signal()\n"));
	switch (event.getClassType())
	{
		case PCT_AccountNewEvent:
		case PCT_AccountOnlineEvent:
		case PCT_AccountOfflineEvent:
			// FIXME: VERY VERY BAD, CHECK WHICH ACCOUNT HAS CHANGED, AND UPDATE THAT
			_setModel(_constructModel());
			break;
		default:
			// we will ignore the rest
			break;
	}
}
