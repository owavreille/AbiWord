/* AbiWord
 * Copyright (C) 2010 Maleesh Prasan
 * Copyright (C) 2026 Hubert Figuière
 */

#include <cmath>

#import <Cocoa/Cocoa.h>

#include "ut_assert.h"
#include "ut_locale.h"
#include "ut_std_string.h"
#include "pp_PropertyMap.h"
#include "gr_CocoaGraphics.h"
#include "xap_App.h"
#include "xap_CocoaFrame.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"
#include "ap_CocoaDialog_Border_Shading.h"

static const char * sBorderStyle[BORDER_SHADING_NUMOFSTYLES] = { "0", "1", "2", "3" };
static const char * sThicknessLabel[BORDER_SHADING_NUMTHICKNESS] = {
	"0.25pt", "0.5pt", "0.75pt", "1.0pt", "1.5pt", "2.25pt", "3pt", "4.5pt", "6.0pt"
};

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

@implementation AP_CocoaBorderPreview
- (BOOL)acceptsFirstResponder { return NO; }
- (BOOL)becomeFirstResponder { return NO; }
- (void)hasBeenResized:(NSNotification *)notification { UT_UNUSED(notification); }
- (void)setShadingPreview:(AP_Border_Shading_preview *)preview { m_preview = preview; }
- (void)drawRect:(NSRect)rect
{
	UT_UNUSED(rect);
	m_drawDepth++;
	_in_draw_rect = true;
	if (m_preview && m_pGR) {
		NSRect bounds = self.bounds;
		m_preview->setWindowSize((UT_sint32)NSWidth(bounds), (UT_sint32)NSHeight(bounds));
		m_preview->drawImmediate(nullptr);
	}
	if (m_drawDepth > 0)
		m_drawDepth--;
	_in_draw_rect = m_drawDepth > 0;
}
@end

@interface AP_CocoaBorderController : NSWindowController <NSWindowDelegate>
{
	AP_CocoaDialog_Border_Shading * _dialog;
}
- (instancetype)initWithDialog:(AP_CocoaDialog_Border_Shading *)dialog frame:(XAP_Frame *)frame;
@end

@implementation AP_CocoaBorderController

- (instancetype)initWithDialog:(AP_CocoaDialog_Border_Shading *)dialog frame:(XAP_Frame *)frame
{
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 560, 300)
													styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable)
													  backing:NSBackingStoreBuffered
														defer:NO];
	self = [super initWithWindow:window];
	if (!self)
		return nil;
	_dialog = dialog;
	[window setDelegate:self];
	[window setReleasedWhenClosed:NO];
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();

	NSView * content = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 560, 300)];
	NSTextField * borders = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Borders)];
	NSTextField * shading = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Shading)];
	[borders setFrame:NSMakeRect(16, 268, 240, 20)];
	[shading setFrame:NSMakeRect(300, 268, 240, 20)];

	NSButton * top = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_PageNumbers_Header) target:self action:@selector(side:)];
	top.tag = AP_Dialog_Border_Shading::toggle_top;
	[top setButtonType:NSButtonTypePushOnPushOff];
	[top setFrame:NSMakeRect(16, 232, 60, 28)];
	NSButton * left = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_Para_AlignLeft) target:self action:@selector(side:)];
	left.tag = AP_Dialog_Border_Shading::toggle_left;
	[left setButtonType:NSButtonTypePushOnPushOff];
	[left setFrame:NSMakeRect(80, 232, 60, 28)];
	NSButton * right = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_Para_AlignRight) target:self action:@selector(side:)];
	right.tag = AP_Dialog_Border_Shading::toggle_right;
	[right setButtonType:NSButtonTypePushOnPushOff];
	[right setFrame:NSMakeRect(144, 232, 60, 28)];
	NSButton * bottom = [NSButton buttonWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_PageNumbers_Footer) target:self action:@selector(side:)];
	bottom.tag = AP_Dialog_Border_Shading::toggle_bottom;
	[bottom setButtonType:NSButtonTypePushOnPushOff];
	[bottom setFrame:NSMakeRect(208, 232, 64, 28)];

	NSTextField * styleLabel = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Style)];
	[styleLabel setFrame:NSMakeRect(16, 200, 120, 20)];
	NSPopUpButton * style = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(140, 196, 140, 26) pullsDown:NO];
	[style addItemWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Style_None)];
	[style addItemWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Style_Solid)];
	[style addItemWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Style_Dotted)];
	[style addItemWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Style_Dashed)];
	[style setTarget:self];
	[style setAction:@selector(styleChanged:)];

	NSTextField * thickLabel = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Thickness)];
	[thickLabel setFrame:NSMakeRect(16, 164, 120, 20)];
	NSPopUpButton * thick = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(140, 160, 140, 26) pullsDown:NO];
	for (int i = 0; i < BORDER_SHADING_NUMTHICKNESS; i++)
		[thick addItemWithTitle:[NSString stringWithUTF8String:sThicknessLabel[i]]];
	[thick setTarget:self];
	[thick setAction:@selector(thicknessChanged:)];

	NSTextField * colorLabel = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Border_Color)];
	[colorLabel setFrame:NSMakeRect(16, 128, 120, 20)];
	NSColorWell * borderWell = [[NSColorWell alloc] initWithFrame:NSMakeRect(140, 124, 44, 28)];
	[borderWell setTarget:self];
	[borderWell setAction:@selector(borderColor:)];

	NSButton * shade = [NSButton checkboxWithTitle:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Use_Shading) target:self action:@selector(shading:)];
	[shade setFrame:NSMakeRect(300, 232, 230, 24)];
	NSTextField * shadeColor = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Shading_Color)];
	[shadeColor setFrame:NSMakeRect(300, 200, 140, 20)];
	NSColorWell * shadeWell = [[NSColorWell alloc] initWithFrame:NSMakeRect(450, 196, 44, 28)];
	[shadeWell setTarget:self];
	[shadeWell setAction:@selector(shadingColor:)];
	NSTextField * offsetLabel = [NSTextField labelWithString:LocalizedString(pSS, AP_STRING_ID_DLG_BorderShading_Offset)];
	[offsetLabel setFrame:NSMakeRect(300, 164, 140, 20)];
	NSPopUpButton * offset = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(440, 160, 100, 26) pullsDown:NO];
	for (int i = 0; i < BORDER_SHADING_NUMOFFSETS; i++)
		[offset addItemWithTitle:[NSString stringWithUTF8String:sThicknessLabel[i]]];
	[offset setTarget:self];
	[offset setAction:@selector(offsetChanged:)];

	AP_CocoaBorderPreview * preview = [[AP_CocoaBorderPreview alloc] initWith:frame andFrame:NSMakeRect(300, 48, 240, 100) andName:@"border-preview"];
	[preview setWantsLayer:NO];

	NSButton * apply = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_DLG_ApplyButton) target:self action:@selector(apply:)];
	NSButton * close = [NSButton buttonWithTitle:xap_plain(pSS, AP_STRING_ID_DLG_CloseButton) target:self action:@selector(close:)];
	[apply setFrame:NSMakeRect(340, 12, 96, 28)];
	[close setFrame:NSMakeRect(444, 12, 96, 28)];

	NSView * kids[] = { borders, shading, top, left, right, bottom, styleLabel, style, thickLabel, thick, colorLabel, borderWell, shade, shadeColor, shadeWell, offsetLabel, offset, preview, apply, close };
	for (NSView * kid : kids)
		[content addSubview:kid];
	[window setContentView:content];

	dialog->m_top = top;
	dialog->m_left = left;
	dialog->m_right = right;
	dialog->m_bottom = bottom;
	dialog->m_style = style;
	dialog->m_thickness = thick;
	dialog->m_offset = offset;
	dialog->m_borderWell = borderWell;
	dialog->m_shadingWell = shadeWell;
	dialog->m_shadingEnable = shade;
	dialog->m_previewView = preview;
	return self;
}

- (void)side:(id)sender
{
	NSButton * button = sender;
	_dialog->event_Side(static_cast<AP_Dialog_Border_Shading::toggle_button>(button.tag), button.state == NSControlStateValueOn);
}

- (void)styleChanged:(id)sender { UT_UNUSED(sender); _dialog->event_Style(); }
- (void)thicknessChanged:(id)sender { UT_UNUSED(sender); _dialog->event_Thickness(); }
- (void)offsetChanged:(id)sender { UT_UNUSED(sender); _dialog->event_Offset(); }
- (void)shading:(id)sender
{
	NSButton * button = sender;
	_dialog->event_Shading(button.state == NSControlStateValueOn);
}
- (void)borderColor:(id)sender { UT_UNUSED(sender); _dialog->event_BorderColor(); }
- (void)shadingColor:(id)sender { UT_UNUSED(sender); _dialog->event_ShadingColor(); }
- (void)apply:(id)sender { UT_UNUSED(sender); _dialog->event_Apply(); }
- (void)close:(id)sender { UT_UNUSED(sender); [self.window close]; }
- (void)windowWillClose:(NSNotification *)notification
{
	UT_UNUSED(notification);
	_dialog->event_Close();
}
@end

XAP_Dialog * AP_CocoaDialog_Border_Shading::static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id)
{
	return new AP_CocoaDialog_Border_Shading(pFactory, id);
}

AP_CocoaDialog_Border_Shading::AP_CocoaDialog_Border_Shading(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id)
	: AP_Dialog_Border_Shading(pDlgFactory, id)
	, m_controller(nil)
	, m_previewView(nil)
	, m_previewGraphics(nullptr)
	, m_style(nil)
	, m_thickness(nil)
	, m_offset(nil)
	, m_borderWell(nil)
	, m_shadingWell(nil)
	, m_shadingEnable(nil)
	, m_left(nil)
	, m_right(nil)
	, m_top(nil)
	, m_bottom(nil)
	, m_syncing(false)
	, m_open(false)
{
}

AP_CocoaDialog_Border_Shading::~AP_CocoaDialog_Border_Shading(void)
{
	stopUpdater();
	DELETEP(m_pBorderShadingPreview);
	DELETEP(m_previewGraphics);
}

void AP_CocoaDialog_Border_Shading::buildWindow(XAP_Frame * pFrame)
{
	if (m_controller)
		return;
	AP_CocoaBorderController * controller = [[AP_CocoaBorderController alloc] initWithDialog:this frame:pFrame];
	m_controller = controller;
	GR_CocoaAllocInfo ai(m_previewView);
	m_previewGraphics = static_cast<GR_CocoaGraphics *>(XAP_App::getApp()->newGraphics(ai));
	if (m_previewGraphics)
		m_previewGraphics->init3dColors();
	NSRect bounds = m_previewView.bounds;
	_createPreviewFromGC(m_previewGraphics, (UT_uint32)NSWidth(bounds), (UT_uint32)NSHeight(bounds));
	[m_previewView setShadingPreview:m_pBorderShadingPreview];
}

void AP_CocoaDialog_Border_Shading::runModeless(XAP_Frame * pFrame)
{
	buildWindow(pFrame);
	UT_sint32 sid = static_cast<UT_sint32>(getDialogId());
	m_pApp->rememberModelessId(sid, static_cast<XAP_Dialog_Modeless *>(m_pDialog));
	m_open = true;
	ConstructWindowName();
	[m_controller.window setTitle:[NSString stringWithUTF8String:m_WindowName]];
	startUpdater();
	activate();
}

void AP_CocoaDialog_Border_Shading::event_Close(void)
{
	if (!m_open)
		return;
	m_open = false;
	stopUpdater();
	m_answer = a_CLOSE;
	modeless_cleanup();
	if (m_controller.window.isVisible)
		[m_controller.window orderOut:nil];
}

void AP_CocoaDialog_Border_Shading::destroy(void)
{
	event_Close();
}

void AP_CocoaDialog_Border_Shading::activate(void)
{
	ConstructWindowName();
	[m_controller.window setTitle:[NSString stringWithUTF8String:m_WindowName]];
	setAllSensitivities();
	[m_controller.window makeKeyAndOrderFront:nil];
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::notifyActiveFrame(XAP_Frame * /*pFrame*/)
{
	if (!m_controller)
		return;
	ConstructWindowName();
	[m_controller.window setTitle:[NSString stringWithUTF8String:m_WindowName]];
	setAllSensitivities();
}

void AP_CocoaDialog_Border_Shading::setSensitivity(bool bSens)
{
	[m_controller.window.contentView setHidden:!bSens];
}

void AP_CocoaDialog_Border_Shading::refreshSides(void)
{
	m_syncing = true;
	[m_left setState:getLeftToggled() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_right setState:getRightToggled() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_top setState:getTopToggled() ? NSControlStateValueOn : NSControlStateValueOff];
	[m_bottom setState:getBottomToggled() ? NSControlStateValueOn : NSControlStateValueOff];
	m_syncing = false;
}

void AP_CocoaDialog_Border_Shading::setBorderStyleInGUI(const std::string & sStyle)
{
	PP_PropertyMap::TypeLineStyle style = PP_PropertyMap::linestyle_type(sStyle.c_str());
	NSInteger index = static_cast<NSInteger>(style) - 1;
	m_syncing = true;
	if (index >= 0 && index < BORDER_SHADING_NUMOFSTYLES)
		[m_style selectItemAtIndex:index];
	m_syncing = false;
	refreshSides();
}

void AP_CocoaDialog_Border_Shading::setBorderThicknessInGUI(const std::string & sThick)
{
	m_syncing = true;
	[m_thickness selectItemAtIndex:_findClosestThickness(sThick.c_str())];
	m_syncing = false;
}

void AP_CocoaDialog_Border_Shading::setShadingOffsetInGUI(const std::string & sOffset)
{
	m_syncing = true;
	[m_offset selectItemAtIndex:_findClosestOffset(sOffset.c_str())];
	m_syncing = false;
}

NSColor * AP_CocoaDialog_Border_Shading::colorFromRGB(const UT_RGBColor & clr) const
{
	return [NSColor colorWithCalibratedRed:clr.m_red / 255.0 green:clr.m_grn / 255.0 blue:clr.m_blu / 255.0 alpha:1.0];
}

void AP_CocoaDialog_Border_Shading::setBorderColorInGUI(const UT_RGBColor & clr)
{
	m_syncing = true;
	[m_borderWell setColor:colorFromRGB(clr)];
	m_syncing = false;
}

void AP_CocoaDialog_Border_Shading::setShadingColorInGUI(const UT_RGBColor & clr)
{
	m_syncing = true;
	[m_shadingWell setColor:colorFromRGB(clr)];
	m_syncing = false;
}

void AP_CocoaDialog_Border_Shading::setShadingPatternInGUI(const std::string & sPattern)
{
	m_syncing = true;
	[m_shadingEnable setState:(sPattern == BORDER_SHADING_SHADING_DISABLE) ? NSControlStateValueOff : NSControlStateValueOn];
	m_syncing = false;
}

UT_RGBColor AP_CocoaDialog_Border_Shading::colorFromWell(NSColorWell * well) const
{
	NSColor * color = [[well color] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
	if (!color)
		return UT_RGBColor(0, 0, 0);
	return UT_RGBColor((unsigned char)lround(color.redComponent * 255.0),
					   (unsigned char)lround(color.greenComponent * 255.0),
					   (unsigned char)lround(color.blueComponent * 255.0));
}

void AP_CocoaDialog_Border_Shading::refreshPreview(void)
{
	if (m_pBorderShadingPreview)
		m_pBorderShadingPreview->queueDraw();
}

void AP_CocoaDialog_Border_Shading::event_Apply(void)
{
	applyChanges();
}

void AP_CocoaDialog_Border_Shading::event_Side(toggle_button side, bool enabled)
{
	if (m_syncing)
		return;
	toggleLineType(side, enabled);
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::event_Style(void)
{
	if (m_syncing)
		return;
	NSInteger index = [m_style indexOfSelectedItem];
	if (index >= 0 && index < BORDER_SHADING_NUMOFSTYLES) {
		setBorderStyle(sBorderStyle[index]);
		refreshPreview();
	}
}

void AP_CocoaDialog_Border_Shading::event_Thickness(void)
{
	if (m_syncing)
		return;
	NSInteger index = [m_thickness indexOfSelectedItem];
	if (index < 0 || index >= BORDER_SHADING_NUMTHICKNESS)
		return;
	std::string thickness;
	{
		UT_LocaleTransactor guard(LC_NUMERIC, "C");
		thickness = UT_std_string_sprintf("%fin", m_dThickness[index]);
	}
	setBorderThickness(thickness);
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::event_Offset(void)
{
	if (m_syncing)
		return;
	NSInteger index = [m_offset indexOfSelectedItem];
	if (index < 0 || index >= BORDER_SHADING_NUMOFFSETS)
		return;
	std::string offset;
	{
		UT_LocaleTransactor guard(LC_NUMERIC, "C");
		offset = UT_std_string_sprintf("%fin", m_dShadingOffset[index]);
	}
	setShadingOffset(offset);
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::event_Shading(bool enabled)
{
	if (m_syncing)
		return;
	setShadingPattern(enabled ? BORDER_SHADING_SHADING_ENABLE : BORDER_SHADING_SHADING_DISABLE);
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::event_BorderColor(void)
{
	if (m_syncing)
		return;
	setBorderColor(colorFromWell(m_borderWell));
	refreshPreview();
}

void AP_CocoaDialog_Border_Shading::event_ShadingColor(void)
{
	if (m_syncing)
		return;
	setShadingColor(colorFromWell(m_shadingWell));
	refreshPreview();
}
