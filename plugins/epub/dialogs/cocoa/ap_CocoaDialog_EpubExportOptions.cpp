/* AbiSource
 *
 * Copyright (C) 2011 Volodymyr Rudyj <vladimir.rudoy@gmail.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "ap_CocoaDialog_EpubExportOptions.h"

#include "ut_assert.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

@interface AP_CocoaEpubExportController : NSObject
{
	AP_CocoaDialog_EpubExportOptions * m_dialog;
	NSButton * m_epub2;
	NSButton * m_split;
	NSButton * m_math;
	BOOL m_syncing;
}
- (void)setDialog:(AP_CocoaDialog_EpubExportOptions *)dialog
	epub2:(NSButton *)epub2
	split:(NSButton *)split
	math:(NSButton *)math;
- (void)refresh;
- (IBAction)toggleEpub2:(id)sender;
- (IBAction)toggleSplit:(id)sender;
- (IBAction)toggleMath:(id)sender;
- (IBAction)saveSettings:(id)sender;
- (IBAction)restoreSettings:(id)sender;
- (IBAction)accept:(id)sender;
- (IBAction)cancel:(id)sender;
@end

@implementation AP_CocoaEpubExportController

- (void)setDialog:(AP_CocoaDialog_EpubExportOptions *)dialog
	epub2:(NSButton *)epub2
	split:(NSButton *)split
	math:(NSButton *)math
{
	m_dialog = dialog;
	m_epub2 = epub2;
	m_split = split;
	m_math = math;
}

- (void)refresh
{
	if (!m_dialog)
		return;
	m_syncing = YES;
	[m_epub2 setState:m_dialog->epub2() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_epub2 setEnabled:m_dialog->allowEpub2()];
	[m_split setState:m_dialog->splitDocument() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_split setEnabled:m_dialog->allowSplit()];
	[m_math setState:m_dialog->renderMath() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_math setEnabled:m_dialog->allowMath()];
	m_syncing = NO;
}

- (IBAction)toggleEpub2:(id)sender
{
	if (m_syncing || !m_dialog)
		return;
	m_dialog->toggle_Epub2([sender state] == NSControlStateValueOn);
	[self refresh];
}

- (IBAction)toggleSplit:(id)sender
{
	if (m_syncing || !m_dialog)
		return;
	m_dialog->toggle_SplitDocument([sender state] == NSControlStateValueOn);
	[self refresh];
}

- (IBAction)toggleMath:(id)sender
{
	if (m_syncing || !m_dialog)
		return;
	m_dialog->toggle_RenderMathMlToPng([sender state] == NSControlStateValueOn);
	[self refresh];
}

- (IBAction)saveSettings:(id)sender
{
	if (m_dialog)
		m_dialog->event_SaveSettings();
	[self refresh];
}

- (IBAction)restoreSettings:(id)sender
{
	if (m_dialog)
		m_dialog->event_RestoreSettings();
	[self refresh];
}

- (IBAction)accept:(id)sender
{
	if (m_dialog)
		m_dialog->event_OK();
	XAP_CocoaStopModal();
}

- (IBAction)cancel:(id)sender
{
	if (m_dialog)
		m_dialog->event_Cancel();
	XAP_CocoaStopModal();
}

@end

pt2Constructor ap_Dialog_EpubExportOptions_Constructor =
	AP_CocoaDialog_EpubExportOptions::static_constructor;

XAP_Dialog * AP_CocoaDialog_EpubExportOptions::static_constructor(
	XAP_DialogFactory * pDF, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_EpubExportOptions(pDF, id);
}

AP_CocoaDialog_EpubExportOptions::AP_CocoaDialog_EpubExportOptions(
	XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_EpubExportOptions(pDlgFactory, id)
{
}

AP_CocoaDialog_EpubExportOptions::~AP_CocoaDialog_EpubExportOptions(void)
{
}

void AP_CocoaDialog_EpubExportOptions::toggle_Epub2(bool on)
{
	set_Epub2(on);
}

void AP_CocoaDialog_EpubExportOptions::toggle_SplitDocument(bool on)
{
	set_SplitDocument(on);
}

void AP_CocoaDialog_EpubExportOptions::toggle_RenderMathMlToPng(bool on)
{
	set_RenderMathMlToPng(on);
}

void AP_CocoaDialog_EpubExportOptions::event_OK(void)
{
	m_bShouldSave = true;
}

void AP_CocoaDialog_EpubExportOptions::event_SaveSettings(void)
{
	saveDefaults();
}

void AP_CocoaDialog_EpubExportOptions::event_RestoreSettings(void)
{
	restoreDefaults();
}

void AP_CocoaDialog_EpubExportOptions::event_Cancel(void)
{
	m_bShouldSave = false;
}

void AP_CocoaDialog_EpubExportOptions::runModal(XAP_Frame * pFrame)
{
	UT_UNUSED(pFrame);
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();

	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 420, 210)
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:@"EPUB Export Options"];
	[window center];
	NSView * content = [window contentView];

	NSTextField * label = [NSTextField labelWithString:@"Select EPUB export options:"];
	[label setFrame:NSMakeRect(20, 168, 380, 20)];
	[content addSubview:label];

	AP_CocoaEpubExportController * controller = [[AP_CocoaEpubExportController alloc] init];
	NSButton * epub2 = [NSButton checkboxWithTitle:@"EPUB 2.0.1" target:controller action:@selector(toggleEpub2:)];
	NSButton * split = [NSButton checkboxWithTitle:@"Split document" target:controller action:@selector(toggleSplit:)];
	NSButton * math = [NSButton checkboxWithTitle:@"Use PNG instead of MathML" target:controller action:@selector(toggleMath:)];
	[epub2 setFrame:NSMakeRect(20, 136, 380, 22)];
	[split setFrame:NSMakeRect(20, 108, 380, 22)];
	[math setFrame:NSMakeRect(20, 80, 380, 22)];
	[content addSubview:epub2];
	[content addSubview:split];
	[content addSubview:math];
	[controller setDialog:this epub2:epub2 split:split math:math];
	[controller refresh];

	NSButton * save = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_HTMLOPT_ExpSave)
		target:controller action:@selector(saveSettings:)];
	NSButton * restore = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_HTMLOPT_ExpRestore)
		target:controller action:@selector(restoreSettings:)];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_Cancel)
		target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_OK)
		target:controller action:@selector(accept:)];
	[save setFrame:NSMakeRect(16, 16, 110, 28)];
	[restore setFrame:NSMakeRect(132, 16, 110, 28)];
	[cancel setFrame:NSMakeRect(248, 16, 76, 28)];
	[ok setFrame:NSMakeRect(330, 16, 74, 28)];
	[ok setKeyEquivalent:@"\r"];
	[content addSubview:save];
	[content addSubview:restore];
	[content addSubview:cancel];
	[content addSubview:ok];

	XAP_CocoaRunModal(window);
	[window orderOut:nil];
}
