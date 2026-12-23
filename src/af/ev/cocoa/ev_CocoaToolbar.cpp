/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */
/* AbiSource Program Utilities
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2001-2003, 2009, 2011-2021 Hubert Figuière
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
#include <stdlib.h>

#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ev_CocoaToolbar.h"
#include "xap_Types.h"
#include "xap_CocoaApp.h"
#include "xap_CocoaFrame.h"
#include "ev_Toolbar_Actions.h"
#include "ev_Toolbar_Layouts.h"
#include "ev_Toolbar_Labels.h"
#include "ev_Toolbar_Control.h"
#include "ev_EditEventMapper.h"
#include "xap_CocoaToolbar_Icons.h"
#include "ev_CocoaToolbar_ViewListener.h"
#include "xav_View.h"
#include "xap_Prefs.h"
#include "xap_EncodingManager.h"
#include "ap_CocoaFrame.h"
#include "ap_FontMenu.h"
#include "xap_CocoaFrameImpl.h"
#include "gr_CocoaGraphics.h"
#include "pd_Style.h"
#include "pd_Document.h"
#include "pt_PieceTable.h"
#include "fv_View.h"
#include "pp_AttrProp.h"
#include "ap_Toolbar_Functions.h"
#include "ut_color.h"
#include "xap_App.h"
#include "xap_Toolbar_ControlFactory.h"

#import <Cocoa/Cocoa.h>
#import "xap_CocoaToolbarWindow.h"


@interface EV_CocoaToolbarTarget : NSObject
{
	EV_CocoaToolbar*	_xap;
}
- (void)dealloc;
- (void)setColor:(XAP_Toolbar_Id)tlbrid;
- (IBAction)aColor_FG:(id)sender;
- (IBAction)aColor_BG:(id)sender;
- (void)toolbarSelected:(id)sender;
- (void)abiApplyToolbarChoice:(XAP_Toolbar_Id)tlbrID text:(NSString *)text;
- (void)abiDeferToolbarChoice:(XAP_Toolbar_Id)tlbrID text:(NSString *)text;
- (void)fontMenuWillPop:(id)sender;
- (void)setXAPOwner:(EV_CocoaToolbar*)owner;
@end


static __unsafe_unretained id s_colorPanelTarget = nil;

@implementation EV_CocoaToolbarTarget

- (void)dealloc
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	if (s_colorPanelTarget == self) {
		s_colorPanelTarget = nil;
		if ([NSColorPanel sharedColorPanelExists]) {
			NSColorPanel * colorPanel = [NSColorPanel sharedColorPanel];
			[colorPanel setAction:nil];
			[colorPanel setTarget:nil];
		}
	}
}


- (void)setXAPOwner:(EV_CocoaToolbar*)owner
{
	_xap = owner;
}

- (void)setColor:(XAP_Toolbar_Id)tlbrid
{
	if (!_xap)
		return;
	NSColor * color = [[NSColorPanel sharedColorPanel] color];
	UT_RGBColor rgbclr;
	GR_CocoaGraphics::_utNSColorToRGBColor(color, rgbclr);
	
	UT_HashColor hash;

	const char * color_string = hash.setColor(rgbclr);
	if (color_string)
	{
		UT_UCS4String color_data(color_string);

		const UT_UCS4Char * pData = color_data.ucs4_str();
		UT_uint32 dataLength = static_cast<UT_uint32>(color_data.length());

		_xap->toolbarEvent(tlbrid, pData, dataLength);
	}
}

- (IBAction)aColor_FG:(id)sender
{
	UT_UNUSED(sender);
	[self setColor:AP_TOOLBAR_ID_COLOR_FORE];
}

- (IBAction)aColor_BG:(id)sender
{
	UT_UNUSED(sender);
	[self setColor:AP_TOOLBAR_ID_COLOR_BACK];
}

- (void)fontMenuWillPop:(id)sender
{
	UT_UNUSED(sender);
	if (_xap)
		_xap->refillFontMenu();
}

- (void)abiApplyToolbarChoice:(XAP_Toolbar_Id)tlbrID text:(NSString *)text
{
	if (!_xap || ![text length])
		return;
	if (tlbrID == AP_TOOLBAR_ID_FMT_STYLE) {
		const char * key = pt_PieceTable::s_getUnlocalisedStyleName([text UTF8String]);
		if (key)
			text = [NSString stringWithUTF8String:key];
	}
	UT_UCS4String ucsText([text UTF8String]);
	_xap->toolbarEvent(tlbrID, ucsText.ucs4_str(), (UT_uint32)ucsText.length());
	if (XAP_Frame * pFrame = _xap->getFrame())
		pFrame->raise();
}

- (void)abiDeferToolbarChoice:(XAP_Toolbar_Id)tlbrID text:(NSString *)text
{
	/* The popup and the combo list send this action from the menu
	 * tracking session. raise() on that stack aborts.
	 */
	NSString * choice = [text copy];
	dispatch_async(dispatch_get_main_queue(), ^{
		[self abiApplyToolbarChoice:tlbrID text:choice];
	});
}

- (void)toolbarSelected:(id)sender
{
	UT_DEBUGMSG (("@EV_CocoaToolbarTarget (id)toolbarSelected:(id)sender\n"));
	if (!_xap)
		return;
	
	if ([sender isKindOfClass:[NSPopUpButton class]])
	{
		XAP_Toolbar_Id tlbrID = (XAP_Toolbar_Id)[sender tag];
		[self abiDeferToolbarChoice:tlbrID text:[sender titleOfSelectedItem]];
	}
	else if ([sender isKindOfClass:[NSButton class]])
	{
		XAP_Toolbar_Id tlbrID = (XAP_Toolbar_Id)[sender tag];

		switch (tlbrID) {
		case AP_TOOLBAR_ID_COLOR_FORE:
		case AP_TOOLBAR_ID_COLOR_BACK:
			{
				NSColorPanel * colorPanel = [NSColorPanel sharedColorPanel];

				// ?? [NSColorPanel setPickerMask:(NSColorPanelRGBModeMask|NSColorPanelWheelModeMask|NSColorPanelGrayModeMask)];

				[colorPanel setAction:nil];
				[colorPanel setTarget:nil];

				if (tlbrID == AP_TOOLBAR_ID_COLOR_FORE)
				{
					[colorPanel setAction:@selector(aColor_FG:)];
				}
				else
				{
					[colorPanel setAction:@selector(aColor_BG:)];
				}
				if (_xap)
				{
					if (EV_Toolbar_LabelSet * pLabelSet = const_cast<EV_Toolbar_LabelSet *>(_xap->getToolbarLabelSet()))
					if (EV_Toolbar_Label * pLabel = pLabelSet->getLabel(tlbrID))
					{
						if (const char * szTitle = pLabel->getToolbarLabel())
							[colorPanel setTitle:[NSString stringWithUTF8String:szTitle]];
					}
					if (AP_CocoaFrame * pFrame = _xap->getFrame())
					{
						if (FV_View * pView = static_cast<FV_View *>(pFrame->getCurrentView()))
						{
							PP_PropertyVector props;
							if (pView->getCharFormat(props))
							{
								const char * prop = (tlbrID == AP_TOOLBAR_ID_COLOR_BACK) ? "bgcolor" : "color";
								const std::string & sz = PP_getAttribute(prop, props);
								UT_RGBColor rgb;
								if (!sz.empty() && sz != "transparent" && rgb.setColor(sz.c_str()))
									[colorPanel setColor:GR_CocoaGraphics::_utRGBColorToNSColor(rgb)];
							}
						}
					}
				}
				[colorPanel orderFront:self];
				[colorPanel setTarget:self];
				s_colorPanelTarget = self;
			}
			break;

		default:
			{
				const UT_UCS4Char * pData = nullptr;
				UT_uint32 dataLength = 0;
		
				_xap->toolbarEvent(tlbrID, pData, dataLength);
			}
			break;
		}
	}
	else if ([sender isKindOfClass:[NSComboBox class]])
	{
		XAP_Toolbar_Id tlbrID = (XAP_Toolbar_Id)[sender tag];

	    if (tlbrID == AP_TOOLBAR_ID_FMT_SIZE)
		{
			int size = [sender intValue];

			if (size < 1)
				size = 1;

			[self abiDeferToolbarChoice:tlbrID text:[NSString stringWithFormat:@"%d", size]];
		}
		else
		{
			NSComboBox * cbZoom = (NSComboBox *) sender;

			NSString * value = [cbZoom stringValue];
			NSArray * values = [cbZoom objectValues];

			if (![values containsObject:value])
			{
				int size = [cbZoom intValue];

				if (size < 1)
					size = 1;    // TODO: ??
				if (size > 1000)
					size = 1000; // TODO: ??

				value = [NSString stringWithFormat:@"%d", size];
			}
			[self abiDeferToolbarChoice:tlbrID text:value];
		}
	}
	else
	{
		UT_DEBUGMSG (("Unexpected object class\n"));
		UT_ASSERT (UT_SHOULD_NOT_HAPPEN);
	}
}
@end


/*****************************************************************/


EV_CocoaToolbar::EV_CocoaToolbar(AP_CocoaFrame * pCocoaFrame,
							   const char * szToolbarLayoutName,
							   const char * szToolbarLabelSetName)
	: EV_Toolbar(XAP_App::getApp()->getEditMethodContainer(),
				 szToolbarLayoutName,
				 szToolbarLabelSetName),
	  m_pCocoaFrame(pCocoaFrame),
	  m_pBoundView(nullptr)
{
	m_pViewListener = nullptr;
	m_wToolbar = nil;
	m_superView = nil;
	m_lid = 0;							// view listener id
	m_target = [[EV_CocoaToolbarTarget alloc] init];
	[m_target setXAPOwner:this];
}

EV_CocoaToolbar::~EV_CocoaToolbar(void)
{
	_releaseListener();
	if (m_target) {
		[m_target setXAPOwner:nullptr];
		[[NSNotificationCenter defaultCenter] removeObserver:m_target];
	}
	m_target = nil;
	m_wToolbar = nil;
}


NSButton * EV_CocoaToolbar::_makeToolbarButton (int type, EV_Toolbar_Label * pLabel, 
												XAP_Toolbar_Id tlbrid, NSView *parent,
												CGFloat& btnX)
{
	const CGFloat BTN_WIDTH = getButtonWidth ();
	const CGFloat BTN_HEIGHT = getButtonHeight ();

	NSButton * btn = nil;
	
	NSRect btnFrame;
	btnFrame.origin.x = btnX;
	btnFrame.origin.y = 0;
	btnFrame.size.width = BTN_WIDTH;
	btnFrame.size.height = BTN_HEIGHT;
	btnX += BTN_WIDTH;
	
	switch (type) {
	case EV_TBIT_PushButton:
		{
			btn = [[XAP_CocoaToolbarButton alloc] initWithFrame:btnFrame];

			[btn setButtonType:NSButtonTypeMomentaryPushIn];
		}
		break;

	case EV_TBIT_ToggleButton:
	case EV_TBIT_GroupButton:
		{
			btn = [[XAP_CocoaToolbarButton alloc] initWithFrame:btnFrame];

			[btn setButtonType:NSButtonTypePushOnPushOff];

			NSButtonCell * cell = (NSButtonCell *) [btn cell];

			[cell setShowsStateBy:NSNoCellMask];
			[cell setHighlightsBy:NSNoCellMask];
		}
		break;
	default:
		UT_ASSERT (UT_SHOULD_NOT_HAPPEN);
	}
	if (btn) {
		/* NSBezelStyleRegularSquare is NSBezelStyleFlexiblePush: its height grows
		 * with the image and every button ends up stacked on the same point.
		 */
		[btn setBezelStyle:NSBezelStyleSmallSquare];
		[btn setBordered:NO];
		[btn setImagePosition:NSImageOnly];
		[btn setImageScaling:NSImageScaleProportionallyDown];
		[btn setAutoresizingMask:NSViewNotSizable];
		[btn setFrame:btnFrame];
		[btn setTag:(int)tlbrid];
		[btn setTarget:m_target];
		[btn setAction:@selector(toolbarSelected:)];

		UT_ASSERT(g_ascii_strcasecmp(pLabel->getIconName(),"NoIcon")!=0);
		NSImage* wPixmap =
			static_cast<XAP_CocoaApp*>(XAP_App::getApp())->getToolbarIcons()->getPixmapForIcon(pLabel->getIconName());		// autoreleased
		UT_ASSERT(wPixmap);
		[btn setImage:wPixmap];
		/* Light mode uses AppKit's inactive image. Dark mode is drawn
		 * by XAP_CocoaToolbarButton, which keeps a quieter icon.
		 */
		[[btn cell] setImageDimsWhenDisabled:YES];

		if (const char * szToolTip = pLabel->getToolTip())
		{
			NSString * tip = [NSString stringWithUTF8String:szToolTip];
			[btn setToolTip:tip];
			[btn setAccessibilityLabel:tip];
		}

		[parent addSubview:btn];
		[btn setFrame:btnFrame];
	}
	return btn;
}

bool EV_CocoaToolbar::toolbarEvent(XAP_Toolbar_Id tlbrid,
									 const UT_UCS4Char * pData,
									 UT_uint32 dataLength)

{
	// user selected something from this toolbar.
	// invoke the appropriate function.
	// return true iff handled.

	const EV_Toolbar_ActionSet * pToolbarActionSet = XAP_App::getApp()->getToolbarActionSet();
	UT_ASSERT(pToolbarActionSet);

	const EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(tlbrid);
	UT_ASSERT(pAction);

	AV_View * pView = m_pCocoaFrame->getCurrentView();

	// make sure we ignore presses on "down" group buttons
	if (pAction->getItemType() == EV_TBIT_GroupButton)
	{
		const char * szState = nullptr;
		EV_Toolbar_ItemState tis = pAction->getToolbarItemState(pView,&szState);

		if (EV_TIS_ShouldBeToggled(tis))
		{
			NSButton * item = [m_wToolbar viewWithTag:tlbrid];
			if ([item isKindOfClass:[NSButton class]])
				[item setState:NSControlStateValueOn];
			return true;
		}
	}

	const char * szMethodName = pAction->getMethodName();
	if (!szMethodName)
		return false;
	
	const EV_EditMethodContainer * pEMC = XAP_App::getApp()->getEditMethodContainer();
	UT_ASSERT(pEMC);

	EV_EditMethod * pEM = pEMC->findEditMethodByName(szMethodName);
	UT_ASSERT(pEM);						// make sure it's bound to something

	invokeToolbarMethod(pView, pEM, pData, dataLength);
	return true;
}


/*!
 * This method destroys the container widget here and returns the position in
 * the overall vbox container.
 */
UT_sint32 EV_CocoaToolbar::destroy(void)
{
	_releaseListener();
	if (m_wToolbar)
		[m_wToolbar removeFromSuperview];
	m_wToolbar = nil;
	return 0;
}

/*!
 * This method rebuilds the toolbar and places it in the position it previously
 * occupied.
 */
void EV_CocoaToolbar::rebuildToolbar(UT_sint32 /*oldpos*/)
{
	synthesize();
	AV_View * pView = getFrame() ? getFrame()->getCurrentView() : nullptr;
	if (pView)
		bindListenerToView(pView);
}

@interface EV_CocoaToolbarView : NSView
{
	BOOL m_lockingLayout;
}
- (void)layout;
- (NSSize)intrinsicContentSize;
@end

@implementation EV_CocoaToolbarView

- (void)layout
{
	/* Keep the frames assigned in synthesize(). The default layout pass
	 * applies flexible button constraints and piles every control at the origin.
	 */
	if (m_lockingLayout)
		return;
	NSArray * subs = [[self subviews] copy];
	NSUInteger n = [subs count];
	NSRect * saved = n ? (NSRect *) malloc(sizeof(NSRect) * n) : nullptr;
	for (NSUInteger i = 0; i < n; i++)
		saved[i] = [[subs objectAtIndex:i] frame];
	NSRect mine = [self frame];

	m_lockingLayout = YES;
	[super layout];
	[self setFrame:mine];
	for (NSUInteger i = 0; i < n; i++)
	{
		NSView * sub = [subs objectAtIndex:i];
		[sub setAutoresizingMask:NSViewNotSizable];
		[sub setFrame:saved[i]];
	}
	m_lockingLayout = NO;

	free(saved);
}

- (NSSize)intrinsicContentSize
{
	return [self frame].size;
}

@end

bool EV_CocoaToolbar::synthesize(void)
{
	// TODO: rationalize those as static members of the class.
//	const CGFloat BTN_WIDTH = getButtonWidth ();
	const CGFloat BTN_HEIGHT = getButtonHeight ();

	// create a Cocoa toolbar from the info provided.
	CGFloat btnX = 0;
	const EV_Toolbar_ActionSet * pToolbarActionSet = XAP_App::getApp()->getToolbarActionSet();
	UT_ASSERT(pToolbarActionSet);

	XAP_Toolbar_ControlFactory * pFactory = XAP_App::getApp()->getControlFactory();
	UT_ASSERT(pFactory);
	
	UT_uint32 nrLabelItemsInLayout = m_pToolbarLayout->getLayoutItemCount();
	UT_ASSERT(nrLabelItemsInLayout > 0);


	NSRect viewBounds;
	viewBounds.origin.x = 0.0f;
	viewBounds.origin.y = 0.0f;
	viewBounds.size.width  = 0.0f;
	viewBounds.size.height = getToolbarHeight();

	m_wToolbar = [[EV_CocoaToolbarView alloc] initWithFrame:viewBounds];

	[m_wToolbar setAutoresizingMask:NSViewNotSizable];
	[m_wToolbar setAutoresizesSubviews:NO];

//
// Make the toolbar a destination for drops
//
	for (UT_uint32 k=0; (k < nrLabelItemsInLayout); k++)
	{
		EV_Toolbar_LayoutItem * pLayoutItem = m_pToolbarLayout->getLayoutItem(k);
		UT_ASSERT(pLayoutItem);

		XAP_Toolbar_Id tlbrID = pLayoutItem->getToolbarId();
		EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(tlbrID);
		UT_ASSERT(pAction);
		EV_Toolbar_Label * pLabel = m_pToolbarLabelSet->getLabel(tlbrID);
		UT_ASSERT(pLabel);

		switch (pLayoutItem->getToolbarLayoutFlags())
		{
		case EV_TLF_Normal:
		{
			const char * szToolTip = pLabel->getToolTip();
			if (!szToolTip || !*szToolTip)
				szToolTip = pLabel->getStatusMsg();

			switch (pAction->getItemType())
			{
			case EV_TBIT_PushButton:
				_makeToolbarButton (EV_TBIT_PushButton, pLabel, tlbrID, m_wToolbar, btnX);
			break;

			case EV_TBIT_ToggleButton:
			case EV_TBIT_GroupButton:
				_makeToolbarButton (pAction->getItemType(), pLabel, tlbrID, m_wToolbar, btnX);
				break;

			case EV_TBIT_EditText:
				break;
					
			case EV_TBIT_DropDown:
				break;
					
			case EV_TBIT_ComboBox:
			{
				EV_Toolbar_Control * pControl = pFactory->getControl(this, tlbrID);
				UT_ASSERT(pControl);

				bool bIsCombo = true;

				CGFloat fWidth = 100;

				if (pControl)
				{
					fWidth = pControl->getPixelWidth();
				}
				switch (tlbrID)
				{
				case AP_TOOLBAR_ID_ZOOM:
					fWidth = 130;
					break;
				case AP_TOOLBAR_ID_FMT_STYLE:
					fWidth = 180;
					bIsCombo = false;
					break;
				case AP_TOOLBAR_ID_FMT_FONT:
					fWidth = 180;
					bIsCombo = false;
					break;
				case AP_TOOLBAR_ID_FMT_SIZE:
					fWidth = 55;
					break;
				default:
					UT_DEBUGMSG(("WARNING: adding combo control with default width.\n"));
					break;
				}

				NSRect btnFrame;
				btnFrame.origin.x = btnX + 1.0f;
				btnFrame.size.width = fWidth;
				btnFrame.size.height = (bIsCombo ? 26.0f : 25.0f);
				btnFrame.origin.y = rintf((BTN_HEIGHT - 26.0f) / 2.0f /* - (bIsCombo ? 0.0f : 1.0f) */);

				NSComboBox * comboBox = nil;
				NSPopUpButton * popupButton = nil;

				if (bIsCombo)
				{
					comboBox = [[NSComboBox alloc] initWithFrame:btnFrame];
					UT_ASSERT(comboBox);

					[m_wToolbar addSubview:comboBox];

					// [comboBox setFont:[NSFont systemFontOfSize:[NSFont smallSystemFontSize]]];

					[comboBox setTag:(int)tlbrID];
					[comboBox setEditable:YES];
					[comboBox setTarget:m_target];
					[comboBox setAction:@selector(toolbarSelected:)];
					if (szToolTip && *szToolTip)
					{
						NSString * tip = [NSString stringWithUTF8String:szToolTip];
						[comboBox setToolTip:tip];
						[comboBox setAccessibilityLabel:tip];
					}

					btnX += [comboBox frame].size.width;
				}
				else
				{
					popupButton = [[NSPopUpButton alloc] initWithFrame:btnFrame pullsDown:NO];
					UT_ASSERT(popupButton);

					[m_wToolbar addSubview:popupButton];

					[popupButton setTag:(int)tlbrID];
					[popupButton setTarget:m_target];
					[popupButton setAction:@selector(toolbarSelected:)];
					if (szToolTip && *szToolTip)
					{
						NSString * tip = [NSString stringWithUTF8String:szToolTip];
						[popupButton setToolTip:tip];
						[popupButton setAccessibilityLabel:tip];
					}

					btnX += [popupButton frame].size.width;
				}

				/* populate it
				 */
				if (tlbrID == AP_TOOLBAR_ID_FMT_SIZE)
				{
					/* AbiWord's other platforms have a bug that the comboboxes in the toolbars
					 * can't be edited and to get around this the comboboxes have a lot of values
					 * to choose from.
					 */
					[comboBox addItemWithObjectValue:@"72"];
					[comboBox addItemWithObjectValue:@"36"];
					[comboBox addItemWithObjectValue:@"24"];
					[comboBox addItemWithObjectValue:@"18"];
					[comboBox addItemWithObjectValue:@"16"];
					[comboBox addItemWithObjectValue:@"14"];
					[comboBox addItemWithObjectValue:@"12"];
					[comboBox addItemWithObjectValue:@"10"];
					[comboBox addItemWithObjectValue:@"8" ];

					[comboBox selectItemAtIndex:0];
					[comboBox setObjectValue:[comboBox objectValueOfSelectedItem]];

					[comboBox setNumberOfVisibleItems:9];
				}
				else if (pControl && tlbrID != AP_TOOLBAR_ID_FMT_FONT)
				{
					pControl->populate();

					const UT_GenericVector<const char*> * v = pControl->getContents();
					UT_ASSERT(v);

					if (v)
					{
						UT_uint32 items = v->getItemCount();
						for (UT_uint32 m=0; m < items; m++)
						{
							const char * sz = v->getNthItem(m);
							if (!sz)
								continue;

							if (popupButton && AP_fontMenuIsSeparator(sz))
							{
								[[popupButton menu] addItem:[NSMenuItem separatorItem]];
								continue;
							}
							NSString * str = [NSString stringWithUTF8String:sz];
							if (!str)
								continue;
							if (comboBox)
								[comboBox addItemWithObjectValue:str];
							else
								[popupButton addItemWithTitle:str];
						}
						if (items > 0)
						{
							if (comboBox)
							{
								[comboBox selectItemAtIndex:0];
								[comboBox setObjectValue:[comboBox objectValueOfSelectedItem]];

								[comboBox setNumberOfVisibleItems:9];
							}
							else
							{
								[popupButton selectItemAtIndex:0];
							}
						}
					}
				}
				if (tlbrID == AP_TOOLBAR_ID_FMT_FONT && popupButton)
				{
					[[NSNotificationCenter defaultCenter] addObserver:m_target
						selector:@selector(fontMenuWillPop:)
						name:NSPopUpButtonWillPopUpNotification
						object:popupButton];
				}
				// for now, we never repopulate, so can just toss it
				DELETEP(pControl);
			}
			break;

			case EV_TBIT_ColorFore:
			case EV_TBIT_ColorBack:
				_makeToolbarButton (EV_TBIT_PushButton, pLabel, tlbrID, m_wToolbar, btnX);
			break;
				
			case EV_TBIT_StaticLabel:
				// TODO do these...
				break;
					
			case EV_TBIT_Spacer:
				break;
					
			case EV_TBIT_BOGUS:
			default:
				UT_DEBUGMSG(("Toolbar item type is not built on Cocoa\n"));
//				UT_ASSERT(0);
				break;
			}
		// add item after bindings to catch widget returned to us
		}
		break;
			
		case EV_TLF_Spacer:
		{
			// Append to the vector even if spacer, to sync up with refresh
			// which expects each item in the layout to have a place in the
			// vector.
			NSRect btnFrame;
			btnFrame.origin.x = btnX + 1.0f;
			btnFrame.size.width = 1.0f;
			btnFrame.size.height = BTN_HEIGHT; 
			btnFrame.origin.y = (BTN_HEIGHT - btnFrame.size.height) / 2;
			btnX += btnFrame.size.width + 3.0f;
			
			NSBox * box = [[NSBox alloc] initWithFrame:btnFrame];
			UT_ASSERT(box);
			[box setBoxType:NSBoxSeparator];
			[m_wToolbar addSubview:box];
			break;
		}

		default:
			UT_ASSERT(0);
		}
	}
	viewBounds.size.width = btnX;
	viewBounds.size.height = getToolbarHeight();

	[m_wToolbar setFrame:viewBounds];
	[m_wToolbar invalidateIntrinsicContentSize];
	for (NSView * sub in [m_wToolbar subviews])
		[sub setAutoresizingMask:NSViewNotSizable];
	repopulateStyles();
	return true;
}

void EV_CocoaToolbar::_releaseListener(void)
{
	if (!m_pViewListener)
		return;
	if (m_pBoundView && m_pCocoaFrame && m_pCocoaFrame->getCurrentView() == m_pBoundView)
	{
		m_pBoundView->removeListener(m_lid);
	}
	m_pBoundView = nullptr;
	DELETEP(m_pViewListener);
	m_pViewListener = nullptr;
	m_lid = 0;
}
	
bool EV_CocoaToolbar::bindListenerToView(AV_View * pView)
{
	_releaseListener();
	if (!pView)
		return false;
	
	m_pViewListener = new EV_CocoaToolbar_ViewListener(this,pView);
	UT_ASSERT(m_pViewListener);

	bool bResult = pView->addListener(static_cast<AV_Listener *>(m_pViewListener),&m_lid);
	UT_ASSERT(bResult);
	if (bResult)
		m_pBoundView = pView;

	if (pView->isDocumentPresent()) {
		repopulateStyles();
		refreshToolbar(pView, AV_CHG_ALL);
	}
	return bResult;
}

bool EV_CocoaToolbar::refreshToolbar(AV_View * pView, AV_ChangeMask mask)
{
	// make the toolbar reflect the current state of the document
	// at the current insertion point or selection.
	
	const EV_Toolbar_ActionSet * pToolbarActionSet = XAP_App::getApp()->getToolbarActionSet();
	UT_ASSERT(pToolbarActionSet);

	ap_ToolbarFormatCacheBegin(pView);
	
	UT_uint32 nrLabelItemsInLayout = m_pToolbarLayout->getLayoutItemCount();
	for (UT_uint32 j=0; (j < nrLabelItemsInLayout); j++)
	{
		EV_Toolbar_LayoutItem * pLayoutItem = m_pToolbarLayout->getLayoutItem(j);
		UT_ASSERT(pLayoutItem);

		XAP_Toolbar_Id tlbrid = pLayoutItem->getToolbarId();
		EV_Toolbar_Action * pAction = pToolbarActionSet->getAction(tlbrid);
		UT_ASSERT(pAction);

		AV_ChangeMask maskOfInterest = pAction->getChangeMaskOfInterest();
		if ((maskOfInterest & mask) == 0)					// if this item doesn't care about
			continue;										// changes of this type, skip it...

		switch (pLayoutItem->getToolbarLayoutFlags())
		{
		case EV_TLF_Normal:
			{
				const char * szState = nullptr;
				EV_Toolbar_ItemState tis = pAction->getToolbarItemState(pView,&szState);

				switch (pAction->getItemType())
				{
				case EV_TBIT_PushButton:
				case EV_TBIT_ColorFore:
				case EV_TBIT_ColorBack:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);

					NSButton * item = [m_wToolbar viewWithTag:tlbrid];
					UT_ASSERT(item);
					UT_ASSERT([item isKindOfClass:[NSButton class]]);
					// Disable/enable toolbar item
					[item setEnabled:(bGrayed?NO:YES)];
					if ((pAction->getItemType() == EV_TBIT_ColorFore || pAction->getItemType() == EV_TBIT_ColorBack)
						&& szState && EV_TIS_ShouldUseString(tis))
					{
						NSString * colorValue = [NSString stringWithUTF8String:szState];
						[item setAccessibilityValue:colorValue];
						if ([item isKindOfClass:[XAP_CocoaToolbarButton class]])
						{
							const bool clear = (strcmp(szState, "transparent") == 0);
							NSColor * swatch = nil;
							if (!clear)
							{
								UT_RGBColor rgb;
								if (rgb.setColor(szState))
								{
									swatch = [NSColor colorWithSRGBRed:(rgb.m_red / 255.0f)
																 green:(rgb.m_grn / 255.0f)
																  blue:(rgb.m_blu / 255.0f)
																 alpha:1.0f];
								}
							}
							[(XAP_CocoaToolbarButton *)item setAbiColorBar:swatch clear:(clear ? YES : NO)];
						}
					}
     					
					//UT_DEBUGMSG(("refreshToolbar: PushButton [%s] is %s\n",
					//			 m_pToolbarLabelSet->getLabel(id)->getToolbarLabel(),
					//			 ((bGrayed) ? "disabled" : "enabled")));
				}
				break;
			
				case EV_TBIT_ToggleButton:
				case EV_TBIT_GroupButton:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);
					bool bToggled = EV_TIS_ShouldBeToggled(tis);

					NSButton * item = [m_wToolbar viewWithTag:tlbrid];
					UT_ASSERT(item);
					UT_ASSERT([item isKindOfClass:[NSButton class]]);						
					[item setState:(bToggled?NSControlStateValueOn:NSControlStateValueOff)];
						
					// Disable/enable toolbar item
					[item setEnabled:(bGrayed?NO:YES)];
						
					//UT_DEBUGMSG(("refreshToolbar: ToggleButton [%s] is %s and %s\n",
					//			 m_pToolbarLabelSet->getLabel(id)->getToolbarLabel(),
					//			 ((bGrayed) ? "disabled" : "enabled"),
					//			 ((bToggled) ? "pressed" : "not pressed")));
				}
				break;

				case EV_TBIT_EditText:
					break;
				case EV_TBIT_DropDown:
					break;
				case EV_TBIT_ComboBox:
				{
					bool bGrayed = EV_TIS_ShouldBeGray(tis);
					
					bool bIsCombo = true;

					switch (tlbrid)
					{
					case AP_TOOLBAR_ID_FMT_STYLE:
					case AP_TOOLBAR_ID_FMT_FONT:
						bIsCombo = false;
						break;
					case AP_TOOLBAR_ID_ZOOM:
					case AP_TOOLBAR_ID_FMT_SIZE:
					default:
						break;
					}
					if (!bIsCombo)
					{
						NSPopUpButton * popupButton = [m_wToolbar viewWithTag:tlbrid];
						UT_ASSERT(popupButton);
						UT_ASSERT([popupButton isKindOfClass:[NSPopUpButton class]]);

						[popupButton setEnabled:(bGrayed ? NO : YES)];

						if (!szState) {
							break; // Mixed selection...
						}
						
						NSString * state = szState ? [NSString stringWithUTF8String:szState] : nil;

						if ((tlbrid == AP_TOOLBAR_ID_FMT_FONT) && state) {
							if ([popupButton indexOfItemWithTitle:state] < 0)
							{
								[popupButton insertItemWithTitle:state atIndex:0];
							}
						}
						if (state) {
							if (tlbrid == AP_TOOLBAR_ID_FMT_STYLE) {
								std::string loc;
								pt_PieceTable::s_getLocalisedStyleName([state UTF8String], loc);
								state = [NSString stringWithUTF8String:loc.c_str()];
								if ([popupButton indexOfItemWithTitle:state] < 0)
									repopulateStyles();
							}
							[popupButton selectItemWithTitle:state];
						}
						
						break;
					}

					NSComboBox * item = [m_wToolbar viewWithTag:tlbrid];
					UT_ASSERT(item);
					UT_ASSERT([item isKindOfClass:[NSComboBox class]]);
					// Disable/enable toolbar item
					[item setEnabled:(bGrayed?NO:YES)];
					NSString* value = nil;
					if (tlbrid == AP_TOOLBAR_ID_FMT_SIZE) {
						// mixed selection? ... UT_DEBUGMSG(("%s:%d fontSize not found.... !!!! FIXME", __FILE__, __LINE__));
						if (szState) {
							value = [[NSString alloc] initWithUTF8String:szState];
						}
						else {
							value = [[NSString alloc] initWithUTF8String:""];
						}
					}
					else {
						if (szState) {
							value = [[NSString alloc] initWithUTF8String:szState];
						}
						else {
							UT_DEBUGMSG(("value is nullptr\n"));
						}
					}
					if (value) {
						NSInteger idx = [item indexOfItemWithObjectValue:value];
						if (idx == NSNotFound) {
							[item setStringValue:value];
						}
						else {
							[item selectItemWithObjectValue:value];
						}
					}
				}
				break;

				case EV_TBIT_StaticLabel:
					break;
				case EV_TBIT_Spacer:
					break;
				case EV_TBIT_BOGUS:
					break;
				default:
					UT_DEBUGMSG (("Toolbar layout flags are: %d It is unexpected !!!\n", pLayoutItem->getToolbarLayoutFlags()));
					UT_ASSERT(0);
					break;
				}
			}
			break;
			
		case EV_TLF_Spacer:
			break;
			
		default:
			UT_ASSERT(0);
			break;
		}
	}

	ap_ToolbarFormatCacheEnd();
	return true;
}

AP_CocoaFrame * EV_CocoaToolbar::getFrame(void)
{
	return m_pCocoaFrame;
}

void EV_CocoaToolbar::show(void)
{
	EV_Toolbar::show();
	[[XAP_CocoaToolbarWindow_Controller sharedToolbar] redisplayToolbars:
		static_cast<XAP_CocoaFrameImpl*>(m_pCocoaFrame->getFrameImpl())->_getController()];
}

void EV_CocoaToolbar::hide(void)
{
	EV_Toolbar::hide();
	[[XAP_CocoaToolbarWindow_Controller sharedToolbar] redisplayToolbars:
		static_cast<XAP_CocoaFrameImpl*>(m_pCocoaFrame->getFrameImpl())->_getController()];
}

/*!
 * This method examines the current document and repopulates the Styles
 * Combo box with what is in the document. It returns false if no styles 
 * combo box was found. True if it all worked.
 */
void EV_CocoaToolbar::refillFontMenu(void)
{
	static bool refilling = false;
	if (refilling || m_wToolbar == nil)
		return;

	NSPopUpButton * button = (NSPopUpButton *)[m_wToolbar viewWithTag:AP_TOOLBAR_ID_FMT_FONT];
	if (button == nil || ![button isKindOfClass:[NSPopUpButton class]])
		return;

	refilling = true;
	NSString * current = [button titleOfSelectedItem];
	SEL action = [button action];
	id target = [button target];
	[button setAction:nil];
	[button removeAllItems];

	XAP_Toolbar_ControlFactory * pFactory = XAP_App::getApp()->getControlFactory();
	EV_Toolbar_Control * pControl = pFactory ? pFactory->getControl(this, AP_TOOLBAR_ID_FMT_FONT) : nullptr;
	if (pControl && pControl->populate())
	{
		const UT_GenericVector<const char*> * v = pControl->getContents();
		if (v)
		{
			for (UT_sint32 m = 0; m < v->getItemCount(); ++m)
			{
				const char * sz = v->getNthItem(m);
				if (!sz)
					continue;
				if (AP_fontMenuIsSeparator(sz))
					[[button menu] addItem:[NSMenuItem separatorItem]];
				else if (NSString * title = [NSString stringWithUTF8String:sz])
					[button addItemWithTitle:title];
			}
		}
	}
	delete pControl;

	if (current)
	{
		if ([button indexOfItemWithTitle:current] < 0)
			[button insertItemWithTitle:current atIndex:0];
		[button selectItemWithTitle:current];
	}
	[button setTarget:target];
	[button setAction:action];
	refilling = false;
}

bool EV_CocoaToolbar::repopulateStyles(void)
{
	if (m_wToolbar == nil)
		return false;

	NSPopUpButton * popupButton = [m_wToolbar viewWithTag:AP_TOOLBAR_ID_FMT_STYLE];
	if (popupButton == nil || ![popupButton isKindOfClass:[NSPopUpButton class]])
		return false;

	NSString * current = [popupButton titleOfSelectedItem];
	SEL action = [popupButton action];
	id target = [popupButton target];
	[popupButton setAction:nil];

	NSMutableArray * styles = [NSMutableArray arrayWithCapacity:32];
	if (m_pCocoaFrame)
	{
		if (PD_Document * pDoc = static_cast<PD_Document *>(m_pCocoaFrame->getCurrentDoc()))
		{
			UT_GenericVector<PD_Style*>* pStyles = nullptr;
			pDoc->enumStyles(pStyles);
			if (pStyles)
			{
				UT_uint32 nStyles = pStyles->getItemCount();
				for (UT_uint32 k = 0; k < nStyles; k++) {
					PD_Style *pStyle = pStyles->getNthItem(k);
					const char * name;
					if (pStyle && (name = pStyle->getName())) {
						std::string loc;
						pt_PieceTable::s_getLocalisedStyleName(name, loc);
						NSString * title = [NSString stringWithUTF8String:loc.c_str()];
						if (title)
							[styles addObject:title];
					}
				}
				DELETEP(pStyles);
			}
		}
	}
	[styles sortUsingSelector:@selector(compare:)];
	[popupButton removeAllItems];
	if ([styles count])
		[popupButton addItemsWithTitles:styles];

	if (current && [popupButton indexOfItemWithTitle:current] >= 0)
		[popupButton selectItemWithTitle:current];

	[popupButton setTarget:target];
	[popupButton setAction:action];
	return true;
}
