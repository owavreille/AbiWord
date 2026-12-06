/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#pragma once

#import <Cocoa/Cocoa.h>

#include <list>
#include <string>
#include <vector>

#include "ap_Dialog_RDFEditor.h"

class AP_CocoaDialog_RDFEditor;

@interface AP_CocoaRDFEditorController : NSWindowController <NSWindowDelegate, NSTableViewDataSource>
- (instancetype)initWithDialog:(AP_CocoaDialog_RDFEditor *)dialog;
- (void)reload;
- (void)setStatusText:(NSString *)status;
- (void)selectRows:(NSIndexSet *)rows;
- (NSIndexSet *)selectedRows;
- (void)setRestrictionHidden:(BOOL)hidden;
@end

class AP_CocoaDialog_RDFEditor : public AP_Dialog_RDFEditor
{
public:
	AP_CocoaDialog_RDFEditor(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_CocoaDialog_RDFEditor(void);

	virtual void runModeless(XAP_Frame * pFrame) override;
	virtual void notifyActiveFrame(XAP_Frame * pFrame) override;
	virtual void activate(void) override;
	virtual void destroy(void) override;
	virtual void clear() override;
	virtual void addStatement(const PD_RDFStatement & statement) override;
	virtual void setStatus(const std::string & msg) override;
	virtual void removeStatement(const PD_RDFStatement & statement) override;
	virtual std::list<PD_RDFStatement> getSelection() override;
	virtual void setSelection(const std::list<PD_RDFStatement> & selection) override;
	virtual void hideRestrictionXMLID(bool hidden) override;

	static XAP_Dialog * static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);

	NSInteger rowCount(void) const;
	NSString * cell(NSInteger row, NSString * column);
	void replaceCell(NSInteger row, NSString * column, NSString * value);
	void event_Close(void);
	void event_ShowAll(void);
	void event_New(void);
	void event_Copy(void);
	void event_Delete(void);
	void event_Import(void);
	void event_Export(void);

private:
	NSString * prefixed(const std::string & uri);
	AP_CocoaRDFEditorController * m_controller;
	std::vector<PD_RDFStatement> m_rows;
	bool m_open;
};
