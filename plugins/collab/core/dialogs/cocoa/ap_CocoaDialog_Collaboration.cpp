/* AbiCollab - Code to enable the modification of remote documents.
 * Copyright (C) 2006-2026 AbiWord contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <map>
#include <string>
#include <vector>

#include "ut_assert.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"

#include "xp/ap_Dialog_CollaborationAccounts.h"
#include "xp/ap_Dialog_CollaborationAddAccount.h"
#include "xp/ap_Dialog_CollaborationAddBuddy.h"
#include "xp/ap_Dialog_CollaborationEditAccount.h"
#include "xp/ap_Dialog_CollaborationJoin.h"
#include "xp/ap_Dialog_CollaborationShare.h"

#include <account/xp/AccountHandler.h>
#include <account/xp/DocHandle.h>
#include <session/xp/AbiCollabSessionManager.h>

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

static void * xap_bridge(NSView * view)
{
	return (__bridge void *)view;
}

static NSString * xap_utf8(const char * text)
{
	return [NSString stringWithUTF8String:text ? text : ""] ?: @"";
}

static NSWindow * cocoa_window(const char * title, CGFloat width, CGFloat height)
{
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, width, height)
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:xap_utf8(title)];
	[window center];
	return window;
}

static NSTableView * cocoa_table(NSView * content, NSRect frame)
{
	NSScrollView * scroll = [[NSScrollView alloc] initWithFrame:frame];
	NSTableView * table = [[NSTableView alloc] initWithFrame:[scroll bounds]];
	[table setHeaderView:nil];
	[scroll setDocumentView:table];
	[scroll setHasVerticalScroller:YES];
	[content addSubview:scroll];
	return table;
}

/* Accounts ---------------------------------------------------------------- */

class AP_CocoaDialog_CollaborationAccounts : public AP_Dialog_CollaborationAccounts
{
	NSTableView * m_table;
	NSButton * m_properties;
	NSButton * m_remove;
public:
	AP_CocoaDialog_CollaborationAccounts(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual void signal(const Event & event, BuddyPtr pSource) override;
	void reload();
	void selectRow();
	void add();
	void properties();
	void remove();
	void toggleOnline(NSInteger row);
	AccountHandler * selected() const;
};

@interface AP_CollabAccountsSource : NSObject <NSTableViewDataSource>
{
	AP_CocoaDialog_CollaborationAccounts * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationAccounts *)dialog;
@end

@interface AP_CollabAccountsController : NSObject
{
	AP_CocoaDialog_CollaborationAccounts * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationAccounts *)dialog;
- (IBAction)add:(id)sender;
- (IBAction)properties:(id)sender;
- (IBAction)remove:(id)sender;
- (IBAction)close:(id)sender;
- (void)tableViewSelectionDidChange:(NSNotification *)notification;
@end

@implementation AP_CollabAccountsSource
- (void)setDialog:(AP_CocoaDialog_CollaborationAccounts *)dialog { m_dialog = dialog; }
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	return manager ? static_cast<NSInteger>(manager->getAccounts().size()) : 0;
}
- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	if (!manager || row < 0 || static_cast<size_t>(row) >= manager->getAccounts().size())
		return @"";
	AccountHandler * handler = manager->getAccounts()[static_cast<size_t>(row)];
	if ([[column identifier] isEqualToString:@"online"])
		return handler && handler->isOnline() ? @YES : @NO;
	if ([[column identifier] isEqualToString:@"type"])
		return handler ? xap_utf8(handler->getDisplayType().utf8_str()) : @"";
	return handler ? xap_utf8(handler->getDescription().utf8_str()) : @"";
}
- (void)tableView:(NSTableView *)tableView setObjectValue:(id)object forTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	if (m_dialog && [[column identifier] isEqualToString:@"online"])
		m_dialog->toggleOnline(row);
}
@end

@implementation AP_CollabAccountsController
- (void)setDialog:(AP_CocoaDialog_CollaborationAccounts *)dialog { m_dialog = dialog; }
- (IBAction)add:(id)sender { if (m_dialog) m_dialog->add(); }
- (IBAction)properties:(id)sender { if (m_dialog) m_dialog->properties(); }
- (IBAction)remove:(id)sender { if (m_dialog) m_dialog->remove(); }
- (IBAction)close:(id)sender { XAP_CocoaStopModal(); }
- (void)tableViewSelectionDidChange:(NSNotification *)notification
{
	UT_UNUSED(notification);
	if (m_dialog)
		m_dialog->selectRow();
}
@end

AP_CocoaDialog_CollaborationAccounts::AP_CocoaDialog_CollaborationAccounts(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationAccounts(factory, id), m_table(nullptr), m_properties(nullptr), m_remove(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationAccounts::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationAccounts(factory, id);
}
pt2Constructor ap_Dialog_CollaborationAccounts_Constructor = &AP_CocoaDialog_CollaborationAccounts::static_constructor;

AccountHandler * AP_CocoaDialog_CollaborationAccounts::selected() const
{
	if (!m_table)
		return nullptr;
	const NSInteger row = [m_table selectedRow];
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	if (!manager || row < 0 || static_cast<size_t>(row) >= manager->getAccounts().size())
		return nullptr;
	return manager->getAccounts()[static_cast<size_t>(row)];
}

void AP_CocoaDialog_CollaborationAccounts::selectRow()
{
	AccountHandler * handler = selected();
	[m_properties setEnabled:handler && handler->canEditProperties()];
	[m_remove setEnabled:handler && handler->canDelete()];
}

void AP_CocoaDialog_CollaborationAccounts::reload()
{
	[m_table reloadData];
	selectRow();
}

void AP_CocoaDialog_CollaborationAccounts::add()
{
	createNewAccount();
	reload();
}

void AP_CocoaDialog_CollaborationAccounts::properties()
{
	if (AccountHandler * handler = selected())
		createEditAccount(handler);
	reload();
}

void AP_CocoaDialog_CollaborationAccounts::remove()
{
	if (AccountHandler * handler = selected())
		_deleteAccount(handler);
	reload();
}

void AP_CocoaDialog_CollaborationAccounts::toggleOnline(NSInteger row)
{
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	if (!manager || row < 0 || static_cast<size_t>(row) >= manager->getAccounts().size())
		return;
	AccountHandler * handler = manager->getAccounts()[static_cast<size_t>(row)];
	if (!handler)
		return;
	if (handler->isOnline())
		handler->disconnect();
	else
		handler->connect();
}

void AP_CocoaDialog_CollaborationAccounts::signal(const Event & event, BuddyPtr)
{
	switch (event.getClassType())
	{
	case PCT_AccountNewEvent:
	case PCT_AccountOnlineEvent:
	case PCT_AccountOfflineEvent:
		reload();
		break;
	default:
		break;
	}
}

void AP_CocoaDialog_CollaborationAccounts::runModal(XAP_Frame * frame)
{
	UT_UNUSED(frame);
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_Accounts_Title), 520, 320);
	NSView * content = [window contentView];
	m_table = cocoa_table(content, NSMakeRect(16, 52, 488, 220));
	NSTableColumn * online = [[NSTableColumn alloc] initWithIdentifier:@"online"];
	NSTableColumn * account = [[NSTableColumn alloc] initWithIdentifier:@"account"];
	NSTableColumn * type = [[NSTableColumn alloc] initWithIdentifier:@"type"];
	[online setWidth:70];
	[account setWidth:250];
	[type setWidth:150];
	[[online headerCell] setStringValue:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Accounts_Online)];
	[[account headerCell] setStringValue:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Accounts_Account)];
	[[type headerCell] setStringValue:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Accounts_Type)];
	NSButtonCell * check = [[NSButtonCell alloc] init];
	[check setButtonType:NSButtonTypeSwitch];
	[check setTitle:@""];
	[online setDataCell:check];
	[m_table addTableColumn:online];
	[m_table addTableColumn:account];
	[m_table addTableColumn:type];
	[m_table setHeaderView:[[NSTableHeaderView alloc] initWithFrame:NSMakeRect(0, 0, 488, 22)]];
	AP_CollabAccountsSource * source = [[AP_CollabAccountsSource alloc] init];
	AP_CollabAccountsController * controller = [[AP_CollabAccountsController alloc] init];
	[source setDialog:this];
	[controller setDialog:this];
	[m_table setDataSource:source];
	[m_table setDelegate:(id)controller];
	m_properties = [NSButton buttonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Accounts_Properties) target:controller action:@selector(properties:)];
	m_remove = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Delete) target:controller action:@selector(remove:)];
	NSButton * add = [NSButton buttonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Accounts_Add) target:controller action:@selector(add:)];
	NSButton * close = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Close) target:controller action:@selector(close:)];
	[add setFrame:NSMakeRect(16, 14, 80, 28)];
	[m_properties setFrame:NSMakeRect(104, 14, 110, 28)];
	[m_remove setFrame:NSMakeRect(222, 14, 80, 28)];
	[close setFrame:NSMakeRect(420, 14, 84, 28)];
	[close setKeyEquivalent:@"\r"];
	for (NSView * view in @[add, m_properties, m_remove, close])
		[content addSubview:view];
	reload();
	XAP_CocoaRunModal(window);
	m_answer = a_CLOSE;
	m_table = nullptr;
	[window orderOut:nil];
}

/* Add / edit account ------------------------------------------------------ */

class AP_CocoaDialog_CollaborationAddAccount : public AP_Dialog_CollaborationAddAccount
{
	std::vector< AccountHandler * > m_handlers;
	NSPopUpButton * m_types;
	NSView * m_embed;
	AccountHandler * m_shown;
public:
	AP_CocoaDialog_CollaborationAddAccount(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual void * _getEmbeddingParent() override { return xap_bridge(m_embed); }
	void changed();
	void accept();
};

class AP_CocoaDialog_CollaborationEditAccount : public AP_Dialog_CollaborationEditAccount
{
	NSView * m_embed;
public:
	AP_CocoaDialog_CollaborationEditAccount(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual void * _getEmbeddingParent() override { return xap_bridge(m_embed); }
	void accept();
};

@interface AP_CollabAddController : NSObject
{
	AP_CocoaDialog_CollaborationAddAccount * m_add;
	AP_CocoaDialog_CollaborationEditAccount * m_edit;
}
- (void)setAdd:(AP_CocoaDialog_CollaborationAddAccount *)dialog;
- (void)setEdit:(AP_CocoaDialog_CollaborationEditAccount *)dialog;
- (IBAction)changed:(id)sender;
- (IBAction)accept:(id)sender;
- (IBAction)cancel:(id)sender;
@end

@implementation AP_CollabAddController
- (void)setAdd:(AP_CocoaDialog_CollaborationAddAccount *)dialog { m_add = dialog; }
- (void)setEdit:(AP_CocoaDialog_CollaborationEditAccount *)dialog { m_edit = dialog; }
- (IBAction)changed:(id)sender { if (m_add) m_add->changed(); }
- (IBAction)accept:(id)sender
{
	if (m_add) m_add->accept();
	if (m_edit) m_edit->accept();
	XAP_CocoaStopModal();
}
- (IBAction)cancel:(id)sender { XAP_CocoaStopModal(); }
@end

AP_CocoaDialog_CollaborationAddAccount::AP_CocoaDialog_CollaborationAddAccount(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationAddAccount(factory, id), m_types(nullptr), m_embed(nullptr), m_shown(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationAddAccount::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationAddAccount(factory, id);
}
pt2Constructor ap_Dialog_CollaborationAddAccount_Constructor = &AP_CocoaDialog_CollaborationAddAccount::static_constructor;

void AP_CocoaDialog_CollaborationAddAccount::changed()
{
	const NSInteger index = [m_types indexOfSelectedItem];
	AccountHandler * handler = (index >= 0 && static_cast<size_t>(index) < m_handlers.size())
		? m_handlers[static_cast<size_t>(index)] : nullptr;
	if (m_shown && m_shown != handler)
		m_shown->removeDialogWidgets(xap_bridge(m_embed));
	m_shown = handler;
	_setAccountHandler(handler);
	if (handler)
	{
		handler->embedDialogWidgets(xap_bridge(m_embed));
		handler->loadProperties();
	}
}

void AP_CocoaDialog_CollaborationAddAccount::accept()
{
	if (AccountHandler * handler = getAccountHandler())
		handler->storeProperties();
	m_answer = a_OK;
}

void AP_CocoaDialog_CollaborationAddAccount::runModal(XAP_Frame *)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_AddAccount_Title), 460, 300);
	NSView * content = [window contentView];
	NSTextField * label = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_AddAccount_Type)];
	[label setFrame:NSMakeRect(16, 260, 120, 22)];
	m_types = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(140, 256, 300, 26) pullsDown:NO];
	m_embed = [[NSView alloc] initWithFrame:NSMakeRect(16, 52, 428, 190)];
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	const std::map< UT_UTF8String, AccountHandlerConstructor > & registered = manager->getRegisteredAccountHandlers();
	for (std::map< UT_UTF8String, AccountHandlerConstructor >::const_iterator it = registered.begin(); it != registered.end(); ++it)
	{
		if (!it->second)
			continue;
		if (AccountHandler * handler = it->second())
		{
			m_handlers.push_back(handler);
			[m_types addItemWithTitle:xap_utf8(handler->getDisplayType().utf8_str())];
		}
	}
	AP_CollabAddController * controller = [[AP_CollabAddController alloc] init];
	[controller setAdd:this];
	[m_types setTarget:controller];
	[m_types setAction:@selector(changed:)];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_OK) target:controller action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(280, 14, 76, 28)];
	[ok setFrame:NSMakeRect(364, 14, 76, 28)];
	[ok setKeyEquivalent:@"\r"];
	for (NSView * view in @[label, m_types, m_embed, cancel, ok])
		[content addSubview:view];
	m_answer = a_CANCEL;
	if (!m_handlers.empty())
	{
		[m_types selectItemAtIndex:0];
		changed();
	}
	XAP_CocoaRunModal(window);
	if (m_shown)
		m_shown->removeDialogWidgets(xap_bridge(m_embed));
	AccountHandler * kept = m_answer == a_OK ? getAccountHandler() : nullptr;
	for (size_t i = 0; i < m_handlers.size(); ++i)
		if (m_handlers[i] != kept)
			delete m_handlers[i];
	[window orderOut:nil];
}

AP_CocoaDialog_CollaborationEditAccount::AP_CocoaDialog_CollaborationEditAccount(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationEditAccount(factory, id), m_embed(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationEditAccount::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationEditAccount(factory, id);
}
pt2Constructor ap_Dialog_CollaborationEditAccount_Constructor = &AP_CocoaDialog_CollaborationEditAccount::static_constructor;

void AP_CocoaDialog_CollaborationEditAccount::accept()
{
	if (AccountHandler * handler = getAccountHandler())
		handler->storeProperties();
	m_answer = a_OK;
}

void AP_CocoaDialog_CollaborationEditAccount::runModal(XAP_Frame *)
{
	AccountHandler * handler = getAccountHandler();
	UT_return_if_fail(handler);
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_EditAccount_Title), 460, 280);
	m_embed = [[NSView alloc] initWithFrame:NSMakeRect(16, 52, 428, 200)];
	[[window contentView] addSubview:m_embed];
	handler->embedDialogWidgets(xap_bridge(m_embed));
	handler->loadProperties();
	AP_CollabAddController * controller = [[AP_CollabAddController alloc] init];
	[controller setEdit:this];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_OK) target:controller action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(280, 14, 76, 28)];
	[ok setFrame:NSMakeRect(364, 14, 76, 28)];
	[ok setKeyEquivalent:@"\r"];
	[[window contentView] addSubview:cancel];
	[[window contentView] addSubview:ok];
	m_answer = a_CANCEL;
	XAP_CocoaRunModal(window);
	handler->removeDialogWidgets(xap_bridge(m_embed));
	[window orderOut:nil];
}

/* Add buddy --------------------------------------------------------------- */

class AP_CocoaDialog_CollaborationAddBuddy : public AP_Dialog_CollaborationAddBuddy
{
	std::vector< AccountHandler * > m_accounts;
	NSPopUpButton * m_popup;
	NSTextField * m_name;
public:
	AP_CocoaDialog_CollaborationAddBuddy(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual AccountHandler * _getActiveAccount() override;
	void accept();
};

@interface AP_CollabBuddyController : NSObject
{
	AP_CocoaDialog_CollaborationAddBuddy * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationAddBuddy *)dialog;
- (IBAction)accept:(id)sender;
- (IBAction)cancel:(id)sender;
@end

@implementation AP_CollabBuddyController
- (void)setDialog:(AP_CocoaDialog_CollaborationAddBuddy *)dialog { m_dialog = dialog; }
- (IBAction)accept:(id)sender { if (m_dialog) m_dialog->accept(); XAP_CocoaStopModal(); }
- (IBAction)cancel:(id)sender { XAP_CocoaStopModal(); }
@end

AP_CocoaDialog_CollaborationAddBuddy::AP_CocoaDialog_CollaborationAddBuddy(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationAddBuddy(factory, id), m_popup(nullptr), m_name(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationAddBuddy::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationAddBuddy(factory, id);
}
pt2Constructor ap_Dialog_CollaborationAddBuddy_Constructor = &AP_CocoaDialog_CollaborationAddBuddy::static_constructor;

AccountHandler * AP_CocoaDialog_CollaborationAddBuddy::_getActiveAccount()
{
	const NSInteger index = m_popup ? [m_popup indexOfSelectedItem] : -1;
	if (index < 0 || static_cast<size_t>(index) >= m_accounts.size())
		return nullptr;
	return m_accounts[static_cast<size_t>(index)];
}

void AP_CocoaDialog_CollaborationAddBuddy::accept()
{
	NSString * name = [m_name stringValue];
	_setName(name ? [name UTF8String] : "");
	m_answer = a_OK;
}

void AP_CocoaDialog_CollaborationAddBuddy::runModal(XAP_Frame *)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_Join_AddBuddy), 380, 150);
	NSView * content = [window contentView];
	m_popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(16, 96, 348, 26) pullsDown:NO];
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	for (size_t i = 0; i < manager->getAccounts().size(); ++i)
	{
		AccountHandler * handler = manager->getAccounts()[i];
		if (handler && handler->allowsManualBuddies())
		{
			m_accounts.push_back(handler);
			[m_popup addItemWithTitle:xap_utf8(handler->getDescription().utf8_str())];
		}
	}
	m_name = [[NSTextField alloc] initWithFrame:NSMakeRect(16, 60, 348, 24)];
	AP_CollabBuddyController * controller = [[AP_CollabBuddyController alloc] init];
	[controller setDialog:this];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_OK) target:controller action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(200, 14, 76, 28)];
	[ok setFrame:NSMakeRect(284, 14, 76, 28)];
	[ok setKeyEquivalent:@"\r"];
	for (NSView * view in @[m_popup, m_name, cancel, ok])
		[content addSubview:view];
	m_answer = a_CANCEL;
	XAP_CocoaRunModal(window);
	[window orderOut:nil];
}

/* Join -------------------------------------------------------------------- */

struct AP_JoinRow
{
	std::string label;
	unsigned handler;
	unsigned buddy;
	DocHandle * document;
};

class AP_CocoaDialog_CollaborationJoin : public AP_Dialog_CollaborationJoin
{
	std::vector< AP_JoinRow > m_rows;
	NSTableView * m_table;
	NSButton * m_open;
	NSButton * m_add;
public:
	AP_CocoaDialog_CollaborationJoin(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual void _refreshWindow() override;
	virtual void _enableBuddyAddition(bool enabled) override;
	virtual void _addDocument(BuddyPtr buddy, DocHandle * document) override;
	void rebuild();
	void selectionChanged();
	void open();
	void addBuddy();
	void refreshDocs();
	const std::vector< AP_JoinRow > & rows() const { return m_rows; }
};

@interface AP_CollabJoinSource : NSObject <NSTableViewDataSource>
{
	AP_CocoaDialog_CollaborationJoin * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationJoin *)dialog;
@end

@interface AP_CollabJoinController : NSObject
{
	AP_CocoaDialog_CollaborationJoin * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationJoin *)dialog;
- (IBAction)open:(id)sender;
- (IBAction)addBuddy:(id)sender;
- (IBAction)refresh:(id)sender;
- (IBAction)cancel:(id)sender;
- (void)tableViewSelectionDidChange:(NSNotification *)notification;
@end

@implementation AP_CollabJoinSource
- (void)setDialog:(AP_CocoaDialog_CollaborationJoin *)dialog { m_dialog = dialog; }
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	return m_dialog ? static_cast<NSInteger>(m_dialog->rows().size()) : 0;
}
- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	UT_UNUSED(column);
	if (!m_dialog || row < 0 || static_cast<size_t>(row) >= m_dialog->rows().size())
		return @"";
	return xap_utf8(m_dialog->rows()[static_cast<size_t>(row)].label.c_str());
}
@end

@implementation AP_CollabJoinController
- (void)setDialog:(AP_CocoaDialog_CollaborationJoin *)dialog { m_dialog = dialog; }
- (IBAction)open:(id)sender { if (m_dialog) m_dialog->open(); }
- (IBAction)addBuddy:(id)sender { if (m_dialog) m_dialog->addBuddy(); }
- (IBAction)refresh:(id)sender { if (m_dialog) m_dialog->refreshDocs(); }
- (IBAction)cancel:(id)sender { XAP_CocoaStopModal(); }
- (void)tableViewSelectionDidChange:(NSNotification *)notification
{
	UT_UNUSED(notification);
	if (m_dialog)
		m_dialog->selectionChanged();
}
@end

AP_CocoaDialog_CollaborationJoin::AP_CocoaDialog_CollaborationJoin(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationJoin(factory, id), m_table(nullptr), m_open(nullptr), m_add(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationJoin::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationJoin(factory, id);
}
pt2Constructor ap_Dialog_CollaborationJoin_Constructor = &AP_CocoaDialog_CollaborationJoin::static_constructor;

void AP_CocoaDialog_CollaborationJoin::rebuild()
{
	m_rows.clear();
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	const std::vector< AccountHandler * > & accounts = manager->getAccounts();
	for (unsigned i = 0; i < accounts.size(); ++i)
	{
		if (!accounts[i] || !accounts[i]->isOnline())
			continue;
		const std::vector< BuddyPtr > & buddies = accounts[i]->getBuddies();
		for (unsigned j = 0; j < buddies.size(); ++j)
		{
			BuddyPtr buddy = buddies[j];
			const DocTreeItem * tree = buddy ? buddy->getDocTreeItems() : nullptr;
			if (!tree)
				continue;
			for (const DocTreeItem * item = tree; item; item = item->m_next)
			{
				if (!item->m_docHandle)
					continue;
				AP_JoinRow row;
				row.label = std::string(buddy->getDescription().utf8_str()) + " — " + item->m_docHandle->getName().utf8_str();
				row.handler = i;
				row.buddy = j;
				row.document = item->m_docHandle;
				m_rows.push_back(row);
			}
		}
	}
	[m_table reloadData];
	selectionChanged();
}

void AP_CocoaDialog_CollaborationJoin::_refreshWindow() { rebuild(); }
void AP_CocoaDialog_CollaborationJoin::_enableBuddyAddition(bool enabled) { [m_add setEnabled:enabled]; }
void AP_CocoaDialog_CollaborationJoin::_addDocument(BuddyPtr, DocHandle *) { rebuild(); }
void AP_CocoaDialog_CollaborationJoin::addBuddy() { _eventAddBuddy(); rebuild(); }
void AP_CocoaDialog_CollaborationJoin::refreshDocs() { _refreshAllDocHandlesAsync(); }

void AP_CocoaDialog_CollaborationJoin::selectionChanged()
{
	const NSInteger row = m_table ? [m_table selectedRow] : -1;
	[m_open setEnabled:row >= 0 && static_cast<size_t>(row) < m_rows.size() && m_rows[static_cast<size_t>(row)].document];
}

void AP_CocoaDialog_CollaborationJoin::open()
{
	const NSInteger row = m_table ? [m_table selectedRow] : -1;
	if (row < 0 || static_cast<size_t>(row) >= m_rows.size() || !m_rows[static_cast<size_t>(row)].document)
	{
		m_answer = a_CANCEL;
		return;
	}
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	const AP_JoinRow & chosen = m_rows[static_cast<size_t>(row)];
	const std::vector< AccountHandler * > & accounts = manager->getAccounts();
	if (chosen.handler >= accounts.size() || chosen.buddy >= accounts[chosen.handler]->getBuddies().size())
	{
		m_answer = a_CANCEL;
		return;
	}
	m_pBuddy = accounts[chosen.handler]->getBuddies()[chosen.buddy];
	m_pDocHandle = chosen.document;
	m_answer = a_OPEN;
	XAP_CocoaStopModal();
}

void AP_CocoaDialog_CollaborationJoin::runModal(XAP_Frame *)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_Join_Title), 480, 340);
	m_table = cocoa_table([window contentView], NSMakeRect(16, 52, 448, 250));
	NSTableColumn * column = [[NSTableColumn alloc] initWithIdentifier:@"doc"];
	[column setWidth:430];
	[m_table addTableColumn:column];
	AP_CollabJoinSource * source = [[AP_CollabJoinSource alloc] init];
	AP_CollabJoinController * controller = [[AP_CollabJoinController alloc] init];
	[source setDialog:this];
	[controller setDialog:this];
	[m_table setDataSource:source];
	[m_table setDelegate:(id)controller];
	m_add = [NSButton buttonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Join_AddBuddy) target:controller action:@selector(addBuddy:)];
	NSButton * refresh = [NSButton buttonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Join_Refresh) target:controller action:@selector(refresh:)];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:controller action:@selector(cancel:)];
	m_open = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Open) target:controller action:@selector(open:)];
	[m_add setFrame:NSMakeRect(16, 14, 70, 28)];
	[refresh setFrame:NSMakeRect(94, 14, 90, 28)];
	[cancel setFrame:NSMakeRect(300, 14, 76, 28)];
	[m_open setFrame:NSMakeRect(384, 14, 80, 28)];
	[m_open setKeyEquivalent:@"\r"];
	for (NSView * view in @[m_add, refresh, cancel, m_open])
		[[window contentView] addSubview:view];
	m_answer = a_CANCEL;
	rebuild();
	_refreshAccounts();
	XAP_CocoaRunModal(window);
	m_table = nullptr;
	[window orderOut:nil];
}

/* Share ------------------------------------------------------------------- */

struct AP_ShareRow
{
	bool share;
	std::string label;
	BuddyPtr buddy;
};

class AP_CocoaDialog_CollaborationShare : public AP_Dialog_CollaborationShare
{
	std::vector< AccountHandler * > m_accounts;
	std::vector< AP_ShareRow > m_buddies;
	NSPopUpButton * m_popup;
	NSTableView * m_table;
	NSTextField * m_hint;
public:
	AP_CocoaDialog_CollaborationShare(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	static XAP_Dialog * static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id);
	virtual void runModal(XAP_Frame * frame) override;
	virtual void _refreshWindow() override;
	virtual void _populateBuddyModel(bool refresh) override;
	virtual AccountHandler * _getActiveAccountHandler() override;
	virtual void _setAccountHint(const UT_UTF8String & hint) override;
	void changed();
	void accept();
	void toggle(NSInteger row);
	const std::vector< AP_ShareRow > & buddies() const { return m_buddies; }
};

@interface AP_CollabShareSource : NSObject <NSTableViewDataSource>
{
	AP_CocoaDialog_CollaborationShare * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationShare *)dialog;
@end

@interface AP_CollabShareController : NSObject
{
	AP_CocoaDialog_CollaborationShare * m_dialog;
}
- (void)setDialog:(AP_CocoaDialog_CollaborationShare *)dialog;
- (IBAction)changed:(id)sender;
- (IBAction)accept:(id)sender;
- (IBAction)cancel:(id)sender;
@end

@implementation AP_CollabShareSource
- (void)setDialog:(AP_CocoaDialog_CollaborationShare *)dialog { m_dialog = dialog; }
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	return m_dialog ? static_cast<NSInteger>(m_dialog->buddies().size()) : 0;
}
- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	if (!m_dialog || row < 0 || static_cast<size_t>(row) >= m_dialog->buddies().size())
		return @"";
	const AP_ShareRow & buddy = m_dialog->buddies()[static_cast<size_t>(row)];
	if ([[column identifier] isEqualToString:@"share"])
		return buddy.share ? @YES : @NO;
	return xap_utf8(buddy.label.c_str());
}
- (void)tableView:(NSTableView *)tableView setObjectValue:(id)object forTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	UT_UNUSED(object);
	if (m_dialog && [[column identifier] isEqualToString:@"share"])
		m_dialog->toggle(row);
}
@end

@implementation AP_CollabShareController
- (void)setDialog:(AP_CocoaDialog_CollaborationShare *)dialog { m_dialog = dialog; }
- (IBAction)changed:(id)sender { if (m_dialog) m_dialog->changed(); }
- (IBAction)accept:(id)sender { if (m_dialog) m_dialog->accept(); XAP_CocoaStopModal(); }
- (IBAction)cancel:(id)sender { XAP_CocoaStopModal(); }
@end

AP_CocoaDialog_CollaborationShare::AP_CocoaDialog_CollaborationShare(XAP_DialogFactory * factory, XAP_Dialog_Id id)
	: AP_Dialog_CollaborationShare(factory, id), m_popup(nullptr), m_table(nullptr), m_hint(nullptr)
{
}
XAP_Dialog * AP_CocoaDialog_CollaborationShare::static_constructor(XAP_DialogFactory * factory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_CollaborationShare(factory, id);
}
pt2Constructor ap_Dialog_CollaborationShare_Constructor = &AP_CocoaDialog_CollaborationShare::static_constructor;

AccountHandler * AP_CocoaDialog_CollaborationShare::_getActiveAccountHandler()
{
	const NSInteger index = m_popup ? [m_popup indexOfSelectedItem] : -1;
	if (index < 0 || static_cast<size_t>(index) >= m_accounts.size())
		return nullptr;
	return m_accounts[static_cast<size_t>(index)];
}

void AP_CocoaDialog_CollaborationShare::_setAccountHint(const UT_UTF8String & hint)
{
	[m_hint setStringValue:xap_utf8(hint.utf8_str())];
	[m_hint setHidden:hint.empty()];
}

void AP_CocoaDialog_CollaborationShare::_populateBuddyModel(bool refresh)
{
	AccountHandler * handler = _getActiveAccountHandler();
	if (!handler)
		return;
	if (refresh)
	{
		handler->getBuddiesAsync();
		m_vAcl = _getSessionACL();
	}
	m_buddies.clear();
	const std::vector< BuddyPtr > & buddies = handler->getBuddies();
	for (size_t i = 0; i < buddies.size(); ++i)
	{
		BuddyPtr buddy = buddies[i];
		if (!buddy || !buddy->getHandler() || !buddy->getHandler()->canShare(buddy))
			continue;
		AP_ShareRow row;
		row.share = _populateShareState(buddy);
		row.label = buddy->getDescription().utf8_str();
		row.buddy = buddy;
		m_buddies.push_back(row);
	}
	[m_table reloadData];
}

void AP_CocoaDialog_CollaborationShare::_refreshWindow() { _populateBuddyModel(false); }

void AP_CocoaDialog_CollaborationShare::changed() { eventAccountChanged(); }

void AP_CocoaDialog_CollaborationShare::toggle(NSInteger row)
{
	if (row < 0 || static_cast<size_t>(row) >= m_buddies.size())
		return;
	m_buddies[static_cast<size_t>(row)].share = !m_buddies[static_cast<size_t>(row)].share;
	[m_table reloadData];
}

void AP_CocoaDialog_CollaborationShare::accept()
{
	m_pAccount = _getActiveAccountHandler();
	m_vAcl.clear();
	for (size_t i = 0; i < m_buddies.size(); ++i)
		if (m_buddies[i].share && m_buddies[i].buddy)
			m_vAcl.push_back(m_buddies[i].buddy->getDescriptor(false).utf8_str());
	m_answer = a_OK;
}

void AP_CocoaDialog_CollaborationShare::runModal(XAP_Frame *)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = cocoa_window(strings->getValue(AP_STRING_ID_DLG_COLLAB_Share_Title), 480, 360);
	NSView * content = [window contentView];
	NSTextField * accountLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Share_Account)];
	[accountLabel setFrame:NSMakeRect(16, 318, 80, 22)];
	m_popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(100, 314, 360, 26) pullsDown:NO];
	m_hint = [NSTextField wrappingLabelWithString:@""];
	[m_hint setFrame:NSMakeRect(16, 280, 448, 28)];
	NSTextField * buddies = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Share_Buddies)];
	[buddies setFrame:NSMakeRect(16, 256, 448, 20)];
	m_table = cocoa_table(content, NSMakeRect(16, 52, 448, 198));
	NSTableColumn * share = [[NSTableColumn alloc] initWithIdentifier:@"share"];
	NSTableColumn * name = [[NSTableColumn alloc] initWithIdentifier:@"name"];
	[share setWidth:36];
	[name setWidth:390];
	NSButtonCell * check = [[NSButtonCell alloc] init];
	[check setButtonType:NSButtonTypeSwitch];
	[check setTitle:@""];
	[share setDataCell:check];
	[m_table addTableColumn:share];
	[m_table addTableColumn:name];
	AbiCollabSessionManager * manager = AbiCollabSessionManager::getManager();
	AccountHandler * locked = _getShareableAccountHandler();
	if (locked)
	{
		m_accounts.push_back(locked);
		[m_popup addItemWithTitle:xap_utf8(locked->getDescription().utf8_str())];
		[m_popup setEnabled:NO];
	}
	else
	{
		for (size_t i = 0; i < manager->getAccounts().size(); ++i)
		{
			AccountHandler * account = manager->getAccounts()[i];
			if (!account || !account->isOnline() || !account->canManuallyStartSession())
				continue;
			m_accounts.push_back(account);
			[m_popup addItemWithTitle:xap_utf8(account->getDescription().utf8_str())];
		}
	}
	AP_CollabShareSource * source = [[AP_CollabShareSource alloc] init];
	AP_CollabShareController * controller = [[AP_CollabShareController alloc] init];
	[source setDialog:this];
	[controller setDialog:this];
	[m_table setDataSource:source];
	[m_popup setTarget:controller];
	[m_popup setAction:@selector(changed:)];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_OK) target:controller action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(300, 14, 76, 28)];
	[ok setFrame:NSMakeRect(384, 14, 76, 28)];
	[ok setKeyEquivalent:@"\r"];
	for (NSView * view in @[accountLabel, m_popup, m_hint, buddies, cancel, ok])
		[content addSubview:view];
	m_answer = a_CANCEL;
	if (!m_accounts.empty())
	{
		[m_popup selectItemAtIndex:0];
		changed();
	}
	else
		[m_hint setStringValue:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_Share_NoAccounts)];
	XAP_CocoaRunModal(window);
	[window orderOut:nil];
}
