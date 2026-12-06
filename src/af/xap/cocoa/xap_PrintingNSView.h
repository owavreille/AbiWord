/* AbiWord
 * Copyright (C) 2003 Hubert Figuiere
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


#import <AppKit/AppKit.h>

// TODO change/rename the header
#import "xap_CocoaFrame.h"


class XAP_PrintingDelegate;


@interface XAP_PrintingNSView : XAP_CocoaNSView {
	XAP_PrintingDelegate* _printingDelegate;
	NSButton * _selectionBox;
	NSInteger _selectionFirst;
	NSInteger _selectionLast;
	NSInteger _previewPage;
}

- (void)setPrintingDelegate:(XAP_PrintingDelegate*)delegate;
/* first and last are 1-based document pages. 0 leaves the control off. */
- (void)setSelectionPagesFrom:(NSInteger)first to:(NSInteger)last;
- (void)setSelectionCheckbox:(NSButton *)box;
- (BOOL)hasSelectionPages;
/* 1-based page drawn when this view paints on screen. 0 keeps screen draws unused. */
- (void)setPreviewPage:(NSInteger)page;
@end
