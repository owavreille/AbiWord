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

#include "ut_assert.h"
#include "ut_debugmsg.h"

#include "xap_PrintingDelegate.h"
#import "xap_PrintingNSView.h"


@implementation XAP_PrintingNSView

- (void)dealloc
{
	DELETEP(_printingDelegate);
}

- (void)setPrintingDelegate:(XAP_PrintingDelegate*)delegate
{
	DELETEP(_printingDelegate);
	_printingDelegate = delegate;
}

- (void)setSelectionPagesFrom:(NSInteger)first to:(NSInteger)last
{
	_selectionFirst = first;
	_selectionLast = last;
}

- (void)setSelectionCheckbox:(NSButton *)box
{
	_selectionBox = box;
}

- (BOOL)hasSelectionPages
{
	return _selectionFirst >= 1 && _selectionLast >= _selectionFirst;
}

- (void)setPreviewPage:(NSInteger)page
{
	_previewPage = page;
}


- (BOOL)knowsPageRange:(NSRangePointer)range 
{
	UT_ASSERT(_printingDelegate);

	NSInteger count = _printingDelegate->getPageCount();
	if (count < 1)
		count = 1;
	NSInteger first = 1;
	NSInteger last = count;
	if (_selectionBox && [_selectionBox isEnabled]
		&& [_selectionBox state] == NSControlStateValueOn
		&& _selectionFirst >= 1 && _selectionLast >= _selectionFirst) {
		first = _selectionFirst;
		last = _selectionLast;
		if (last > count)
			last = count;
		if (first > last)
			first = 1;
	}
	range->location = static_cast<NSUInteger>(first);
	range->length = static_cast<NSUInteger>(last - first + 1);

	return YES;
}

- (NSRect)rectForPage:(NSInteger)page
{
	UT_UNUSED(page);
	return [self bounds];
}

- (void)drawRect:(NSRect)rect
{
	UT_UNUSED(rect);
	/* Color and line width are applied only while in_draw_rect is set.
	 * This view replaces the screen drawRect, so the flag has to be raised
	 * here or a printed page is drawn with the wrong state, and endPaint
	 * marks the view dirty again.
	 */
	m_drawDepth++;
	_in_draw_rect = true;
	NSGraphicsContext * context = [NSGraphicsContext currentContext];
	if (context && [context isDrawingToScreen]) {
		if (_previewPage >= 1 && _printingDelegate)
			_printingDelegate->printPage((int)_previewPage);
	} else if (_printingDelegate) {
		/* PDFOperationWithView draws the view once and leaves currentPage at 0.
		 * A paginated job numbers pages from 1. Page 0 would ask drawPage for -1.
		 */
		NSPrintOperation * op = [NSPrintOperation currentOperation];
		NSInteger page = op ? [op currentPage] : 1;
		if (page < 1)
			page = 1;
		_printingDelegate->printPage((int)page);
	}
	if (m_drawDepth > 0)
		m_drawDepth--;
	_in_draw_rect = (m_drawDepth > 0);
}

@end


