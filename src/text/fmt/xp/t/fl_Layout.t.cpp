/* AbiWord Layout, Section, Table, Page & View Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "tf_test.h"
#include "xap_App.h"
#include "pd_Document.h"
#include "fl_DocLayout.h"
#include "fl_SectionLayout.h"
#include "fl_TableLayout.h"
#include "fp_Page.h"
#include "fp_TableContainer.h"
#include "fv_View.h"

#ifdef TOOLKIT_WIN
#include <windows.h>
#include "gr_Win32Graphics.h"
#else
#include "gr_CairoNullGraphics.h"
#endif

#define TFSUITE "core.text.fmt.layout"

namespace {

struct TestGraphicsHolder
{
	GR_Graphics * pG;
#ifdef TOOLKIT_WIN
	HDC hDC;
#endif
	TestGraphicsHolder()
		: pG(nullptr)
#ifdef TOOLKIT_WIN
		, hDC(nullptr)
#endif
	{
		XAP_App * app = XAP_App::getApp();
		if (!app)
			return;
#ifdef TOOLKIT_WIN
		hDC = CreateCompatibleDC(nullptr);
		if (hDC)
		{
			GR_Win32AllocInfo ai(hDC, static_cast<HWND>(nullptr));
			pG = app->newGraphics(ai);
		}
#else
		GR_CairoNullGraphicsAllocInfo ai;
		pG = app->newGraphics(ai);
#endif
	}

	~TestGraphicsHolder()
	{
		delete pG;
		pG = nullptr;
#ifdef TOOLKIT_WIN
		if (hDC)
		{
			DeleteDC(hDC);
			hDC = nullptr;
		}
#endif
	}
};

} // namespace

TFTEST_MAIN("FL_DocLayout + FV_View table insertion formats immediately")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	// Page geometry sanity (fp_Page)
	TFPASS(pLayout->countPages() >= 1);
	fp_Page * pPage = pLayout->getNthPage(0);
	TFPASS(pPage != nullptr);
	if (pPage)
	{
		TFPASS(pPage->getWidth() > 0);
		TFPASS(pPage->getHeight() > 0);
	}

	// Regression guard: inserting a table in the body must format it immediately
	// (no stale format-queue flag leaving the table invisible until another edit).
	pView->cmdInsertTable(2, 3, PP_NOPROPS);

	fl_DocSectionLayout * pDSL = pLayout->getFirstSection();
	TFPASS(pDSL != nullptr);
	fl_TableLayout * pTL = nullptr;
	if (pDSL)
	{
		for (fl_ContainerLayout * pCL = pDSL->getFirstLayout(); pCL; pCL = pCL->getNext())
		{
			if (pCL->getContainerType() == FL_CONTAINER_TABLE)
			{
				pTL = static_cast<fl_TableLayout *>(pCL);
				break;
			}
		}
	}
	TFPASS(pTL != nullptr);
	if (pTL)
	{
		fp_TableContainer * pTab = static_cast<fp_TableContainer *>(pTL->getFirstContainer());
		TFPASS(pTab != nullptr);
		if (pTab)
		{
			TFPASS(pTab->getNumRows() == 2);
			TFPASS(pTab->getNumCols() == 3);
			TFPASS(pTab->getHeight() > 0);
		}
	}

	// Typing inside the newly inserted cell + Undo/Redo must keep layout consistent.
	TFPASS(pView->cmdCharInsert("CellText", false));
	pLayout->updateLayout();
	TFPASS(pLayout->countPages() >= 1);

	pView->cmdUndo(1);
	pLayout->updateLayout();
	pView->cmdRedo(1);
	pLayout->updateLayout();

	// Switching view modes must preserve pages cleanly.
	pView->setViewMode(VIEW_NORMAL);
	TFPASS(pLayout->countPages() >= 1);
	pView->setViewMode(VIEW_WEB);
	TFPASS(pLayout->countPages() >= 1);
	pView->setViewMode(VIEW_PRINT);
	TFPASS(pLayout->countPages() >= 1);

	delete pView;
	delete pLayout;
	doc->unref();
}
