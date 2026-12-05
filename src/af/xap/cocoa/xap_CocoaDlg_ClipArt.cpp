/* AbiWord
 * Copyright (C) 2000 AbiSource, Inc.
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

#include <stdlib.h>
#include <string>

#include "ut_string.h"
#include "ut_assert.h"

#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "xap_App.h"
#include "xap_Strings.h"
#include "xap_Dlg_ClipArt.h"
#include "xap_CocoaDlg_ClipArt.h"

/*****************************************************************/

XAP_Dialog * XAP_CocoaDialog_ClipArt::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id id)
{
	XAP_CocoaDialog_ClipArt * p = new XAP_CocoaDialog_ClipArt(pFactory,id);
	return p;
}

XAP_CocoaDialog_ClipArt::XAP_CocoaDialog_ClipArt(XAP_DialogFactory * pDlgFactory,
										 XAP_Dialog_Id id)
	: XAP_Dialog_ClipArt(pDlgFactory,id)
{
}

XAP_CocoaDialog_ClipArt::~XAP_CocoaDialog_ClipArt(void)
{
}

void XAP_CocoaDialog_ClipArt::runModal(XAP_Frame * pFrame)
{
	UT_return_if_fail(pFrame);

	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	std::string title;
	if (pSS)
		pSS->getValueUTF8(XAP_STRING_ID_DLG_CLIPART_Title, title);

	NSOpenPanel * panel = [NSOpenPanel openPanel];
	[panel setAllowsMultipleSelection:NO];
	[panel setCanChooseDirectories:NO];
	[panel setCanChooseFiles:YES];
	[panel setAllowedContentTypes:@[UTTypePNG, UTTypeJPEG, UTTypeGIF, UTTypeTIFF, UTTypeBMP, UTTypeSVG]];
	if (!title.empty())
		[panel setTitle:[NSString stringWithUTF8String:title.c_str()]];

	if (const char * dir = getInitialDir())
	{
		NSString * path = [NSString stringWithUTF8String:dir];
		BOOL isDir = NO;
		if (path && [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&isDir] && isDir)
			[panel setDirectoryURL:[NSURL fileURLWithPath:path isDirectory:YES]];
	}

	if ([panel runModal] == NSModalResponseOK)
	{
		NSURL * url = [panel URL];
		if (url)
		{
			setGraphicName([[url absoluteString] UTF8String]);
			setAnswer(XAP_Dialog_ClipArt::a_OK);
			return;
		}
	}

	setAnswer(XAP_Dialog_ClipArt::a_CANCEL);
}
