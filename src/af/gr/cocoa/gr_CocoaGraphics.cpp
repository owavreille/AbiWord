/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:nil; -*- */
/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>

#include "gr_CharWidths.h"
#include "gr_CocoaFont.h"
#include "gr_CocoaGraphics.h"
#include "gr_CocoaImage.h"
#include "gr_CoreGraphicsUtils.h"
#include "ut_endian.h"
#include "ut_sleep.h"
#include "xap_CocoaApp.h"
#include "xap_CocoaAppController.h"
#include "xap_CocoaFrame.h"

#include "ut_assert.h"
#include "ut_debugmsg.h"

UT_uint32 GR_CocoaCaretBlinkPhase(void)
{
	NSUserDefaults * defaults = [NSUserDefaults standardUserDefaults];
	id onValue = [defaults objectForKey:@"NSTextInsertionPointBlinkPeriodOn"];
	id offValue = [defaults objectForKey:@"NSTextInsertionPointBlinkPeriodOff"];
	NSInteger on = onValue ? [defaults integerForKey:@"NSTextInsertionPointBlinkPeriodOn"] : 0;
	NSInteger off = offValue ? [defaults integerForKey:@"NSTextInsertionPointBlinkPeriodOff"] : 0;
	/* No custom period on this Mac. 600 ms per phase was quicker than the
	 * insertion point in TextEdit. One second in each state matches a calm caret.
	 */
	if (on < 1)
		on = 1000;
	if (off < 1)
		off = 1000;
	return (UT_uint32)((on + off) / 2);
}
#include "ut_misc.h"
#include "ut_unicode.h"
#include "ut_std_vector.h"

#include "ut_OverstrikingChars.h"
#include "xap_EncodingManager.h"

#include <ApplicationServices/ApplicationServices.h>
#import <Cocoa/Cocoa.h>
#include <CoreServices/CoreServices.h>

#define DISABLE_VERBOSE 1

#if defined(DISABLE_VERBOSE) && DISABLE_VERBOSE
#undef UT_DEBUGMSG
#define UT_DEBUGMSG(x)
#endif

#define TDUX(x) (_tduXD(x))
// #define TDUX(x) (_tduX(x)+1.0)

void GR_CGContextIsNull(NSString* format, ...)
{
    va_list vl;
    va_start(vl, format);
    NSLogv(format, vl);
    va_end(vl);
}
#define _ASSERT_CG_CONTEXT                                                               \
    if (m_CGContext == nullptr) {                                                        \
        GR_CGContextIsNull(@"%s:%d: %s no CGContext", __FILE__, __LINE__, __FUNCTION__); \
    }

bool GR_CocoaGraphics::m_colorAndImageInited = false;

NSImage* GR_CocoaGraphics::m_imageBlue16x15 = nil;
NSImage* GR_CocoaGraphics::m_imageBlue11x16 = nil;
NSImage* GR_CocoaGraphics::m_imageGrey16x15 = nil;
NSImage* GR_CocoaGraphics::m_imageGrey11x16 = nil;

NSColor* GR_CocoaGraphics::m_colorBlue16x15 = nil;
NSColor* GR_CocoaGraphics::m_colorBlue11x16 = nil;
NSColor* GR_CocoaGraphics::m_colorGrey16x15 = nil;
NSColor* GR_CocoaGraphics::m_colorGrey11x16 = nil;

NSCursor* GR_CocoaGraphics::m_Cursor_E = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_N = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_NE = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_NW = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_S = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_SE = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_SW = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_W = nil;

NSCursor* GR_CocoaGraphics::m_Cursor_Wait = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_LeftArrow = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_RightArrow = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_Compass = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_Exchange = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_LeftRight = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_UpDown = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_Crosshair = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_HandPointer = nil;
NSCursor* GR_CocoaGraphics::m_Cursor_DownArrow = nil;

void GR_CocoaGraphics::_initColorAndImage(void)
{
    NSBundle* bundle = [NSBundle mainBundle];
    NSString* path = nil;
    NSImage* image = nil;

    if (m_colorAndImageInited) {
        return;
    }

    path = [bundle pathForResource:@"Blue16x15" ofType:@"png"];
    if (path) {
        m_imageBlue16x15 = [[NSImage alloc] initWithContentsOfFile:path];
        if (m_imageBlue16x15) {
            m_colorBlue16x15 = [NSColor colorWithPatternImage:m_imageBlue16x15];
        }
    }
    if (!m_colorBlue16x15) {
        m_colorBlue16x15 = NSColor.blueColor;
    }
    path = [bundle pathForResource:@"Blue11x16" ofType:@"png"];
    if (path) {
        m_imageBlue11x16 = [[NSImage alloc] initWithContentsOfFile:path];
        if (m_imageBlue11x16) {
            m_colorBlue11x16 = [NSColor colorWithPatternImage:m_imageBlue11x16];
        }
    }
    if (!m_colorBlue11x16) {
        m_colorBlue11x16 = NSColor.blueColor;
    }
    path = [bundle pathForResource:@"Grey16x15" ofType:@"png"];
    if (path) {
        m_imageGrey16x15 = [[NSImage alloc] initWithContentsOfFile:path];
        if (m_imageGrey16x15) {
            m_colorGrey16x15 = [NSColor colorWithPatternImage:m_imageGrey16x15];
        }
    }
    if (!m_colorGrey16x15) {
        m_colorGrey16x15 = NSColor.grayColor;
    }
    path = [bundle pathForResource:@"Grey11x16" ofType:@"png"];
    if (path) {
        m_imageGrey11x16 = [[NSImage alloc] initWithContentsOfFile:path];
        if (m_imageGrey11x16) {
            m_colorGrey11x16 = [NSColor colorWithPatternImage:m_imageGrey11x16];
        }
    }
    if (!m_colorGrey11x16) {
        m_colorGrey11x16 = NSColor.grayColor;
    }

    // Cursors
    path = [bundle pathForResource:@"Cursor_E" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_E = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_E) {
        m_Cursor_E = NSCursor.resizeLeftRightCursor;
    }
    path = [bundle pathForResource:@"Cursor_N" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_N = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 8)];
        }
    }
    if (!m_Cursor_N) {
        m_Cursor_N = NSCursor.resizeUpDownCursor;
    }
    path = [bundle pathForResource:@"Cursor_NE" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_NE = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 7)];
        }
    }
    if (!m_Cursor_NE) {
        m_Cursor_NE = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_NW" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_NW = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_NW) {
        m_Cursor_NW = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_S" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_S = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_S) {
        m_Cursor_S = NSCursor.resizeUpDownCursor;
    }
    path = [bundle pathForResource:@"Cursor_SE" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_SE = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 8)];
        }
    }
    if (!m_Cursor_SE) {
        m_Cursor_SE = [NSCursor arrowCursor];
    }
    path = [bundle pathForResource:@"Cursor_SW" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_SW = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 8)];
        }
    }
    if (!m_Cursor_SW) {
        m_Cursor_SW = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_W" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_W = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 7)];
        }
    }
    if (!m_Cursor_W) {
        m_Cursor_W = NSCursor.resizeLeftRightCursor;
    }

    path = [bundle pathForResource:@"Cursor_Wait" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_Wait = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 7)];
        }
    }
    if (!m_Cursor_Wait) {
        m_Cursor_Wait = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_LeftArrow" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_LeftArrow = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 8)];
        }
    }
    if (!m_Cursor_LeftArrow) {
        m_Cursor_LeftArrow = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_RightArrow" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_RightArrow = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 7)];
        }
    }
    if (!m_Cursor_RightArrow) {
        m_Cursor_RightArrow = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_Compass" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_Compass = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_Compass) {
        m_Cursor_Compass = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"Cursor_Exchange" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_Exchange = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_Exchange) {
        m_Cursor_Exchange = NSCursor.arrowCursor;
    }
    path = [bundle pathForResource:@"leftright_cursor" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_LeftRight = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 8)];
        }
    }
    if (!m_Cursor_LeftRight) {
        m_Cursor_LeftRight = NSCursor.resizeLeftRightCursor;
    }
    path = [bundle pathForResource:@"updown_cursor" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_UpDown = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(8, 8)];
        }
    }
    if (!m_Cursor_UpDown) {
        m_Cursor_UpDown = NSCursor.resizeUpDownCursor;
    }
    path = [bundle pathForResource:@"Cursor_Crosshair" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_Crosshair = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(7, 7)];
        }
    }
    if (!m_Cursor_Crosshair) {
        m_Cursor_Crosshair = NSCursor.crosshairCursor;
    }
    path = [bundle pathForResource:@"Cursor_HandPointer" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_HandPointer = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(6, 0)];
        }
    }
    if (!m_Cursor_HandPointer) {
        m_Cursor_HandPointer = NSCursor.pointingHandCursor;
    }
    path = [bundle pathForResource:@"Cursor_DownArrow" ofType:@"png"];
    if (path) {
        image = [[NSImage alloc] initWithContentsOfFile:path];
        if (image) {
            m_Cursor_DownArrow = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(6, 0)];
        }
    }
    if (!m_Cursor_DownArrow) {
        m_Cursor_DownArrow = NSCursor.arrowCursor;
    }

    m_colorAndImageInited = true;
}

GR_CocoaGraphics::GR_CocoaGraphics(XAP_CocoaNSView* view, bool ownView)
    : m_updateCallback(nullptr)
    , m_updateCBparam(nullptr)
    , m_view(view)
    , m_CGContext(nullptr)
    , m_cacheArray(10)
    , m_cacheRectArray(10)
    , m_currentColor(nil)
    , m_currentCGColor(nullptr)
    , m_bHasCurrentRGB(false)
    , m_lastFillCGColor(nullptr)
    , m_bHasLastFillRGB(false)
    , m_bAsciiGlyphsValid(false)
    , m_pFont(nullptr)
    , m_fontForGraphics(nil)
    , m_cachedFontZoom(0)
    , m_fontAttrs(nil)
    , m_fontAttrsNoLigatures(nil)
    , m_pFontGUI(nullptr)
    , m_fLineWidth(1.0)
    , m_joinStyle(JOIN_MITER)
    , m_capStyle(CAP_BUTT)
    , m_lineStyle(LINE_SOLID)
    , m_GrabCursor(GR_CURSOR_DEFAULT)
    , m_screenResolution(0)
    , m_bIsPrinting(false)
    , m_bIsDrawing(false)
    , m_ownView(ownView)
    , m_pdfContext(nullptr)
    , m_pdfSavedContext(nil)
    , m_pdfPageOpen(false)
    , m_pdfGStateSaved(false)
{
    /* The view member is strong: it stays alive for this object either way. */
    UT_UNUSED(m_ownView);
    _initColorAndImage();

    UT_ASSERT(m_view);
    if (![m_view isKindOfClass:[XAP_CocoaNSView class]]) {
        NSLog(@"attaching a non-XAP_CocoaNSView to a GR_CocoaGraphics");
    }

    [m_view setGraphics:this];
    init3dColors();

    /* Screen resolution stays fixed. PDF export replaces it with 72 dpi. */
    m_screenResolution = lrintf(_getScreenResolution());

    m_currentColor = [NSColor blackColor];
    m_currentCGColor = ::CGColorRetain(m_currentColor.CGColor);

    m_cs = GR_Graphics::GR_COLORSPACE_COLOR;
    m_cursor = GR_CURSOR_INVALID;
    setCursor(GR_CURSOR_DEFAULT);
}

void GR_CocoaGraphics::_clearCTLineCache()
{
    for (auto& kv : m_ctLineCache) {
        if (kv.second) {
            ::CFRelease(kv.second);
        }
    }
    m_ctLineCache.clear();
}

GR_CocoaGraphics::~GR_CocoaGraphics()
{
    _clearCTLineCache();
    if (m_currentCGColor) {
        ::CGColorRelease(m_currentCGColor);
        m_currentCGColor = nullptr;
    }
    if (m_lastFillCGColor) {
        ::CGColorRelease(m_lastFillCGColor);
        m_lastFillCGColor = nullptr;
    }

    DELETEP(m_pFontGUI);

    _destroyFonts();

    m_cacheArray.clear();
    UT_std_vector_sparsepurgeall(m_cacheRectArray);

    if (m_view)
        [m_view setGraphics:nullptr];
}

void GR_CocoaGraphics::fillNSRect(NSRect& aRect, NSColor* color)
{
    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    ::CGContextSetFillColorWithColor(m_CGContext, color.CGColor);
    ::CGContextFillRect(m_CGContext, aRect);
}

void GR_CocoaGraphics::_beginPaint(void)
{
    if (m_pdfContext) {
        if (m_pdfGStateSaved)
            ::CGContextRestoreGState(m_pdfContext);
        ::CGContextSaveGState(m_pdfContext);
        m_pdfGStateSaved = true;
        m_CGContext = m_pdfContext;
        _resetContext();
        _setClipRectImpl(nullptr);
        m_pdfSavedContext = [NSGraphicsContext currentContext];
        NSGraphicsContext* pdfContext = [NSGraphicsContext graphicsContextWithCGContext:m_pdfContext flipped:NO];
        [NSGraphicsContext setCurrentContext:pdfContext];
        return;
    }
    NSGraphicsContext* context = NSGraphicsContext.currentContext;
    m_CGContext = context.CGContext;
    if (!m_CGContext) {
        // no context, let's draw in the CGLayer
        m_CGContext = ::CGLayerGetContext(getCGLayer());
    }
    _ASSERT_CG_CONTEXT;

    if (m_CGContext) {
        ::CGContextSaveGState(m_CGContext);
        _resetContext();
        _setClipRectImpl(nullptr);
    }
}

void GR_CocoaGraphics::_endPaint(void)
{
    if (m_pdfContext) {
        [NSGraphicsContext setCurrentContext:m_pdfSavedContext];
        m_pdfSavedContext = nil;
    } else if (m_CGContext) {
        ::CGContextRestoreGState(m_CGContext);
    }
    m_CGContext = nullptr;
    /* Selecting text paints before AppKit has a context. Ask for a real
     * draw once that paint ends, or the view keeps the blank bitmap.
     */
    if (!m_pdfContext && m_view && !m_view.in_draw_rect)
        [m_view setNeedsDisplay:YES];
}

CGContextRef GR_CocoaGraphics::bindBitmapForReenteredPaint(CGContextRef bitmap)
{
    CGContextRef previous = m_CGContext;
    m_CGContext = bitmap;
    if (m_CGContext) {
        ::CGContextSaveGState(m_CGContext);
        _resetContext();
        _setClipRectImpl(nullptr);
    }
    return previous;
}

void GR_CocoaGraphics::unbindBitmapForReenteredPaint(CGContextRef previous)
{
    if (m_CGContext)
        ::CGContextRestoreGState(m_CGContext);
    m_CGContext = previous;
}

bool GR_CocoaGraphics::queryProperties(GR_Graphics::Properties gp) const
{
    switch (gp) {
    case DGP_SCREEN:
    case DGP_OPAQUEOVERLAY:
        return !isPrinting();
    case DGP_PAPER:
        return isPrinting();
    default:
        UT_ASSERT(0);
        return false;
    }
}

void GR_CocoaGraphics::setZoomPercentage(UT_uint32 iZoom)
{
    if (m_pFont == m_pFontGUI) {
        m_pFont = nullptr;
        m_fontForGraphics = nil;
        m_cachedFontZoom = 0;
        m_fontAttrs = nil;
        m_fontAttrsNoLigatures = nil;
    }
    DELETEP(m_pFontGUI);
    GR_Graphics::setZoomPercentage(iZoom); // chain up
    if (m_pFont && m_cachedFontZoom != iZoom) {
        setFont(m_pFont);
    }
}

void GR_CocoaGraphics::setLineProperties(double inWidth,
    JoinStyle inJoinStyle,
    CapStyle inCapStyle,
    LineStyle inLineStyle)
{
    m_fLineWidth = tduD(inWidth);
    m_joinStyle = inJoinStyle;
    m_capStyle = inCapStyle;
    m_lineStyle = inLineStyle;

    if (m_CGContext) {
        ::CGContextSetLineWidth(m_CGContext, m_fLineWidth);
        _setCapStyle(m_capStyle);
        _setJoinStyle(m_joinStyle);
        _setLineStyle(m_lineStyle);
    }
}

void GR_CocoaGraphics::_setCapStyle(CapStyle inCapStyle)
{
    _ASSERT_CG_CONTEXT;
    CGLineCap cap;

    switch (inCapStyle) {
    case CAP_BUTT:
        cap = kCGLineCapButt;
        break;
    case CAP_ROUND:
        cap = kCGLineCapRound;
        break;
    case CAP_PROJECTING:
        cap = kCGLineCapSquare;
        break;
    default:
        UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
        return;
    }
    ::CGContextSetLineCap(m_CGContext, cap);
}

void GR_CocoaGraphics::_setJoinStyle(JoinStyle inJoinStyle)
{
    _ASSERT_CG_CONTEXT;
    CGLineJoin join;

    switch (inJoinStyle) {
    case JOIN_MITER:
        join = kCGLineJoinMiter;
        break;
    case JOIN_ROUND:
        join = kCGLineJoinRound;
        break;
    case JOIN_BEVEL:
        join = kCGLineJoinBevel;
        break;
    default:
        UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
        return;
    }
    ::CGContextSetLineJoin(m_CGContext, join);
}

void GR_CocoaGraphics::_setLineStyle(LineStyle inLineStyle)
{
    _ASSERT_CG_CONTEXT;
    CGFloat lws = m_fLineWidth;

    switch (inLineStyle) {
    case LINE_SOLID:
        ::CGContextSetLineDash(m_CGContext, 0, nullptr, 0);
        break;
    case LINE_ON_OFF_DASH:
    {
        CGFloat dash_list[] = { 4. * lws, 5. * lws };
        ::CGContextSetLineDash(m_CGContext, 0, dash_list, 2);
    } break;
    case LINE_DOUBLE_DASH:
    {
        CGFloat dash_list[] = { 1. * lws, 3. * lws, 4. * lws, 2. * lws };
        ::CGContextSetLineDash(m_CGContext, 0, dash_list, 4);
    } break;
    case LINE_DOTTED:
    {
        CGFloat dash_list[] = { 1. * lws, 4. * lws };
        ::CGContextSetLineDash(m_CGContext, 0, dash_list, 2);
    } break;
    default:
        UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
    }
}

void GR_CocoaGraphics::_drawTextLine(CTLineRef ctLine,
    CGFloat x, CGFloat y)
{
    // NSLog(@"real draw char x=%lf, y=%lf", x, y);

    ::CGContextSetTextPosition(m_CGContext, x, y);
    ::CTLineDraw(ctLine, m_CGContext);
}

void GR_CocoaGraphics::_drawSpacedTextLine(CTLineRef ctLine,
    CGFloat x, CGFloat y, int length,
    int* charWidths)
{
    /* Each AbiWord width belongs to one character. A ligature, or a run
     * whose glyphs are not stored inline, must not index that array.
     */
    CFArrayRef glyphRuns = ctLine ? ::CTLineGetGlyphRuns(ctLine) : nullptr;
    const CFIndex runCount = glyphRuns ? ::CFArrayGetCount(glyphRuns) : 0;
    if (!charWidths || length <= 0 || !m_fontForGraphics || runCount == 0
        || ::CTLineGetGlyphCount(ctLine) != length) {
        _drawTextLine(ctLine, x, y);
        return;
    }

    int i = 0;
    for (CFIndex runIndex = 0; runIndex < runCount; ++runIndex) {
        CTRunRef currentRun = (CTRunRef)::CFArrayGetValueAtIndex(glyphRuns, runIndex);
        if (!currentRun)
            break;
        const CFIndex runGlyphCount = ::CTRunGetGlyphCount(currentRun);
        if (runGlyphCount <= 0)
            continue;
        if (i + static_cast<int>(runGlyphCount) > length)
            break;

        CFDictionaryRef runAttrs = ::CTRunGetAttributes(currentRun);
        CTFontRef runFont = runAttrs
            ? (CTFontRef)::CFDictionaryGetValue(runAttrs, kCTFontAttributeName)
            : nullptr;
        if (!runFont)
            runFont = (__bridge CTFontRef)m_fontForGraphics;

        const CGGlyph* glyphs = ::CTRunGetGlyphsPtr(currentRun);
        CGGlyph stackGlyphs[128];
        std::unique_ptr<CGGlyph[]> ownedGlyphs;
        if (!glyphs) {
            CGGlyph* dstGlyphs = stackGlyphs;
            if (runGlyphCount > 128) {
                ownedGlyphs.reset(new CGGlyph[runGlyphCount]);
                dstGlyphs = ownedGlyphs.get();
            }
            ::CTRunGetGlyphs(currentRun, CFRangeMake(0, runGlyphCount), dstGlyphs);
            glyphs = dstGlyphs;
        }

        CGPoint stackPoints[128];
        std::unique_ptr<CGPoint[]> ownedPoints;
        CGPoint* points = stackPoints;
        if (runGlyphCount > 128) {
            ownedPoints.reset(new CGPoint[runGlyphCount]);
            points = ownedPoints.get();
        }
        for (CFIndex inRun = 0; inRun < runGlyphCount; ++inRun) {
            points[inRun] = ::CGPointMake(x, y);
            x += TDUX(charWidths[i + static_cast<int>(inRun)]);
        }
        if (getFontScale() != 100) {
            const CGFloat s = static_cast<CGFloat>(getFontScale()) / 100.0;
            for (CFIndex inRun = 0; inRun < runGlyphCount; ++inRun) {
                GR_CGStateSave glyphState(m_CGContext);
                ::CGContextTranslateCTM(m_CGContext, points[inRun].x, 0);
                ::CGContextScaleCTM(m_CGContext, s, 1.0);
                ::CGContextTranslateCTM(m_CGContext, -points[inRun].x, 0);
                ::CTFontDrawGlyphs(runFont, glyphs + inRun, points + inRun, 1, m_CGContext);
            }
        } else {
            ::CTFontDrawGlyphs(runFont, glyphs, points, runGlyphCount, m_CGContext);
        }
        i += static_cast<int>(runGlyphCount);
    }
}

void GR_CocoaGraphics::drawChars(const UT_UCS4Char* pChars, int iCharOffset,
    int iLength, UT_sint32 xoffLU, UT_sint32 yoffLU,
    int* pCharWidths)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::drawChars()\n"));
    _ASSERT_CG_CONTEXT;

    CGFloat xoff = xoffLU; // layout Unit !

    const UT_UCS4Char* begin = pChars + iCharOffset;

    NSFont* font = m_fontForGraphics;
    if (!font || iLength <= 0)
        return;

    // Fast path for printable ASCII with explicit per-char widths: bypass
    // NSString / NSAttributedString / CTLineRef entirely and draw cached glyphs directly.
    if (pCharWidths && m_bAsciiGlyphsValid) {
        CGGlyph stackGlyphs[128];
        std::unique_ptr<CGGlyph[]> ownedGlyphs;
        CGGlyph* glyphs = stackGlyphs;
        if (iLength > 128) {
            ownedGlyphs.reset(new CGGlyph[iLength]);
            glyphs = ownedGlyphs.get();
        }
        bool allAsciiMapped = true;
        for (int k = 0; k < iLength; ++k) {
            const UT_UCS4Char ch = begin[k];
            if (ch < 0x20 || ch >= 0x7F) {
                allAsciiMapped = false;
                break;
            }
            const CGGlyph g = m_asciiGlyphs[ch];
            if (g == 0) {
                allAsciiMapped = false;
                break;
            }
            glyphs[k] = g;
        }
        if (allAsciiMapped) {
            GR_CGStateSave state(m_CGContext);
            ::CGContextSetShouldAntialias(m_CGContext, true);
            if (m_currentCGColor) {
                ::CGContextSetFillColorWithColor(m_CGContext, m_currentCGColor);
                ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
            }
            ::CGContextSetTextMatrix(m_CGContext, CGAffineTransformIdentity);
            const CGFloat viewHeight = m_view.bounds.size.height;
            ::CGContextTranslateCTM(m_CGContext, 0, viewHeight);
            ::CGContextScaleCTM(m_CGContext, 1.0, -1.0);
            const CGFloat y = viewHeight - (_tduYD(yoffLU) + [font ascender]);
            CGFloat x = TDUX(xoff);

            CGPoint stackPoints[128];
            std::unique_ptr<CGPoint[]> ownedPoints;
            CGPoint* points = stackPoints;
            if (iLength > 128) {
                ownedPoints.reset(new CGPoint[iLength]);
                points = ownedPoints.get();
            }
            const int* widths = pCharWidths + iCharOffset;
            for (int k = 0; k < iLength; ++k) {
                points[k] = ::CGPointMake(x, y);
                x += TDUX(widths[k]);
            }
            if (getFontScale() != 100) {
                const CGFloat s = static_cast<CGFloat>(getFontScale()) / 100.0;
                for (int k = 0; k < iLength; ++k) {
                    GR_CGStateSave glyphState(m_CGContext);
                    ::CGContextTranslateCTM(m_CGContext, points[k].x, 0);
                    ::CGContextScaleCTM(m_CGContext, s, 1.0);
                    ::CGContextTranslateCTM(m_CGContext, -points[k].x, 0);
                    ::CTFontDrawGlyphs((CTFontRef)font, glyphs + k, points + k, 1, m_CGContext);
                }
            } else {
                ::CTFontDrawGlyphs((CTFontRef)font, glyphs, points, iLength, m_CGContext);
            }
            return;
        }
    }

    /* Per-character widths assume one glyph per character. */
    const bool noLigatures = (pCharWidths != nullptr);
    NSDictionary* attributes = noLigatures ? m_fontAttrsNoLigatures : m_fontAttrs;
    CTLineRef ctLine = nullptr;
    bool ownedLine = true;

    if (iLength <= 256 && getFontKerning()) {
        const size_t byteLen = static_cast<size_t>(iLength) * sizeof(UT_UCS4Char);
        const void* fontPtr = (__bridge const void*)font;
        m_ctLineKeyScratch.resize(sizeof(fontPtr) + 1 + byteLen);
        memcpy(&m_ctLineKeyScratch[0], &fontPtr, sizeof(fontPtr));
        m_ctLineKeyScratch[sizeof(fontPtr)] = noLigatures ? 1 : 0;
        memcpy(&m_ctLineKeyScratch[sizeof(fontPtr) + 1], begin, byteLen);

        auto it = m_ctLineCache.find(m_ctLineKeyScratch);
        if (it != m_ctLineCache.end()) {
            ctLine = it->second;
            ownedLine = false;
        } else {
            NSString* string = [[NSString alloc]
                initWithBytes:(void*)begin
                       length:byteLen
                     encoding:NSUTF32LittleEndianStringEncoding];
            if (!string)
                return;
            NSMutableDictionary* drawAttrs = [attributes mutableCopy];
            if (!getFontKerning())
                drawAttrs[(__bridge NSString*)kCTKernAttributeName] = @0;
            NSAttributedString* attrString = [[NSAttributedString alloc]
                initWithString:string
                    attributes:drawAttrs];
            ctLine = ::CTLineCreateWithAttributedString((CFAttributedStringRef)attrString);
            if (!ctLine)
                return;
            if (m_ctLineCache.size() >= 256) {
                _clearCTLineCache();
            }
            m_ctLineCache.emplace(m_ctLineKeyScratch, ctLine);
            ownedLine = false;
        }
    } else {
        NSString* string = [[NSString alloc]
            initWithBytes:(void*)begin
                   length:(NSUInteger)iLength * sizeof(UT_UCS4Char)
                 encoding:NSUTF32LittleEndianStringEncoding];
        if (!string)
            return;
        NSMutableDictionary* drawAttrs = [attributes mutableCopy];
        if (!getFontKerning())
            drawAttrs[(__bridge NSString*)kCTKernAttributeName] = @0;
        NSAttributedString* attrString = [[NSAttributedString alloc]
            initWithString:string
                attributes:drawAttrs];
        ctLine = ::CTLineCreateWithAttributedString((CFAttributedStringRef)attrString);
        if (!ctLine)
            return;
    }

    GR_CGStateSave state(m_CGContext);
    ::CGContextSetShouldAntialias(m_CGContext, true);
    if (m_currentCGColor) {
        ::CGContextSetFillColorWithColor(m_CGContext, m_currentCGColor);
        ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
    }

    // This is needed to set the text transformation matrix to sensible
    // value
    ::CGContextSetTextMatrix(m_CGContext, CGAffineTransformIdentity);

    const CGFloat viewHeight = m_view.bounds.size.height;
    ::CGContextTranslateCTM(m_CGContext, 0, viewHeight);
    ::CGContextScaleCTM(m_CGContext, 1.0, -1.0);
    // The position is on the baseline, while yoffLU is the top of the bounding box.
    CGFloat y = viewHeight - (_tduYD(yoffLU) + [font ascender]);

    if (!pCharWidths) {
        /*
		  We don't have char widths because we don't care. Just draw the text.
		 */
        _drawTextLine(ctLine, TDUX(xoff), y);
    } else {
        _drawSpacedTextLine(ctLine, TDUX(xoff), y, iLength, pCharWidths + iCharOffset);
    }
    if (ownedLine) {
        ::CFRelease(ctLine);
    }
}

void GR_CocoaGraphics::setFont(const GR_Font* pFont)
{
    const GR_CocoaFont* pUFont = static_cast<const GR_CocoaFont*>(pFont);
    UT_ASSERT(pUFont);
    const UT_uint32 zoom = getZoomPercentage();
    if (m_pFont == pUFont && m_cachedFontZoom == zoom && m_fontForGraphics) {
        return;
    }
    if (m_cachedFontZoom != zoom) {
        _clearCTLineCache();
    }
    m_pFont = pUFont;
    m_cachedFontZoom = zoom;
    NSFont* font = pUFont->getNSFont();
    if (zoom == 100 || !font) {
        m_fontForGraphics = font;
    } else {
        m_fontForGraphics = [[NSFontManager sharedFontManager] convertFont:font
                                                                     toSize:[font pointSize] * (zoom / 100.)];
    }
    m_bAsciiGlyphsValid = false;
    if (m_fontForGraphics) {
        m_fontAttrs = @{
            NSFontAttributeName : m_fontForGraphics,
            (__bridge NSString*)kCTForegroundColorFromContextAttributeName : @YES
        };
        m_fontAttrsNoLigatures = @{
            NSFontAttributeName : m_fontForGraphics,
            (__bridge NSString*)kCTLigatureAttributeName : @0,
            (__bridge NSString*)kCTForegroundColorFromContextAttributeName : @YES
        };
        UniChar asciiChars[95];
        for (int i = 0; i < 95; ++i) {
            asciiChars[i] = static_cast<UniChar>(0x20 + i);
        }
        memset(m_asciiGlyphs, 0, sizeof(m_asciiGlyphs));
        ::CTFontGetGlyphsForCharacters((CTFontRef)m_fontForGraphics, asciiChars, m_asciiGlyphs + 0x20, 95);
        m_bAsciiGlyphsValid = true;
    } else {
        m_fontAttrs = nil;
        m_fontAttrsNoLigatures = nil;
    }
}

UT_uint32 GR_CocoaGraphics::getFontHeight(const GR_Font* fnt)
{
    if (!fnt)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(static_cast<const GR_CocoaFont*>(fnt)->getHeight())));
}

UT_uint32 GR_CocoaGraphics::getFontHeight()
{
    if (!m_pFont)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(m_pFont->getHeight())));
}

/*!
	Internal version to measure unremapped char
	
	\return width in Device Unit
 */
CGFloat GR_CocoaGraphics::_measureUnRemappedCharCached(const UT_UCS4Char c)
{
    CGFloat width;
    width = m_pFont->getCharWidthFromCache(c);
    width *= (m_pFont->getSize() / GR_CharWidthsCache::CACHE_FONT_SIZE);
    return width;
}

/*!
	Measure unremapped char
	
	\return width in Layout Unit
 */
UT_sint32 GR_CocoaGraphics::measureUnRemappedChar(const UT_UCS4Char c, UT_uint32* height)
{
    // measureString() could be defined in terms of measureUnRemappedChar()
    // but its not (for presumed performance reasons).  Also, a difference
    // is that measureString() uses remapping to get past zero-width
    // character cells.
    if (height != nullptr) {
        *height = 0;
    }
    if (c == 0x200B || c == 0xFEFF) { // 0-with spaces
        return 0;
    }

    if (!m_pFont)
        return 0;
    NSFont* font = m_pFont->getNSFont();
    if (!font)
        return 0;
    if (c < 256) {
        const double cached = m_pFont->getCachedLatin1Advance(c);
        if (cached >= 0.0) {
            UT_sint32 iWidth = static_cast<UT_sint32>(lrint(ftluD(cached)));
            if (getFontScale() != 100)
                iWidth = (iWidth * getFontScale()) / 100;
            return iWidth;
        }
        UniChar ch = static_cast<UniChar>(c);
        CGGlyph glyph = 0;
        double advance = 0.0;
        if (::CTFontGetGlyphsForCharacters((CTFontRef)font, &ch, &glyph, 1) && glyph != 0) {
            CGSize size;
            advance = ::CTFontGetAdvancesForGlyphs((CTFontRef)font, kCTFontOrientationDefault, &glyph, &size, 1);
        } else {
            advance = m_pFont->advanceOfCharacter(c);
        }
        if (advance >= 0.0) {
            m_pFont->setCachedLatin1Advance(c, advance);
        }
        {
            UT_sint32 iWidth = static_cast<UT_sint32>(lrint(ftluD(advance)));
            if (getFontScale() != 100)
                iWidth = (iWidth * getFontScale()) / 100;
            return iWidth;
        }
    }
    /* CTFont maps one UTF-16 unit. Above U+FFFF that is a surrogate, not the character. */
    if (c > 0xFFFF) {
        UT_sint32 iWidth = static_cast<UT_sint32>(lrint(ftluD(m_pFont->advanceOfCharacter(c))));
        if (getFontScale() != 100)
            iWidth = (iWidth * getFontScale()) / 100;
        return iWidth;
    }
    UT_UCS2Char units[2];
    const int count = UT_Unicode::UCS4_to_UTF16(c, units, false);
    if (count <= 0)
        return 0;
    UniChar chars[2];
    for (int i = 0; i < count; ++i)
        chars[i] = static_cast<UniChar>(units[i]);
    CGGlyph glyphs[2] = { 0, 0 };
    double advance = 0.0;
    if (::CTFontGetGlyphsForCharacters((CTFontRef)font, chars, glyphs, count) && glyphs[0] != 0) {
        CGSize size;
        advance = ::CTFontGetAdvancesForGlyphs((CTFontRef)font, kCTFontOrientationDefault, glyphs, &size, 1);
    } else {
        advance = m_pFont->advanceOfCharacter(c);
    }

    {
        UT_sint32 iWidth = static_cast<UT_sint32>(lrint(ftluD(advance)));
        if (getFontScale() != 100)
            iWidth = (iWidth * getFontScale()) / 100;
        return iWidth;
    }
}

void GR_CocoaGraphics::getCoverage(UT_NumberVector& coverage)
{
    coverage.clear();
    if (!m_pFont)
        return;
    m_pFont->getCoverage(coverage);
}

UT_uint32 GR_CocoaGraphics::_getResolution(void) const
{
    return m_screenResolution;
}

/*!
	Convert a UT_RGBColor to a NSColor
	\param clr the UT_RGBColor to convert
	\return an autoreleased NSColor

	Handle the transparency as well.
 */
NSColor* GR_CocoaGraphics::_utRGBColorToNSColor(const UT_RGBColor& clr)
{
    CGFloat r, g, b;
    r = (CGFloat)clr.m_red / 255.0f;
    g = (CGFloat)clr.m_grn / 255.0f;
    b = (CGFloat)clr.m_blu / 255.0f;
    UT_DEBUGMSG(("converting color r=%lf, g=%lf, b=%lf from %d, %d, %d\n", r, g, b, clr.m_red, clr.m_grn, clr.m_blu));
    NSColor* c = [NSColor colorWithSRGBRed:r green:g blue:b alpha:1.0 /*(clr.m_bIsTransparent ? 0.0 : 1.0)*/];
    return c;
}

void GR_CocoaGraphics::setColor(const UT_RGBColor& clr)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::setColor(const UT_RGBColor&): setting color %d, %d, %d\n", clr.m_red, clr.m_grn, clr.m_blu));
    if (m_bHasCurrentRGB && m_currentRGB == clr && m_currentCGColor) {
        if (m_CGContext) {
            ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
            ::CGContextSetFillColorWithColor(m_CGContext, m_currentCGColor);
        }
        return;
    }
    NSColor* c = _utRGBColorToNSColor(clr);
    _setColor(c);
    m_currentRGB = clr;
    m_bHasCurrentRGB = true;
}

void GR_CocoaGraphics::getColor(UT_RGBColor& clr)
{
    _utNSColorToRGBColor(m_currentColor, clr);
}

/* c will be copied */
void GR_CocoaGraphics::_setColor(NSColor* c)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::_setColor(NSColor*): setting NSColor\n"));
    m_bHasCurrentRGB = false;
    m_currentColor = c;
    if (m_currentCGColor) {
        ::CGColorRelease(m_currentCGColor);
        m_currentCGColor = nullptr;
    }
    if (m_currentColor) {
        m_currentCGColor = ::CGColorRetain(m_currentColor.CGColor);
    }

    if (m_CGContext && m_currentCGColor) {
        ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
        ::CGContextSetFillColorWithColor(m_CGContext, m_currentCGColor);
    }
}

GR_Font* GR_CocoaGraphics::getGUIFont(void)
{
    if (!m_pFontGUI) {
        // get the font resource
        UT_DEBUGMSG(("GR_CocoaGraphics::getGUIFont: getting default font\n"));
        // bury it in a new font handle
        m_pFontGUI = new GR_CocoaFont([NSFont labelFontOfSize:
                                                  ([NSFont labelFontSize] * 100.0 / getZoomPercentage())]); // Hardcoded GUI font size
        UT_ASSERT(m_pFontGUI);
    }

    return m_pFontGUI;
}

GR_Font* GR_CocoaGraphics::_findFont(const char* pszFontFamily,
    const char* pszFontStyle,
    const char* pszFontVariant,
    const char* pszFontWeight,
    const char* pszFontStretch,
    const char* pszFontSize,
    const char* pszLang)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::findFont(%s, %s, %s)\n", pszFontFamily, pszFontStyle, pszFontSize));

    UT_ASSERT(pszFontFamily);
    UT_ASSERT(pszFontStyle);
    UT_ASSERT(pszFontWeight);
    UT_ASSERT(pszFontSize);

    CGFloat size = ceil(UT_convertToPoints(pszFontSize));

    size = (size < 1.0) ? 1.0 : size;

    NSString* font_name = [NSString stringWithUTF8String:pszFontFamily];

    NSFontTraitMask s = 0;

    // this is kind of sloppy
    if (strcmp(pszFontStyle, "italic") == 0) {
        s |= NSItalicFontMask;
    }
    if (strcmp(pszFontWeight, "bold") == 0) {
        s |= NSBoldFontMask;
    }

    NSFont* nsfont = [[NSFontManager sharedFontManager] fontWithFamily:font_name traits:s weight:5 size:size];
    if (!nsfont) {
        /* Try direct PostScript / face name without forcing full system font enumeration. */
        nsfont = [NSFont fontWithName:font_name size:((CGFloat)size)];
    }

    if (!nsfont) {
        /* add a few hooks for a few predefined font names that MAY differ.
         * for example "Dingbats" is called "Zapf Dingbats" on MacOS X. 
         * Only fallback AFTER. WARNING: this is recursive call, watch out the
         * font family you pass.
         */
        if (g_ascii_strcasecmp(pszFontFamily, "Dingbats") == 0) {
            GR_Font* pGRFont = findFont("Zapf Dingbats", pszFontStyle, pszFontVariant, pszFontWeight, pszFontStretch, pszFontSize, pszLang);
            GR_CocoaFont* pFont = static_cast<GR_CocoaFont*>(pGRFont);
            nsfont = pFont->getNSFont();
        }
        if (!nsfont && g_ascii_strcasecmp(pszFontFamily, "Helvetic") == 0) {
            GR_Font* pGRFont = findFont("Helvetica", pszFontStyle, pszFontVariant, pszFontWeight, pszFontStretch, pszFontSize, pszLang);
            GR_CocoaFont* pFont = static_cast<GR_CocoaFont*>(pGRFont);
            nsfont = pFont->getNSFont();
        }
        if (!nsfont) // this is bad; the wrong font name ends up in the font popups - FIXME please!
        {
            NSLog(@"Unable to find font \"%s\".", pszFontFamily);

            NSString* fallbackFamily = @"Times";
            if (pszFontFamily) {
                NSString* lower = [[NSString stringWithUTF8String:pszFontFamily] lowercaseString];
                if ([lower containsString:@"mono"] || [lower containsString:@"courier"] ||
                    [lower containsString:@"consolas"] || [lower containsString:@"inconsolata"] ||
                    [lower containsString:@"menlo"]) {
                    fallbackFamily = @"Menlo";
                } else if ([lower containsString:@"sans"] || [lower containsString:@"calibri"] ||
                           [lower containsString:@"carlito"] || [lower containsString:@"arial"] ||
                           [lower containsString:@"helvetica"] || [lower containsString:@"segoe"] ||
                           [lower containsString:@"roboto"] || [lower containsString:@"ubuntu"] ||
                           [lower containsString:@"lato"] || [lower containsString:@"inter"] ||
                           [lower containsString:@"cantarell"] || [lower containsString:@"aptos"] ||
                           [lower containsString:@"candara"] || [lower containsString:@"corbel"] ||
                           [lower containsString:@"tahoma"] || [lower containsString:@"verdana"] ||
                           [lower containsString:@"trebuchet"]) {
                    fallbackFamily = @"Helvetica";
                }
            }
            nsfont = [[NSFontManager sharedFontManager] fontWithFamily:fallbackFamily traits:s weight:5 size:size];
        }
        if (!nsfont)
            nsfont = [NSFont userFontOfSize:size];
        if (!nsfont)
            nsfont = [NSFont systemFontOfSize:size];
    }

    /* bury the pointer to our Cocoa font in a GR_CocoaFont */
    return new GR_CocoaFont(nsfont);
}

// returns in LU
UT_uint32 GR_CocoaGraphics::getFontAscent(const GR_Font* fnt)
{
    if (!fnt)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(static_cast<const GR_CocoaFont*>(fnt)->getAscent())));
}

// returns in LU
UT_uint32 GR_CocoaGraphics::getFontAscent()
{
    if (!m_pFont)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(m_pFont->getAscent())));
}

// returns in LU
UT_uint32 GR_CocoaGraphics::getFontDescent(const GR_Font* fnt)
{
    if (!fnt)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(static_cast<const GR_CocoaFont*>(fnt)->getDescent())));
}

UT_uint32 GR_CocoaGraphics::getFontDescent()
{
    if (!m_pFont)
        return 0;
    return static_cast<UT_uint32>(lrint(ftluD(m_pFont->getDescent())));
}

void GR_CocoaGraphics::rawPolyAtOffset(NSPoint* point, int npoint, UT_sint32 offset_x, UT_sint32 offset_y, NSColor* color, bool bFill)
{
    UT_ASSERT(point && (npoint > 2) && color);
    if (!(point && (npoint > 2) && color)) {
        return;
    }

    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    ::CGContextBeginPath(m_CGContext);
    ::CGContextMoveToPoint(m_CGContext, TDUX(offset_x) + point[0].x, _tduY(offset_y) + point[0].y);

    for (int i = 1; i < npoint; i++) {
        ::CGContextAddLineToPoint(m_CGContext, TDUX(offset_x) + point[i].x, _tduY(offset_y) + point[i].y);
    }

    ::CGContextClosePath(m_CGContext);

    if (bFill) {
        ::CGContextSetFillColorWithColor(m_CGContext, color.CGColor);
        ::CGContextFillPath(m_CGContext);
    } else {
        ::CGContextSetStrokeColorWithColor(m_CGContext, color.CGColor);
        ::CGContextStrokePath(m_CGContext);
    }
}

void GR_CocoaGraphics::drawLine(UT_sint32 x1, UT_sint32 y1,
    UT_sint32 x2, UT_sint32 y2)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::drawLine(%d, %d, %d, %d) width=%lf\n", x1, y1, x2, y2, m_fLineWidth));
    _ASSERT_CG_CONTEXT;

    // if ((y1 == y2) && (x1 >= 500)) fprintf(stderr, "GR_CocoaGraphics::drawLine(%ld, %ld, %ld, %ld) width=%f\n", x1, y1, x2, y2, m_fLineWidth);
    GR_CGStateSave state(m_CGContext);
    ::CGContextBeginPath(m_CGContext);
    ::CGContextMoveToPoint(m_CGContext, TDUX(x1), _tduY(y1));
    ::CGContextAddLineToPoint(m_CGContext, TDUX(x2), _tduY(y2));
    if (m_currentCGColor) {
        ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
    }
    ::CGContextStrokePath(m_CGContext);
}

void GR_CocoaGraphics::setLineWidth(UT_sint32 iLineWidth)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::setLineWidth(%d) was %lf\n", iLineWidth, m_fLineWidth));
    m_fLineWidth = ceil(tduD(iLineWidth) - 0.75);
    m_fLineWidth = (m_fLineWidth > 0) ? m_fLineWidth : 1.0f;

    if (m_view.in_draw_rect) {
        _ASSERT_CG_CONTEXT;

        ::CGContextSetLineWidth(m_CGContext, m_fLineWidth);
        _setLineStyle(m_lineStyle);
    }
}

void GR_CocoaGraphics::polyLine(const UT_Point* pts, UT_uint32 nPoints)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::polyLine() width=%f\n", m_fLineWidth));
    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    ::CGContextBeginPath(m_CGContext);

    ::CGContextMoveToPoint(m_CGContext, TDUX(pts[0].x), _tduY(pts[0].y));
    for (UT_uint32 i = 1; i < nPoints; i++) {
        ::CGContextAddLineToPoint(m_CGContext, TDUX(pts[i].x), _tduY(pts[i].y));
    }
    ::CGContextStrokePath(m_CGContext);
}

void GR_CocoaGraphics::invertRect(const UT_Rect* pRect)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::invertRect()\n"));
    UT_ASSERT(pRect);
    if (!pRect)
        return;

    if (m_CGContext) {
        GR_CGStateSave state(m_CGContext);
        ::CGContextSetFillColorWithColor(m_CGContext, [NSColor selectedContentBackgroundColor].CGColor);
        ::CGContextFillRect(m_CGContext, ::CGRectMake(TDUX(pRect->left), _tduY(pRect->top), _tduR(pRect->width), _tduR(pRect->height)));
        return;
    }

    NSRect inverted = NSMakeRect(TDUX(pRect->left), _tduY(pRect->top), _tduR(pRect->width), _tduR(pRect->height));
    [[NSColor selectedContentBackgroundColor] set];
    [[NSBezierPath bezierPathWithRect:inverted] fill];
}

void GR_CocoaGraphics::queueDraw(const UT_Rect* pRect)
{
    if (!m_view)
        return;
    if (!pRect) {
        [m_view setNeedsDisplay:YES];
        return;
    }
    /* Layout Y grows downward. The view origin is at the bottom. */
    const CGFloat x = TDUX(pRect->left);
    const CGFloat yTop = _tduY(pRect->top);
    const CGFloat w = _tduR(pRect->width);
    const CGFloat h = _tduR(pRect->height);
    CGFloat y = yTop;
    if (![m_view isFlipped])
        y = m_view.bounds.size.height - (yTop + h);
    [m_view setNeedsDisplayInRect:CGRectMake(x, y, w, h)];
}

void GR_CocoaGraphics::setClipRect(const UT_Rect* pRect)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::setClipRect()\n"));
    if (pRect) {
        UT_Rect copy(*pRect);
        m_pRect = copy;
    } else {
        m_pRect.reset();
    }
}

/* ClipToRect drops the clip when the CTM has a negative Y scale, which
 * is the flipped page context. Convert the rectangle to device space first. */
static void s_clipRect(CGContextRef ctx, CGRect rect)
{
    if (!ctx || CGRectIsEmpty(rect))
        return;
    CGAffineTransform t = ::CGContextGetCTM(ctx);
    const CGFloat det = t.a * t.d - t.b * t.c;
    if (det == 0.0 || t.d >= 0.0) {
        ::CGContextClipToRect(ctx, rect);
        return;
    }
    CGPoint a = ::CGPointApplyAffineTransform(CGPointMake(CGRectGetMinX(rect), CGRectGetMinY(rect)), t);
    CGPoint b = ::CGPointApplyAffineTransform(CGPointMake(CGRectGetMaxX(rect), CGRectGetMaxY(rect)), t);
    CGRect dev = CGRectMake(fmin(a.x, b.x), fmin(a.y, b.y), fabs(a.x - b.x), fabs(a.y - b.y));
    ::CGContextConcatCTM(ctx, ::CGAffineTransformInvert(t));
    ::CGContextClipToRect(ctx, dev);
    ::CGContextConcatCTM(ctx, t);
}

void GR_CocoaGraphics::_setClipRectImpl(const UT_Rect*)
{
    _ASSERT_CG_CONTEXT;
    if (m_pRect) {
        UT_DEBUGMSG(("ClipRect set\n"));
        s_clipRect(m_CGContext,
            ::CGRectMake(TDUX(m_pRect->left), _tduY(m_pRect->top), _tduR(m_pRect->width), _tduR(m_pRect->height)));
    } else {
        UT_DEBUGMSG(("ClipRect reset!!\n"));
        s_clipRect(m_CGContext, m_view.bounds);
    }
}

void GR_CocoaGraphics::fillRect(const UT_RGBColor& clr, UT_sint32 x, UT_sint32 y,
    UT_sint32 w, UT_sint32 h)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::fillRect(UT_RGBColor&, %d, %d, %d, %d)\n", x, y, w, h));

    /* Same device origin as drawLine: scroll-adjusted _tduXD / _tduYD.
     */
    double _x1 = _tduXD(x);
    double _y1 = _tduYD(y);

    double x1 = floor(_x1);
    double y1 = floor(_y1);

    double _x2 = _tduXD(x + w);
    double _y2 = _tduYD(y + h);

    double x2 = ceil(_x2);
    double y2 = ceil(_y2);

    double dw = ceil(tduD(w));
    double dh = ceil(tduD(h));

    CGFloat f_x = x1;
    CGFloat f_y = y1;
    CGFloat f_w = dw;
    CGFloat f_h = dh;

    if (((_x1 - x1) > 0.75) || ((x2 - _x2) < 0.25) || ((_x1 - x1) > (x2 - _x2))) {
        f_x = x2 - dw;
    }
    if (((_y1 - y1) > 0.75) || ((y2 - _y2) < 0.25) || ((_y1 - y1) > (y2 - _y2))) {
        f_y = y2 - dh;
    }

    CGColorRef fillCGColor = nullptr;
    if (m_bHasCurrentRGB && m_currentRGB == clr && m_currentCGColor) {
        fillCGColor = m_currentCGColor;
    } else if (m_bHasLastFillRGB && m_lastFillRGB == clr && m_lastFillCGColor) {
        fillCGColor = m_lastFillCGColor;
    } else {
        NSColor* c = _utRGBColorToNSColor(clr);
        if (m_lastFillCGColor) {
            ::CGColorRelease(m_lastFillCGColor);
        }
        m_lastFillCGColor = ::CGColorRetain(c.CGColor);
        m_lastFillRGB = clr;
        m_bHasLastFillRGB = true;
        fillCGColor = m_lastFillCGColor;
    }

    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    ::CGContextSetFillColorWithColor(m_CGContext, fillCGColor);
    ::CGContextFillRect(m_CGContext, ::CGRectMake(f_x, f_y, f_w, f_h));
}

void GR_CocoaGraphics::fillRect(GR_Color3D c, UT_sint32 x, UT_sint32 y, UT_sint32 w, UT_sint32 h)
{
    UT_ASSERT(c < COUNT_3D_COLORS);
    UT_DEBUGMSG(("GR_CocoaGraphics::fillRect(GR_Color3D %d, %d, %d, %d, %d)\n", c, x, y, w, h));

    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    ::CGContextSetFillColorWithColor(m_CGContext, m_3dColors[c].CGColor);
    ::CGContextFillRect(m_CGContext, ::CGRectMake(TDUX(x), _tduY(y), _tduR(w), _tduR(h)));
}

void GR_CocoaGraphics::fillRect(GR_Color3D c, UT_Rect& r)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::fillRect(GR_Color3D, UT_Rect &)\n"));
    UT_ASSERT(c < COUNT_3D_COLORS);
    fillRect(c, r.left, r.top, r.width, r.height);
}

void GR_CocoaGraphics::scroll(UT_sint32 dx, UT_sint32 dy)
{
    if (!dx && !dy)
        return;

    /* The page is painted into a bitmap and copied whole. Shifting only
     * the uncovered strip leaves the rest of that bitmap where it was,
     * or fills it with white when the copy happens under a clip.
     */
    setPrevXOffset(getPrevXOffset() + dx);
    setPrevYOffset(getPrevYOffset() + dy);
    if (m_view)
        [m_view setNeedsDisplay:YES];
}

void GR_CocoaGraphics::scroll(UT_sint32 x_dest, UT_sint32 y_dest,
    UT_sint32 x_src, UT_sint32 y_src,
    UT_sint32 /*width*/, UT_sint32 /*height*/)
{
    scroll(x_src - x_dest, y_src - y_dest);
}

void GR_CocoaGraphics::clearArea(UT_sint32 x, UT_sint32 y,
    UT_sint32 width, UT_sint32 height)
{
    UT_DEBUGMSG(("ClearArea: %d %d %d %d\n", x, y, width, height));
    if (width > 0) {
        _ASSERT_CG_CONTEXT;
        GR_CGStateSave state(m_CGContext);
        ::CGContextSetFillColorWithColor(m_CGContext, ::CGColorGetConstantColor(kCGColorWhite));
        ::CGContextFillRect(m_CGContext, ::CGRectMake(TDUX(x), _tduY(y), _tduR(width), _tduR(height)));
    }
}

bool GR_CocoaGraphics::startPrint(void)
{
    UT_ASSERT(m_bIsPrinting);
    return true;
}

bool GR_CocoaGraphics::startPage(const char* /*szPageLabel*/, UT_uint32 /*pageNumber*/,
    bool /*bPortrait*/, UT_uint32 iWidth, UT_uint32 iHeight)
{
    if (m_pdfContext) {
        if (m_pdfGStateSaved) {
            ::CGContextRestoreGState(m_pdfContext);
            m_pdfGStateSaved = false;
        }
        if (m_pdfPageOpen) {
            ::CGPDFContextEndPage(m_pdfContext);
            m_pdfPageOpen = false;
        }
        CFDictionaryRef pageInfo = nullptr;
        if (iWidth > 0 && iHeight > 0) {
            const CGRect mediaBox = ::CGRectMake(0, 0, tduD(iWidth), tduD(iHeight));
            CFDataRef boxData = ::CFDataCreate(kCFAllocatorDefault,
                reinterpret_cast<const UInt8*>(&mediaBox), sizeof(mediaBox));
            if (boxData) {
                const void* keys[] = { kCGPDFContextMediaBox };
                const void* values[] = { boxData };
                pageInfo = ::CFDictionaryCreate(kCFAllocatorDefault, keys, values, 1,
                    &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
                ::CFRelease(boxData);
            }
        }
        ::CGPDFContextBeginPage(m_pdfContext, pageInfo);
        if (pageInfo)
            ::CFRelease(pageInfo);
        m_pdfPageOpen = true;
        m_CGContext = nullptr;
        return true;
    }
    UT_ASSERT(m_bIsPrinting);
    return true;
}

bool GR_CocoaGraphics::endPrint(void)
{
    if (m_pdfContext) {
        if (m_pdfGStateSaved) {
            ::CGContextRestoreGState(m_pdfContext);
            m_pdfGStateSaved = false;
        }
        if (m_pdfPageOpen) {
            ::CGPDFContextEndPage(m_pdfContext);
            m_pdfPageOpen = false;
        }
        m_CGContext = nullptr;
        return true;
    }
    UT_ASSERT(m_bIsPrinting);
    return true;
}

void GR_CocoaGraphics::setPdfContext(CGContextRef context)
{
    m_pdfContext = context;
    m_bIsPrinting = context != nullptr;
    if (context)
        m_screenResolution = 72;
}

void GR_CocoaGraphics::drawGlyph(UT_uint32 glyph_idx, UT_sint32 xoff, UT_sint32 yoff)
{
    const UT_UCS4Char ch = static_cast<UT_UCS4Char>(glyph_idx);
    drawChars(&ch, 0, 1, xoff, yoff, nullptr);
}

GR_CocoaGraphics* GR_CocoaGraphics::createOffscreen(UT_sint32 width, UT_sint32 height)
{
    if (NSApp == nil)
        [NSApplication sharedApplication];
    if (width < 1)
        width = 64;
    if (height < 1)
        height = 64;
    XAP_CocoaNSView* view = [[XAP_CocoaNSView alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
    if (!view)
        return nullptr;
    GR_CocoaGraphics* graphics = new GR_CocoaGraphics(view, true);
    return graphics;
}

GR_Image* GR_CocoaGraphics::createNewImage(const char* pszName, const UT_ConstByteBufPtr& pBB, const std::string& mimetype, UT_sint32 iDisplayWidth, UT_sint32 iDisplayHeight, GR_Image::GRType iType)
{
    GR_Image* pImg = nullptr;
    if (iType == GR_Image::GRT_Raster) {
        pImg = new GR_CocoaImage(pszName);
    } else {
        pImg = new GR_VectorImage(pszName);
    }

    pImg->convertFromBuffer(pBB, mimetype, _tduR(iDisplayWidth), _tduR(iDisplayHeight));
    return pImg;
}

static CGFloat s_cocoaBackingScale(XAP_CocoaNSView* view, bool printing)
{
    if (printing)
        return 1.0;
    CGFloat scale = 1.0;
    if (view && view.window)
        scale = view.window.backingScaleFactor;
    else if ([NSScreen mainScreen])
        scale = [NSScreen mainScreen].backingScaleFactor;
    return (scale < 1.0) ? 1.0 : scale;
}

static CGImageRef s_rasterizeNSImage(NSImage* image, NSRect srcRect, CGFloat destW, CGFloat destH, CGFloat scale)
{
    if (!image || destW < 1.0 || destH < 1.0)
        return nullptr;
    if (scale < 1.0)
        scale = 1.0;
    size_t pw = (size_t)ceil(destW * scale);
    size_t ph = (size_t)ceil(destH * scale);
    if (pw < 1)
        pw = 1;
    if (ph < 1)
        ph = 1;
    CGColorSpaceRef cs = ::CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef flat = ::CGBitmapContextCreate(nullptr, pw, ph, 8, 0, cs, kCGImageAlphaPremultipliedLast);
    ::CGColorSpaceRelease(cs);
    if (!flat)
        return nullptr;
    ::CGContextScaleCTM(flat, scale, scale);
    NSGraphicsContext *saved = [NSGraphicsContext currentContext];
    NSGraphicsContext *flatNS = [NSGraphicsContext graphicsContextWithCGContext:flat flipped:NO];
    [NSGraphicsContext setCurrentContext:flatNS];
    [image drawInRect:NSMakeRect(0, 0, destW, destH)
             fromRect:srcRect
            operation:NSCompositingOperationSourceOver
             fraction:1.0f];
    [NSGraphicsContext setCurrentContext:saved];
    CGImageRef cgImage = ::CGBitmapContextCreateImage(flat);
    ::CGContextRelease(flat);
    return cgImage;
}

void GR_CocoaGraphics::drawImage(GR_Image* pImg, UT_sint32 xDest, UT_sint32 yDest)
{
    UT_ASSERT(pImg);

    if (pImg->getType() != GR_Image::GRT_Raster) {
        pImg->render(this, (UT_sint32)rint(TDUX(xDest)), (UT_sint32)rint(_tduY(yDest)));
        return;
    }

    GR_CocoaImage* pCocoaImage = static_cast<GR_CocoaImage*>(pImg);

    NSImage* image = pCocoaImage->getNSImage();

    if (image == nil) {
        UT_DEBUGMSG(("Found no image data. This is probably SVG masquerading as a raster!\n"));
        return;
    }

    UT_sint32 iImageHeight = pCocoaImage->getDisplayHeight();
    NSSize size = [image size];

    _ASSERT_CG_CONTEXT;

    /* NSImage drawing follows the AppKit context, which does not track
     * the page's flipped CoreGraphics transform. Rasterize with alpha
     * preserved, then draw that bitmap in the flipped context. */
    CGFloat destX = TDUX(xDest);
    CGFloat destY = _tduY(yDest);
    CGFloat destW = pCocoaImage->getDisplayWidth();
    CGFloat destH = iImageHeight;
    if (destW < 1.0 || destH < 1.0)
        return;

    CGImageRef cgImage = nullptr;
    if (isPrinting() || m_pdfContext) {
        CGImageRef nativeImg = [image CGImageForProposedRect:nullptr context:nil hints:nil];
        if (nativeImg) {
            cgImage = ::CGImageRetain(nativeImg);
        } else {
            cgImage = s_rasterizeNSImage(image, NSMakeRect(0, 0, size.width, size.height), destW, destH, 4.0);
        }
        if (!cgImage)
            return;
    } else {
        const CGFloat scale = s_cocoaBackingScale(m_view, false);
        const UT_sint32 cacheW = static_cast<UT_sint32>(lrint(destW));
        const UT_sint32 cacheH = static_cast<UT_sint32>(lrint(destH));
        cgImage = pCocoaImage->copyCachedDrawImage(cacheW, cacheH, scale);
        if (!cgImage) {
            cgImage = s_rasterizeNSImage(image, NSMakeRect(0, 0, size.width, size.height), destW, destH, scale);
            if (!cgImage)
                return;
            pCocoaImage->storeCachedDrawImage(cgImage, cacheW, cacheH, scale);
        }
    }

    GR_CGStateSave state(m_CGContext);
    ::CGContextTranslateCTM(m_CGContext, destX, destY + destH);
    ::CGContextScaleCTM(m_CGContext, 1.0, -1.0);
    ::CGContextDrawImage(m_CGContext, CGRectMake(0, 0, destW, destH), cgImage);
    ::CGImageRelease(cgImage);
}

void GR_CocoaGraphics::drawImage(GR_Image* pImg, UT_sint32 xDest, UT_sint32 yDest, const GR_ImageTune& tune)
{
    if (!pImg || !tune.isAdjusted() || pImg->getType() != GR_Image::GRT_Raster) {
        drawImage(pImg, xDest, yDest);
        return;
    }

    GR_CocoaImage* pCocoaImage = static_cast<GR_CocoaImage*>(pImg);
    NSImage* image = pCocoaImage->getNSImage();
    if (image == nil) {
        return;
    }

    _ASSERT_CG_CONTEXT;

    CGFloat destX = TDUX(xDest);
    CGFloat destY = _tduY(yDest);
    CGFloat destW = pCocoaImage->getDisplayWidth();
    CGFloat destH = pCocoaImage->getDisplayHeight();
    if (destW < 1.0 || destH < 1.0)
        return;

    NSSize size = [image size];
    if (size.width <= 0.0 || size.height <= 0.0)
        return;

    CGFloat cropL = size.width * (CGFloat)tune.cropLeft / 100.0;
    CGFloat cropR = size.width * (CGFloat)tune.cropRight / 100.0;
    CGFloat cropT = size.height * (CGFloat)tune.cropTop / 100.0;
    CGFloat cropB = size.height * (CGFloat)tune.cropBottom / 100.0;
    if (cropL + cropR >= size.width)
        cropR = size.width - cropL - 1.0;
    if (cropT + cropB >= size.height)
        cropB = size.height - cropT - 1.0;
    CGFloat srcW = size.width - cropL - cropR;
    CGFloat srcH = size.height - cropT - cropB;
    if (srcW < 1.0 || srcH < 1.0)
        return;

    int rot = ((tune.rotate % 360) + 360) % 360;
    bool swapDims = (rot >= 45 && rot < 135) || (rot >= 225 && rot < 315);
    CGFloat drawW = swapDims ? destH : destW;
    CGFloat drawH = swapDims ? destW : destH;

    const CGFloat scale = (isPrinting() || m_pdfContext) ? 4.0 : s_cocoaBackingScale(m_view, false);
    size_t pw = (size_t)ceil(drawW * scale);
    size_t ph = (size_t)ceil(drawH * scale);
    if (pw < 1) pw = 1;
    if (ph < 1) ph = 1;

    CGColorSpaceRef cs = ::CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef flat = ::CGBitmapContextCreate(nullptr, pw, ph, 8, pw * 4, cs, kCGImageAlphaPremultipliedLast);
    ::CGColorSpaceRelease(cs);
    if (!flat)
        return;
    ::CGContextScaleCTM(flat, scale, scale);

    NSGraphicsContext *saved = [NSGraphicsContext currentContext];
    NSGraphicsContext *flatNS = [NSGraphicsContext graphicsContextWithCGContext:flat flipped:NO];
    [NSGraphicsContext setCurrentContext:flatNS];
    // AppKit fromRect uses non-flipped coordinates (origin at bottom-left).
    [image drawInRect:NSMakeRect(0, 0, drawW, drawH)
             fromRect:NSMakeRect(cropL, cropB, srcW, srcH)
            operation:NSCompositingOperationSourceOver
             fraction:1.0f];
    [NSGraphicsContext setCurrentContext:saved];

    if (tune.brightness != 0) {
        unsigned char* data = static_cast<unsigned char*>(::CGBitmapContextGetData(flat));
        if (data) {
            const int delta = tune.brightness * 255 / 100;
            const size_t stride = ::CGBitmapContextGetBytesPerRow(flat);
            for (size_t y = 0; y < ph; ++y) {
                unsigned char* row = data + y * stride;
                for (size_t x = 0; x < pw; ++x) {
                    unsigned char* px = row + x * 4;
                    int a = px[3];
                    if (a == 0)
                        continue;
                    for (int c = 0; c < 3; ++c) {
                        int v = (a < 255) ? (px[c] * 255 / a) : px[c];
                        v += delta;
                        if (v < 0) v = 0;
                        else if (v > 255) v = 255;
                        px[c] = static_cast<unsigned char>((a < 255) ? (v * a / 255) : v);
                    }
                }
            }
        }
    }

    CGImageRef cgImage = ::CGBitmapContextCreateImage(flat);
    ::CGContextRelease(flat);
    if (!cgImage)
        return;

    int opacity = tune.opacity;
    if (opacity < 0) opacity = 0;
    else if (opacity > 100) opacity = 100;

    GR_CGStateSave state(m_CGContext);
    s_clipRect(m_CGContext, CGRectMake(destX, destY, destW, destH));
    if (opacity < 100) {
        ::CGContextSetAlpha(m_CGContext, (CGFloat)opacity / 100.0);
    }
    ::CGContextTranslateCTM(m_CGContext, destX + destW * 0.5, destY + destH * 0.5);
    if (rot != 0) {
        ::CGContextRotateCTM(m_CGContext, (CGFloat)rot * (CGFloat)M_PI / 180.0);
    }
    ::CGContextScaleCTM(m_CGContext, tune.flipH ? -1.0 : 1.0, tune.flipV ? 1.0 : -1.0);
    ::CGContextDrawImage(m_CGContext, CGRectMake(-drawW * 0.5, -drawH * 0.5, drawW, drawH), cgImage);
    ::CGImageRelease(cgImage);
}

void GR_CocoaGraphics::flush(void)
{
    if (!m_view)
        return;
    /* displayIfNeeded does nothing unless the view is dirty. The caret
     * blink asks for a paint so it can stroke during drawRect.
     * A scroll is still clipped to the strip it uncovered. Presenting
     * that paint would copy white over the rest of the page.
     * A selection paint is already active here. Displaying immediately
     * would present a new bitmap while the page is drawn elsewhere.
     */
    [m_view setNeedsDisplay:YES];
    if (m_bIsDrawing || m_pRect || getPaintCount() > 0 || m_view.in_draw_rect)
        return;
    [m_view displayIfNeeded];
}

void GR_CocoaGraphics::setColorSpace(GR_Graphics::ColorSpace /* c */)
{
    // we only use ONE color space here now (GdkRGB's space)
    // and we don't let people change that on us.
    UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
}

GR_Graphics::ColorSpace GR_CocoaGraphics::getColorSpace(void) const
{
    return m_cs;
}

void GR_CocoaGraphics::setCursor(GR_Graphics::Cursor c)
{
    GR_Graphics::Cursor old_cursor = m_cursor;

    if (c == GR_CURSOR_GRAB && m_GrabCursor != GR_CURSOR_DEFAULT && m_GrabCursor != GR_CURSOR_GRAB)
        c = m_GrabCursor;
    m_cursor = c;

    if (m_cursor == old_cursor)
        return;

    bool bImplemented = true;

    switch (m_cursor) {
    case GR_CURSOR_DEFAULT:
        // NSLog(@"Cursor default");
        [m_view setCursor:NSCursor.arrowCursor];
        break;

    case GR_CURSOR_IBEAM:
        // NSLog(@"Cursor IBeam");
        [m_view setCursor:NSCursor.IBeamCursor];
        break;

    case GR_CURSOR_VLINE_DRAG:
        // NSLog(@"Cursor VLine Drag (unimplemented)");
        m_cursor = GR_CURSOR_LEFTRIGHT;
        // fall through...

    case GR_CURSOR_LEFTRIGHT:
        // NSLog(@"Cursor LeftRight");
        if (m_cursor != old_cursor) {
            [m_view setCursor:m_Cursor_LeftRight];
        }
        break;

    case GR_CURSOR_HLINE_DRAG:
        // NSLog(@"Cursor HLine Drag (unimplemented)");
        m_cursor = GR_CURSOR_UPDOWN;
        // fall through...

    case GR_CURSOR_UPDOWN:
        // NSLog(@"Cursor UpDown");
        if (m_cursor != old_cursor) {
            [m_view setCursor:m_Cursor_UpDown];
        }
        break;

    case GR_CURSOR_IMAGE:
        // NSLog(@"Cursor Image");
        [m_view setCursor:m_Cursor_Compass];
        break;

    case GR_CURSOR_IMAGESIZE_E:
        // NSLog(@"Cursor ImageSize [ E]");
        [m_view setCursor:m_Cursor_E];
        break;

    case GR_CURSOR_IMAGESIZE_N:
        // NSLog(@"Cursor ImageSize [N ]");
        [m_view setCursor:m_Cursor_N];
        break;

    case GR_CURSOR_IMAGESIZE_NE:
        // NSLog(@"Cursor ImageSize [NE]");
        [m_view setCursor:m_Cursor_NE];
        break;

    case GR_CURSOR_IMAGESIZE_NW:
        // NSLog(@"Cursor ImageSize [NW]");
        [m_view setCursor:m_Cursor_NW];
        break;

    case GR_CURSOR_IMAGESIZE_S:
        // NSLog(@"Cursor ImageSize [S ]");
        [m_view setCursor:m_Cursor_S];
        break;

    case GR_CURSOR_IMAGESIZE_SE:
        // NSLog(@"Cursor ImageSize [SE]");
        [m_view setCursor:m_Cursor_SE];
        break;

    case GR_CURSOR_IMAGESIZE_SW:
        // NSLog(@"Cursor ImageSize [SW]");
        [m_view setCursor:m_Cursor_SW];
        break;

    case GR_CURSOR_IMAGESIZE_W:
        // NSLog(@"Cursor ImageSize [ W]");
        [m_view setCursor:m_Cursor_W];
        break;

    case GR_CURSOR_WAIT:
        // NSLog(@"Cursor Wait");
        [m_view setCursor:m_Cursor_Wait];
        break;

    case GR_CURSOR_RIGHTARROW:
        // NSLog(@"Cursor RightArrow");
        [m_view setCursor:m_Cursor_RightArrow];
        break;

    case GR_CURSOR_LEFTARROW:
        // NSLog(@"Cursor LeftArrow");
        [m_view setCursor:m_Cursor_LeftArrow];
        break;

    case GR_CURSOR_EXCHANGE:
        // NSLog(@"Cursor Exchange");
        [m_view setCursor:m_Cursor_Exchange];
        break;

    case GR_CURSOR_CROSSHAIR:
        // NSLog(@"Cursor Crosshair");
        [m_view setCursor:m_Cursor_Crosshair];
        break;

    case GR_CURSOR_LINK:
        // NSLog(@"Cursor Link");
        [m_view setCursor:m_Cursor_HandPointer];
        break;

    case GR_CURSOR_DOWNARROW:
        // NSLog(@"Cursor DownArrow");
        [m_view setCursor:m_Cursor_DownArrow];
        break;

    case GR_CURSOR_GRAB:
        [m_view setCursor:NSCursor.openHandCursor];
        break;

    case GR_CURSOR_INVALID:
        [m_view setCursor:NSCursor.operationNotAllowedCursor];
        break;

    default:
        bImplemented = false;
        break;
    }
    if (!bImplemented) {
        m_cursor = GR_CURSOR_DEFAULT;
        if (m_cursor != old_cursor) {
            [m_view setCursor:NSCursor.arrowCursor];
        }
    }
    if (m_cursor != old_cursor) {
        [m_view.window invalidateCursorRectsForView:m_view];
    }
}

GR_Graphics::Cursor GR_CocoaGraphics::getCursor(void) const
{
    return m_cursor;
}

GR_CocoaPatternImpl::GR_CocoaPatternImpl(NSImage* img)
    : m_pattern([img copy])
{
}

GR_CocoaPatternImpl::~GR_CocoaPatternImpl()
{
}

UT_ColorPatImpl* GR_CocoaPatternImpl::clone() const
{
    return new GR_CocoaPatternImpl(m_pattern);
}

/*!
    Convert a NSColor to an UT_RGBColor
    \param c NSColor to convert
    \retval clr destination UT_RGBColor.

    Handle the transparency as well.
 */
void GR_CocoaGraphics::_utNSColorToRGBColor(NSColor* c, UT_RGBColor& clr)
{
    if (c.type == NSColorTypePattern) {
        NSImage* img = c.patternImage;
        UT_ASSERT(img);
        UT_DEBUGMSG(("NSColor pattern size is %f, %f\n", img.size.width, img.size.height));

        clr.setPattern(new GR_CocoaPatternImpl(img));
    } else {
        NSColor * rgb = [c colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
        CGFloat r = 0, g = 0, b = 0, a = 0;
        if (rgb)
            [rgb getRed:&r green:&g blue:&b alpha:&a];
        auto channel = [](CGFloat v) -> uint8_t {
            if (v < 0.0)
                v = 0.0;
            if (v > 1.0)
                v = 1.0;
            return static_cast<uint8_t>(v * 255.0f + 0.5f);
        };
        clr.m_red = channel(r);
        clr.m_grn = channel(g);
        clr.m_blu = channel(b);
        clr.m_bIsTransparent = false;
    }
}

void GR_CocoaGraphics::setColor3D(GR_Color3D c)
{
    UT_DEBUGMSG(("GR_CocoaGraphics::setColor3D(GR_Color3D %d)\n", c));
    UT_ASSERT(c < COUNT_3D_COLORS);
    _setColor(m_3dColors[c]);
}

bool GR_CocoaGraphics::getColor3D(GR_Color3D c, UT_RGBColor& /*colour*/)
{
    UT_UNUSED(c);
    UT_ASSERT(c < COUNT_3D_COLORS);
    return false;
}

void GR_CocoaGraphics::init3dColors()
{
    UT_DEBUGMSG(("init3dColors()\n"));
    m_3dColors[CLR3D_Foreground] = NSColor.labelColor;
    m_3dColors[CLR3D_Background] = NSColor.windowBackgroundColor;
    m_3dColors[CLR3D_BevelUp] = NSColor.controlBackgroundColor;
    m_3dColors[CLR3D_BevelDown] = NSColor.separatorColor;
    m_3dColors[CLR3D_Highlight] = NSColor.selectedContentBackgroundColor;
}

void GR_CocoaGraphics::polygon(const UT_RGBColor& clr, const UT_Point* pts, UT_uint32 nPoints)
{
    _ASSERT_CG_CONTEXT;

    GR_CGStateSave state(m_CGContext);
    NSColor* c = _utRGBColorToNSColor(clr);
    ::CGContextBeginPath(m_CGContext);
    for (UT_uint32 i = 0; i < nPoints; i++) {
        if (i == 0) {
            ::CGContextMoveToPoint(m_CGContext, TDUX(pts[i].x), _tduY(pts[i].y));
        } else {
            ::CGContextAddLineToPoint(m_CGContext, TDUX(pts[i].x), _tduY(pts[i].y));
        }
    }
    ::CGContextSetFillColorWithColor(m_CGContext, c.CGColor);
    ::CGContextFillPath(m_CGContext);
}

void GR_CocoaGraphics::_setUpdateCallback(gr_cocoa_graphics_update callback, void* param)
{
    m_updateCallback = callback;
    m_updateCBparam = param;
}

/*!
	Call the update Callback that has been set

	\param aRect: the rect that should be updated
	\return false if no callback. Otherwise returns what the callback returns.
 */
bool GR_CocoaGraphics::_callUpdateCallback(NSRect* aRect)
{
    if (m_updateCallback == nullptr) {
        return false;
    }
    m_bIsDrawing = true;
    bool ret = (*m_updateCallback)(aRect, this, m_updateCBparam);
    m_bIsDrawing = false;
    return ret;
}

bool GR_CocoaGraphics::_isFlipped()
{
    return true;
}

//////////////////////////////////////////////////////////////////
// This is a static method in the GR_Font base class implemented
// in platform code.
//////////////////////////////////////////////////////////////////

void GR_Font::s_getGenericFontProperties(const char* szFontName,
    FontFamilyEnum* pff,
    FontPitchEnum* pfp,
    bool* pbTrueType)
{
    if (pff)
        *pff = FF_Unknown;
    if (pfp)
        *pfp = FP_Variable;
    if (pbTrueType)
        *pbTrueType = true;
    if (!szFontName || !szFontName[0])
        return;

    if (g_ascii_strcasecmp(szFontName, "serif") == 0) {
        if (pff)
            *pff = FF_Roman;
        return;
    }
    if (g_ascii_strcasecmp(szFontName, "sans-serif") == 0) {
        if (pff)
            *pff = FF_Swiss;
        return;
    }
    if (g_ascii_strcasecmp(szFontName, "monospace") == 0) {
        if (pff)
            *pff = FF_Modern;
        if (pfp)
            *pfp = FP_Fixed;
        return;
    }
    if (g_ascii_strcasecmp(szFontName, "cursive") == 0) {
        if (pff)
            *pff = FF_Script;
        return;
    }
    if (g_ascii_strcasecmp(szFontName, "fantasy") == 0) {
        if (pff)
            *pff = FF_Decorative;
        return;
    }

    NSString* name = [NSString stringWithUTF8String:szFontName];
    if (!name)
        return;
    NSFontManager* manager = [NSFontManager sharedFontManager];
    NSFont* nsfont = [manager fontWithFamily:name traits:0 weight:5 size:(CGFloat)12.0];
    if (!nsfont)
        nsfont = [NSFont fontWithName:name size:(CGFloat)12.0];
    if (!nsfont)
        return;

    const NSFontTraitMask traits = [manager traitsOfFont:nsfont];
    if (pfp)
        *pfp = (traits & NSFixedPitchFontMask) ? FP_Fixed : FP_Variable;
    if (!pff)
        return;

    /* The class constants are signed. The trait mask is unsigned. */
    const uint32_t family = static_cast<uint32_t>(traits) & static_cast<uint32_t>(NSFontFamilyClassMask);
    if (family == static_cast<uint32_t>(NSFontOldStyleSerifsClass)
        || family == static_cast<uint32_t>(NSFontTransitionalSerifsClass)
        || family == static_cast<uint32_t>(NSFontModernSerifsClass)
        || family == static_cast<uint32_t>(NSFontClarendonSerifsClass)
        || family == static_cast<uint32_t>(NSFontSlabSerifsClass)
        || family == static_cast<uint32_t>(NSFontFreeformSerifsClass))
        *pff = FF_Roman;
    else if (family == static_cast<uint32_t>(NSFontSansSerifClass))
        *pff = FF_Swiss;
    else if (family == static_cast<uint32_t>(NSFontScriptsClass))
        *pff = FF_Script;
    else if (family == static_cast<uint32_t>(NSFontOrnamentalsClass)
        || family == static_cast<uint32_t>(NSFontSymbolicClass))
        *pff = FF_Decorative;
    if ((traits & NSFixedPitchFontMask) && *pff != FF_Script && *pff != FF_Decorative)
        *pff = FF_Modern;
}

GR_Image* GR_CocoaGraphics::genImageFromRectangle(const UT_Rect& r)
{
    if (!m_view)
        return nullptr;
    GR_CocoaImage* img = new GR_CocoaImage("ScreenShot");
    NSRect rect = NSMakeRect(TDUX(r.left), _tduY(r.top),
        _tduR(r.width), _tduR(r.height));

    NSBitmapImageRep* imageRep = [m_view bitmapImageRepForCachingDisplayInRect:rect];
    if (!imageRep) {
        delete img;
        return nullptr;
    }
    [m_view cacheDisplayInRect:rect toBitmapImageRep:imageRep];
    img->setFromImageRep(imageRep);

    return img;
}

void GR_CocoaGraphics::saveRectangle(UT_Rect& rect, UT_uint32 iIndx)
{
    if (!m_view || iIndx >= m_cacheArray.size() || iIndx >= m_cacheRectArray.size())
        return;
    NSRect* cacheRect = new NSRect;
    cacheRect->origin.x = _tduX(rect.left) - 1.0f;
    cacheRect->origin.y = _tduY(rect.top) - 1.0f;
    cacheRect->size.width = _tduR(rect.width) + 2.0f;
    cacheRect->size.height = _tduR(rect.height) + 2.0f;

    NSRect bounds = m_view.bounds;
    if (cacheRect->size.height > bounds.size.height - cacheRect->origin.y) {
        cacheRect->size.height = bounds.size.height - cacheRect->origin.y;
    }

    NSBitmapImageRep* imageRep = [m_view bitmapImageRepForCachingDisplayInRect:*cacheRect];
    if (!imageRep) {
        delete cacheRect;
        return;
    }
    [m_view cacheDisplayInRect:*cacheRect toBitmapImageRep:imageRep];
    NSImage* cache = [[NSImage alloc] initWithSize:[imageRep size]];
    [cache addRepresentation:imageRep];

    /* Replacing the strong id releases the previous image. */
    m_cacheArray[iIndx] = cache;

    NSRect* old = m_cacheRectArray[iIndx];
    if (old) {
        delete old;
    }
    m_cacheRectArray[iIndx] = cacheRect;
}

void GR_CocoaGraphics::restoreRectangle(UT_uint32 iIndx)
{
    if (iIndx >= m_cacheRectArray.size() || iIndx >= m_cacheArray.size())
        return;
    NSRect* cacheRect = m_cacheRectArray[iIndx];
    NSImage* cache = m_cacheArray[iIndx];
    if (!cacheRect || !cache)
        return;
    NSPoint pt = cacheRect->origin;
    if (m_view && [m_view isFlipped])
        pt.y += cacheRect->size.height;
    [cache drawAtPoint:pt fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1.0];
}

UT_uint32 GR_CocoaGraphics::getDeviceResolution(void) const
{
    return _getResolution();
}

void GR_CocoaGraphics::_resetContext()
{
    if (m_CGContext == nullptr) {
        GR_CGContextIsNull(@"Attempted to reset nullptr context");
    }
    /* The page paint flips Y once. The caret paints again inside that
     * paint; flipping a second time would put the caret off the text.
     */
    CGAffineTransform t = ::CGContextGetCTM(m_CGContext);
    if (t.d >= 0.0) {
        ::CGContextScaleCTM(m_CGContext, 1.0, -1.0);
        ::CGContextTranslateCTM(m_CGContext, 0, -m_view.bounds.size.height);
    }
    // TODO check that we properly reset parameters according to what has been saved.
    ::CGContextSetLineWidth(m_CGContext, m_fLineWidth);
    _setCapStyle(m_capStyle);
    _setJoinStyle(m_joinStyle);
    _setLineStyle(m_lineStyle);
    ::CGContextSetShouldAntialias(m_CGContext, true);
    ::CGContextSetAllowsFontSmoothing(m_CGContext, true);
    if (m_currentCGColor) {
        ::CGContextSetFillColorWithColor(m_CGContext, m_currentCGColor);
        ::CGContextSetStrokeColorWithColor(m_CGContext, m_currentCGColor);
    }
}

CGFloat GR_CocoaGraphics::_getScreenResolution(void)
{
    static CGFloat fResolution = 0.0;
    if (fResolution == 0.0) {
        NSScreen* screen = NSScreen.mainScreen;
        NSValue* value = screen ? [screen.deviceDescription objectForKey:NSDeviceResolution] : nil;
        if (screen && value)
            fResolution = value.sizeValue.height / screen.backingScaleFactor;
        if (fResolution < 1.0)
            fResolution = 72.0;
    }
    return fResolution;
}

/// Convenience to get the CGLayer, to abstract who owns / creates it.
CGLayerRef GR_CocoaGraphics::getCGLayer() const
{
    return m_view.drawingLayer;
}

GR_Graphics* GR_CocoaGraphics::graphicsAllocator(GR_AllocInfo& info)
{
    GR_CocoaAllocInfo& allocator = static_cast<GR_CocoaAllocInfo&>(info);

    return new GR_CocoaGraphics(allocator.m_view);
}
