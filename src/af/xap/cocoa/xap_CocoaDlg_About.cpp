/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2001-2002 Hubert Figuiere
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

#import <Cocoa/Cocoa.h>
#include <stdlib.h>
#include <string.h>
#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"

#include "xap_App.h"
#include "xap_Dialog_Id.h"
#include "xap_CocoaApp.h"
#include "xap_CocoaFrame.h"

#include "xap_Dialog_Id.h"
#include "xap_Dlg_About.h"
#include "xap_CocoaDialog_Utilities.h"
#include "xap_CocoaDlg_About.h"

#import "xap_Cocoa_ResourceIDs.h"

/* The same sidebar mark the Windows and GTK about boxes draw from memory. */
extern unsigned char g_pngSidebar[];
extern unsigned long g_pngSidebar_sizeof;


/*****************************************************************/


XAP_Dialog * XAP_CocoaDialog_About::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id dlgid)
{
	XAP_CocoaDialog_About * p = new XAP_CocoaDialog_About(pFactory,dlgid);
	return p;
}

XAP_CocoaDialog_About::XAP_CocoaDialog_About(XAP_DialogFactory * pDlgFactory,
											 XAP_Dialog_Id dlgid)
	: XAP_Dialog_About(pDlgFactory,dlgid)
{
}

XAP_CocoaDialog_About::~XAP_CocoaDialog_About(void)
{
}

/*****************************************************************/

void XAP_CocoaDialog_About::runModal(XAP_Frame * )
{
	m_dlg = [[XAP_CocoaDlg_AboutController alloc] initFromNib];
	[m_dlg setXAPOwner:this];
	NSWindow *win = [m_dlg window];		// force the window to be loaded.

	XAP_CocoaRunModal(win);

	[m_dlg discardXAP];
	[m_dlg close];
}

void XAP_CocoaDialog_About::event_OK(void)
{
	XAP_CocoaStopModal();
}

void XAP_CocoaDialog_About::event_URL(void)
{
	XAP_App::getApp()->openURL("https://github.com/owavreille/AbiWord");
}

/*****************************************************************/


@implementation XAP_CocoaDlg_AboutController

/* The nib's text view is 246 pt wide, its scroller sits on top of the
 * last glyphs, and the container does not track that width. Long GPL
 * lines are therefore clipped. Lay the column out from the fonts.
 */
- (void)abiLayoutLicense
{
	NSView * content = [[self window] contentView];
	if (!content || !m_licenseText)
		return;

	NSRect bounds = [content bounds];
	const CGFloat margin = 16.0;
	const CGFloat gap = 8.0;
	CGFloat columnX = NSMaxX([m_imageView frame]) + gap;
	CGFloat columnW = NSMaxX(bounds) - margin - columnX;
	if (columnW < 80.0)
		columnW = 80.0;

	NSFont * titleFont = [NSFont boldSystemFontOfSize:22.0];
	[m_appName setFont:titleFont];
	[m_appName setBezeled:NO];
	[m_appName setBordered:NO];
	[m_appName setDrawsBackground:NO];
	[m_appName setEditable:NO];
	[m_appName setSelectable:NO];
	[m_appName setAlignment:NSTextAlignmentCenter];
	CGFloat titleH = ceil([titleFont ascender] - [titleFont descender]) + 4.0;

	NSFont * versionFont = [NSFont systemFontOfSize:13.0];
	[m_versionLabel setFont:versionFont];
	[m_versionLabel setBezeled:NO];
	[m_versionLabel setBordered:NO];
	[m_versionLabel setDrawsBackground:NO];
	[m_versionLabel setEditable:NO];
	[m_versionLabel setSelectable:NO];
	[m_versionLabel setAlignment:NSTextAlignmentCenter];
	CGFloat versionH = ceil([versionFont ascender] - [versionFont descender]) + 4.0;

	NSScrollView * scroll = [m_licenseText enclosingScrollView];
	[scroll setHasHorizontalScroller:NO];
	[scroll setHasVerticalScroller:YES];
	[scroll setAutohidesScrollers:NO];
	[scroll setScrollerStyle:NSScrollerStyleLegacy];
	[scroll setBorderType:NSBezelBorder];
	[scroll setDrawsBackground:YES];
	[scroll setBackgroundColor:[NSColor textBackgroundColor]];

	[m_licenseText setUsesRuler:NO];
	[m_licenseText setRulerVisible:NO];
	[m_licenseText setEditable:NO];
	[m_licenseText setHorizontallyResizable:NO];
	[m_licenseText setVerticallyResizable:YES];
	[m_licenseText setAutoresizingMask:NSViewWidthSizable];
	[m_licenseText setTextContainerInset:NSMakeSize(6.0, 4.0)];
	[m_licenseText setBackgroundColor:[NSColor textBackgroundColor]];

	NSTextContainer * box = [m_licenseText textContainer];
	[box setWidthTracksTextView:NO];
	[box setHeightTracksTextView:NO];
	[box setLineFragmentPadding:2.0];
	CGFloat inner = columnW - 28.0;
	[m_licenseText setFrameSize:NSMakeSize(inner + 12.0, 2000.0)];
	[box setContainerSize:NSMakeSize(inner, CGFLOAT_MAX)];
	[m_licenseText setMinSize:NSMakeSize(inner, 0.0)];
	[m_licenseText setMaxSize:NSMakeSize(inner, CGFLOAT_MAX)];

	NSMutableParagraphStyle * style = [[NSMutableParagraphStyle alloc] init];
	[style setLineBreakMode:NSLineBreakByWordWrapping];
	NSDictionary * attrs = @{
		NSFontAttributeName: [NSFont systemFontOfSize:12.0],
		NSParagraphStyleAttributeName: style,
		NSForegroundColorAttributeName: [NSColor textColor]
	};
	NSString * body = [m_licenseText string] ?: @"";
	[[m_licenseText textStorage] setAttributedString:[[NSAttributedString alloc] initWithString:body attributes:attrs]];
	[[m_licenseText layoutManager] ensureLayoutForTextContainer:box];
	CGFloat textH = ceil(NSHeight([[m_licenseText layoutManager] usedRectForTextContainer:box])) + 16.0;
	if (textH < 120.0)
		textH = 120.0;

	const CGFloat buttonH = 32.0;
	CGFloat needed = margin + titleH + gap + versionH + gap + textH + gap + buttonH + margin;
	CGFloat height = MIN(MAX(needed, NSHeight(bounds)), 720.0);
	[[self window] setContentMinSize:NSMakeSize(NSWidth(bounds), height)];
	[[self window] setContentMaxSize:NSMakeSize(NSWidth(bounds), height)];
	[[self window] setContentSize:NSMakeSize(NSWidth(bounds), height)];
	bounds = [content bounds];

	CGFloat top = NSMaxY(bounds) - margin;
	[m_appName setFrame:NSMakeRect(columnX, top - titleH, columnW, titleH)];
	[m_versionLabel setFrame:NSMakeRect(columnX, NSMinY([m_appName frame]) - gap - versionH, columnW, versionH)];

	CGFloat buttonY = margin;
	CGFloat okW = 84.0;
	CGFloat webW = MAX(80.0, columnW - okW - gap);
	[m_webBtn setFrame:NSMakeRect(columnX, buttonY, webW, buttonH)];
	[m_okBtn setFrame:NSMakeRect(columnX + webW + gap, buttonY, okW, buttonH)];

	CGFloat textBottom = buttonY + buttonH + gap;
	CGFloat textTop = NSMinY([m_versionLabel frame]) - gap;
	[scroll setFrame:NSMakeRect(columnX, textBottom, columnW, MAX(40.0, textTop - textBottom))];
	[scroll tile];
	[box setWidthTracksTextView:YES];
	NSSize visible = [scroll contentSize];
	inner = visible.width - 12.0;
	if (inner < 40.0)
		inner = columnW - 28.0;
	[box setContainerSize:NSMakeSize(inner, CGFLOAT_MAX)];
	[m_licenseText setMinSize:NSMakeSize(inner, 0.0)];
	[m_licenseText setMaxSize:NSMakeSize(inner, CGFLOAT_MAX)];
	[m_licenseText setFrameSize:NSMakeSize(visible.width, MAX(visible.height, textH))];
	[[m_licenseText layoutManager] ensureLayoutForTextContainer:box];
	[m_licenseText scrollRangeToVisible:NSMakeRange(0, 0)];

	NSRect image = [m_imageView frame];
	image.origin.y = margin;
	image.size.height = NSHeight(bounds) - margin * 2.0;
	[m_imageView setFrame:image];
}

- (id)initFromNib
{
	return [super initWithWindowNibName:@"xap_CocoaDlg_About"];
}

-(void)discardXAP
{
	m_xap = nullptr;
}

- (void)setXAPOwner:(XAP_Dialog *)owner
{
	m_xap = dynamic_cast<XAP_CocoaDialog_About*>(owner);
}

- (void)windowDidLoad
{
	XAP_App * app = XAP_App::getApp();
	// we get all our strings from the application string set
	const XAP_StringSet * pSS = app->getStringSet();
	std::string s;
	pSS->getValueUTF8(XAP_STRING_ID_DLG_ABOUT_Title, s);
	[[self window] setTitle:[NSString stringWithFormat:[NSString stringWithUTF8String:s.c_str()], app->getApplicationName()]];	
	[m_okBtn setTitle:[NSString stringWithUTF8String:pSS->getValue(XAP_STRING_ID_DLG_OK)]];
	[m_appName setStringValue:[NSString stringWithUTF8String:app->getApplicationName()]];
	pSS->getValueUTF8(XAP_STRING_ID_DLG_ABOUT_Version, s);
	[m_versionLabel setStringValue:[NSString stringWithFormat:[NSString stringWithUTF8String:s.c_str()], XAP_App::s_szBuild_Version]];
	NSString * gpl = [NSString stringWithFormat:@XAP_ABOUT_GPL_LONG_LF, app->getApplicationName()];
	[m_licenseText setString:[NSString stringWithFormat:@"%s\n\n%@", XAP_ABOUT_COPYRIGHT, gpl]];
	[self abiLayoutLicense];

	NSData * png = [NSData dataWithBytes:g_pngSidebar length:(NSUInteger)g_pngSidebar_sizeof];
	NSImage * image = [[NSImage alloc] initWithData:png];
	if (!image)
		image = [NSImage imageNamed:XAP_COCOA_ABOUT_SIDEBAR_RESOURCE_NAME];
	[m_imageView setImage:image];
	[m_imageView setImageScaling:NSImageScaleProportionallyUpOrDown];
}

- (IBAction)okBtnAction:(id)sender
{
	UT_UNUSED(sender);
	m_xap->event_OK();
}

- (IBAction)webBtnAction:(id)sender
{
	UT_UNUSED(sender);
	m_xap->event_URL();
}

@end

