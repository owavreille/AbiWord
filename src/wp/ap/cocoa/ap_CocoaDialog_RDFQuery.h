/* AbiWord
 * Copyright (C) 2011 Ben Martin
 * Copyright (C) 2026 Hubert Figuière
 */

#pragma once

#import <Cocoa/Cocoa.h>

#include <map>
#include <string>
#include <vector>

#include "ap_Dialog_RDFQuery.h"

class AP_CocoaDialog_RDFQuery;

@interface AP_CocoaRDFQueryController : NSWindowController <NSWindowDelegate, NSTableViewDataSource>
- (instancetype)initWithDialog:(AP_CocoaDialog_RDFQuery *)dialog;
- (void)setQuery:(NSString *)query;
- (NSString *)query;
- (void)setStatusText:(NSString *)status;
- (void)setColumns:(const std::vector<std::string> &)columns;
- (void)clearRows;
- (void)addRow:(NSDictionary<NSString *, NSString *> *)row;
@end

class AP_CocoaDialog_RDFQuery : public AP_Dialog_RDFQuery
{
public:
	AP_CocoaDialog_RDFQuery(XAP_DialogFactory * pDlgFactory, XAP_Dialog_Id id);
	virtual ~AP_CocoaDialog_RDFQuery(void);

	virtual void runModeless(XAP_Frame * pFrame) override;
	virtual void notifyActiveFrame(XAP_Frame * pFrame) override;
	virtual void activate(void) override;
	virtual void destroy(void) override;
	virtual void clear() override;
	virtual void addBinding(std::map<std::string, std::string> & bindings) override;
	virtual void setStatus(const std::string & msg) override;
	virtual void setQueryString(const std::string & sparql) override;
	virtual void setupBindingsView(std::map<std::string, std::string> & bindings) override;

	static XAP_Dialog * static_constructor(XAP_DialogFactory *, XAP_Dialog_Id id);
	void event_Close(void);
	void event_Execute(void);
	void event_ShowAll(void);

private:
	AP_CocoaRDFQueryController * m_controller;
	bool m_open;
};
