/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2003-2009 Hubert Figuiere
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#import <Cocoa/Cocoa.h>

#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ut_assert.h"
#include "pd_Document.h"
#include "gr_CocoaGraphics.h"
#include "xap_Dialog_Id.h"
#include "xap_CocoaDlg_Print.h"
#include "xap_CocoaApp.h"
#include "xap_CocoaFrame.h"
#import "xap_PrintingNSView.h"
#include "fv_View.h"
#include "fl_BlockLayout.h"
#include "fl_DocLayout.h"
#include "fp_Run.h"
#include "fp_Line.h"
#include "fp_Page.h"
#include "ap_Strings.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_CocoaFrame.h"
#include "ap_PrintingDelegate.h"

/*****************************************************************/

XAP_Dialog * XAP_CocoaDialog_Print::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id dlgid)
{
	XAP_CocoaDialog_Print * p = new XAP_CocoaDialog_Print(pFactory,dlgid);
	return p;
}

XAP_CocoaDialog_Print::XAP_CocoaDialog_Print(XAP_DialogFactory * pDlgFactory,
										   XAP_Dialog_Id dlgid)
	: XAP_Dialog_Print(pDlgFactory,dlgid),
		m_pPrintGraphics(nullptr)
{
}

XAP_CocoaDialog_Print::~XAP_CocoaDialog_Print(void)
{
//	DELETEP(m_pPrintGraphics);
}

void XAP_CocoaDialog_Print::useStart(void)
{
	XAP_Dialog_Print::useStart();

}

void XAP_CocoaDialog_Print::useEnd(void)
{
	XAP_Dialog_Print::useEnd();
}

GR_Graphics * XAP_CocoaDialog_Print::getPrinterGraphicsContext(void)
{
	if (m_pPrintGraphics == nullptr) {
		NSSize size = [[NSPrintInfo sharedPrintInfo] paperSize];
		XAP_PrintingNSView* printingView = [[XAP_PrintingNSView  alloc] initWithFrame:NSMakeRect(0,0,size.width,size.height)];
		GR_CocoaAllocInfo ai(printingView);
		m_pPrintGraphics = (GR_CocoaGraphics*)XAP_App::getApp()->newGraphics(ai);
		m_pPrintGraphics->setIsPrinting(true);
	}
	return m_pPrintGraphics;
}


void XAP_CocoaDialog_Print::releasePrinterGraphicsContext(GR_Graphics * pGraphics)
{
	UT_ASSERT(pGraphics == m_pPrintGraphics);
	DELETEP(pGraphics);
}

/*****************************************************************/

void XAP_CocoaDialog_Print::runModal(XAP_Frame * /*pFrame*/)
{
	UT_ASSERT_NOT_REACHED();
}


@interface XAP_PrintSelectionAccessory : NSViewController <NSPrintPanelAccessorizing>
@end

@implementation XAP_PrintSelectionAccessory
- (NSArray<NSDictionary<NSPrintPanelAccessorySummaryKey, NSString *> *> *)localizedSummaryItems
{
	return @[];
}
@end

/* The print view has no selection. Page numbers come from the screen view. */
static int s_pageAt(FV_View * view, PT_DocPosition pos)
{
	if (!view || pos == 0)
		return 0;
	fl_BlockLayout * block = view->getBlockAtPosition(pos);
	if (!block)
		return 0;
	UT_sint32 x = 0, y = 0, x2 = 0, y2 = 0, height = 0;
	bool direction = false;
	fp_Run * run = block->findPointCoords(pos, false, x, y, x2, y2, height, direction);
	if (!run || !run->getLine() || !run->getLine()->getPage())
		return 0;
	FL_DocLayout * layout = view->getLayout();
	if (!layout)
		return 0;
	UT_sint32 index = layout->findPage(run->getLine()->getPage());
	return index >= 0 ? static_cast<int>(index) + 1 : 0;
}

void XAP_CocoaDialog_Print::runPrint(XAP_Frame * /*pFrame*/, FV_View * pPrintView,
							UT_sint32 /*iWidth*/, UT_sint32 /*iHeight*/)
{
	UT_ASSERT(m_pPrintGraphics);
	XAP_PrintingNSView* printingView = (XAP_PrintingNSView*)m_pPrintGraphics->_getView();
	[printingView setPrintingDelegate:(new AP_PrintingDelegate(pPrintView))];
	fp_PageSize ps = pPrintView->getPageSize();
	const CGFloat pageWidth = static_cast<CGFloat>(ps.Width(DIM_PT));
	const CGFloat pageHeight = static_cast<CGFloat>(ps.Height(DIM_PT));
	m_pPrintGraphics->setPortrait(ps.isPortrait());

	NSPrintInfo * info = [[NSPrintInfo sharedPrintInfo] copy];
	info.orientation = ps.isPortrait() ? NSPaperOrientationPortrait : NSPaperOrientationLandscape;
	if (pageWidth >= 1.0 && pageHeight >= 1.0)
		info.paperSize = NSMakeSize(pageWidth, pageHeight);
	[printingView setFrame:NSMakeRect(0, 0, info.paperSize.width, info.paperSize.height)];

	NSPrintOperation * op = [NSPrintOperation printOperationWithView:printingView printInfo:info];
	if (m_szDocumentTitle && m_szDocumentTitle[0])
		op.jobTitle = [NSString stringWithUTF8String:m_szDocumentTitle];
	/* The system panel has no selection job. The accessory adds one. */
	{
		const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
		NSString * label = pSS ? LocalizedString(pSS, XAP_STRING_ID_DLG_Print_Selection) : @"Selection";
		NSButton * box = [NSButton checkboxWithTitle:label target:nil action:nullptr];
		[box setEnabled:[printingView hasSelectionPages]];
		NSView * wrap = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 240, 28)];
		[box setFrame:NSMakeRect(0, 2, 230, 22)];
		[wrap addSubview:box];
		XAP_PrintSelectionAccessory * accessory = [[XAP_PrintSelectionAccessory alloc] init];
		[accessory setView:wrap];
		[accessory setTitle:label];
		[[op printPanel] addAccessoryController:accessory];
		[printingView setSelectionCheckbox:box];
	}
	if (m_bBypassActualDialog) {
		[op setShowsPrintPanel:NO];
	}
	m_answer = [op runOperation] ? a_OK : a_CANCEL;
}



/*****************************************************************/


bool s_doPrint(FV_View * pView, bool bTryToSuppressDialog,bool bPrintDirectly)
{
	XAP_Frame * pFrame = static_cast<XAP_Frame *> ( pView->getParentData());
	UT_ASSERT(pFrame);

	pFrame->raise();

	XAP_DialogFactory * pDialogFactory
		= static_cast<XAP_DialogFactory *>(pFrame->getDialogFactory());

	XAP_Dialog_Print * pDialog
		= static_cast<XAP_Dialog_Print *>(pDialogFactory->requestDialog(bPrintDirectly? XAP_DIALOG_ID_PRINT_DIRECTLY: XAP_DIALOG_ID_PRINT));
	UT_ASSERT(pDialog);
	if (!pDialog)
		return false;

	FL_DocLayout* pLayout = pView->getLayout();
	PD_Document * doc = pLayout->getDocument();

	pDialog->setPaperSize (pView->getPageSize().getPredefinedName());
	pDialog->setDocumentTitle(pFrame->getNonDecoratedTitle());
	pDialog->setDocumentPathname(!doc->getFilename().empty()
				     ? doc->getFilename().c_str()
				     : pFrame->getNonDecoratedTitle());
	pDialog->setEnablePageRangeButton(true,1,pLayout->countPages());
	int selectionFirst = 0;
	int selectionLast = 0;
	if (!pView->isSelectionEmpty()) {
		PD_DocumentRange range;
		pView->getDocumentRangeOfCurrentSelection(&range);
		selectionFirst = s_pageAt(pView, range.m_pos1);
		PT_DocPosition end = range.m_pos2;
		if (end > range.m_pos1)
			end--;
		selectionLast = s_pageAt(pView, end);
		if (selectionLast < selectionFirst) {
			int swap = selectionFirst;
			selectionFirst = selectionLast;
			selectionLast = swap;
		}
	}
	pDialog->setEnablePrintSelection(selectionFirst >= 1 && selectionLast >= selectionFirst);
	pDialog->setEnablePrintToFile(true);
	pDialog->setTryToBypassActualDialog(bTryToSuppressDialog);

//
// Turn on Wait cursor
//
	pView->setCursorWait();
//		s_pLoadingFrame = pFrame;
//		s_pLoadingDoc = static_cast<AD_Document *>(doc);

	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	std::string msg;
	pSS->getValueUTF8(AP_STRING_ID_MSG_PrintingDoc, msg);

	pFrame->setStatusMessage (msg);

	GR_Graphics * pGraphics = dynamic_cast<XAP_CocoaDialog_Print*>(pDialog)->getPrinterGraphicsContext();
	UT_ASSERT(pGraphics->queryProperties(GR_Graphics::DGP_PAPER));

	FL_DocLayout * pDocLayout = new FL_DocLayout(doc,pGraphics);
	FV_View * pPrintView = new FV_View(XAP_App::getApp(), nullptr, pDocLayout);
	pPrintView->getLayout()->fillLayouts();
	pPrintView->getLayout()->formatAll();


//	const char *pDocName = ((doc->getFilename()) ? doc->getFilename() : pFrame->getNonDecoratedTitle());

	GR_CocoaGraphics * cocoaGraphics = dynamic_cast<GR_CocoaGraphics *>(pGraphics);
	XAP_PrintingNSView * printingView = (XAP_PrintingNSView *)cocoaGraphics->_getView();
	[printingView setSelectionPagesFrom:selectionFirst to:selectionLast];
	dynamic_cast<XAP_CocoaDialog_Print*>(pDialog)->runPrint(pFrame, pPrintView, 0, 0);

//	s_actuallyPrint(doc, pGraphics, pPrintView, pDocName, nCopies, bCollate,
//			iWidth,  iHeight, nToPage, nFromPage);

	delete pDocLayout;
	delete pPrintView;

	pDialog->releasePrinterGraphicsContext(pGraphics);

//
// Turn off wait cursor
//
	pView->clearCursorWait();
//	s_pLoadingFrame = nullptr;


	XAP_Dialog_Print::tAnswer ans = pDialog->getAnswer();
	bool bOK = (ans == XAP_Dialog_Print::a_OK);


	pDialogFactory->releaseDialog(pDialog);

	return bOK;
}
