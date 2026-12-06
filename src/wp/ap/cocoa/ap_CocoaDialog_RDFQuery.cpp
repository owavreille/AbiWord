/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#include <map>
#include <string>
#include <vector>

#import <Cocoa/Cocoa.h>

#include "ut_assert.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"
#include "ap_CocoaDialog_RDFQuery.h"

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

static NSString * xap_utf8(const std::string & text)
{
	return [NSString stringWithUTF8String:text.c_str()] ?: @"";
}

@implementation AP_CocoaRDFQueryController
{
	AP_CocoaDialog_RDFQuery * _dialog;
	NSTextView * _query;
	NSTableView * _table;
	NSTextField * _status;
	NSMutableArray<NSString *> * _columns;
	NSMutableArray<NSDictionary<NSString *, NSString *> *> * _rows;
}

- (instancetype)initWithDialog:(AP_CocoaDialog_RDFQuery *)dialog
{
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 720, 520)
													styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
													  backing:NSBackingStoreBuffered
														defer:NO];
	self = [super initWithWindow:window];
	if (!self)
		return nil;
	_dialog = dialog;
	_columns = [NSMutableArray array];
	_rows = [NSMutableArray array];
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	[window setTitle:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_Title)];
	[window setDelegate:self];
	[window setReleasedWhenClosed:NO];

	NSScrollView * queryScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(12, 360, 696, 140)];
	queryScroll.hasVerticalScroller = YES;
	queryScroll.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
	_query = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 696, 140)];
	_query.editable = YES;
	_query.richText = NO;
	_query.font = [NSFont userFixedPitchFontOfSize:12];
	queryScroll.documentView = _query;

	NSButton * execute = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_Execute) target:self action:@selector(execute:)];
	NSButton * showAll = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_ShowAll) target:self action:@selector(showAll:)];
	NSButton * close = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_Close) target:self action:@selector(close:)];
	[execute setFrame:NSMakeRect(12, 324, 160, 28)];
	[showAll setFrame:NSMakeRect(180, 324, 160, 28)];
	[close setFrame:NSMakeRect(596, 324, 112, 28)];
	execute.autoresizingMask = NSViewMinYMargin;
	showAll.autoresizingMask = NSViewMinYMargin;
	close.autoresizingMask = NSViewMinXMargin | NSViewMinYMargin;

	NSScrollView * tableScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(12, 36, 696, 280)];
	tableScroll.hasVerticalScroller = YES;
	tableScroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	_table = [[NSTableView alloc] initWithFrame:tableScroll.bounds];
	_table.dataSource = self;
	_table.columnAutoresizingStyle = NSTableViewUniformColumnAutoresizingStyle;
	tableScroll.documentView = _table;

	_status = [NSTextField labelWithString:@""];
	[_status setFrame:NSMakeRect(12, 8, 696, 20)];
	_status.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;

	NSView * content = window.contentView;
	[content addSubview:queryScroll];
	[content addSubview:execute];
	[content addSubview:showAll];
	[content addSubview:close];
	[content addSubview:tableScroll];
	[content addSubview:_status];
	return self;
}

- (void)setQuery:(NSString *)query
{
	[_query setString:query ?: @""];
}

- (NSString *)query
{
	return _query.string ?: @"";
}

- (void)setStatusText:(NSString *)status
{
	_status.stringValue = status ?: @"";
}

- (void)setColumns:(const std::vector<std::string> &)columns
{
	while (_table.tableColumns.count)
		[_table removeTableColumn:_table.tableColumns.lastObject];
	[_columns removeAllObjects];
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	for (const std::string & column : columns) {
		NSString * ident = xap_utf8(column);
		[_columns addObject:ident];
		NSTableColumn * tableColumn = [[NSTableColumn alloc] initWithIdentifier:ident];
		NSString * title = ident;
		if (column == "s")
			title = LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_Column_Subject);
		else if (column == "p")
			title = LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_Column_Predicate);
		else if (column == "o")
			title = LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Query_Column_Object);
		tableColumn.title = title;
		tableColumn.width = 200;
		[_table addTableColumn:tableColumn];
	}
	[_table reloadData];
}

- (void)clearRows
{
	[_rows removeAllObjects];
	[_table reloadData];
}

- (void)addRow:(NSDictionary<NSString *, NSString *> *)row
{
	[_rows addObject:row];
	[_table reloadData];
}

- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	return _rows.count;
}

- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)tableColumn row:(NSInteger)row
{
	UT_UNUSED(tableView);
	if (row < 0 || row >= (NSInteger)_rows.count)
		return @"";
	return _rows[row][tableColumn.identifier] ?: @"";
}

- (void)execute:(id)sender
{
	UT_UNUSED(sender);
	_dialog->event_Execute();
}

- (void)showAll:(id)sender
{
	UT_UNUSED(sender);
	_dialog->event_ShowAll();
}

- (void)close:(id)sender
{
	UT_UNUSED(sender);
	[self.window close];
}

- (void)windowWillClose:(NSNotification *)notification
{
	UT_UNUSED(notification);
	_dialog->event_Close();
}

@end

XAP_Dialog * AP_CocoaDialog_RDFQuery::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_RDFQuery(pFactory, id);
}

AP_CocoaDialog_RDFQuery::AP_CocoaDialog_RDFQuery(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_RDFQuery(pDlgFactory, id)
	, m_controller(nil)
	, m_open(false)
{
}

AP_CocoaDialog_RDFQuery::~AP_CocoaDialog_RDFQuery(void)
{
}

void AP_CocoaDialog_RDFQuery::runModeless(XAP_Frame * /*pFrame*/)
{
	if (!m_controller)
		m_controller = [[AP_CocoaRDFQueryController alloc] initWithDialog:this];
	m_pApp->rememberModelessId(static_cast<UT_sint32>(getDialogId()), static_cast<XAP_Dialog_Modeless *>(m_pDialog));
	m_open = true;
	activate();
	showAllRDF();
}

void AP_CocoaDialog_RDFQuery::activate(void)
{
	ConstructWindowName();
	[m_controller.window setTitle:[NSString stringWithUTF8String:m_WindowName.c_str()]];
	[m_controller.window makeKeyAndOrderFront:nil];
}

void AP_CocoaDialog_RDFQuery::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
	activate();
}

void AP_CocoaDialog_RDFQuery::event_Close(void)
{
	if (!m_open)
		return;
	m_open = false;
	modeless_cleanup();
	if (m_controller.window.isVisible)
		[m_controller.window orderOut:nil];
}

void AP_CocoaDialog_RDFQuery::destroy(void)
{
	event_Close();
}

void AP_CocoaDialog_RDFQuery::event_Execute(void)
{
	NSString * query = [m_controller query];
	executeQuery(query ? std::string(query.UTF8String) : std::string());
}

void AP_CocoaDialog_RDFQuery::event_ShowAll(void)
{
	showAllRDF();
}

void AP_CocoaDialog_RDFQuery::clear()
{
	AP_Dialog_RDFQuery::clear();
	[m_controller clearRows];
}

void AP_CocoaDialog_RDFQuery::setupBindingsView(std::map<std::string, std::string> & bindings)
{
	AP_Dialog_RDFQuery::setupBindingsView(bindings);
	std::vector<std::string> columns;
	for (const auto & binding : bindings)
		columns.push_back(binding.first);
	[m_controller setColumns:columns];
}

void AP_CocoaDialog_RDFQuery::addBinding(std::map<std::string, std::string> & bindings)
{
	AP_Dialog_RDFQuery::addBinding(bindings);
	NSMutableDictionary<NSString *, NSString *> * row = [NSMutableDictionary dictionary];
	for (const auto & binding : bindings)
		row[xap_utf8(binding.first)] = xap_utf8(uriToPrefixed(binding.second));
	[m_controller addRow:row];
}

void AP_CocoaDialog_RDFQuery::setStatus(const std::string & msg)
{
	[m_controller setStatusText:xap_utf8(msg)];
}

void AP_CocoaDialog_RDFQuery::setQueryString(const std::string & sparql)
{
	[m_controller setQuery:xap_utf8(sparql)];
}
