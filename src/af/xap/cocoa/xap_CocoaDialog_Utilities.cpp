/* AbiWord
 * Copyright (C) 2002-2005 Hubert Figuiere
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
#import <objc/runtime.h>

#include <cstring>

#include "xap_CocoaDialog_Utilities.h"

void _SetNSControlLabel (id control, const char *label)
{
 	char buf [1024];
	NSString*	str;

	_convertLabelToMac(buf, sizeof (buf), label);

	str = [[NSString alloc] initWithUTF8String:buf];

	if ([control isKindOfClass:[NSButton class]]
		|| [control isKindOfClass:[NSBox class]]
		|| [control isKindOfClass:[NSCell class]]
		|| [control isKindOfClass:[XAP_CocoaFormRow class]]) {
		[control setTitle:str];
	}
	else if ([control isKindOfClass:[NSTabViewItem class]]) {
		[control setLabel:str];
	}
	else if ([control isKindOfClass:[NSTextField class]]) {
		[control setStringValue:str];
	}
	else if ([control isKindOfClass:[NSWindow class]]) {
		[control setTitle:str];
	}
	else {
		NSLog(@"Unknown control type to localize: %@", [control class]);
	}
}


/** set the label of a NSControl
	\param control the control AppKit object
	\param label UT_UTF8String to set. It is a well formed XP label
	that will be converted.
	\note if the control object you pass is of an unknown type, the function will
	NSLog something on the console. Feel g_free to update the function if you want to
	handle that kind of object.
*/
void SetNSControlLabel (id control, const UT_UTF8String &label)
{
	_SetNSControlLabel(control, label.utf8_str());
}

void SetNSControlLabel (id control, const std::string &label)
{
	_SetNSControlLabel(control, label.c_str());
}

/*!
	Localize a control with a string from a string set
	
	\param control the control AppKit object
	\param pSS the string set
	\param stringID the string ID from the string set
	\seealso SetNSControlLabel
 */
void LocalizeControl (id control, const XAP_StringSet * pSS, XAP_String_Id stringId)
{
	std::string label;
	pSS->getValueUTF8(stringId, label);
	SetNSControlLabel(control, label);
}

/*!
	Fetch a string from the string set and return a NSString
	
	\param pSS the string set
	\param stringId the string id
	\return a NSString
 */
NSString* LocalizedString (const XAP_StringSet * pSS, XAP_String_Id stringId)
{
	std::string label;
	pSS->getValueUTF8(stringId, label);
	return [NSString stringWithUTF8String:label.c_str()];
}

/*!
	Append a menu item to the popup button
	
	\param menu the popup button
	\param pSS the string set
	\param stringId the string id
 */
void AppendLocalizedMenuItem (NSPopUpButton * menu, const XAP_StringSet * pSS, XAP_String_Id stringId, int tag)
{
	NSString * str = LocalizedString(pSS, stringId);

	[menu addItemWithTitle:str];

	[[menu lastItem] setTag:tag];
}

/*!
	Strip the '&' from the label
	
	\param buf the result buffer
	\param bufSize the allocated size for buf
	\param label the label to convert as an UT_String
 */
void _convertLabelToMac (char * buf, size_t bufSize, const char * label)
{
	UT_ASSERT(buf);
	UT_ASSERT(strlen(label) < bufSize);

	strncpy (buf, label, bufSize);
	buf[bufSize - 1] = '\0';
	if (char * tab = strchr(buf, '\t'))
		*tab = '\0';

	char * src, *dst;
	src = dst = buf;
	while (*src)
	{
		*dst = *src;
		src++;
		if (*dst != '&') {
			dst++;
		}
	}
	*dst = 0;
}

static NSMutableArray * s_sheetParents = nil;
static NSMutableArray * s_sheets = nil;

static void xap_modalEnsure(void)
{
	if (!s_sheetParents) {
		s_sheetParents = [[NSMutableArray alloc] init];
		s_sheets = [[NSMutableArray alloc] init];
	}
}

static NSWindow * xap_hostWindow(NSWindow * sheet)
{
	if ([s_sheets count])
		return [s_sheets lastObject];
	NSWindow * key = [NSApp keyWindow];
	if (key && key != sheet && [key isVisible])
		return key;
	NSWindow * main = [NSApp mainWindow];
	if (main && main != sheet)
		return main;
	for (NSWindow * window in [NSApp windows]) {
		if (window != sheet && [window isVisible] && [window canBecomeMainWindow])
			return window;
	}
	return nil;
}

void XAP_CocoaRunModal(NSWindow * window)
{
	if (!window)
		return;
	xap_modalEnsure();
	if ([s_sheets indexOfObjectIdenticalTo:window] != NSNotFound)
		return;

	NSWindow * parent = xap_hostWindow(window);
	while (parent && [parent attachedSheet] && [parent attachedSheet] != window)
		parent = [parent attachedSheet];
	if (!parent) {
		[window makeKeyAndOrderFront:nil];
		[NSApp runModalForWindow:window];
		return;
	}
	[s_sheetParents addObject:parent];
	[s_sheets addObject:window];
	/* Menu commands arrive from a block on the main queue. CFRunLoopRun
	 * on that stack never calls nextEventMatchingMask:, so the sheet is
	 * visible and the process sits in mach_msg. The hang report of
	 * 6 Dec 2026 (220 s) is that wait. Pump AppKit events the same way
	 * -[NSApplication run] does. A pop-up tracks inside sendEvent: and
	 * returns here without closing the sheet; only endSheet does.
	 */
	__block BOOL ended = NO;
	[parent beginSheet:window completionHandler:^(NSModalResponse) {
		ended = YES;
		NSEvent * wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
		                                    location:NSZeroPoint
		                               modifierFlags:0
		                                   timestamp:0
		                                windowNumber:0
		                                     context:nil
		                                     subtype:0
		                                       data1:0
		                                       data2:0];
		if (wake)
			[NSApp postEvent:wake atStart:YES];
	}];
	while (!ended) {
		@autoreleasepool {
			NSEvent * event = [NSApp nextEventMatchingMask:NSEventMaskAny
			                                      untilDate:[NSDate distantFuture]
			                                         inMode:NSDefaultRunLoopMode
			                                        dequeue:YES];
			if (event && [event type] != NSEventTypeApplicationDefined)
				[NSApp sendEvent:event];
		}
	}
	NSUInteger idx = [s_sheets indexOfObjectIdenticalTo:window];
	if (idx != NSNotFound) {
		[s_sheets removeObjectAtIndex:idx];
		if (idx < [s_sheetParents count])
			[s_sheetParents removeObjectAtIndex:idx];
	}
	[window orderOut:nil];
}

void XAP_CocoaStopModal(void)
{
	if ([s_sheets count]) {
		NSWindow * sheet = [s_sheets lastObject];
		NSWindow * parent = [s_sheetParents lastObject];
		[parent endSheet:sheet];
		return;
	}
	[NSApp stopModal];
}

static const char XAPRadioSourceCellKey = 0;
static const char XAPRadioGroupKey = 0;

static NSCell * xap_sourceCell(NSButton * button)
{
	id cell = objc_getAssociatedObject(button, &XAPRadioSourceCellKey);
	return [cell isKindOfClass:[NSCell class]] ? (NSCell *)cell : nil;
}

@interface XAP_CocoaRadioGroup (XAPRadioSync)
- (void)xap_cellTurnedOn:(NSCell *)cell;
- (void)xap_cell:(NSCell *)cell enabled:(BOOL)enabled;
@end

/* The nib cell stays the object the dialog already holds. Its state has to
 * move the visible button, because the dialog calls setState: on the cell.
 */
@interface XAP_CocoaRadioSourceCell : NSButtonCell
@end

@implementation XAP_CocoaRadioSourceCell

- (void)setState:(NSInteger)value
{
	[super setState:value];
	if (value != NSControlStateValueOn)
		return;
	id group = objc_getAssociatedObject(self, &XAPRadioGroupKey);
	if ([group isKindOfClass:[XAP_CocoaRadioGroup class]])
		[(XAP_CocoaRadioGroup *)group xap_cellTurnedOn:self];
}

- (void)setEnabled:(BOOL)enabled
{
	[super setEnabled:enabled];
	id group = objc_getAssociatedObject(self, &XAPRadioGroupKey);
	if ([group isKindOfClass:[XAP_CocoaRadioGroup class]])
		[(XAP_CocoaRadioGroup *)group xap_cell:self enabled:enabled];
}

@end

/* setState on a radio button calls back into the group. */
static BOOL s_xapSelecting = NO;

@implementation XAP_CocoaRadioButton

- (void)setState:(NSInteger)value
{
	[super setState:value];
	if (value != NSControlStateValueOn || s_xapSelecting)
		return;
	if ([[self superview] isKindOfClass:[XAP_CocoaRadioGroup class]])
		[(XAP_CocoaRadioGroup *)[self superview] xap_selectButton:self];
}

- (BOOL)sendAction:(SEL)action to:(id)target
{
	if ([[self superview] isKindOfClass:[XAP_CocoaRadioGroup class]])
		[(XAP_CocoaRadioGroup *)[self superview] xap_selectButton:self];
	return [super sendAction:action to:target];
}

@end

@implementation XAP_CocoaRadioGroup

+ (XAP_CocoaRadioGroup *)groupByReplacingMatrix:(id)control
{
	if ([control isKindOfClass:[XAP_CocoaRadioGroup class]]) {
		[(XAP_CocoaRadioGroup *)control xap_indexButtons];
		return control;
	}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	NSMatrix * matrix = control;
	if (![matrix isKindOfClass:[NSMatrix class]] || ![matrix superview])
		return (XAP_CocoaRadioGroup *)matrix;

	NSView * parent = [matrix superview];
	XAP_CocoaRadioGroup * group = [[XAP_CocoaRadioGroup alloc] initWithFrame:[matrix frame]];
	[group setAutoresizingMask:[matrix autoresizingMask]];
	NSInteger cols = [matrix numberOfColumns];
	NSInteger rows = [matrix numberOfRows];
	if (cols < 1)
		cols = 1;
	group->m_cols = cols;
	group->m_rows = rows > 0 ? rows : 1;
	NSInteger index = 0;
	for (NSInteger row = 0; row < rows; row++) {
		for (NSInteger col = 0; col < [matrix numberOfColumns]; col++) {
			NSCell * cell = [matrix cellAtRow:row column:col];
			/* A disabled cell with no action is a grid spacer. The tab
			 * alignment matrix uses one so the last row stays even.
			 */
			if (!cell || (![cell isEnabled] && ![cell action]))
				continue;
			if ([cell class] == [NSButtonCell class])
				object_setClass(cell, [XAP_CocoaRadioSourceCell class]);
			objc_setAssociatedObject(cell, &XAPRadioGroupKey, group, OBJC_ASSOCIATION_ASSIGN);
			/* A modern NSButton draws its own title. Putting the matrix cell
			 * in with setCell: leaves that title on the cell, so the button
			 * is blank. Each cell also has its own action; the matrix often has none.
			 */
			NSButton * button = [[NSButton alloc] initWithFrame:[matrix cellFrameAtRow:row column:col]];
			[button setButtonType:NSButtonTypeRadio];
			[button setTitle:[cell title] ? [cell title] : @""];
			if ([cell font])
				[button setFont:[cell font]];
			[button setControlSize:[cell controlSize]];
			[button setAlignment:NSTextAlignmentLeft];
			[button setImagePosition:NSImageLeft];
			[button setTag:[cell tag]];
			[button setState:[cell state]];
			[button setEnabled:[cell isEnabled]];
			[button setTarget:group];
			[button setAction:@selector(xapRadioClicked:)];
			[button setAutoresizingMask:NSViewNotSizable];
			objc_setAssociatedObject(button, &XAPRadioSourceCellKey, cell, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
			objc_setAssociatedObject(button, @selector(selectedRow), @(index), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
			[group addSubview:button];
			index++;
		}
	}
	[parent addSubview:group positioned:NSWindowAbove relativeTo:matrix];
	[matrix removeFromSuperview];
#pragma clang diagnostic pop
	return group;
}

- (void)dealloc
{
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSCell * cell = xap_sourceCell((NSButton *)sub);
		if (cell)
			objc_setAssociatedObject(cell, &XAPRadioGroupKey, nil, OBJC_ASSOCIATION_ASSIGN);
	}
}

- (void)xap_cellTurnedOn:(NSCell *)cell
{
	if (m_syncing)
		return;
	m_syncing = YES;
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		NSCell * source = xap_sourceCell(button);
		BOOL on = (source == cell);
		[button setState:on ? NSControlStateValueOn : NSControlStateValueOff];
		if (source && !on && [source state] != NSControlStateValueOff)
			[source setState:NSControlStateValueOff];
	}
	m_syncing = NO;
}

- (void)xap_cell:(NSCell *)cell enabled:(BOOL)enabled
{
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		if (xap_sourceCell(button) == cell)
			[button setEnabled:enabled];
	}
}

- (BOOL)isFlipped
{
	/* Cell frames come from NSMatrix, whose origin is the top left. */
	return YES;
}

- (void)xap_selectButton:(NSButton *)chosen
{
	if (m_syncing || !chosen)
		return;
	s_xapSelecting = YES;
	m_syncing = YES;
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		NSInteger want = (button == chosen) ? NSControlStateValueOn : NSControlStateValueOff;
		if ([button state] != want)
			[button setState:want];
		NSCell * source = xap_sourceCell(button);
		if (source && [source state] != want)
			[source setState:want];
	}
	m_syncing = NO;
	s_xapSelecting = NO;
}

- (void)xap_indexButtons
{
	NSMutableArray * buttons = [NSMutableArray array];
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSButton class]])
			[buttons addObject:sub];
	}
	[buttons sortUsingComparator:^NSComparisonResult(NSButton * a, NSButton * b) {
		CGFloat ay = NSMinY([a frame]);
		CGFloat by = NSMinY([b frame]);
		if (fabs(ay - by) > 0.5)
			return ay < by ? NSOrderedAscending : NSOrderedDescending;
		CGFloat ax = NSMinX([a frame]);
		CGFloat bx = NSMinX([b frame]);
		if (fabs(ax - bx) < 0.5)
			return NSOrderedSame;
		return ax < bx ? NSOrderedAscending : NSOrderedDescending;
	}];
	NSInteger index = 0;
	CGFloat firstY = CGFLOAT_MAX;
	NSInteger firstRow = 0;
	for (NSButton * button in buttons) {
		CGFloat y = NSMinY([button frame]);
		if (firstY == CGFLOAT_MAX)
			firstY = y;
		if (fabs(y - firstY) < 1.0)
			firstRow++;
		objc_setAssociatedObject(button, @selector(selectedRow), @(index), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		index++;
	}
	if (m_cols < 1)
		m_cols = firstRow > 0 ? firstRow : 1;
	m_rows = (m_cols > 0) ? ((index + m_cols - 1) / m_cols) : index;
}

- (void)awakeFromNib
{
	[self xap_indexButtons];
}

- (void)xap_syncFromSourceCells
{
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		NSCell * cell = xap_sourceCell(button);
		if (!cell)
			continue;
		NSString * title = [cell title] ? [cell title] : @"";
		if (![[button title] isEqualToString:title])
			[button setTitle:title];
		[button setTag:[cell tag]];
		[button setEnabled:[cell isEnabled]];
	}
}

- (void)viewWillDraw
{
	[self xap_syncFromSourceCells];
	[super viewWillDraw];
}

- (IBAction)xapRadioClicked:(id)sender
{
	if (![sender isKindOfClass:[NSButton class]])
		return;
	NSButton * chosen = (NSButton *)sender;
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSButton class]])
			[(NSButton *)sub setState:(sub == chosen) ? NSControlStateValueOn : NSControlStateValueOff];
	}
	NSCell * cell = xap_sourceCell(chosen);
	SEL action = cell ? [cell action] : nil;
	if (cell)
		[cell setState:NSControlStateValueOn];
	if (!action)
		return;
	[chosen setTag:[cell tag]];
	[NSApp sendAction:action to:[cell target] from:chosen];
}

- (NSButton *)xap_selectedButton
{
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSButton class]] && [(NSButton *)sub state] == NSControlStateValueOn)
			return (NSButton *)sub;
	}
	return nil;
}

- (NSCell *)selectedCell
{
	NSButton * button = [self xap_selectedButton];
	NSCell * cell = xap_sourceCell(button);
	if (cell)
		return cell;
	/* Nib buttons are the outlets. Callers compare this pointer and read its tag. */
	return (NSCell *)button;
}

- (void)selectCellWithTag:(NSInteger)tag
{
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		NSCell * cell = xap_sourceCell(button);
		NSInteger cellTag = cell ? [cell tag] : [button tag];
		[button setState:cellTag == tag ? NSControlStateValueOn : NSControlStateValueOff];
	}
}

- (void)selectCell:(NSCell *)cell
{
	for (NSView * sub in [self subviews]) {
		if (![sub isKindOfClass:[NSButton class]])
			continue;
		NSButton * button = (NSButton *)sub;
		NSCell * source = xap_sourceCell(button);
		BOOL match = source ? (source == cell) : ([button cell] == cell);
		[button setState:match ? NSControlStateValueOn : NSControlStateValueOff];
	}
}

- (void)deselectAllCells
{
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSButton class]])
			[(NSButton *)sub setState:NSControlStateValueOff];
	}
}

- (NSInteger)xap_selectedIndex
{
	NSButton * button = [self xap_selectedButton];
	if (!button)
		return -1;
	NSNumber * index = objc_getAssociatedObject(button, @selector(selectedRow));
	return index ? [index integerValue] : -1;
}

- (NSInteger)selectedColumn
{
	NSInteger index = [self xap_selectedIndex];
	if (index < 0)
		return -1;
	NSInteger cols = m_cols > 0 ? m_cols : 1;
	return index % cols;
}

- (NSInteger)selectedRow
{
	NSInteger index = [self xap_selectedIndex];
	if (index < 0)
		return -1;
	NSInteger cols = m_cols > 0 ? m_cols : 1;
	return index / cols;
}

- (void)setEnabled:(BOOL)enabled
{
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSControl class]])
			[(NSControl *)sub setEnabled:enabled];
	}
}

@end

static XAP_CocoaRadioGroup * xap_radioGroup(id sender)
{
	if ([sender isKindOfClass:[XAP_CocoaRadioGroup class]])
		return sender;
	if ([[sender superview] isKindOfClass:[XAP_CocoaRadioGroup class]])
		return (XAP_CocoaRadioGroup *)[sender superview];
	return nil;
}

NSInteger XAP_CocoaRadioSelectedRow(id sender)
{
	XAP_CocoaRadioGroup * group = xap_radioGroup(sender);
	return group ? [group selectedRow] : 0;
}

NSCell * XAP_CocoaSenderCell(id sender)
{
	if ([sender isKindOfClass:[NSCell class]])
		return sender;
	if ([sender isKindOfClass:[NSButton class]]) {
		NSCell * source = xap_sourceCell((NSButton *)sender);
		if (source)
			return source;
	}
	if ([sender respondsToSelector:@selector(cell)])
		return [sender cell];
	if ([sender respondsToSelector:@selector(selectedCell)])
		return [sender selectedCell];
	return nil;
}

void XAP_CocoaReplaceRadioMatricesInView(NSView * view)
{
	for (NSView * sub in [[view subviews] copy]) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
		if ([sub isKindOfClass:[NSMatrix class]])
			[XAP_CocoaRadioGroup groupByReplacingMatrix:sub];
		else
			XAP_CocoaReplaceRadioMatricesInView(sub);
#pragma clang diagnostic pop
	}
}

@implementation XAP_CocoaFormRow

- (void)xap_buildFields
{
	NSRect frame = [self bounds];
	if (NSWidth(frame) < 1.0)
		frame.size.width = 180.0;
	if (NSHeight(frame) < 1.0)
		frame.size.height = 22.0;
	CGFloat labelW = MIN(90.0, NSWidth(frame) * 0.42);
	m_label = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, labelW, NSHeight(frame))];
	[m_label setEditable:NO];
	[m_label setSelectable:NO];
	[m_label setBezeled:NO];
	[m_label setDrawsBackground:NO];
	[m_label setBordered:NO];
	[m_label setAlignment:NSTextAlignmentRight];
	[m_label setAutoresizingMask:NSViewHeightSizable];
	[self addSubview:m_label];
	m_field = [[NSTextField alloc] initWithFrame:NSMakeRect(labelW + 6.0, 0, MAX(20.0, NSWidth(frame) - labelW - 6.0), NSHeight(frame))];
	[m_field setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
	[m_field setTarget:self];
	[m_field setAction:@selector(xapFieldChanged:)];
	[self addSubview:m_field];
}

- (void)xap_adoptFields
{
	if (m_label && m_field)
		return;
	NSMutableArray * fields = [NSMutableArray array];
	for (NSView * sub in [self subviews]) {
		if ([sub isKindOfClass:[NSTextField class]])
			[fields addObject:sub];
	}
	if ([fields count] >= 2) {
		m_label = fields[0];
		m_field = fields[1];
		[m_label setEditable:NO];
		[m_label setSelectable:NO];
		[m_label setBezeled:NO];
		[m_label setDrawsBackground:NO];
		[m_label setBordered:NO];
		if (![m_field action]) {
			[m_field setTarget:self];
			[m_field setAction:@selector(xapFieldChanged:)];
		}
		return;
	}
	[self xap_buildFields];
}

- (id)initWithCoder:(NSCoder *)coder
{
	/* Subviews arrive with the keyed archive. awakeFromNib adopts them. */
	return [super initWithCoder:coder];
}

- (void)awakeFromNib
{
	[self xap_adoptFields];
}

- (id)initWithFrame:(NSRect)frame
{
	if (!(self = [super initWithFrame:frame]))
		return nil;
	[self xap_buildFields];
	return self;
}

- (void)dealloc
{
}

- (void)setTitle:(NSString *)title
{
	[self xap_adoptFields];
	[m_label setStringValue:title ? title : @""];
}

- (NSString *)title
{
	return [m_label stringValue];
}

- (NSString *)stringValue
{
	[self xap_adoptFields];
	return [m_field stringValue];
}

- (void)setStringValue:(NSString *)value
{
	[self xap_adoptFields];
	[m_field setStringValue:value ? value : @""];
}

- (void)setEnabled:(BOOL)enabled
{
	[super setEnabled:enabled];
	[m_field setEnabled:enabled];
}

- (BOOL)acceptsFirstResponder
{
	return YES;
}

- (BOOL)becomeFirstResponder
{
	return [m_field becomeFirstResponder];
}

- (IBAction)xapFieldChanged:(id)sender
{
	(void)sender;
	[NSApp sendAction:[self action] to:[self target] from:self];
}

@end

NSArray * XAP_CocoaReplaceForm(id control)
{
	if ([control isKindOfClass:[XAP_CocoaFormRow class]])
		return @[control];
	if ([control isKindOfClass:[NSView class]]) {
		NSMutableArray * rows = [NSMutableArray array];
		for (NSView * sub in [control subviews]) {
			if ([sub isKindOfClass:[XAP_CocoaFormRow class]])
				[rows addObject:sub];
		}
		if ([rows count]) {
			[rows sortUsingComparator:^NSComparisonResult(NSView * a, NSView * b) {
				CGFloat ay = NSMinY([a frame]);
				CGFloat by = NSMinY([b frame]);
				if (fabs(ay - by) < 0.5)
					return NSOrderedSame;
				/* An unflipped parent keeps the first row at the top. */
				return ay > by ? NSOrderedAscending : NSOrderedDescending;
			}];
			return rows;
		}
	}
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	NSForm * form = control;
	if (![form isKindOfClass:[NSForm class]] || ![form superview])
		return nil;
	NSView * parent = [form superview];
	NSMutableArray * rows = [NSMutableArray array];
	NSInteger count = [form numberOfRows];
	id target = [form target];
	SEL action = [form action];
	for (NSInteger row = 0; row < count; row++) {
		NSFormCell * cell = [form cellAtRow:row column:0];
		NSRect frame = [form cellFrameAtRow:row column:0];
		NSRect formFrame = [form frame];
		frame.origin.x += NSMinX(formFrame);
		/* NSForm is flipped, so row 0 sits at the top. An unflipped parent
		 * counts y from the bottom, which had swapped the rows.
		 */
		if ([parent isFlipped])
			frame.origin.y += NSMinY(formFrame);
		else
			frame.origin.y = NSMinY(formFrame) + (NSHeight(formFrame) - NSMaxY(frame));
		XAP_CocoaFormRow * field = [[XAP_CocoaFormRow alloc] initWithFrame:frame];
		[field setTitle:[cell title]];
		[field setStringValue:[cell stringValue]];
		[field setTag:[cell tag]];
		[field setTarget:target];
		[field setAction:action];
		[field setAutoresizingMask:[form autoresizingMask]];
		[parent addSubview:field];
		[rows addObject:field];
	}
	[form removeFromSuperview];
#pragma clang diagnostic pop
	return rows;
}

static char s_tableAppearanceAdapted;

/* Nibs archive a calibrated white table background. In Dark Aqua that
 * white stays on every other row while the text follows the window and
 * becomes light, so those rows look empty. */
static void XAP_CocoaAdaptTableAppearance(NSTableView * table)
{
	if (!table || objc_getAssociatedObject(table, &s_tableAppearanceAdapted))
		return;
	objc_setAssociatedObject(table, &s_tableAppearanceAdapted, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[table setBackgroundColor:[NSColor textBackgroundColor]];
	BOOL alternate = [table usesAlternatingRowBackgroundColors];
	[table setUsesAlternatingRowBackgroundColors:NO];
	[table setUsesAlternatingRowBackgroundColors:alternate];
	for (NSTableColumn * column in [table tableColumns]) {
		NSCell * cell = [column dataCell];
		if ([cell isKindOfClass:[NSTextFieldCell class]]) {
			NSTextFieldCell * text = (NSTextFieldCell *) cell;
			[text setDrawsBackground:NO];
			[text setTextColor:[NSColor labelColor]];
		}
	}
}

NSView * XAP_CocoaTableTextView(NSTableView * table, NSTableColumn * column, id value, NSFont * font, BOOL drawsBackground, NSColor * background)
{
	XAP_CocoaAdaptTableAppearance(table);
	NSString * ident = [column identifier];
	if (![ident length])
		ident = @"abi-cell";
	ident = [ident stringByAppendingString:@".abi"];
	NSTableCellView * cellView = [table makeViewWithIdentifier:ident owner:nil];
	NSTextField * view = nil;
	if (![cellView isKindOfClass:[NSTableCellView class]]) {
		cellView = [[NSTableCellView alloc] initWithFrame:NSZeroRect];
		[cellView setIdentifier:ident];
		view = [[NSTextField alloc] initWithFrame:NSZeroRect];
		[view setBordered:NO];
		[view setBezeled:NO];
		[view setEditable:NO];
		[view setSelectable:NO];
		[view setLineBreakMode:NSLineBreakByTruncatingTail];
		[view setTranslatesAutoresizingMaskIntoConstraints:NO];
		[cellView setTextField:view];
		[cellView addSubview:view];
		[NSLayoutConstraint activateConstraints:@[
			[view.leadingAnchor constraintEqualToAnchor:cellView.leadingAnchor constant:2],
			[view.trailingAnchor constraintEqualToAnchor:cellView.trailingAnchor constant:-2],
			[view.centerYAnchor constraintEqualToAnchor:cellView.centerYAnchor]
		]];
	} else {
		view = [cellView textField];
	}
	[view setDrawsBackground:drawsBackground];
	if (drawsBackground && background)
		[view setBackgroundColor:background];
	if (font)
		[view setFont:font];
	NSString * text = @"";
	if ([value isKindOfClass:[NSAttributedString class]])
		text = [(NSAttributedString *) value string];
	else if ([value isKindOfClass:[NSString class]])
		text = value;
	else if (value)
		text = [value description];
	[view setStringValue:text ? text : @""];
	return cellView;
}
