/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2001, 2003, 2009 Hubert Figuiere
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
 
#include <stdio.h>
#include <string.h>

#include "ut_color.h"
#include "ut_assert.h"
#include "ut_string.h"

#include "xap_CocoaApp.h"
#include "xap_CocoaToolbar_Icons.h"

static NSPoint s_ButtonOnPoint[12] = {
	{	 0.0f,	 7.0f	},
	{	 0.0f,	 0.0f	},
	{	 7.0f,	 0.0f	},
	{	19.0f,	 0.0f	},
	{	26.0f,	 0.0f	},
	{	26.0f,	 7.0f	},
	{	26.0f,	19.0f	},
	{	26.0f,	26.0f	},
	{	19.0f,	26.0f	},
	{	 7.0f,	26.0f	},
	{	 0.0f,	26.0f	},
	{	 0.0f,	19.0f	}
};

static NSPoint s_ButtonMenuPoint[3] = {
	{	26.0f,	21.0f	},
	{	20.0f,	21.0f	},
	{	23.0f,	26.0f	}
};

static void abiHslToRgb(float hue, float saturation, float lightness, float *red, float *green, float *blue);

static BOOL xap_viewIsDark(NSView *view)
{
	NSAppearance *appearance = [view effectiveAppearance];
	if (!appearance)
		appearance = [NSApp effectiveAppearance];
	NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[
		NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
	return [match isEqualToString:NSAppearanceNameDarkAqua];
}

/* NSButton is a flipped view. AppKit keeps the stock image upright, but
 * drawInRect: follows the flipped context and turns the icon upside down.
 */
static void xap_drawIconUpright(NSImage *image, NSRect dest, CGFloat fraction)
{
	[image drawInRect:dest
			 fromRect:NSZeroRect
			operation:NSCompositingOperationSourceOver
			 fraction:fraction
	   respectFlipped:YES
				hints:nil];
}

/* The inactive icon keeps its silhouette. Saturation drops, and the
 * lightness stays in a band that reads on a dark titlebar, below the
 * colored active icon.
 */
static void xap_drawQuietIcon(NSImage *image, NSRect dest, NSView *view)
{
	const CGFloat scale = view.window ? view.window.backingScaleFactor : 2.0;
	const NSInteger width = (NSInteger)(NSWidth(dest) * scale + 0.5);
	const NSInteger height = (NSInteger)(NSHeight(dest) * scale + 0.5);
	if (width < 1 || height < 1)
		return;

	static NSCache<NSString *, NSImage *> *s_quietCache = nil;
	if (!s_quietCache) {
		s_quietCache = [[NSCache alloc] init];
		[s_quietCache setCountLimit:128];
	}
	NSString *cacheKey = [NSString stringWithFormat:@"%p_%ldx%ld",
		(const void *)image, (long)width, (long)height];
	NSImage *cached = [s_quietCache objectForKey:cacheKey];
	if (cached) {
		xap_drawIconUpright(cached, dest, 1.0);
		return;
	}

	NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
		pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:4
		hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace
		bytesPerRow:0 bitsPerPixel:0];
	NSGraphicsContext *ctx = rep ? [NSGraphicsContext graphicsContextWithBitmapImageRep:rep] : nil;
	if (!ctx) {
		xap_drawIconUpright(image, dest, 0.55);
		return;
	}

	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext:ctx];
	[image drawInRect:NSMakeRect(0, 0, width, height)
			 fromRect:NSZeroRect
			operation:NSCompositingOperationSourceOver
			 fraction:1.0];
	[NSGraphicsContext restoreGraphicsState];

	const NSBitmapFormat format = [rep bitmapFormat];
	const BOOL premul = (format & NSBitmapFormatAlphaNonpremultiplied) == 0;
	const BOOL alphaFirst = (format & NSBitmapFormatAlphaFirst) != 0;
	unsigned char *base = [rep bitmapData];
	const NSInteger rowBytes = [rep bytesPerRow];
	if (!base || [rep samplesPerPixel] != 4) {
		xap_drawIconUpright(image, dest, 0.55);
		return;
	}

	for (NSInteger y = 0; y < height; y++) {
		unsigned char *row = base + y * rowBytes;
		for (NSInteger x = 0; x < width; x++) {
			unsigned char *px = row + x * 4;
			const int alphaIndex = alphaFirst ? 0 : 3;
			const int redIndex = alphaFirst ? 1 : 0;
			const unsigned char alpha = px[alphaIndex];
			if (alpha < 8)
				continue;
			const float alphaUnit = alpha / 255.0f;
			float red = px[redIndex] / 255.0f;
			float green = px[redIndex + 1] / 255.0f;
			float blue = px[redIndex + 2] / 255.0f;
			if (premul && alpha < 255) {
				red /= alphaUnit;
				green /= alphaUnit;
				blue /= alphaUnit;
			}
			const float peak = red > green ? (red > blue ? red : blue) : (green > blue ? green : blue);
			const float floor = red < green ? (red < blue ? red : blue) : (green < blue ? green : blue);
			float lightness = (peak + floor) * 0.5f;
			float hue = 0.0f;
			float saturation = 0.0f;
			const float delta = peak - floor;
			if (delta > 0.001f) {
				saturation = lightness > 0.5f ? delta / (2.0f - peak - floor) : delta / (peak + floor);
				if (peak == red)
					hue = (green - blue) / delta + (green < blue ? 6.0f : 0.0f);
				else if (peak == green)
					hue = (blue - red) / delta + 2.0f;
				else
					hue = (red - green) / delta + 4.0f;
				hue /= 6.0f;
			}
			saturation *= 0.22f;
			lightness = 0.46f + lightness * 0.28f;
			float quietRed, quietGreen, quietBlue;
			abiHslToRgb(hue, saturation, lightness, &quietRed, &quietGreen, &quietBlue);
			const float quietAlpha = alphaUnit * 0.92f;
			auto store = [&](float channel) {
				float value = premul ? channel * quietAlpha : channel;
				if (value < 0.0f)
					value = 0.0f;
				if (value > 1.0f)
					value = 1.0f;
				return (unsigned char)(value * 255.0f + 0.5f);
			};
			px[redIndex] = store(quietRed);
			px[redIndex + 1] = store(quietGreen);
			px[redIndex + 2] = store(quietBlue);
			px[alphaIndex] = (unsigned char)(quietAlpha * 255.0f + 0.5f);
		}
	}

	NSImage *quiet = [[NSImage alloc] initWithSize:dest.size];
	[quiet addRepresentation:rep];
	[s_quietCache setObject:quiet forKey:cacheKey];
	xap_drawIconUpright(quiet, dest, 1.0);
}

@implementation XAP_CocoaToolbarButton

- (id)initWithFrame:(NSRect)frameRect
{
	if (![super initWithFrame:frameRect]) {
		return nil;
	}
	m_menu = nil;
	m_controller = nil;
	m_colorBar = nil;
	m_hasColorBar = NO;
	m_colorBarClear = NO;
	return self;
}

- (void)setAbiColorBar:(NSColor *)color clear:(BOOL)clear
{
	const BOOL sameColor = (m_colorBar == color) || (m_colorBar && color && [m_colorBar isEqual:color]);
	if (m_hasColorBar && m_colorBarClear == clear && (clear || sameColor))
		return;
	m_colorBar = color;
	m_hasColorBar = YES;
	m_colorBarClear = clear;
	[self setNeedsDisplay:YES];
}

- (void)setMenu:(NSMenu *)menu withController:(id <XAP_CocoaButtonController>)controller
{
	m_menu = menu;
	m_controller = controller;
}

- (void)mouseDown:(NSEvent *)theEvent
{
	if (m_menu && [self isEnabled])
	{
		if (m_controller)
		{
			[m_controller menuWillActivate:m_menu forButton:self];
		}
		[NSMenu popUpContextMenu:m_menu withEvent:theEvent forView:self];
	}
	else
	{
		[super mouseDown:theEvent];
	}
}

- (void)drawRect:(NSRect)aRect
{
	/* A black wash marks the pressed state on a light bar. On a dark
	 * bar the same wash disappears, so the pressed icon looks idle.
	 */
	if ([self state] == NSControlStateValueOn)
	{
		if (xap_viewIsDark(self))
			[[NSColor colorWithWhite:1.0f alpha:0.32f] set];
		else
			[[NSColor colorWithWhite:0.0f alpha:0.25f] set];

		NSBezierPath * path = [NSBezierPath bezierPath];

		[path  moveToPoint:s_ButtonOnPoint[ 0]];
		[path curveToPoint:s_ButtonOnPoint[ 2] controlPoint1:s_ButtonOnPoint[ 1] controlPoint2:s_ButtonOnPoint[ 1]];
		[path  lineToPoint:s_ButtonOnPoint[ 3]];
		[path curveToPoint:s_ButtonOnPoint[ 5] controlPoint1:s_ButtonOnPoint[ 4] controlPoint2:s_ButtonOnPoint[ 4]];
		[path  lineToPoint:s_ButtonOnPoint[ 6]];
		[path curveToPoint:s_ButtonOnPoint[ 8] controlPoint1:s_ButtonOnPoint[ 7] controlPoint2:s_ButtonOnPoint[ 7]];
		[path  lineToPoint:s_ButtonOnPoint[ 9]];
		[path curveToPoint:s_ButtonOnPoint[11] controlPoint1:s_ButtonOnPoint[10] controlPoint2:s_ButtonOnPoint[10]];
		[path closePath];
		[path fill];
	}
	/* Stock disabled drawing embosses toward black and the icon vanishes
	 * on the dark titlebar. Draw a gray, still-legible copy instead.
	 * A light bar keeps AppKit's own inactive image.
	 */
	if (![self isEnabled] && xap_viewIsDark(self) && [self image]) {
		NSRect imageRect = [[self cell] imageRectForBounds:[self bounds]];
		xap_drawQuietIcon([self image], imageRect, self);
	} else {
		[super drawRect:aRect];
	}

	if (m_menu)
	{
		[[NSColor labelColor] set];

		NSBezierPath * path = [NSBezierPath bezierPath];

		[path moveToPoint:s_ButtonMenuPoint[0]];
		[path lineToPoint:s_ButtonMenuPoint[1]];
		[path lineToPoint:s_ButtonMenuPoint[2]];
		[path closePath];
		[path fill];
	}

	/* tb_text_fgcolor.png keeps a red underline on rows 39-47 of 48.
	 * Paint the current text or background color over that band. */
	if (m_hasColorBar && [self image])
	{
		NSRect imageRect = [[self cell] imageRectForBounds:[self bounds]];
		CGFloat barH = imageRect.size.height * 9.0f / 48.0f;
		if (barH < 2.0f)
			barH = 2.0f;
		NSRect bar = imageRect;
		bar.origin.y = NSMaxY(imageRect) - barH;
		bar.size.height = barH;
		if (m_colorBarClear)
			[[NSColor colorWithWhite:0.86f alpha:1.0f] set];
		else if (m_colorBar)
			[m_colorBar set];
		else
			[[NSColor blackColor] set];
		NSRectFill(bar);
	}
}

@end

XAP_CocoaToolbar_Icons::XAP_CocoaToolbar_Icons(void)
{
}

XAP_CocoaToolbar_Icons::~XAP_CocoaToolbar_Icons(void)
{
	// TODO do we need to keep some kind of list
	// TODO of the things we have created and
	// TODO handed out, so that we can delete them ??
}

NSString * XAP_CocoaToolbar_Icons::getPNGNameForIcon(const char * szIconID)
{
	const char * szIconName = nullptr;

	if (XAP_Toolbar_Icons::_findIconNameForID(szIconID, &szIconName))
	{
		UT_UTF8String name(szIconName);

		if (const char * suffix = strstr(szIconName, "_xpm"))
		{
			name.assign(szIconName, suffix - szIconName);
		}
		name += ".png";

		return [NSString stringWithUTF8String:(name.utf8_str())];
	}

	UT_ASSERT_NOT_REACHED();
	return nil;
}

NSString * XAP_CocoaToolbar_Icons::getFilenameForIcon(NSString * iconName)
{
	NSString * filename = iconName;

	if (iconName)
	{
		XAP_CocoaApp * pApp = static_cast<XAP_CocoaApp *>(XAP_App::getApp());

		std::string path;

		if (pApp->findAbiSuiteLibFile(path, [iconName UTF8String], "ToolbarIcons")) // I'd love to do this inside the bundle but Cocoa gets confused if I try
		{
			filename = [NSString stringWithUTF8String:(path.c_str())];
		}
		else if (pApp->findAbiSuiteBundleFile(path, [iconName UTF8String]))
		{
			filename = [NSString stringWithUTF8String:(path.c_str())];
		}
	}
	return filename;
}


static void abiHslToRgb(float hue, float saturation, float lightness, float *red, float *green, float *blue)
{
	if (saturation <= 0.001f) {
		*red = *green = *blue = lightness;
		return;
	}
	const float q = lightness < 0.5f ? lightness * (1.0f + saturation) : lightness + saturation - lightness * saturation;
	const float p = 2.0f * lightness - q;
	auto channel = [&](float t) {
		if (t < 0.0f)
			t += 1.0f;
		if (t > 1.0f)
			t -= 1.0f;
		if (t < 1.0f / 6.0f)
			return p + (q - p) * 6.0f * t;
		if (t < 0.5f)
			return q;
		if (t < 2.0f / 3.0f)
			return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
		return p;
	};
	*red = channel(hue + 1.0f / 3.0f);
	*green = channel(hue);
	*blue = channel(hue - 1.0f / 3.0f);
}

/* Colibre art is drawn for a light background: gray strokes near #3a3a38
 * disappear on a dark titlebar. Dark Aqua lifts those neutral strokes and
 * only the darkest colors, while keeping the original shading and hue.
 * Aqua draws the file.
 */
static NSImage *abiNeutralLiftedCopy(NSImage *source, NSSize pointSize)
{
	const NSInteger scale = 2;
	const NSInteger width = (NSInteger)(pointSize.width * scale + 0.5);
	const NSInteger height = (NSInteger)(pointSize.height * scale + 0.5);
	if (width < 1 || height < 1)
		return source;

	NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
		pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:4
		hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace
		bytesPerRow:0 bitsPerPixel:0];
	NSGraphicsContext *ctx = rep ? [NSGraphicsContext graphicsContextWithBitmapImageRep:rep] : nil;
	if (!ctx)
		return source;

	[NSGraphicsContext saveGraphicsState];
	[NSGraphicsContext setCurrentContext:ctx];
	[source drawInRect:NSMakeRect(0, 0, width, height)
			  fromRect:NSZeroRect
			 operation:NSCompositingOperationSourceOver
			  fraction:1.0];
	[NSGraphicsContext restoreGraphicsState];

	const NSBitmapFormat format = [rep bitmapFormat];
	const BOOL premul = (format & NSBitmapFormatAlphaNonpremultiplied) == 0;
	const BOOL alphaFirst = (format & NSBitmapFormatAlphaFirst) != 0;
	unsigned char *base = [rep bitmapData];
	const NSInteger rowBytes = [rep bytesPerRow];
	if (!base || [rep samplesPerPixel] != 4)
		return source;

	for (NSInteger y = 0; y < height; y++) {
		unsigned char *row = base + y * rowBytes;
		for (NSInteger x = 0; x < width; x++) {
			unsigned char *px = row + x * 4;
			const int alphaIndex = alphaFirst ? 0 : 3;
			const int redIndex = alphaFirst ? 1 : 0;
			const unsigned char alpha = px[alphaIndex];
			if (alpha < 8)
				continue;
			const float alphaUnit = alpha / 255.0f;
			float red = px[redIndex] / 255.0f;
			float green = px[redIndex + 1] / 255.0f;
			float blue = px[redIndex + 2] / 255.0f;
			if (premul && alpha < 255) {
				red /= alphaUnit;
				green /= alphaUnit;
				blue /= alphaUnit;
			}
			const float peak = red > green ? (red > blue ? red : blue) : (green > blue ? green : blue);
			const float floor = red < green ? (red < blue ? red : blue) : (green < blue ? green : blue);
			float lightness = (peak + floor) * 0.5f;
			float hue = 0.0f;
			float saturation = 0.0f;
			const float delta = peak - floor;
			if (delta > 0.001f) {
				saturation = lightness > 0.5f ? delta / (2.0f - peak - floor) : delta / (peak + floor);
				if (peak == red)
					hue = (green - blue) / delta + (green < blue ? 6.0f : 0.0f);
				else if (peak == green)
					hue = (blue - red) / delta + 2.0f;
				else
					hue = (red - green) / delta + 4.0f;
				hue /= 6.0f;
			}
			if (saturation < 0.22f) {
				if (lightness >= 0.78f)
					continue;
				lightness = 0.62f + lightness * (0.90f - 0.62f) / 0.78f;
			} else if (lightness < 0.42f) {
				lightness = 0.46f + lightness * 0.20f;
			} else {
				continue;
			}
			float liftedRed, liftedGreen, liftedBlue;
			abiHslToRgb(hue, saturation, lightness, &liftedRed, &liftedGreen, &liftedBlue);
			auto store = [&](float channel) {
				float value = premul ? channel * alphaUnit : channel;
				if (value < 0.0f)
					value = 0.0f;
				if (value > 1.0f)
					value = 1.0f;
				return (unsigned char)(value * 255.0f + 0.5f);
			};
			px[redIndex] = store(liftedRed);
			px[redIndex + 1] = store(liftedGreen);
			px[redIndex + 2] = store(liftedBlue);
		}
	}

	NSImage *lifted = [[NSImage alloc] initWithSize:pointSize];
	[lifted addRepresentation:rep];
	return lifted;
}

static NSImage *abiToolbarImageForAppearances(NSImage *source)
{
	NSSize size = [source size];
	__block NSImage *dark = nil;
	NSImage *image = [NSImage imageWithSize:size flipped:NO drawingHandler:^BOOL(NSRect destination) {
		NSAppearance *appearance = [NSAppearance currentDrawingAppearance];
		if (!appearance)
			appearance = [NSApp effectiveAppearance];
		NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[
			NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
		NSImage *chosen = source;
		if ([match isEqualToString:NSAppearanceNameDarkAqua]) {
			if (!dark)
				dark = abiNeutralLiftedCopy(source, size);
			chosen = dark ? dark : source;
		}
		[chosen drawInRect:destination fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0];
		return YES;
	}];
	[image setCacheMode:NSImageCacheNever];
	return image;
}

/*!
	returns the pixmap for the named icon
	
	\param szIconName the name of the icon
	\return the newly allocated NSImage [autoreleased]
 */
NSImage * XAP_CocoaToolbar_Icons::getPixmapForIcon(const char * szIconID)
{
	UT_ASSERT(szIconID && *szIconID);

	static NSMutableDictionary<NSString *, NSImage *> * s_iconCache = nil;
	if (!s_iconCache)
		s_iconCache = [[NSMutableDictionary alloc] initWithCapacity:128];

	NSString * cacheKey = [NSString stringWithUTF8String:szIconID];
	if (cacheKey) {
		NSImage * cached = [s_iconCache objectForKey:cacheKey];
		if (cached)
			return cached;
	}

	NSImage * pixmap = nil;

	NSString * path = XAP_CocoaToolbar_Icons::getFilenameForIcon(XAP_CocoaToolbar_Icons::getPNGNameForIcon(szIconID));

	if (path)
	{
		pixmap = [[NSImage alloc] initWithContentsOfFile:path];

		if (pixmap)
		{
			// 48x48 Colibre PNGs render at crisp 2x Retina when sized to 24pt (or 16pt for menu icons).
			NSString * base = [path lastPathComponent];
			CGFloat targetSize = [base hasPrefix:@"menu_"] ? 16.0 : 24.0;
			[pixmap setSize:NSMakeSize(targetSize, targetSize)];
			pixmap = abiToolbarImageForAppearances(pixmap);
		}
		else
		{
			UT_ASSERT(pixmap);
			pixmap = [NSImage imageNamed:@"NSApplicationIcon"];
		}
	}
	else
	{
		UT_ASSERT_NOT_REACHED();
	}
	if (cacheKey && pixmap)
		[s_iconCache setObject:pixmap forKey:cacheKey];
	return pixmap;
}

