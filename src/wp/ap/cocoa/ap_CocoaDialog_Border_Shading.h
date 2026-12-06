/* AbiWord
 * Copyright (C) 2010 Maleesh Prasan
 * Copyright (C) 2026 Hubert Figuière
 */

#pragma once

#include "xap_CocoaFrame.h"
#include "ap_Dialog_Border_Shading.h"

class GR_CocoaGraphics;
class AP_Border_Shading_preview;

@interface AP_CocoaBorderPreview : XAP_CocoaNSView
{
	AP_Border_Shading_preview * m_preview;
}
- (void)setShadingPreview:(AP_Border_Shading_preview *)preview;
@end

class AP_CocoaDialog_Border_Shading : public AP_Dialog_Border_Shading
{
public:
	AP_CocoaDialog_Border_Shading(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_CocoaDialog_Border_Shading(void);

	virtual void runModeless(XAP_Frame * pFrame) override;
	virtual void destroy(void) override;
	virtual void activate(void) override;
	virtual void notifyActiveFrame(XAP_Frame * pFrame) override;
	virtual void setSensitivity(bool bSens) override;
	virtual void setBorderStyleInGUI(const std::string & sStyle) override;
	virtual void setBorderThicknessInGUI(const std::string & sThick) override;
	virtual void setBorderColorInGUI(const UT_RGBColor & clr) override;
	virtual void setShadingColorInGUI(const UT_RGBColor & clr) override;
	virtual void setShadingPatternInGUI(const std::string & sPattern) override;
	virtual void setShadingOffsetInGUI(const std::string & sOffset) override;

	static XAP_Dialog * static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);

	void event_Close(void);
	void event_Apply(void);
	void event_Side(AP_Dialog_Border_Shading::toggle_button side, bool enabled);
	void event_Style(void);
	void event_Thickness(void);
	void event_Offset(void);
	void event_Shading(bool enabled);
	void event_BorderColor(void);
	void event_ShadingColor(void);
	void refreshPreview(void);

	NSPopUpButton * stylePopup(void) const { return m_style; }
	NSPopUpButton * thicknessPopup(void) const { return m_thickness; }
	NSPopUpButton * offsetPopup(void) const { return m_offset; }
	NSColorWell * borderWell(void) const { return m_borderWell; }
	NSColorWell * shadingWell(void) const { return m_shadingWell; }

private:
	void buildWindow(XAP_Frame * pFrame);
	void refreshSides(void);
	UT_RGBColor colorFromWell(NSColorWell * well) const;
	NSColor * colorFromRGB(const UT_RGBColor & clr) const;

public:
	NSWindowController * m_controller;
	AP_CocoaBorderPreview * m_previewView;
	GR_CocoaGraphics * m_previewGraphics;
	NSPopUpButton * m_style;
	NSPopUpButton * m_thickness;
	NSPopUpButton * m_offset;
	NSColorWell * m_borderWell;
	NSColorWell * m_shadingWell;
	NSButton * m_shadingEnable;
	NSButton * m_left;
	NSButton * m_right;
	NSButton * m_top;
	NSButton * m_bottom;
	bool m_syncing;
	bool m_open;
};
