/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#include <string>

#import <Cocoa/Cocoa.h>

#include "ut_assert.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"
#include "ap_CocoaDialog_InsertXMLID.h"

@interface AP_CocoaInsertXMLIDController : NSWindowController <NSWindowDelegate, NSTextFieldDelegate>
{
	AP_CocoaDialog_InsertXMLID * _dialog;
	NSTextField * _field;
	BOOL _answered;
}
- (instancetype)initWithDialog:(AP_CocoaDialog_InsertXMLID *)dialog;
@end

@implementation AP_CocoaInsertXMLIDController

- (instancetype)initWithDialog:(AP_CocoaDialog_InsertXMLID *)dialog
{
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 420, 148)
													styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
													  backing:NSBackingStoreBuffered
														defer:NO];
	self = [super initWithWindow:window];
	if (!self)
		return nil;
	_dialog = dialog;
	_answered = NO;
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	[window setTitle:LocalizedString(pSS, AP_STRING_ID_DLG_InsertXMLID_Title)];
	[window setDelegate:self];
	[window setReleasedWhenClosed:NO];

	NSView * content = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 420, 148)];
	content.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	NSTextField * label = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_InsertXMLID_Msg)];
	[label setFrame:NSMakeRect(16, 108, 388, 20)];
	_field = [[NSTextField alloc] initWithFrame:NSMakeRect(16, 76, 388, 24)];
	[_field setDelegate:self];
	NSButton * cancel = [NSButton buttonWithTitle:LocalizedString(pSS, XAP_STRING_ID_DLG_Cancel) target:self action:@selector(cancel:)];
	NSButton * remove = [NSButton buttonWithTitle:LocalizedString(pSS, XAP_STRING_ID_DLG_Delete) target:self action:@selector(remove:)];
	NSString * insertTitle = [LocalizedString(pSS, AP_STRING_ID_DLG_InsertButton) stringByReplacingOccurrencesOfString:@"&" withString:@""];
	NSButton * insert = [NSButton buttonWithTitle:insertTitle target:self action:@selector(insert:)];
	[cancel setFrame:NSMakeRect(16, 16, 110, 28)];
	[remove setFrame:NSMakeRect(136, 16, 110, 28)];
	[insert setFrame:NSMakeRect(294, 16, 110, 28)];
	[insert setKeyEquivalent:@"\r"];
	[content addSubview:label];
	[content addSubview:_field];
	[content addSubview:cancel];
	[content addSubview:remove];
	[content addSubview:insert];
	[window setContentView:content];
	return self;
}

- (std::string)value
{
	NSString * text = [_field stringValue];
	return text ? std::string(text.UTF8String) : std::string();
}

- (void)finish
{
	_answered = YES;
	XAP_CocoaStopModal();
}

- (void)insert:(id)sender
{
	UT_UNUSED(sender);
	_dialog->event_OK([self value]);
	[self finish];
}

- (void)remove:(id)sender
{
	UT_UNUSED(sender);
	_dialog->event_Delete([self value]);
	[self finish];
}

- (void)cancel:(id)sender
{
	UT_UNUSED(sender);
	_dialog->event_Cancel();
	[self finish];
}

- (void)windowWillClose:(NSNotification *)notification
{
	UT_UNUSED(notification);
	if (_answered)
		return;
	_dialog->event_Cancel();
	[self finish];
}

- (void)controlTextDidChange:(NSNotification *)notification
{
	NSTextField * field = notification.object;
	NSString * text = field.stringValue;
	NSMutableString * clean = [NSMutableString string];
	for (NSUInteger i = 0; i < text.length; i++) {
		unichar c = [text characterAtIndex:i];
		bool keep = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
		if (keep)
			[clean appendFormat:@"%C", c];
	}
	if (![clean isEqualToString:text])
		field.stringValue = clean;
}

@end

XAP_Dialog * AP_CocoaDialog_InsertXMLID::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_InsertXMLID(pFactory, id);
}

AP_CocoaDialog_InsertXMLID::AP_CocoaDialog_InsertXMLID(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_InsertXMLID(pDlgFactory, id)
{
}

AP_CocoaDialog_InsertXMLID::~AP_CocoaDialog_InsertXMLID(void)
{
}

void AP_CocoaDialog_InsertXMLID::event_OK(const std::string & value)
{
	if (value.empty())
		setAnswer(a_CANCEL);
	else {
		setAnswer(a_OK);
		setString(value);
	}
}

void AP_CocoaDialog_InsertXMLID::event_Delete(const std::string & value)
{
	setString(value);
	setAnswer(a_DELETE);
}

void AP_CocoaDialog_InsertXMLID::event_Cancel(void)
{
	setAnswer(a_CANCEL);
}

void AP_CocoaDialog_InsertXMLID::runModal(XAP_Frame * pFrame)
{
	UT_UNUSED(pFrame);
	setAnswer(a_CANCEL);
	AP_CocoaInsertXMLIDController * controller = [[AP_CocoaInsertXMLIDController alloc] initWithDialog:this];
	[controller.window center];
	XAP_CocoaRunModal(controller.window);
}
