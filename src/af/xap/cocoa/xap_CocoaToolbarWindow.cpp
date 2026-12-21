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

/* One toolbar row inside the document window's titlebar. The row spans the
 * window; the controls stay at their own width on the left.
 */
@interface XAP_CocoaToolbarShelf : NSView
{
	BOOL m_separator;
}
- (void)setDrawsSeparator:(BOOL)draws;
@end

@implementation XAP_CocoaToolbarShelf

- (BOOL)isOpaque
{
	return NO;
}

- (void)setDrawsSeparator:(BOOL)draws
{
	m_separator = draws;
	[self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirty
{
	UT_UNUSED(dirty);
	if (!m_separator)
		return;
	[[NSColor separatorColor] setFill];
	NSRect bounds = [self bounds];
	NSRectFill(NSMakeRect(NSMinX(bounds), NSMinY(bounds), NSWidth(bounds), 1.0));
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
	m_accessories = [[NSMutableArray alloc] initWithCapacity:4];
	m_SummaryID = @"";
	m_bounds.size.height = 0;
	m_host = nil;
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

- (void)_detachAccessories
{
	/* Pull the toolbar views out first. The shelf must not be the only owner. */
	for (NSTitlebarAccessoryViewController * accessory in m_accessories)
	{
		for (NSView * sub in [[[accessory view] subviews] copy])
		{
			if ([sub isKindOfClass:[NSScrollView class]])
			{
				NSView * doc = [(NSScrollView *)sub documentView];
				[(NSScrollView *)sub setDocumentView:nil];
				[doc removeFromSuperview];
			}
			[sub removeFromSuperview];
		}
	}
	NSWindow * host = m_host;
	if (host)
	{
		/* Setting the accessory array from a menu action throws and AppKit
		 * then drops the action. Remove by index instead.
		 */
		for (;;)
		{
			NSArray * current = [host titlebarAccessoryViewControllers];
			NSInteger found = NSNotFound;
			NSInteger n = (NSInteger)[current count];
			for (NSInteger i = 0; i < n; i++)
			{
				if ([m_accessories containsObject:[current objectAtIndex:i]])
				{
					found = i;
					break;
				}
			}
			if (found == NSNotFound)
				break;
			[host removeTitlebarAccessoryViewControllerAtIndex:found];
		}
	}
	[m_accessories removeAllObjects];
	m_host = nil;
}

- (void)removeAllToolbars
{
	m_SummaryID = @"";
	m_bounds.size.height = 0;
	[self _detachAccessories];
}

- (NSView *)_toolbarViewOnShelf:(NSView *)shelf
{
	for (NSView * sub in [shelf subviews])
	{
		if ([sub isKindOfClass:[NSScrollView class]])
			return [(NSScrollView *)sub documentView];
		return sub;
	}
	return nil;
}

- (void)_placeToolbarView:(NSView *)view onShelf:(NSView *)shelf width:(CGFloat)shelfWidth insetX:(CGFloat)insetX insetY:(CGFloat)insetY
{
	if (!view || !shelf)
		return;

	for (NSView * sub in [[shelf subviews] copy])
	{
		if ([sub isKindOfClass:[NSScrollView class]])
			[(NSScrollView *)sub setDocumentView:nil];
		[sub removeFromSuperview];
	}

	NSRect viewFrame = [view frame];
	CGFloat avail = shelfWidth - (insetX * 2.0);
	if (avail < 40.0)
		avail = 40.0;

	[view setAutoresizingMask:NSViewNotSizable];
	[view setAutoresizesSubviews:NO];

	if (NSWidth(viewFrame) > avail)
	{
		NSScrollView * scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(insetX, insetY, avail, NSHeight(viewFrame))];
		[scroll setBorderType:NSNoBorder];
		[scroll setDrawsBackground:NO];
		[scroll setHasHorizontalScroller:YES];
		[scroll setHasVerticalScroller:NO];
		[scroll setAutohidesScrollers:YES];
		[scroll setScrollerStyle:NSScrollerStyleOverlay];
		[scroll setHorizontalScrollElasticity:NSScrollElasticityAllowed];
		[view setFrame:NSMakeRect(0, 0, NSWidth(viewFrame), NSHeight(viewFrame))];
		[scroll setDocumentView:view];
		[shelf addSubview:scroll];
	}
	else
	{
		[view setFrame:NSMakeRect(insetX, insetY, NSWidth(viewFrame), NSHeight(viewFrame))];
		[shelf addSubview:view];
	}
}

- (void)_relayoutShelves:(NSWindow *)docWindow toolbars:(NSArray *)toolbars
{
	if (!docWindow || !toolbars)
		return;

	static const CGFloat kInsetX = 10.0;
	static const CGFloat kInsetY = 4.0;
	CGFloat shelfWidth = NSWidth([[docWindow contentView] bounds]);
	if (shelfWidth < 1.0)
		shelfWidth = NSWidth([docWindow frame]);

	NSUInteger count = [toolbars count];
	if ([m_accessories count] != count)
		return;

	for (NSUInteger i = 0; i < count; i++)
	{
		NSTitlebarAccessoryViewController * accessory = [m_accessories objectAtIndex:i];
		NSView * shelf = [accessory view];
		NSView * view = [toolbars objectAtIndex:i];
		NSRect shelfFrame = [shelf frame];
		shelfFrame.size.width = shelfWidth;
		[shelf setFrame:shelfFrame];
		[self _placeToolbarView:view onShelf:shelf width:shelfWidth insetX:kInsetX insetY:kInsetY];
	}
}

- (void)autoResize
{
}

- (void)redisplayToolbars:(XAP_CocoaFrameController *)frame
{
	if (!m_lock)
		[self _showAllToolbars:frame];
}

- (void)redisplayToolbarsIfActive:(XAP_CocoaFrameController *)frame
{
	if (!m_lock && frame && [frame frameImpl]
		&& (frame == m_current || (m_host && m_host == [frame window])))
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

	if (!wframe || ![wframe frameImpl])
	{
		[self removeAllToolbars];
		m_showing = NO;
		return;
	}

	NSString * SummaryID = [wframe getToolbarSummaryID];
	bool bNewConfiguration = ![m_SummaryID isEqualToString:SummaryID];

	NSArray * toolbars = [wframe getToolbars];
	NSUInteger count = [toolbars count];
	NSWindow * docWindow = [wframe window];
	/* NSToolbar draws over the page. The rows live in the titlebar instead. */
	if ([docWindow toolbar])
		[docWindow setToolbar:nil];
	[docWindow setTitlebarSeparatorStyle:NSTitlebarSeparatorStyleNone];

	if (!bNewConfiguration && m_host == docWindow && [m_accessories count] == count && count > 0)
	{
		BOOL sameViews = YES;
		for (NSUInteger i = 0; i < count; i++)
		{
			NSTitlebarAccessoryViewController * accessory = [m_accessories objectAtIndex:i];
			NSView * shown = [self _toolbarViewOnShelf:[accessory view]];
			if (shown != [toolbars objectAtIndex:i])
			{
				sameViews = NO;
				break;
			}
		}
		if (sameViews)
		{
			[self _relayoutShelves:docWindow toolbars:toolbars];
			m_showing = NO;
			return;
		}
	}

	[self _detachAccessories];
	m_SummaryID = SummaryID ? SummaryID : @"";

	if (!docWindow || !count)
	{
		m_bounds.size.height = 0;
		m_showing = NO;
		return;
	}

	static const CGFloat kInsetX = 10.0;
	static const CGFloat kInsetY = 4.0;
	CGFloat shelfWidth = NSWidth([[docWindow contentView] bounds]);
	if (shelfWidth < 1.0)
		shelfWidth = NSWidth([docWindow frame]);

	CGFloat totalH = 0;
	for (NSUInteger i = 0; i < count; i++)
	{
		NSView * view = [toolbars objectAtIndex:i];
		NSRect viewFrame = [view frame];
		const CGFloat rowH = NSHeight(viewFrame) + (kInsetY * 2.0);
		totalH += rowH;

		XAP_CocoaToolbarShelf * shelf = [[XAP_CocoaToolbarShelf alloc] initWithFrame:NSMakeRect(0, 0, shelfWidth, rowH)];
		[shelf setTranslatesAutoresizingMaskIntoConstraints:NO];
		[shelf setClipsToBounds:YES];
		[shelf setDrawsSeparator:YES];
		[[shelf heightAnchor] constraintEqualToConstant:rowH].active = YES;

		[self _placeToolbarView:view onShelf:shelf width:shelfWidth insetX:kInsetX insetY:kInsetY];

		NSTitlebarAccessoryViewController * accessory = [[NSTitlebarAccessoryViewController alloc] init];
		[accessory setLayoutAttribute:NSLayoutAttributeBottom];
		[accessory setFullScreenMinHeight:rowH];
		[accessory setView:shelf];
		[docWindow addTitlebarAccessoryViewController:accessory];
		[m_accessories addObject:accessory];
	}

	m_host = docWindow;
	m_bounds.size.height = totalH;
	m_showing = NO;
}

- (void)_anchorQueuedToolbars
{
	m_anchorQueued = NO;
	if (m_showing)
		return;
	XAP_CocoaFrameController * frame = m_current;
	if (!frame || ![frame frameImpl] || ![frame window] || ![[frame window] isVisible])
		return;
	[self _showAllToolbars:frame];
}

- (void)_anchorCurrentToolbars:(NSNotification *)notif
{
	if (m_showing || m_anchorQueued)
		return;
	XAP_CocoaFrameController * frame = m_current;
	NSWindow * doc = [frame window];
	if (!doc || [notif object] != doc)
		return;
	/* AppKit posts this from inside setFrame:, including while it restores
	 * the saved window frame. Repositioning the document there re-enters
	 * setFrame: and aborts.
	 */
	m_anchorQueued = YES;
	dispatch_async(dispatch_get_main_queue(), ^{
		[self _anchorQueuedToolbars];
	});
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
	[self _detachAccessories];
}

@end
