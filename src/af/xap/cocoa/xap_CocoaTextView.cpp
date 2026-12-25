/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource Application Framework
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
/*
	Implements the text view that supports the NSTextInputClient protocol
 */
 
#include "ut_assert.h"
#include "ut_debugmsg.h" 

#include "ev_CocoaKeyboard.h"
#include "ev_EditMethod.h"
#include "ev_NamedVirtualKey.h"

#include "gr_Caret.h"
#include "xap_App.h"
#include "xap_CocoaDialog_Utilities.h"
#include "xap_CocoaTextView.h"
#include "xap_CocoaToolPalette.h"
#include "xap_Frame.h"
#include "xav_View.h"

#include "fv_View.h"

#include "pd_Document.h"
#include "pt_PieceTable.h"
#include "pf_Frag.h"
#include "pf_Frag_Strux.h"
#include "pf_Frag_Text.h"

#include <string>

static NSRect cocoa_view_rect_on_screen(NSView* view, NSRect rect)
{
	if (!view || ![view window])
		return NSZeroRect;
	return [[view window] convertRectToScreen:[view convertRect:rect toView:nil]];
}

@implementation XAP_CocoaTextView

- (id)initWith:(XAP_Frame *)frame andFrame:(NSRect)windowFrame andName:(NSString*)name
{
	if (![super initWith:frame andFrame:windowFrame andName:name]) {
		return nil;
	}
	m_hasMarkedText = NO;
	[self setAccessibilityRole:NSAccessibilityTextAreaRole];
	const XAP_StringSet * pSS = XAP_App::getApp() ? XAP_App::getApp()->getStringSet() : nullptr;
	NSString * documentLabel = pSS ? LocalizedString(pSS, XAP_STRING_ID_ACCESSIBILITY_Document) : nil;
	[self setAccessibilityLabel:[documentLabel length] ? documentLabel : @"Document"];
	[self setAccessibilityElement:YES];
	[self setCursor:[NSCursor IBeamCursor]];
	NSTrackingArea * tracking = [[NSTrackingArea alloc] initWithRect:NSZeroRect
		options:(NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
		owner:self userInfo:nil];
	[self addTrackingArea:tracking];
	return self;
}

- (id)accessibilityValue
{
	static constexpr size_t kMaxAccessibleBytes = 4u * 1024u * 1024u;
	XAP_Frame * frame = [self xapFrame];
	FV_View * view = frame ? static_cast<FV_View *>(frame->getCurrentView()) : nullptr;
	PD_Document * doc = view ? view->getDocument() : nullptr;
	pt_PieceTable * piece = doc ? doc->getPieceTable() : nullptr;
	std::string utf8;
	if (piece)
	{
		bool started = false;
		for (pf_Frag * frag = piece->getFragments().getFirst(); frag; frag = frag->getNext())
		{
			if (utf8.size() >= kMaxAccessibleBytes)
				break;
			if (frag->getType() == pf_Frag::PFT_Strux)
			{
				const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
				if (started && kind == PTX_Block)
					utf8.push_back('\n');
			}
			else if (frag->getType() == pf_Frag::PFT_Text)
			{
				const std::string chunk = static_cast<const pf_Frag_Text *>(frag)->toString();
				const size_t remaining = kMaxAccessibleBytes - utf8.size();
				if (chunk.size() <= remaining)
				{
					utf8 += chunk;
				}
				else
				{
					size_t cut = remaining;
					while (cut > 0 && (static_cast<unsigned char>(chunk[cut]) & 0xC0) == 0x80)
						--cut;
					utf8.append(chunk, 0, cut);
					break;
				}
				started = true;
			}
		}
	}
	NSString * value = [NSString stringWithUTF8String:utf8.c_str()];
	return value ? value : @"";
}

- (void)mouseMoved:(NSEvent *)theEvent
{
	/* Hover selects the I-beam. A pressed drag still arrives as mouseDragged:. */
	if ([self eventDelegate])
		[[self eventDelegate] mouseDragged:theEvent from:self];
}

/* standard methods */

- (BOOL)resignFirstResponder
{
	return YES;
}


/*!
	Invoke an Abi method
 */
- (void)invokeEditMethod:(const char*)method
{
	if (!m_pFrame || !method || !XAP_App::getApp() || !XAP_App::getApp()->getEditMethodContainer())
		return;
	EV_EditMethod* pEM;
	pEM = XAP_App::getApp()->getEditMethodContainer()->findEditMethodByName(method);
	AV_View * pView = m_pFrame->getCurrentView();
	EV_Keyboard * pCocoaKeyboard = m_pFrame->getKeyboard();
	if (!pEM || !pView || !pCocoaKeyboard)
		return;
	pCocoaKeyboard->invokeKeyboardMethod(pView, pEM, nullptr, 0);
}


/* Return and Tab arrive as text commands. The binding table still
 * distinguishes Shift, Control and Option, which those selectors hide.
 */
- (const char *)abiCommandForReturn
{
	NSEvent * event = [NSApp currentEvent];
	NSEventModifierFlags flags = 0;
	if (event && [event type] == NSEventTypeKeyDown)
		flags = [event modifierFlags];
	if (flags & NSEventModifierFlagCommand)
		return nullptr;
	BOOL shift = (flags & NSEventModifierFlagShift) != 0;
	BOOL control = (flags & NSEventModifierFlagControl) != 0;
	BOOL option = (flags & NSEventModifierFlagOption) != 0;
	if (option)
		return (control || shift) ? nullptr : "insertSectionBreak";
	if (control && shift)
		return "insertColumnBreak";
	if (control)
		return "insertPageBreak";
	if (shift)
		return "insertLineBreak";
	return "insertParagraphBreak";
}

- (void)abiDispatchReturn
{
	const char * method = [self abiCommandForReturn];
	if (method)
		[self invokeEditMethod:method];
}

- (BOOL)abiEventIsReturn
{
	NSEvent * event = [NSApp currentEvent];
	if (!event || [event type] != NSEventTypeKeyDown)
		return NO;
	/* 36 is Return, 76 is the keypad Enter. */
	return [event keyCode] == 36 || [event keyCode] == 76;
}

/* NSResponder methods */
- (void)insertNewline:(id)sender
{
	UT_UNUSED(sender);
	[self abiDispatchReturn];
}

- (void)insertLineBreak:(id)sender
{
	UT_UNUSED(sender);
	[self abiDispatchReturn];
}

- (void)insertNewlineIgnoringFieldEditor:(id)sender
{
	UT_UNUSED(sender);
	if ([self abiEventIsReturn])
		[self abiDispatchReturn];
}

- (void)insertTab:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"insertTab"];
}

- (void)insertBacktab:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"insertTabShift"];
}

- (void)selectNextKeyView:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"insertTabCTL"];
}

- (void)selectPreviousKeyView:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"cycleWindows"];
}

- (void)insertTabIgnoringFieldEditor:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"cycleWindowsBck"];
}

- (void)cancelOperation:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"doEscape"];
}

- (void)deleteBackward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delLeft"];
}

- (void)deleteForward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delRight"];
}

- (void)delete:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delRight"];
}

- (void)deleteWordBackward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delBOW"];
}

- (void)deleteWordForward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delEOW"];
}

- (void)deleteBackwardByDecomposingPreviousCharacter:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delBOW"];
}

- (void)deleteToBeginningOfLine:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delBOL"];
}

- (void)deleteToEndOfParagraph:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"delEOL"];
}

- (void)moveForward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtRight"];
}

- (void)moveRight:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtRight"];
}

- (void)moveBackward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtLeft"];
}

- (void)moveLeft:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtLeft"];
}

- (void)moveUp:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtPrevLine"];
}

- (void)moveDown:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtNextLine"];
}
- (void)moveWordForward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOW"];
}
- (void)moveWordBackward:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOW"];
}

- (void)moveWordRight:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOW"];
}

- (void)moveWordLeft:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOW"];
}

- (void)moveToBeginningOfLine:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOL"];
}

- (void)moveToEndOfLine:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOL"];
}

/* Command-Left and Command-Right use these names, not the line selectors above. */
- (void)moveToLeftEndOfLine:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOL"];
}

- (void)moveToRightEndOfLine:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOL"];
}

- (void)moveToLeftEndOfLineAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelBOL"];
}

- (void)moveToRightEndOfLineAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelEOL"];
}
- (void)moveToBeginningOfParagraph:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOP"];
}
- (void)moveToEndOfParagraph:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOP"];
}

- (void)moveToEndOfDocument:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtEOD"];
}

- (void)moveToBeginningOfDocument:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtBOD"];
}

- (void)moveToEndOfDocumentAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelEOD"];
}
- (void)moveToBeginningOfDocumentAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelBOD"];
}

- (void)pageDown:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtNextScreen"];
}
- (void)pageUp:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"warpInsPtPrevScreen"];
}

- (void)pageDownAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelScreenDown"];
}

- (void)pageUpAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelScreenUp"];
}

- (void)moveLeftAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelLeft"];
}
- (void)moveRightAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelRight"];
}

- (void)moveBackwardAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelLeft"];
}
- (void)moveForwardAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelRight"];
}

- (void)moveWordForwardAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelEOW"];
}
- (void)moveWordRightAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelEOW"];
}

- (void)moveWordBackwardAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelBOW"];
}
- (void)moveWordLeftAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelBOW"];
}

- (void)moveUpAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelPrevLine"];
}
- (void)moveDownAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelNextLine"];
}
- (void)moveToBeginningOfLineAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelBOL"];
}
- (void)moveToEndOfLineAndModifySelection:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"extSelEOL"];
}

- (void)scrollPageUp:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollPageUp"];
}
- (void)scrollPageDown:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollPageDown"];
}
- (void)scrollLineUp:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollLineUp"];
}
- (void)scrollLineDown:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollLineDown"];
}
- (void)scrollToBeginningOfDocument:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollToTop"];
}
- (void)scrollToEndOfDocument:(id)sender
{
	UT_UNUSED(sender);
	[self invokeEditMethod:"scrollToBottom"];
}


/* NSTextInputClient protocol */
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
	UT_UNUSED(range);
	if (actualRange)
		*actualRange = NSMakeRange(NSNotFound, 0);
	return nil;
}


- (NSUInteger)characterIndexForPoint:(NSPoint)thePoint
{
	UT_UNUSED(thePoint);
	return NSNotFound;
}

- (void)doCommandBySelector:(SEL)aSelector
{
	if ([self respondsToSelector:aSelector]) {
		/* The selector comes from the text system. A direct call keeps ARC quiet. */
		IMP imp = [self methodForSelector:aSelector];
		void (*command)(id, SEL, id) = (void (*)(id, SEL, id))imp;
		command(self, aSelector, self);
		return;
	}
	UT_DEBUGMSG(("Unrecognized selector:%s\n", [NSStringFromSelector(aSelector) UTF8String]));
//	UT_ASSERT_NOT_REACHED();
}


- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
	if (actualRange)
		*actualRange = range;
	if (m_pFrame) {
		if (AV_View * pView = m_pFrame->getCurrentView()) {
			if (GR_Graphics * pG = pView->getGraphics()) {
				if (GR_Caret * pCaret = pG->getNthCaret(0)) {
					UT_sint32 cx = 0, cy = 0;
					if (pCaret->getCoords(cx, cy)) {
						CGFloat px = pG->tduD(cx);
						CGFloat py = pG->tduD(cy);
						CGFloat h = 16.0;
						if (![self isFlipped])
							py = [self bounds].size.height - (py + h);
						return cocoa_view_rect_on_screen(self, NSMakeRect(px, py, 1.0, h));
					}
				}
			}
		}
	}
	return cocoa_view_rect_on_screen(self, [self visibleRect]);
}

- (NSRect)documentVisibleRect
{
	return cocoa_view_rect_on_screen(self, [self visibleRect]);
}

- (NSRect)unionRectInVisibleSelectedRange
{
	return [self documentVisibleRect];
}


- (BOOL)hasMarkedText
{
	UT_DEBUGMSG(("m_hasMarkedText=%s\n",m_hasMarkedText ? "YES" : "NO"));
	return m_hasMarkedText;
}


- (void)insertText:(id)aString replacementRange:(NSRange)replacementRange
{
	UT_UNUSED(replacementRange);
	UT_DEBUGMSG(("insertText: length=%u\n", (unsigned)[(NSString *)aString length]));
//  	pFrame->setTimeOfLastEvent([theEvent timestamp]);
	if (!m_pFrame)
		return;
	AV_View * pView = m_pFrame->getCurrentView();
	ev_CocoaKeyboard * pCocoaKeyboard = static_cast<ev_CocoaKeyboard *>
		(m_pFrame->getKeyboard());

	if (pView && pCocoaKeyboard)
		pCocoaKeyboard->insertTextEvent(pView, aString);	

	[XAP_CocoaToolPalette setPreviewText:@""];

	m_selectedRange = NSMakeRange(NSNotFound, 0);
	m_markedRange = NSMakeRange(NSNotFound, 0);
	m_hasMarkedText = NO;
}


- (NSRange)markedRange
{
	if (!m_hasMarkedText)
		return NSMakeRange(NSNotFound, 0);
	return m_markedRange;
}

- (NSRange)selectedRange
{
	UT_DEBUGMSG(("selectedRange=(location=%lu,length=%lu)\n",
		static_cast<unsigned long>(m_selectedRange.location),
		static_cast<unsigned long>(m_selectedRange.length)));
	return m_selectedRange;
}

- (void)setMarkedText:(id)aString selectedRange:(NSRange)selRange replacementRange:(NSRange)replacementRange
{
	UT_UNUSED(replacementRange);
	NSString * incoming = nil;
	if ([aString isKindOfClass:[NSString class]])
		incoming = (NSString *) aString;
	else if ([aString isKindOfClass:[NSAttributedString class]])
		incoming = [(NSAttributedString *) aString string];
	if (!incoming || [incoming length] == 0) {
		if (m_hasMarkedText && m_pFrame) {
			if (FV_View * pView = static_cast<FV_View *>(m_pFrame->getCurrentView())) {
				if (!pView->isSelectionEmpty())
					pView->cmdCharDelete(true, 1);
			}
		}
		[XAP_CocoaToolPalette setPreviewText:@""];
		m_selectedRange = NSMakeRange(NSNotFound, 0);
		m_markedRange = NSMakeRange(NSNotFound, 0);
		m_hasMarkedText = NO;
		return;
	}
	[XAP_CocoaToolPalette setPreviewText:aString];

	m_selectedRange = selRange;
	m_markedRange = NSMakeRange(0, [incoming length]);
	m_hasMarkedText = NO;

	UT_DEBUGMSG(("range=(location=%lu,length=%lu) [aString length]=%lu\n",
		static_cast<unsigned long>(selRange.location),
		static_cast<unsigned long>(selRange.length),
		static_cast<unsigned long>([incoming length])));
	/*
		Steal code from the selection handling code in XP land. We have the AV_View
		so everything is here.
	 */

	if (m_pFrame) {
	if (FV_View * pView = static_cast<FV_View *>(m_pFrame->getCurrentView())) {
		PT_DocPosition oldPos = pView->getPoint();

		if (!pView->isSelectionEmpty()) {
			PT_DocPosition anchor = pView->getSelectionAnchor();
			if (anchor < oldPos)
				oldPos = anchor;
		}

		ev_CocoaKeyboard * pCocoaKeyboard = static_cast<ev_CocoaKeyboard *>(m_pFrame->getKeyboard());
		if (pCocoaKeyboard)
			pCocoaKeyboard->insertTextEvent(pView, incoming);

		pView->cmdSelect(oldPos, pView->getPoint());
		m_hasMarkedText = YES;
	}
	}
}

- (void)unmarkText
{
	/* AppKit calls unmarkText to accept/commit the current marked composition,
	 * NOT to delete it: collapse selection to end of the composed text. */
	if (m_hasMarkedText && m_pFrame) {
		if (FV_View * pView = static_cast<FV_View *>(m_pFrame->getCurrentView())) {
			if (!pView->isSelectionEmpty()) {
				PT_DocPosition endPos = pView->getPoint();
				PT_DocPosition anchor = pView->getSelectionAnchor();
				if (anchor > endPos)
					endPos = anchor;
				pView->moveInsPtTo(endPos);
			}
		}
	}
	[XAP_CocoaToolPalette setPreviewText:@""];
	m_selectedRange = NSMakeRange(NSNotFound, 0);
	m_markedRange = NSMakeRange(NSNotFound, 0);
	m_hasMarkedText = NO;
}

- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText
{
	return [NSArray array];
}

@end
