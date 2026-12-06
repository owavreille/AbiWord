/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#pragma once

#include "ap_Dialog_InsertXMLID.h"

class AP_CocoaDialog_InsertXMLID : public AP_Dialog_InsertXMLID
{
public:
	AP_CocoaDialog_InsertXMLID(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_CocoaDialog_InsertXMLID(void);

	virtual void runModal(XAP_Frame * pFrame) override;
	static XAP_Dialog * static_constructor(XAP_DialogFactory * pFactory, XAP_Dialog_Id id);

	void event_OK(const std::string & value);
	void event_Delete(const std::string & value);
	void event_Cancel(void);
};
