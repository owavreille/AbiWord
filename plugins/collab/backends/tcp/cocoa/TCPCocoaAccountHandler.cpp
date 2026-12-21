/* AbiCollab - Code to enable the modification of remote documents.
 * Copyright (C) 2007 by Marc Maurer <uwog@uwog.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "TCPCocoaAccountHandler.h"

#import <objc/runtime.h>

#include <cstdio>
#include "ut_assert.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

AccountHandlerConstructor TCPAccountHandlerConstructor = &TCPCocoaAccountHandler::static_constructor;

AccountHandler * TCPCocoaAccountHandler::static_constructor()
{
	return static_cast<AccountHandler *>(new TCPCocoaAccountHandler());
}

@interface AP_TCPCocoaBox : NSObject
{
	TCPCocoaAccountHandler * m_handler;
}
- (void)setHandler:(TCPCocoaAccountHandler *)handler;
- (IBAction)groupChanged:(id)sender;
@end

@implementation AP_TCPCocoaBox
- (void)setHandler:(TCPCocoaAccountHandler *)handler { m_handler = handler; }
- (IBAction)groupChanged:(id)sender
{
	if (m_handler)
		m_handler->eventGroupChanged();
}
@end

TCPCocoaAccountHandler::TCPCocoaAccountHandler()
	: TCPAccountHandler(),
	  m_box(nullptr),
	  m_server(nullptr),
	  m_client(nullptr),
	  m_address(nullptr),
	  m_port(nullptr),
	  m_allow(nullptr),
	  m_listen(nullptr),
	  m_startup(nullptr)
{
}

void TCPCocoaAccountHandler::embedDialogWidgets(void * pEmbeddingParent)
{
	UT_return_if_fail(pEmbeddingParent);
	NSView * parent = (__bridge NSView *)pEmbeddingParent;
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	AP_TCPCocoaBox * box = [[AP_TCPCocoaBox alloc] init];
	[box setHandler:this];
	NSView * form = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 420, 210)];
	NSButton * server = [NSButton radioButtonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Accept)
		target:box action:@selector(groupChanged:)];
	NSButton * client = [NSButton radioButtonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Connect)
		target:box action:@selector(groupChanged:)];
	[server setFrame:NSMakeRect(8, 180, 400, 22)];
	[client setFrame:NSMakeRect(8, 154, 400, 22)];
	NSTextField * addressLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Address)];
	NSTextField * address = [[NSTextField alloc] initWithFrame:NSMakeRect(110, 126, 290, 22)];
	NSTextField * portLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Port)];
	NSTextField * port = [[NSTextField alloc] initWithFrame:NSMakeRect(110, 98, 80, 22)];
	[addressLabel setFrame:NSMakeRect(28, 126, 76, 22)];
	[portLabel setFrame:NSMakeRect(28, 98, 76, 22)];
	NSButton * allow = [NSButton checkboxWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Grant)
		target:nil action:nullptr];
	NSButton * listen = [NSButton checkboxWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_ListenAll)
		target:nil action:nullptr];
	NSButton * startup = [NSButton checkboxWithTitle:xap_plain(strings, AP_STRING_ID_DLG_COLLAB_TCP_Startup)
		target:nil action:nullptr];
	[allow setFrame:NSMakeRect(8, 66, 400, 22)];
	[listen setFrame:NSMakeRect(8, 38, 400, 22)];
	[startup setFrame:NSMakeRect(8, 8, 400, 22)];
	for (NSView * view in @[server, client, addressLabel, address, portLabel, port, allow, listen, startup])
		[form addSubview:view];
	[parent addSubview:form];
	m_box = (__bridge void *)form;
	m_server = (__bridge void *)server;
	m_client = (__bridge void *)client;
	m_address = (__bridge void *)address;
	m_port = (__bridge void *)port;
	m_allow = (__bridge void *)allow;
	m_listen = (__bridge void *)listen;
	m_startup = (__bridge void *)startup;
	/* The controller must outlive the form. The form retains its buttons,
	 * and the buttons retain their target. */
	objc_setAssociatedObject(form, "handler", box, OBJC_ASSOCIATION_RETAIN);
}

void TCPCocoaAccountHandler::removeDialogWidgets(void * pEmbeddingParent)
{
	UT_UNUSED(pEmbeddingParent);
	NSView * form = (__bridge NSView *)m_box;
	[form removeFromSuperview];
	m_box = m_server = m_client = m_address = m_port = m_allow = m_listen = m_startup = nullptr;
}

void TCPCocoaAccountHandler::loadProperties()
{
	const bool serve = getProperty("server").empty();
	NSButton * server = (__bridge NSButton *)m_server;
	NSButton * client = (__bridge NSButton *)m_client;
	NSTextField * address = (__bridge NSTextField *)m_address;
	NSTextField * port = (__bridge NSTextField *)m_port;
	NSButton * allow = (__bridge NSButton *)m_allow;
	NSButton * listen = (__bridge NSButton *)m_listen;
	NSButton * startup = (__bridge NSButton *)m_startup;
	[server setState:serve ? NSControlStateValueOn : NSControlStateValueOff];
	[client setState:serve ? NSControlStateValueOff : NSControlStateValueOn];
	[address setStringValue:[NSString stringWithUTF8String:getProperty("server").c_str()]];
	int number = DEFAULT_TCP_PORT;
	if (hasProperty("port"))
		number = atoi(getProperty("port").c_str());
	if (number < 1)
		number = DEFAULT_TCP_PORT;
	char buffer[16];
	snprintf(buffer, sizeof buffer, "%d", number);
	[port setStringValue:[NSString stringWithUTF8String:buffer]];
	[allow setState:(hasProperty("allow-all") && getProperty("allow-all") == "true")
		? NSControlStateValueOn : NSControlStateValueOff];
	[listen setState:(hasProperty("listen-all") && getProperty("listen-all") == "true")
		? NSControlStateValueOn : NSControlStateValueOff];
	const bool autoconnect = hasProperty("autoconnect") ? getProperty("autoconnect") == "true" : false;
	[startup setState:autoconnect ? NSControlStateValueOn : NSControlStateValueOff];
	eventGroupChanged();
}

void TCPCocoaAccountHandler::storeProperties()
{
	NSButton * server = (__bridge NSButton *)m_server;
	NSTextField * address = (__bridge NSTextField *)m_address;
	NSTextField * port = (__bridge NSTextField *)m_port;
	NSButton * allow = (__bridge NSButton *)m_allow;
	NSButton * listen = (__bridge NSButton *)m_listen;
	NSButton * startup = (__bridge NSButton *)m_startup;
	const bool serve = [server state] == NSControlStateValueOn;
	NSString * host = serve ? @"" : [address stringValue];
	addProperty("server", host ? [host UTF8String] : "");
	NSString * portText = [port stringValue];
	addProperty("port", portText ? [portText UTF8String] : "");
	addProperty("allow-all", [allow state] == NSControlStateValueOn ? "true" : "false");
	addProperty("listen-all", [listen state] == NSControlStateValueOn ? "true" : "false");
	addProperty("autoconnect", [startup state] == NSControlStateValueOn ? "true" : "false");
}

void TCPCocoaAccountHandler::eventGroupChanged()
{
	NSButton * server = (__bridge NSButton *)m_server;
	NSTextField * address = (__bridge NSTextField *)m_address;
	[address setEnabled:[server state] != NSControlStateValueOn];
}
