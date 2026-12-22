/* AbiSource Application Framework
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2001-2021 Hubert Figuière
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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>

#include "ut_types.h"
#include "ut_debugmsg.h"
#include "ut_assert.h"
#include "ut_files.h"
#include "ut_sleep.h"
#include "xap_ViewListener.h"
#include "xap_CocoaApp.h"
#include "xap_CocoaFrame.h"
#include "xap_CocoaTimer.h"
#include "ev_CocoaKeyboard.h"
#include "ev_CocoaMouse.h"
#include "ev_CocoaMenuBar.h"
#include "ev_CocoaMenuPopup.h"
#include "ev_CocoaToolbar.h"
#include "ev_EditMethod.h"
#include "xav_View.h"
#include "fv_View.h"
#include "xad_Document.h"
#include "gr_CocoaGraphics.h"
#include "gr_Painter.h"
#include "gr_CoreGraphicsUtils.h"
#include "xap_Dlg_Zoom.h"

static void cocoa_set_zoom_percent(XAP_Frame * frame, UT_uint32 next)
{
	if (next < XAP_DLG_ZOOM_MINIMUM_ZOOM)
		next = XAP_DLG_ZOOM_MINIMUM_ZOOM;
	if (next > XAP_DLG_ZOOM_MAXIMUM_ZOOM)
		next = XAP_DLG_ZOOM_MAXIMUM_ZOOM;
	if (next == frame->getZoomPercentage() && frame->getZoomType() == XAP_Frame::z_PERCENT)
		return;
	frame->setZoomType(XAP_Frame::z_PERCENT);
	frame->quickZoom(next);
}

@implementation XAP_CocoaNSView
- (id)initWith:(XAP_Frame *)frame andFrame:(NSRect)windowFrame andName:(NSString*)name
{
	UT_DEBUGMSG (("Cocoa: @XAP_CocoaNSView initWith:Frame\n"));
	UT_ASSERT (frame);
	if (![super initWithFrame:windowFrame]) {
		return nil;
	}
    m_name = name;
	m_pFrame = frame;
	m_pGR = nullptr;
	m_drawable = nullptr;
	m_layer = nullptr;
	m_layer_needs_resize = false;
	m_backingBitmap = nullptr;
	m_backingW = 0;
	m_backingH = 0;
	m_backingScale = 0.0;
	m_drawDepth = 0;
	m_resizeDepth = 0;
	_cursor = [NSCursor arrowCursor];
	if (frame) {
		[[NSNotificationCenter defaultCenter] addObserver:self
						selector:@selector(hasBeenResized:)
						name:NSViewFrameDidChangeNotification object:self];
	}
	return self;
}

- (void)dealloc
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	if (m_backingBitmap) {
		::CGContextRelease(m_backingBitmap);
		m_backingBitmap = nullptr;
	}
	if (m_layer) {
		::CGLayerRelease(m_layer);
	}
}

- (BOOL)acceptsFirstResponder
{
	return YES;
}

- (BOOL)becomeFirstResponder
{
	if (m_pFrame) {
		UT_ASSERT (m_pFrame);
		
		if (m_pFrame->getCurrentView()) {
			m_pFrame->getCurrentView()->focusChange(AV_FOCUS_HERE);
		}
		UT_DEBUGMSG(("became first responder!\n"));
		return YES;
	}
	UT_DEBUGMSG (("refused to become first responder, because gr_Graphics is not setup.\n"));
	return NO;
}

- (XAP_Frame *)xapFrame
{
	return m_pFrame;
}

- (void)detachFrame
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	m_pFrame = nullptr;
	m_pGR = nullptr;
	m_drawable = nullptr;
	_eventDelegate = nil;
}

- (void)setGraphics:(GR_CocoaGraphics *)gr
{
	m_pGR = gr;
}

@synthesize in_draw_rect = _in_draw_rect;
@synthesize drawable = m_drawable;
@synthesize drawingLayer = m_layer;

- (CGLayerRef)makeDrawingLayer
{
	if (m_layer_needs_resize) {
		CGLayerRelease(m_layer);
		m_layer = nil;
	}
	if (m_layer == nil) {
		NSGraphicsContext* context = nil;

		CGSize layerSize = self.bounds.size;
		if (layerSize.width >= 1 && layerSize.height >= 1) {
			CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
			CGContextRef bitmap = CGBitmapContextCreate(nullptr, (size_t)layerSize.width, (size_t)layerSize.height,
				8, 0, colorSpace, kCGImageAlphaPremultipliedLast);
			CGColorSpaceRelease(colorSpace);
			if (bitmap) {
				context = [NSGraphicsContext graphicsContextWithCGContext:bitmap flipped:[self isFlipped]];
				CGContextRelease(bitmap);
			}
		}
		if (!context && _in_draw_rect) {
			context = NSGraphicsContext.currentContext;
		}
		//UT_ASSERT(context);
		if (!context) {
			return nullptr;
		}
		m_layer = ::CGLayerCreateWithContext(context.CGContext, self.bounds.size, nullptr);
		m_layer_needs_resize = false;
	}
	return m_layer;
}

/// Draw the layer in the current context.
- (void)drawLayer
{
	if (m_layer) {
		NSGraphicsContext* gc = [NSGraphicsContext currentContext];
		if (gc) {
			CGContextRef context = gc.CGContext;
			GR_CGStateSave state(context);
			::CGContextScaleCTM(context, 1.0, -1.0);
			::CGContextTranslateCTM(context, 0, -self.bounds.size.height);
			::CGContextDrawLayerAtPoint(context, CGPointMake(0, 0), m_layer);
		}
		if (m_layer_needs_resize) {
			[self makeDrawingLayer];
		} else {
			CGContextRef context = ::CGLayerGetContext(m_layer);
			GR_CGStateSave state(context);
			CGColorRef white = ::CGColorGetConstantColor(kCGColorWhite);
			::CGContextSetFillColorWithColor(context, white);
			::CGContextFillRect(context, {{0.0, 0.0}, ::CGLayerGetSize(m_layer)});
		}
	}
}

- (void)_finishDrawRect
{
	if (m_drawDepth > 0)
		m_drawDepth--;
	_in_draw_rect = m_drawDepth > 0;
}

- (void)drawRect:(NSRect)aRect
{
	UT_UNUSED(aRect);
	m_drawDepth++;
	_in_draw_rect = true;
	/* The first paint often arrives before any resize notification.
	 * A zero window size makes the layout skip every page, so the
	 * view stays the window background. */
	NSRect bounds = self.bounds;
	if (m_pFrame) {
		AV_View * pView = m_pFrame->getCurrentView();
		if (pView && !pView->isLayoutFilling()
			&& pView->getWindowWidth() <= 0
			&& bounds.size.width >= 1.0 && bounds.size.height >= 1.0) {
			pView->setWindowSize((UT_sint32)rint(bounds.size.width),
					     (UT_sint32)rint(bounds.size.height));
		}
	}
	if (!m_pGR || bounds.size.width < 1.0 || bounds.size.height < 1.0) {
		[self _finishDrawRect];
		return;
	}

	/* CoreGraphics fills issued on the view's own context never reach
	 * the bitmap AppKit presents. Reuse a persistent bitmap we own,
	 * then hand that image to AppKit. */
	CGFloat scale = self.window ? self.window.backingScaleFactor : 1.0;
	if (scale < 1.0)
		scale = 1.0;
	size_t pw = (size_t)ceil(bounds.size.width * scale);
	size_t ph = (size_t)ceil(bounds.size.height * scale);
	if (!m_backingBitmap || m_backingW != pw || m_backingH != ph || m_backingScale != scale) {
		if (m_backingBitmap) {
			::CGContextRelease(m_backingBitmap);
			m_backingBitmap = nullptr;
		}
		CGColorSpaceRef cs = ::CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
		m_backingBitmap = ::CGBitmapContextCreate(nullptr, pw, ph, 8, 0, cs,
				kCGImageAlphaPremultipliedLast);
		::CGColorSpaceRelease(cs);
		if (!m_backingBitmap) {
			m_backingW = 0;
			m_backingH = 0;
			m_backingScale = 0.0;
			[self _finishDrawRect];
			return;
		}
		::CGContextScaleCTM(m_backingBitmap, scale, scale);
		m_backingW = pw;
		m_backingH = ph;
		m_backingScale = scale;
	}
	CGContextRef bitmap = m_backingBitmap;
	::CGContextSaveGState(bitmap);
	::CGContextSetRGBFillColor(bitmap, 1.0, 1.0, 1.0, 1.0);
	::CGContextFillRect(bitmap, CGRectMake(0, 0, bounds.size.width, bounds.size.height));

	NSGraphicsContext *saved = [NSGraphicsContext currentContext];
	NSGraphicsContext *offscreen = [NSGraphicsContext graphicsContextWithCGContext:bitmap flipped:NO];
	[NSGraphicsContext setCurrentContext:offscreen];

	/* The bitmap is the whole page. A clip left by the scrollbar's
	 * strip would leave the rest of that bitmap white.
	 * Word selection flushes while its painter is still active.
	 * beginPaint will not pick up this bitmap, so bind it explicitly.
	 */
	m_pGR->setClipRect(nullptr);
	CGContextRef suspendedPaint = nullptr;
	const bool reenteredPaint = m_pGR->getPaintCount() > 0;
	if (reenteredPaint)
		suspendedPaint = m_pGR->bindBitmapForReenteredPaint(bitmap);
	NSRect full = bounds;
	if (m_drawable)
		m_drawable->drawImmediate();
	else
		m_pGR->_callUpdateCallback(&full);
	if (reenteredPaint)
		m_pGR->unbindBitmapForReenteredPaint(suspendedPaint);

	[NSGraphicsContext setCurrentContext:saved];
	::CGContextRestoreGState(bitmap);

	CGImageRef page = ::CGBitmapContextCreateImage(bitmap);
	if (page) {
		NSImage *image = [[NSImage alloc] initWithCGImage:page size:bounds.size];
		::CGImageRelease(page);
		[image drawInRect:bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0];
	}
	[self _finishDrawRect];
}

/*!
	Cocoa overridden method.

	\return NO. Coordinates are still upside down, but we'll reverse
	the offscreen instead.
*/
- (BOOL)isFlipped
{
	return NO; //GR_CocoaGraphics::_isFlipped();
}

- (BOOL)isOpaque
{
	return YES;
}

/*
- (XAP_Frame *)_getOwnerFrame
{
	id controller = [[self window] delegate];
	if ([controller isKindOfClass:[XAP_CocoaFrameController class]])
	{
		XAP_Frame* frame = [(XAP_CocoaFrameController*)controller frameImpl]->getFrame();
		return frame;
	}
	NSLog (@"-[_getOwnerFrame] could find owner frame");
	return nullptr;
}
*/

- (void)resetCursorRects
{
	[self addCursorRect:[self visibleRect] cursor:_cursor];
	//[_cursor setOnMouseEntered:YES];
}

- (void)setCursor:(NSCursor*)cursor
{
	_cursor = cursor;
}

- (void)setEventDelegate:(NSObject <XAP_MouseEventDelegate>*)delegate
{
	_eventDelegate = delegate;
}

- (void)hasBeenResized:(NSNotification*)notif
{
	UT_UNUSED(notif);
	/* setYScrollRange changes this frame and posts the same notification.
	 * Whole-page zoom then measures the window again and never returns.
	 * One nested pass lets the scrollbars settle.
	 */
	if (m_resizeDepth > 1)
		return;
	m_resizeDepth++;
	if (m_pGR && m_pFrame) {
		AV_View* pView = m_pFrame->getCurrentView();
		NSRect rect = self.bounds;
		if (pView && !pView->isLayoutFilling()) {
			pView->setWindowSize((UT_sint32)rint(rect.size.width), (UT_sint32)rint(rect.size.height));
			m_pFrame->quickZoom(); // was update zoom
		}
	}
	if (m_layer) {
		m_layer_needs_resize = true;
	}
	m_resizeDepth--;
}



- (NSObject <XAP_MouseEventDelegate>*)eventDelegate
{
	return _eventDelegate;
}


- (void)mouseDown:(NSEvent *)theEvent
{
	NSTextInputContext * inputContext = [self inputContext];
	if (!inputContext)
		inputContext = [NSTextInputContext currentInputContext];
	if (inputContext)
		[inputContext discardMarkedText];
	[_eventDelegate mouseDown:theEvent from:self];
}
- (void)rightMouseDown:(NSEvent *)theEvent
{
	NSTextInputContext * inputContext = [self inputContext];
	if (!inputContext)
		inputContext = [NSTextInputContext currentInputContext];
	if (inputContext)
		[inputContext discardMarkedText];
	[_eventDelegate mouseDown:theEvent from:self];
}
- (void)otherMouseDown:(NSEvent *)theEvent
{
	NSTextInputContext * inputContext = [self inputContext];
	if (!inputContext)
		inputContext = [NSTextInputContext currentInputContext];
	if (inputContext)
		[inputContext discardMarkedText];
	[_eventDelegate mouseDown:theEvent from:self];
}

- (void)mouseDragged:(NSEvent *)theEvent
{
	[_eventDelegate mouseDragged:theEvent from:self];
}
- (void)rightMouseDragged:(NSEvent *)theEvent
{
	[_eventDelegate mouseDragged:theEvent from:self];
}
- (void)otherMouseDragged:(NSEvent *)theEvent
{
	[_eventDelegate mouseDragged:theEvent from:self];
}

- (void)mouseUp:(NSEvent *)theEvent
{
	[_eventDelegate mouseUp:theEvent from:self];
}
- (void)rightMouseUp:(NSEvent *)theEvent
{
	[_eventDelegate mouseUp:theEvent from:self];
}
- (void)otherMouseUp:(NSEvent *)theEvent
{
	[_eventDelegate mouseUp:theEvent from:self];
}

- (void)scrollWheel:(NSEvent *)theEvent
{
	if (!m_pFrame || !m_pGR)
		return;
	AV_View * pAV_View = m_pFrame->getCurrentView();
	if (!pAV_View)
		return;

	if (([theEvent modifierFlags] & NSEventModifierFlagCommand) != 0) {
		CGFloat deltaY = [theEvent scrollingDeltaY];
		if (![theEvent hasPreciseScrollingDeltas])
			deltaY *= 10.0;
		int step = static_cast<int>(deltaY >= 0 ? deltaY + 0.5 : deltaY - 0.5);
		if (step == 0)
			return;
		int next = static_cast<int>(m_pFrame->getZoomPercentage()) + step;
		if (next < 0)
			next = 0;
		cocoa_set_zoom_percent(m_pFrame, static_cast<UT_uint32>(next));
		return;
	}

	CGFloat deltaX = [theEvent scrollingDeltaX];
	CGFloat deltaY = [theEvent scrollingDeltaY];
	if (![theEvent hasPreciseScrollingDeltas]) {
		deltaX *= 30.0;
		deltaY *= 30.0;
	}

	auto scrollBy = [&](AV_ScrollCmd cmd, CGFloat points) {
		if (points < 0)
			points = -points;
		UT_sint32 device = static_cast<UT_sint32>(points + 0.5);
		if (device <= 0)
			return;
		UT_sint32 layout = m_pGR->tlu(device);
		if (layout > 0)
			pAV_View->cmdScroll(cmd, static_cast<UT_uint32>(layout));
	};

	if (deltaX > 0)
		scrollBy(AV_SCROLLCMD_LINELEFT, deltaX);
	else if (deltaX < 0)
		scrollBy(AV_SCROLLCMD_LINERIGHT, deltaX);

	if (deltaY > 0)
		scrollBy(AV_SCROLLCMD_LINEUP, deltaY);
	else if (deltaY < 0)
		scrollBy(AV_SCROLLCMD_LINEDOWN, deltaY);
}

- (void)magnifyWithEvent:(NSEvent *)theEvent
{
	if (!m_pFrame)
		return;
	double factor = 1.0 + [theEvent magnification];
	if (factor < 0.1)
		factor = 0.1;
	UT_uint32 next = static_cast<UT_uint32>(m_pFrame->getZoomPercentage() * factor + 0.5);
	cocoa_set_zoom_percent(m_pFrame, next);
}

- (void)smartMagnifyWithEvent:(NSEvent *)theEvent
{
	UT_UNUSED(theEvent);
	if (!m_pFrame)
		return;
	if (m_pFrame->getZoomType() == XAP_Frame::z_PAGEWIDTH) {
		m_pFrame->setZoomType(XAP_Frame::z_100);
		m_pFrame->quickZoom(100);
		return;
	}
	m_pFrame->setZoomType(XAP_Frame::z_PAGEWIDTH);
	m_pFrame->quickZoom();
}

@end
