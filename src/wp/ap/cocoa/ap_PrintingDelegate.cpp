/* AbiWord
 * Copyright (C) 2003 Hubert Figuiere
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

#include "ut_types.h"
#include "gr_DrawArgs.h"
#include "fp_PageSize.h"
#include "fp_Page.h"
#include "fl_DocLayout.h"
#include "fv_View.h"
#include "ap_PrintingDelegate.h"


void s_printPage(PD_Document */*doc*/,  GR_Graphics *pGraphics,
		     FV_View * pPrintView, const char *pDocName,
		     UT_sint32 iWidth,  UT_sint32 iHeight,
             int nPage)
{
	dg_DrawArgs da;
	memset(&da, 0, sizeof(da));
	da.pG = pGraphics;

	FL_DocLayout * pLayout = pPrintView ? pPrintView->getLayout() : nullptr;
	fp_Page * pPage = (pLayout && nPage >= 1) ? pLayout->getNthPage(nPage - 1) : nullptr;
	const fp_PageSize ps = pPage ? pPage->getPageSize() : pPrintView->getPageSize();
	const UT_sint32 pageWidth = pPage ? pPage->getWidth() : iWidth;
	const UT_sint32 pageHeight = pPage ? pPage->getHeight() : iHeight;

	pGraphics->setPortrait(ps.isPortrait());
	pGraphics->m_iRasterPosition = (nPage - 1) * pageHeight;
	pGraphics->startPage(pDocName, nPage, ps.isPortrait(), pageWidth, pageHeight);
	pPrintView->drawPage(nPage-1, &da);
}

AP_PrintingDelegate::AP_PrintingDelegate(FV_View* pView, GR_Graphics* pGraphics)
	: XAP_PrintingDelegate(),
		m_pView(pView),
		m_pGraphics(pGraphics)
{
	
}


int AP_PrintingDelegate::getPageCount()
{
	return m_pView->getLayout()->countPages();
}



void AP_PrintingDelegate::printPage(int pageNum)
{
	GR_Graphics* pG = m_pGraphics ? m_pGraphics : m_pView->getLayout()->getGraphics();
	s_printPage(m_pView->getLayout()->getDocument(), pG, m_pView, 
			"", 0, 0, pageNum);
}

