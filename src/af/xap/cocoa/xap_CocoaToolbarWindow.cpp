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
		return nil;
	m_SummaryID = @"";
	NSNotificationCenter * NC = [NSNotificationCenter defaultCenter];
	[NC addObserver:self selector:@selector(showToolbarNotification:) name:(XAP_CocoaFrameImpl::XAP_FrameNeedToolbar)    object:nil];
	[NC addObserver:self selector:@selector(hideToolbarNotification:) name:(XAP_CocoaFrameImpl::XAP_FrameReleaseToolbar) object:nil];
	return self;
}

- (void)dealloc
{
	[m_toolbar setDelegate:nil];
	[self removeAllToolbars];
	[[NSNotificationCenter defaultCenter] removeObserver:self];
}

- (void)_ensureToolbar
{
	if (m_toolbar)
		return;
	m_stack = [[NSStackView alloc] initWithFrame:NSZeroRect];
	[m_stack setOrientation:NSUserInterfaceLayoutOrientationVertical];
	[m_stack setAlignment:NSLayoutAttributeLeading];
	[m_stack setSpacing:0];
	[m_stack setDistribution:NSStackViewDistributionGravityAreas];
	[m_stack setContentHuggingPriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationVertical];
	[m_stack setContentCompressionResistancePriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationVertical];
	m_toolbar = [[NSToolbar alloc] initWithIdentifier:@"com.abisource.AbiWord.toolbars"];
	[m_toolbar setDelegate:self];
	[m_toolbar setAllowsUserCustomization:YES];
	[m_toolbar setDisplayMode:NSToolbarDisplayModeIconOnly];
	[m_toolbar setShowsBaselineSeparator:NO];
}

- (void)_installViews:(NSArray *)toolbars
{
	for (NSView * view in [[m_stack arrangedSubviews] copy])
	{
		[m_stack removeArrangedSubview:view];
		[view removeFromSuperview];
	}
	for (NSView * view in toolbars)
	{
		[view setAutoresizingMask:NSViewNotSizable];
		[view setContentHuggingPriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationVertical];
		[view setContentCompressionResistancePriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationVertical];
		[view invalidateIntrinsicContentSize];
		[m_stack addArrangedSubview:view];
	}
	NSSize fit = [m_stack fittingSize];
	if (fit.width < 1.0)
		fit.width = 1.0;
	if (fit.height < 1.0)
		fit.height = 1.0;
	[m_stack setFrame:NSMakeRect(0, 0, fit.width, fit.height)];
	[m_stack invalidateIntrinsicContentSize];
	if (m_item)
		[m_item setVisibilityPriority:NSToolbarItemVisibilityPriorityHigh];
}

- (void)removeAllToolbars
{
	m_SummaryID = @"";
	NSWindow * doc = m_current ? [m_current window] : nil;
	if (doc && m_toolbar && [doc toolbar] == m_toolbar)
		[doc setToolbar:nil];
	if (m_stack)
		[self _installViews:@[]];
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
		m_SummaryID = SummaryID ? SummaryID : @"";

	NSArray * toolbars = [wframe getToolbars];
	[self _ensureToolbar];
	[self _installViews:toolbars ? toolbars : @[]];

	NSWindow * docWindow = [wframe window];
	if (docWindow)
	{
		[docWindow setToolbarStyle:NSWindowToolbarStyleUnified];
		[docWindow setCollectionBehavior:([docWindow collectionBehavior] | NSWindowCollectionBehaviorFullScreenPrimary)];
		if ([docWindow toolbar] != m_toolbar)
			[docWindow setToolbar:m_toolbar];
		[m_toolbar setVisible:YES];
		[self _installViews:toolbars ? toolbars : @[]];
	}
	m_showing = NO;
}

- (void)_anchorCurrentToolbars:(NSNotification *)notif
{
	UT_UNUSED(notif);
}

- (float)height
{
	return 0;
}

- (NSToolbarItem *)toolbar:(NSToolbar *)toolbar itemForItemIdentifier:(NSString *)itemIdentifier willBeInsertedIntoToolbar:(BOOL)flag
{
	UT_UNUSED(toolbar);
	UT_UNUSED(flag);
	if (![itemIdentifier isEqualToString:@"com.abisource.AbiWord.toolbar-stack"])
		return nil;
	NSToolbarItem * item = [[NSToolbarItem alloc] initWithItemIdentifier:itemIdentifier];
	[item setLabel:@"Toolbars"];
	[item setPaletteLabel:@"Toolbars"];
	[item setView:m_stack];
	[item setVisibilityPriority:NSToolbarItemVisibilityPriorityHigh];
	m_item = item;
	return item;
}

- (NSArray<NSToolbarItemIdentifier> *)toolbarDefaultItemIdentifiers:(NSToolbar *)toolbar
{
	UT_UNUSED(toolbar);
	return @[ @"com.abisource.AbiWord.toolbar-stack" ];
}

- (NSArray<NSToolbarItemIdentifier> *)toolbarAllowedItemIdentifiers:(NSToolbar *)toolbar
{
	UT_UNUSED(toolbar);
	return @[ @"com.abisource.AbiWord.toolbar-stack", NSToolbarFlexibleSpaceItemIdentifier ];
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
	NSWindow * doc = [m_current window];
	if (doc && m_toolbar && [doc toolbar] == m_toolbar)
		[m_toolbar setVisible:NO];
	m_current = nil;
}

@end
