/* AbiSource
 *
 * Copyright (C) 2011 Volodymyr Rudyj <vladimir.rudoy@gmail.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#ifndef AP_COCOADIALOG_EPUBEXPORTOPTIONS_H
#define AP_COCOADIALOG_EPUBEXPORTOPTIONS_H

#include "ap_Dialog_EpubExportOptions.h"

class ABI_EXPORT AP_CocoaDialog_EpubExportOptions : public AP_Dialog_EpubExportOptions
{
public:
	AP_CocoaDialog_EpubExportOptions(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_CocoaDialog_EpubExportOptions(void);
	virtual void runModal(XAP_Frame * pFrame) override;
	static XAP_Dialog * static_constructor(XAP_DialogFactory * pDF, XAP_Dialog_Id id);

	void toggle_Epub2(bool on);
	void toggle_SplitDocument(bool on);
	void toggle_RenderMathMlToPng(bool on);
	bool epub2() const { return get_Epub2(); }
	bool splitDocument() const { return get_SplitDocument(); }
	bool renderMath() const { return get_RenderMathMlToPng(); }
	bool allowEpub2() const { return can_set_Epub2(); }
	bool allowSplit() const { return can_set_SplitDocument(); }
	bool allowMath() const { return can_set_RenderMathMlToPng(); }
	void event_OK(void);
	void event_SaveSettings(void);
	void event_RestoreSettings(void);
	void event_Cancel(void);
};

#endif
