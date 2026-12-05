/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource Program Utilities
 * Copyright (C) 2002-2004 Hubert Figuiere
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
 
#include "ut_debugmsg.h"

#include "ev_CocoaToolbar.h"

#include "xap_CocoaFrameImpl.h"
#include "xap_CocoaToolbarWindow.h"

static XAP_CocoaToolbarWindow_Controller * s_pSharedToolbar = nil;

@interface XAP_CocoaToolbarWindow : NSPanel
{
	// 
}
- (id)initWithContentRect:(NSRect)frame;
- (BOOL)canBecomeKeyWindow;
@end

@implementation XAP_CocoaToolbarWindow

- (id)initWithContentRect:(NSRect)windowFrame
{
	if (![super initWithContentRect:windowFrame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES])	{
		return nil;
	}
	[self setBecomesKeyOnlyIfNeeded:YES];
	[self setHidesOnDeactivate:YES];
	[self setReleasedWhenClosed:YES]; // ??
	[self setExcludedFromWindowsMenu:YES];
	[self setCanHide:YES];
	return self;
}

- (BOOL)canBecomeKeyWindow
{
	return YES;
}

@end

@implementation XAP_CocoaToolbarWindow_Controller

+ (XAP_CocoaToolbarWindow_Controller *)sharedToolbar
{
	if (!s_pSharedToolbar)
	{
		/* no toolbar created. create one and show it:
		 */
		s_pSharedToolbar = [[XAP_CocoaToolbarWindow_Controller alloc] initWithWindow:nil];

		// TODO!! [s_pSharedToolbar showWindow:s_pSharedToolbar];
		xxx_UT_DEBUGMSG (("Toolbar is visible ? : %d\n", [myWindow isVisible]));
	}
	return s_pSharedToolbar;
}


- (id)initWithWindow:(NSWindow *)window
{
	if (![super initWithWindow:window])
	{
		return nil;
	}
	m_windows = [[NSMutableArray alloc] initWithCapacity:4];
	if (!m_windows)
	{
		[self release];
		return nil;
	}
	m_SummaryID = @"";
	[m_SummaryID retain];

	m_bounds.size.height = 0;
	NSNotificationCenter * NC = [NSNotificationCenter defaultCenter];
	[NC addObserver:self selector:@selector(showToolbarNotification:) name:(XAP_CocoaFrameImpl::XAP_FrameNeedToolbar)    object:nil];
	[NC addObserver:self selector:@selector(hideToolbarNotification:) name:(XAP_CocoaFrameImpl::XAP_FrameReleaseToolbar) object:nil];
	[NC addObserver:self selector:@selector(_anchorCurrentToolbars:) name:NSWindowDidMoveNotification object:nil];
	[NC addObserver:self selector:@selector(_anchorCurrentToolbars:) name:NSWindowDidResizeNotification object:nil];
	return self;
}

- (void)dealloc
{
	if (m_windows)
	{
		[self removeAllToolbars];

		[m_windows release];
		m_windows = nullptr;
	}
	[m_SummaryID release];

	[[NSNotificationCenter defaultCenter] removeObserver:self];
	[super dealloc];
}

- (void)removeAllToolbars
{
	[m_SummaryID release];
	m_SummaryID = @"";
	[m_SummaryID retain];

	m_bounds.size.height = 0;

	unsigned count = [m_windows count];

	for (unsigned i = 0; i < count; i++)
	{
		NSWindowController * window = (NSWindowController *) [m_windows objectAtIndex:i];
		NSWindow * toolbarWindow = [window window];
		NSWindow * parent = [toolbarWindow parentWindow];
		if (parent)
			[parent removeChildWindow:toolbarWindow];

		[window close];
		[window release];
	}
	[m_windows removeAllObjects];
}

- (void)autoResize
{
	// ??
}

- (void)redisplayToolbars:(XAP_CocoaFrameController *)frame
{
	if (!m_lock)
	{
		[self _showAllToolbars:frame];
	}
}

- (void)_showAllToolbars:(XAP_CocoaFrameController *)wframe
{
	/* orderFront: and setFrame:display: post window notifications that call
	 * back into this method. A re-entrant pass would swap the same views again.
	 */
	if (m_showing)
		return;
	m_showing = YES;

	UT_ASSERT(wframe);
	if (!wframe)
	{
		[self removeAllToolbars];
		m_showing = NO;
		return;
	}

	bool bNewConfiguration = true;

	NSString * SummaryID = [wframe getToolbarSummaryID];
	if ([m_SummaryID isEqualToString:SummaryID])
		bNewConfiguration = false;
	if (bNewConfiguration)
	{
		[self removeAllToolbars];

		[m_SummaryID release];
		m_SummaryID = [SummaryID retain];
	}

	NSArray * toolbars = [wframe getToolbars];

	unsigned count = [toolbars count];
	if (!count)
	{
		m_showing = NO;
		return;
	}

	NSWindow * docWindow = [wframe window];
	NSScreen * screen = [docWindow screen];
	if (!screen)
		screen = [NSScreen mainScreen];
	NSRect visible = [screen visibleFrame];
	NSRect docFrame = docWindow ? [docWindow frame] : visible;

	CGFloat totalH = 0;
	for (unsigned i = 0; i < count; i++)
		totalH += NSHeight([[toolbars objectAtIndex:i] frame]);

	/* Keep the stacked bars on screen, directly above the document window. */
	CGFloat overflow = NSMaxY(docFrame) + totalH - NSMaxY(visible);
	if (docWindow && overflow > 0.5)
	{
		CGFloat newH = docFrame.size.height - overflow;
		if (newH < 240.0)
			newH = 240.0;
		docFrame.size.height = newH;
		if (NSMaxY(docFrame) + totalH > NSMaxY(visible))
			docFrame.origin.y = NSMaxY(visible) - totalH - docFrame.size.height;
		if (docFrame.origin.y < visible.origin.y)
			docFrame.origin.y = visible.origin.y;
		if (!NSEqualRects(docFrame, [docWindow frame]))
			[docWindow setFrame:docFrame display:YES];
		docFrame = [docWindow frame];
	}

	CGFloat y = NSMaxY(docFrame) + totalH;
	CGFloat maxW = 0;

	for (unsigned i = 0; i < count; i++)
	{
		NSView * view = [toolbars objectAtIndex:i];
		NSRect viewFrame = [view frame];
		y -= NSHeight(viewFrame);
		if (NSWidth(viewFrame) > maxW)
			maxW = NSWidth(viewFrame);

		NSRect windowFrame;
		windowFrame.size = viewFrame.size;
		windowFrame.origin.x = docFrame.origin.x;
		windowFrame.origin.y = y;
		if (NSMaxX(windowFrame) > NSMaxX(visible))
			windowFrame.origin.x = NSMaxX(visible) - NSWidth(windowFrame);
		if (windowFrame.origin.x < visible.origin.x)
			windowFrame.origin.x = visible.origin.x;

		NSWindow * window = nil;
		if (!bNewConfiguration && i < [m_windows count])
		{
			NSWindowController * controller = (NSWindowController *) [m_windows objectAtIndex:i];
			window = [controller window];
			NSView * contentView = [window contentView];
			NSArray * current = [contentView subviews];
			if (!([current count] == 1 && [current objectAtIndex:0] == view))
				[contentView setSubviews:[NSArray arrayWithObject:view]];
		}
		else if (bNewConfiguration)
		{
			window = [[XAP_CocoaToolbarWindow alloc] initWithContentRect:windowFrame];
			if (window)
			{
				NSWindowController * controller = [[NSWindowController alloc] initWithWindow:window];
				[m_windows addObject:controller];
				[window release];
			}
		}
		if (!window)
			continue;

		[window setContentSize:viewFrame.size];
		[window setContentMinSize:viewFrame.size];
		[window setContentMaxSize:viewFrame.size];
		[window setFrame:windowFrame display:YES];

		NSRect local = NSMakeRect(0, 0, NSWidth(viewFrame), NSHeight(viewFrame));
		[view setAutoresizingMask:NSViewNotSizable];
		[view setAutoresizesSubviews:NO];
		[view setFrame:local];
		if ([view superview] != [window contentView])
			[[window contentView] addSubview:view];

		if (docWindow && [window parentWindow] != docWindow)
		{
			if ([window parentWindow])
				[[window parentWindow] removeChildWindow:window];
			[docWindow addChildWindow:window ordered:NSWindowAbove];
		}
		[window orderFront:self];
	}

	m_bounds = NSMakeRect(docFrame.origin.x, NSMaxY(docFrame), maxW, totalH);
	m_showing = NO;
}

- (void)_anchorCurrentToolbars:(NSNotification *)notif
{
	if (!m_current || m_showing)
		return;
	if ([notif object] != [m_current window])
		return;
	[self _showAllToolbars:m_current];
}

- (float)height
{
	return m_bounds.size.height;
}

- (void)lock
{
	UT_ASSERT(m_lock == NO);
	m_lock = YES;
}

- (void)unlock
{
	UT_ASSERT(m_lock);
	m_lock = NO;
}

- (void)showToolbarNotification:(NSNotification*)notif
{
	UT_DEBUGMSG(("received showToolbarNotification:\n"));
	XAP_CocoaFrameController * frame = [notif object];
	
	if (frame == m_current)
	{
		UT_DEBUGMSG(("already shown\n"));
		return;
	}
	m_current = frame;

	[self _showAllToolbars:frame];
}

- (void)hideToolbarNotification:(NSNotification*)notif
{
	UT_DEBUGMSG(("received hideToolbarNotification:\n"));
	if (m_current != [notif object]) {
		NSLog(@"attempt to hide toolbar for a different frame.");
		return;
	}
	m_current = nil;

	unsigned count = [m_windows count];
	if (!count)
		return;

	for (unsigned i = 0; i < count; i++)
	{
		NSWindowController * controller = (NSWindowController *) [m_windows objectAtIndex:i];
		[[controller window] orderOut:self];
	}
}

@end
