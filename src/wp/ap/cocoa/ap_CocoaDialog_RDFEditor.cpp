/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#include <string>
#include <vector>

#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "ut_assert.h"
#include "pd_RDFSupport.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"
#include "ap_CocoaDialog_RDFEditor.h"

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

static NSString * xap_utf8(const std::string & text)
{
	return [NSString stringWithUTF8String:text.c_str()] ?: @"";
}

@implementation AP_CocoaRDFEditorController
{
	AP_CocoaDialog_RDFEditor * _dialog;
	NSTableView * _table;
	NSTextField * _status;
	NSTextField * _restriction;
}

- (instancetype)initWithDialog:(AP_CocoaDialog_RDFEditor *)dialog
{
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 760, 480)
													styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
													  backing:NSBackingStoreBuffered
														defer:NO];
	self = [super initWithWindow:window];
	if (!self)
		return nil;
	_dialog = dialog;
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	[window setTitle:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Editor_Title)];
	[window setDelegate:self];
	[window setReleasedWhenClosed:NO];

	NSButton * update = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Editor_ShowAll) target:self action:@selector(showAll:)];
	NSButton * created = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_NEW) target:self action:@selector(create:)];
	NSButton * copied = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_MENU_LABEL_EDIT_COPY) target:self action:@selector(copy:)];
	NSButton * removed = [NSButton buttonWithTitle:LocalizedString(pSS, XAP_STRING_ID_DLG_Delete) target:self action:@selector(remove:)];
	NSButton * imported = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_MENU_LABEL_FILE_IMPORT) target:self action:@selector(importRDF:)];
	NSButton * exported = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_MENU_LABEL_FILE_EXPORT) target:self action:@selector(exportRDF:)];
	NSButton * close = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_Close) target:self action:@selector(close:)];
	NSButton * buttons[] = { update, created, copied, removed, imported, exported, close };
	CGFloat x = 12;
	for (NSButton * button : buttons) {
		[button setFrame:NSMakeRect(x, 440, 100, 28)];
		button.autoresizingMask = NSViewMinYMargin;
		x += 106;
		[window.contentView addSubview:button];
	}

	_restriction = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_RDF_Editor_Restrict)];
	[_restriction setFrame:NSMakeRect(12, 412, 400, 20)];
	_restriction.autoresizingMask = NSViewMinYMargin;
	[window.contentView addSubview:_restriction];

	NSScrollView * tableScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(12, 36, 736, 368)];
	tableScroll.hasVerticalScroller = YES;
	tableScroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	_table = [[NSTableView alloc] initWithFrame:tableScroll.bounds];
	_table.dataSource = self;
	_table.allowsMultipleSelection = YES;
	const XAP_String_Id titles[] = {
		AP_STRING_ID_DLG_RDF_Query_Column_Subject,
		AP_STRING_ID_DLG_RDF_Query_Column_Predicate,
		AP_STRING_ID_DLG_RDF_Query_Column_Object
	};
	const char * idents[] = { "s", "p", "o" };
	for (int i = 0; i < 3; i++) {
		NSTableColumn * column = [[NSTableColumn alloc] initWithIdentifier:[NSString stringWithUTF8String:idents[i]]];
		column.title = LocalizedString(pSS, titles[i]);
		column.width = 220;
		column.editable = YES;
		[_table addTableColumn:column];
	}
	tableScroll.documentView = _table;
	[window.contentView addSubview:tableScroll];

	_status = [NSTextField labelWithString:@""];
	[_status setFrame:NSMakeRect(12, 8, 736, 20)];
	_status.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
	[window.contentView addSubview:_status];
	return self;
}

- (void)reload { [_table reloadData]; }
- (void)setStatusText:(NSString *)status { _status.stringValue = status ?: @""; }
- (void)selectRows:(NSIndexSet *)rows { [_table selectRowIndexes:rows byExtendingSelection:NO]; }
- (NSIndexSet *)selectedRows { return _table.selectedRowIndexes; }
- (void)setRestrictionHidden:(BOOL)hidden { _restriction.hidden = hidden; }

- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	return _dialog->rowCount();
}

- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)tableColumn row:(NSInteger)row
{
	UT_UNUSED(tableView);
	return _dialog->cell(row, tableColumn.identifier);
}

- (void)tableView:(NSTableView *)tableView setObjectValue:(id)object forTableColumn:(NSTableColumn *)tableColumn row:(NSInteger)row
{
	UT_UNUSED(tableView);
	NSString * text = [object isKindOfClass:[NSString class]] ? object : [object description];
	_dialog->replaceCell(row, tableColumn.identifier, text ?: @"");
}

- (void)showAll:(id)sender { UT_UNUSED(sender); _dialog->event_ShowAll(); }
- (void)create:(id)sender { UT_UNUSED(sender); _dialog->event_New(); }
- (void)copy:(id)sender { UT_UNUSED(sender); _dialog->event_Copy(); }
- (void)remove:(id)sender { UT_UNUSED(sender); _dialog->event_Delete(); }
- (void)importRDF:(id)sender { UT_UNUSED(sender); _dialog->event_Import(); }
- (void)exportRDF:(id)sender { UT_UNUSED(sender); _dialog->event_Export(); }
- (void)close:(id)sender { UT_UNUSED(sender); [self.window close]; }
- (void)windowWillClose:(NSNotification *)notification
{
	UT_UNUSED(notification);
	_dialog->event_Close();
}
@end

XAP_Dialog * AP_CocoaDialog_RDFEditor::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_RDFEditor(pFactory, id);
}

AP_CocoaDialog_RDFEditor::AP_CocoaDialog_RDFEditor(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_RDFEditor(pDlgFactory, id)
	, m_controller(nil)
	, m_open(false)
{
}

AP_CocoaDialog_RDFEditor::~AP_CocoaDialog_RDFEditor(void)
{
}

NSString * AP_CocoaDialog_RDFEditor::prefixed(const std::string & uri)
{
	return xap_utf8(uriToPrefixed(uri));
}

NSInteger AP_CocoaDialog_RDFEditor::rowCount(void) const
{
	return static_cast<NSInteger>(m_rows.size());
}

NSString * AP_CocoaDialog_RDFEditor::cell(NSInteger row, NSString * column)
{
	if (row < 0 || row >= rowCount() || !column)
		return @"";
	const PD_RDFStatement & statement = m_rows[static_cast<size_t>(row)];
	std::string ident(column.UTF8String);
	if (ident == "s")
		return prefixed(statement.getSubject().toString());
	if (ident == "p")
		return prefixed(statement.getPredicate().toString());
	return prefixed(statement.getObject().toString());
}

void AP_CocoaDialog_RDFEditor::replaceCell(NSInteger row, NSString * column, NSString * value)
{
	if (row < 0 || row >= rowCount() || !column || !value)
		return;
	PD_RDFStatement oldStatement = m_rows[static_cast<size_t>(row)];
	PD_URI uri(value.UTF8String ? value.UTF8String : "");
	uri = uri.prefixedToURI(getModel());
	PD_RDFStatement replacement;
	std::string ident(column.UTF8String);
	if (ident == "s")
		replacement = PD_RDFStatement(uri, oldStatement.getPredicate(), oldStatement.getObject());
	else if (ident == "p")
		replacement = PD_RDFStatement(oldStatement.getSubject(), uri, oldStatement.getObject());
	else
		replacement = PD_RDFStatement(oldStatement.getSubject(), oldStatement.getPredicate(), PD_Object(uri.toString()));
	PD_DocumentRDFMutationHandle mutation = getModel()->createMutation();
	if (mutation && mutation->add(replacement)) {
		mutation->remove(oldStatement);
		mutation->commit();
		m_rows[static_cast<size_t>(row)] = replacement;
	}
	[m_controller reload];
}

void AP_CocoaDialog_RDFEditor::runModeless(XAP_Frame * /*pFrame*/)
{
	if (!m_controller)
		m_controller = [[AP_CocoaRDFEditorController alloc] initWithDialog:this];
	[m_controller setRestrictionHidden:m_hideRestrictionXMLID ? YES : NO];
	m_pApp->rememberModelessId(static_cast<UT_sint32>(getDialogId()), static_cast<XAP_Dialog_Modeless *>(m_pDialog));
	m_open = true;
	activate();
	showAllRDF();
}

void AP_CocoaDialog_RDFEditor::activate(void)
{
	ConstructWindowName();
	[m_controller.window setTitle:[NSString stringWithUTF8String:m_WindowName.c_str()]];
	[m_controller.window makeKeyAndOrderFront:nil];
}

void AP_CocoaDialog_RDFEditor::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
	activate();
}

void AP_CocoaDialog_RDFEditor::event_Close(void)
{
	if (!m_open)
		return;
	m_open = false;
	modeless_cleanup();
	if (m_controller.window.isVisible)
		[m_controller.window orderOut:nil];
}

void AP_CocoaDialog_RDFEditor::destroy(void)
{
	event_Close();
}

void AP_CocoaDialog_RDFEditor::clear()
{
	AP_Dialog_RDFEditor::clear();
	m_rows.clear();
	[m_controller reload];
}

void AP_CocoaDialog_RDFEditor::addStatement(const PD_RDFStatement & statement)
{
	AP_Dialog_RDFEditor::addStatement(statement);
	m_rows.push_back(statement);
	[m_controller reload];
}

void AP_CocoaDialog_RDFEditor::removeStatement(const PD_RDFStatement & statement)
{
	for (std::vector<PD_RDFStatement>::iterator it = m_rows.begin(); it != m_rows.end(); ++it) {
		if (*it == statement) {
			m_rows.erase(it);
			break;
		}
	}
	[m_controller reload];
}

void AP_CocoaDialog_RDFEditor::setStatus(const std::string & msg)
{
	[m_controller setStatusText:xap_utf8(msg)];
}

std::list<PD_RDFStatement> AP_CocoaDialog_RDFEditor::getSelection()
{
	std::list<PD_RDFStatement> selection;
	NSIndexSet * rows = [m_controller selectedRows];
	NSUInteger idx = rows.firstIndex;
	while (idx != NSNotFound) {
		if (idx < m_rows.size())
			selection.push_back(m_rows[idx]);
		idx = [rows indexGreaterThanIndex:idx];
	}
	return selection;
}

void AP_CocoaDialog_RDFEditor::setSelection(const std::list<PD_RDFStatement> & selection)
{
	NSMutableIndexSet * indexes = [NSMutableIndexSet indexSet];
	for (const PD_RDFStatement & statement : selection) {
		for (size_t i = 0; i < m_rows.size(); ++i) {
			if (m_rows[i] == statement)
				[indexes addIndex:i];
		}
	}
	[m_controller selectRows:indexes];
}

void AP_CocoaDialog_RDFEditor::hideRestrictionXMLID(bool hidden)
{
	AP_Dialog_RDFEditor::hideRestrictionXMLID(hidden);
	if (m_controller)
		[m_controller setRestrictionHidden:hidden ? YES : NO];
}

void AP_CocoaDialog_RDFEditor::event_ShowAll(void) { showAllRDF(); }
void AP_CocoaDialog_RDFEditor::event_New(void) { createStatement(); }
void AP_CocoaDialog_RDFEditor::event_Copy(void) { copyStatement(); }

void AP_CocoaDialog_RDFEditor::event_Delete(void)
{
	std::list<PD_RDFStatement> selection = getSelection();
	if (selection.empty() || !getModel())
		return;
	PD_DocumentRDFMutationHandle mutation = getModel()->createMutation();
	if (!mutation)
		return;
	for (const PD_RDFStatement & statement : selection) {
		mutation->remove(statement);
		removeStatement(statement);
		if (m_count > 0)
			m_count--;
	}
	mutation->commit();
	statusIsTripleCount();
}

void AP_CocoaDialog_RDFEditor::event_Import(void)
{
	NSOpenPanel * panel = [NSOpenPanel openPanel];
	panel.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"rdf"], UTTypeXML ];
	if ([panel runModal] != NSModalResponseOK || !panel.URL.path)
		return;
	NSData * data = [NSData dataWithContentsOfFile:panel.URL.path];
	if (!data)
		return;
	std::string rdfxml(static_cast<const char *>(data.bytes), data.length);
	PD_DocumentRDFMutationHandle mutation = getModel() ? getModel()->createMutation() : PD_DocumentRDFMutationHandle();
	if (!mutation)
		return;
	loadRDFXML(mutation, rdfxml);
	mutation->commit();
	showAllRDF();
}

void AP_CocoaDialog_RDFEditor::event_Export(void)
{
	NSSavePanel * panel = [NSSavePanel savePanel];
	panel.allowedContentTypes = @[ [UTType typeWithFilenameExtension:@"rdf"] ];
	panel.nameFieldStringValue = @"document.rdf";
	if ([panel runModal] != NSModalResponseOK || !panel.URL.path)
		return;
	if (!getModel())
		return;
	std::string rdfxml = toRDFXML(getModel());
	NSData * data = [NSData dataWithBytes:rdfxml.data() length:rdfxml.size()];
	[data writeToFile:panel.URL.path atomically:YES];
}
