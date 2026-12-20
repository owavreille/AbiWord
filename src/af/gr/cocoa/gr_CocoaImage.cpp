/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:nil; -*- */
/* AbiWord
 * Copyright (C) 2001-2002, 2009-2021 Hubert Figuière
 * Copyright (C) 1998 AbiSource, Inc.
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

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ut_assert.h"
#include "ut_bytebuf.h"
#include "ut_debugmsg.h"
#include "ut_std_string.h"

#import "xap_CocoaAbiConversions.h"

#include "gr_CocoaImage.h"
#include "gr_Graphics.h"

static NSBitmapImageRep * cocoa_image_bitmap(NSImage * image)
{
    if (!image)
        return nil;
    for (NSImageRep * rep in [image representations]) {
        if ([rep isKindOfClass:[NSBitmapImageRep class]])
            return (NSBitmapImageRep *)rep;
    }
    NSData * tiff = [image TIFFRepresentation];
    return tiff ? [NSBitmapImageRep imageRepWithData:tiff] : nil;
}

GR_CocoaImage::GR_CocoaImage(const char* szName)
    : m_grtype(GRT_Raster) // Probably the safest default.
    , m_image(nil)
{
    setName(szName ? szName : "CocoaImage");
}

GR_CocoaImage::~GR_CocoaImage()
{
}

bool GR_CocoaImage::convertToBuffer(UT_ConstByteBufPtr& pBB) const
{
    NSBitmapImageRep * rep = cocoa_image_bitmap(m_image);
    NSData * png = rep ? [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] : nil;
    if (!png || png.length == 0)
        return false;
    UT_ByteBufPtr bb(new UT_ByteBuf);
    if (!bb->append(static_cast<const UT_Byte *>(png.bytes), static_cast<UT_uint32>(png.length)))
        return false;
    pBB = bb;
    return true;
}

void GR_CocoaImage::setFromImageRep(NSImageRep* imageRep)
{
    NSSize size = imageRep.size;
    m_image = [[NSImage alloc] initWithSize:size];
    [m_image addRepresentation:imageRep];
    setDisplaySize((UT_sint32)lrintl(size.width), (UT_sint32)lrintl(size.height));
}

GR_Image* GR_CocoaImage::createImageSegment(GR_Graphics* pG, const UT_Rect& rec)
{
    UT_sint32 dH = getDisplayHeight();
    UT_sint32 dW = getDisplayWidth();
    if (!m_image || dW <= 0 || dH <= 0) {
        return nullptr;
    }
    UT_sint32 x = pG->tdu(rec.left);
    UT_sint32 y = pG->tdu(rec.top);
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if (x >= dW) {
        x = dW - 1;
    }
    if (y >= dH) {
        y = dH - 1;
    }
    UT_sint32 width = pG->tdu(rec.width);
    UT_sint32 height = pG->tdu(rec.height);
    if (height > dH) {
        height = dH;
    }
    if (width > dW) {
        width = dW;
    }
    if (x + width > dW) {
        width = dW - x;
    }
    if (y + height > dH) {
        height = dH - y;
    }
    if (width <= 0) {
        x = dW - 1;
        width = 1;
    }
    if (height <= 0) {
        y = dH - 1;
        height = 1;
    }
    std::string sName;
    getName(sName);
    std::string sSub = UT_std_string_sprintf("_segemnt_%d_%d_%d_%d", x, y, width, height);
    sName += sSub;

    NSImage* srcImage = m_image;
    NSSize srcSize = [srcImage size];
    if (srcSize.width <= 0.0 || srcSize.height <= 0.0) {
        return nullptr;
    }
    CGFloat scaleX = srcSize.width / static_cast<CGFloat>(dW);
    CGFloat scaleY = srcSize.height / static_cast<CGFloat>(dH);
    CGFloat sx = static_cast<CGFloat>(x) * scaleX;
    CGFloat sw = static_cast<CGFloat>(width) * scaleX;
    CGFloat sh = static_cast<CGFloat>(height) * scaleY;
    CGFloat sy = srcSize.height - (static_cast<CGFloat>(y + height) * scaleY);
    if (sy < 0.0) {
        sy = 0.0;
    }
    NSRect srcRect = NSMakeRect(sx, sy, sw, sh);

    GR_CocoaImage* image = new GR_CocoaImage(sName.c_str());
    NSImage* segImage = [NSImage imageWithSize:NSMakeSize(width, height) flipped:NO drawingHandler:^BOOL(NSRect dstRect) {
        [srcImage drawInRect:dstRect fromRect:srcRect operation:NSCompositingOperationCopy fraction:1.0];
        return YES;
    }];
    image->m_image = segImage;
    image->setDisplaySize(width, height);
    return image;
}

/*! 
 * Returns true if pixel at point (x,y) in device units is transparent.
 * See gr_UnixImage.cpp for how it's done in GTK.
 */
bool GR_CocoaImage::isTransparentAt(UT_sint32 x, UT_sint32 y)
{
    NSBitmapImageRep * rep = cocoa_image_bitmap(m_image);
    if (!rep || x < 0 || y < 0 || x >= rep.pixelsWide || y >= rep.pixelsHigh)
        return false;
    NSColor * color = [rep colorAtX:x y:y];
    return color && [color alphaComponent] < 0.01;
}

/*!
 * Returns true if there is any transparency in the image.
 */
bool GR_CocoaImage::hasAlpha(void) const
{
    NSBitmapImageRep * rep = cocoa_image_bitmap(m_image);
    return rep && [rep hasAlpha];
}

bool GR_CocoaImage::convertFromBuffer(const UT_ConstByteBufPtr& pBB, const std::string& mimetype,
    UT_sint32 iDisplayWidth, UT_sint32 iDisplayHeight)
{
    const char* buffer = (const char*)pBB->getPointer(0);
    UT_uint32 buflen = pBB->getLength();

    // We explicitely do not scale the image on load, since cairo can do
    // that during rendering. Scaling during loading will result in lost
    // image information, which in turns results in bugs like
    // in bugs like #12183.
    // So simply remember the display size for drawing later.
    setDisplaySize(iDisplayWidth, iDisplayHeight);

    const bool png = (mimetype == "image/png");
    const bool jpeg = (mimetype == "image/jpeg" || mimetype == "image/jpg");
    const bool otherRaster = (mimetype == "image/gif" || mimetype == "image/tiff"
        || mimetype == "image/bmp" || mimetype == "image/x-ms-bmp");
    if (png || jpeg || otherRaster) {
        if (buflen < 4)
            return false;
        if (png && strncmp(buffer, "\211PNG", 4) != 0
            && (buflen < 6 || strncmp(buffer, "<89>PNG", 6) != 0))
            return false;
        if (jpeg && (unsigned char)buffer[0] != 0xff)
            return false;

        NSData* data = [NSData dataWithBytesNoCopy:(void*)pBB->getPointer(0) length:pBB->getLength() freeWhenDone:NO];
        NSImage* image = [[NSImage alloc] initWithData:data];
        if (image && [image isValid]) {
            NSBitmapImageRep * rep = cocoa_image_bitmap(image);
            if (rep && ([rep pixelsWide] > 16384 || [rep pixelsHigh] > 16384))
                return false;
            m_grtype = GRT_Raster;
            m_image = image;
            if (iDisplayWidth <= 0 || iDisplayHeight <= 0) {
                NSSize native = [image size];
                setDisplaySize((UT_sint32)lrintl(native.width),
                               (UT_sint32)lrintl(native.height));
            }
        }
    } else {
        m_grtype = GRT_Vector;
    }

    return true;
}

bool GR_CocoaImage::render(GR_Graphics* /*pGR*/, UT_sint32 /*iDisplayWidth*/, UT_sint32 /*iDisplayHeight*/)
{
    UT_DEBUGMSG(("Choosing not to render what can't be a raster image!\n"));

    return false;
}
