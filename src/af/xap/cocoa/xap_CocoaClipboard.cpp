/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2001, 2003 Hubert Figuiere
 * Copyright (C) 2005 Net Integration Technologies Inc. (written by Hubert Figuiere)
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

#include <string.h>

#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ut_assert.h"

#include "xap_CocoaClipboard.h"

const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT =		"TEXT";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_STRING			=		"STRING";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_COMPOUND_TEXT	=		"COMPOUND_TEXT";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_RTF 			=		"text/rtf";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_IMAGE 			=		"image/png";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_HTML			=		"text/html";
const char *	XAP_CocoaClipboard::XAP_CLIPBOARD_ODT			=		"application/vnd.oasis.opendocument.text";

static NSString * const s_odtUTI = @"org.oasis-open.opendocument.text";

static NSData * s_pngFromTIFF(NSData * tiff)
{
	if (!tiff)
		return nil;
	NSBitmapImageRep * rep = [[NSBitmapImageRep alloc] initWithData:tiff];
	if (!rep)
		return nil;
	return [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}

XAP_CocoaClipboard::XAP_CocoaClipboard()
{
}


XAP_CocoaClipboard::~XAP_CocoaClipboard()
{
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////
/*!
	Should be called beore adding text data to clipboard
 */
void XAP_CocoaClipboard::prepareForText(void)
{
	NSPasteboard* pb = _getPasteboard();
	[pb clearContents];
}

bool XAP_CocoaClipboard::addData(const char* format, void* pData, UT_sint32 iNumBytes)
{
	if (!format || !pData || iNumBytes <= 0)
		return false;
	NSPasteboard* pb = _getPasteboard();
	NSData* data = [[NSData alloc] initWithBytes:pData length:iNumBytes];
	if (strcmp(format, XAP_CLIPBOARD_RTF) == 0) {
		[pb addTypes:@[NSPasteboardTypeRTF] owner:nil];
		[pb setData:data forType:NSPasteboardTypeRTF];
	}
	else if (strcmp(format, XAP_CLIPBOARD_TEXTPLAIN_8BIT) == 0
			|| strcmp(format, XAP_CLIPBOARD_STRING) == 0) {
		[pb addTypes:@[NSPasteboardTypeString] owner:nil];
		[pb setData:data forType:NSPasteboardTypeString];
	}
	else if (strcmp(format, XAP_CLIPBOARD_HTML) == 0) {
		[pb addTypes:@[NSPasteboardTypeHTML] owner:nil];
		[pb setData:data forType:NSPasteboardTypeHTML];
	}
	else if (strcmp(format, XAP_CLIPBOARD_ODT) == 0) {
		[pb addTypes:@[@(XAP_CLIPBOARD_ODT), s_odtUTI] owner:nil];
		[pb setData:data forType:@(XAP_CLIPBOARD_ODT)];
		[pb setData:data forType:s_odtUTI];
	}
	else if (strcmp(format, XAP_CLIPBOARD_IMAGE) == 0) {
		[pb addTypes:@[NSPasteboardTypePNG, NSPasteboardTypeTIFF] owner:nil];
		[pb setData:data forType:NSPasteboardTypePNG];
		NSImage * image = [[NSImage alloc] initWithData:data];
		NSData * tiff = [image TIFFRepresentation];
		if (tiff)
			[pb setData:tiff forType:NSPasteboardTypeTIFF];
	}
	return true;
}

bool XAP_CocoaClipboard::getClipboardData(const char** formatAccepted, void ** ppData, UT_uint32 * pLen, const char ** szFormatFound)
{
	const char** current = formatAccepted;
	NSString* pbType = nil;
	NSPasteboard* pb = _getPasteboard();
	while (*current) {
		pbType = _abi2ns_cbType(*current);
		if (strcmp(*current, XAP_CLIPBOARD_IMAGE) == 0) {
			NSData * png = [pb dataForType:NSPasteboardTypePNG];
			if (!png)
				png = s_pngFromTIFF([pb dataForType:NSPasteboardTypeTIFF]);
			if (png && [png length] > 0) {
				*pLen = static_cast<UT_uint32>([png length]);
				*ppData = g_try_malloc(*pLen);
				if (!*ppData)
					return false;
				memcpy(*ppData, [png bytes], *pLen);
				*szFormatFound = *current;
				return true;
			}
		}
		else if (strcmp(*current, XAP_CLIPBOARD_ODT) == 0) {
			NSData * odt = [pb dataForType:@(XAP_CLIPBOARD_ODT)];
			if (!odt)
				odt = [pb dataForType:s_odtUTI];
			if (odt && [odt length] > 0) {
				*pLen = static_cast<UT_uint32>([odt length]);
				*ppData = g_try_malloc(*pLen);
				if (!*ppData)
					return false;
				memcpy(*ppData, [odt bytes], *pLen);
				*szFormatFound = *current;
				return true;
			}
		}
		else if (pbType) {
			NSData* data = [pb dataForType:pbType];
			if (data && [data length] > 0) {
				*pLen = static_cast<UT_uint32>([data length]);
				*ppData = g_try_malloc(*pLen);
				if (!*ppData)
					return false;
				memcpy(*ppData, [data bytes], *pLen);
				*szFormatFound = *current;
				return true;
			}
		}
		current++;
	}
	return false;
}


bool XAP_CocoaClipboard::clearClipboard(void)
{
	// The general pasteboard is shared with other applications, and a
	// copied item must survive closing the AbiWord window that produced it.
	return true;
}


bool XAP_CocoaClipboard::hasFormat(const char* format)
{
	NSString *pbType = _abi2ns_cbType(format);
	
	if (strcmp(format, XAP_CLIPBOARD_IMAGE) == 0) {
		NSString * found = [_getPasteboard() availableTypeFromArray:@[NSPasteboardTypePNG, NSPasteboardTypeTIFF]];
		return found != nil;
	}
	if (strcmp(format, XAP_CLIPBOARD_ODT) == 0) {
		NSString * found = [_getPasteboard() availableTypeFromArray:@[@(XAP_CLIPBOARD_ODT), s_odtUTI]];
		return found != nil;
	}
	if (pbType) {
		NSString * availableFormat = [_getPasteboard() availableTypeFromArray:[NSArray arrayWithObject:pbType]];

		if (availableFormat) {
			return true;
		}
	}
	return false;
}



bool XAP_CocoaClipboard::hasFormats(const char** format)
{
	bool found = false;
	while(*format) {
		found = hasFormat(*format);
		
		format++;
		
		if (found) {
			break;
		}
	}
	
	return found;
}



NSString *XAP_CocoaClipboard::_abi2ns_cbType(const char *cbType)
{
	NSString *pbType = nil;
	
	if (strcmp(cbType, XAP_CLIPBOARD_RTF) == 0) {
		pbType = NSPasteboardTypeRTF;
	}
	else if (strcmp(cbType, XAP_CLIPBOARD_TEXTPLAIN_8BIT) == 0
			|| strcmp(cbType, XAP_CLIPBOARD_STRING) == 0) {
		pbType = NSPasteboardTypeString;
	}
	else if (strcmp(cbType, XAP_CLIPBOARD_IMAGE) == 0) {
		pbType = NSPasteboardTypePNG;
	}
	else if (strcmp(cbType, XAP_CLIPBOARD_HTML) == 0) {
		pbType = NSPasteboardTypeHTML;
	}
	else if (strcmp(cbType, XAP_CLIPBOARD_ODT) == 0) {
		pbType = @(XAP_CLIPBOARD_ODT);
	}
	return pbType;
}

