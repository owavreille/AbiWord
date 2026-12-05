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
}
- (id)initWithContentRect:(NSRect)frame;
- (BOOL)canBecomeKeyWindow;
@end

@implementation XAP_CocoaToolbarWindow

- (id)initWithContentRect:(NSRect)windowFrame
{
	if (![super initWithContentRect:windowFrame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES])
		return nil;
	[self setBecomesKeyOnlyIfNeeded:YES];
	[self setHidesOnDeactivate:YES];
	/* The controller owns the panel. Releasing it on close would free it twice under ARC. */
	[self setReleasedWhenClosed:NO];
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
		s_pSharedToolbar = [[XAP_CocoaToolbarWindow_Controller alloc] initWithWindow:nil];
		xxx_UT_DEBUGMSG (("Toolbar is visible ? : %d\n", [[s_pSharedToolbar window] isVisible]));
	}
	return s_pSharedToolbar;
}


- (id)initWithWindow:(NSWindow *)window
{
	if (![super initWithWindow:window])
		return nil;
	m_windows = [[NSMutableArray alloc] initWithCapacity:4];
	m_SummaryID = @"";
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
	[self removeAllToolbars];
	[[NSNotificationCenter defaultCenter] removeObserver:self];
}

- (void)removeAllToolbars
{
	m_SummaryID = @"";
	m_bounds.size.height = 0;

	for (NSWindowController * controller in [m_windows copy])
	{
		NSWindow * toolbarWindow = [controller window];
		NSWindow * parent = [toolbarWindow parentWindow];
		if (parent)
			[parent removeChildWindow:toolbarWindow];
		[controller close];
	}
	[m_windows removeAllObjects];
}

- (void)autoResize
{
}

- (void)redisplayToolbars:(XAP_CocoaFrameController *)frame
{
	if (!m_lock)
		[self _showAllToolbars:frame];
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

	NSString * SummaryID = [wframe getToolbarSummaryID];
	bool bNewConfiguration = ![m_SummaryID isEqualToString:SummaryID];
	if (bNewConfiguration)
	{
		[self removeAllToolbars];
		m_SummaryID = SummaryID ? SummaryID : @"";
	}

	NSArray * toolbars = [wframe getToolbars];
	NSUInteger count = [toolbars count];
	NSWindow * docWindow = [wframe window];
	/* A toolbar attached to the document window draws over the page and the rulers. */
	if ([docWindow toolbar])
		[docWindow setToolbar:nil];

	if (!count)
	{
		m_showing = NO;
		return;
	}

	NSScreen * screen = [docWindow screen];
	if (!screen)
		screen = [NSScreen mainScreen];
	NSRect visible = [screen visibleFrame];
	NSRect docFrame = docWindow ? [docWindow frame] : visible;

	CGFloat totalH = 0;
	for (NSUInteger i = 0; i < count; i++)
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

	for (NSUInteger i = 0; i < count; i++)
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
	return static_cast<float>(m_bounds.size.height);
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

	for (NSWindowController * controller in m_windows)
		[[controller window] orderOut:self];
}

@end
