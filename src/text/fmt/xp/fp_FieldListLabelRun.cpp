/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
 * BIDI Copyright (c) 2001,2002 Tomas Frydrych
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


#include "fp_FieldListLabelRun.h"
#include "fl_BlockLayout.h"
#include "ut_debugmsg.h"
#include "pd_Document.h"
#include "gr_Graphics.h"
#include "gr_Image.h"
#include "gr_Painter.h"
#include "gr_DrawArgs.h"
#include "fp_Line.h"
#include <string.h>

fp_FieldListLabelRun::fp_FieldListLabelRun(fl_BlockLayout* pBL,UT_uint32 iOffsetFirst, UT_uint32 iLen)
	: fp_FieldRun(pBL,iOffsetFirst, iLen),
	  m_pBulletImage(nullptr),
	  m_iBulletWidth(0),
	  m_iBulletHeight(0)
{
    UT_ASSERT(pBL);
	_setDirection(pBL->getDominantDirection());
}

fp_FieldListLabelRun::~fp_FieldListLabelRun()
{
	DELETEP(m_pBulletImage);
}

bool fp_FieldListLabelRun::calculateValue(void)
{
	UT_UCS4Char sz_ucs_FieldValue[FPFIELD_MAX_LENGTH + 1];
	UT_uint32 i = 0;
	const UT_UCS4Char *  listlabel = nullptr;
	if(getBlock()->isContainedByTOC())
	{
		xxx_UT_DEBUGMSG(("!!!!!!------!!!! ListLabel in TOC!!!! \n"));
//
// First Find the block in the document.
//
		pf_Frag_Strux* sdh = getBlock()->getStruxDocHandle();
		PD_Document * pDoc = getBlock()->getDocument();
		PT_DocPosition pos = pDoc->getStruxPosition(sdh)+1;
		FL_DocLayout * pLayout = getBlock()->getDocLayout();
		fl_BlockLayout * pBlockInDoc = pLayout->findBlockAtPosition(pos);
		if(pBlockInDoc == nullptr)
		{
			sz_ucs_FieldValue[0] = static_cast<UT_UCS4Char>(' ');
			sz_ucs_FieldValue[1] = 0;
			return _setValue(sz_ucs_FieldValue);
		}
		i = 0;
		listlabel = pBlockInDoc->getListLabel();

	}
	else
	{
		i = 0;
		listlabel = getBlock()->getListLabel();
	}
	if(listlabel == nullptr)
	{
		sz_ucs_FieldValue[0] = 0;
	}
	else
	{
		//
		// This code is here because UT_UCS_copy_char is broken
		//
		i = 0;
		UT_uint32 len = UT_MIN(UT_UCS4_strlen(listlabel), static_cast<UT_uint32>(FPFIELD_MAX_LENGTH));
		for(i = 0; i < len; i++)
		{
			sz_ucs_FieldValue[i] = *listlabel++;
		}
		sz_ucs_FieldValue[len] = 0;
//		m_sFieldValue[0] =  0; // Force an update!!!
	}
	return _setValue(sz_ucs_FieldValue);
}

void fp_FieldListLabelRun::_ensureBulletImage(GR_Graphics * pG)
{
	if (m_sBulletImage.empty() || !pG)
		return;
	if (m_pBulletImage)
		return;

	UT_ConstByteBufPtr pBytes;
	std::string sMime;
	if (!getBlock()->getDocument()->getDataItemDataByName(m_sBulletImage.c_str(),
														  pBytes, &sMime, nullptr)
		|| !pBytes)
		return;

	UT_sint32 iSize = getAscent() + getDescent();
	if (iSize <= 0)
		iSize = getHeight();
	if (iSize <= 0)
		iSize = pG->tlu(12);

	const gchar * pszNoAuto = nullptr;
	if (getBlock())
		pszNoAuto = getBlock()->getProperty("list-bullet-no-autosize", true);
	const bool bNoAuto = pszNoAuto && strcmp(pszNoAuto, "yes") == 0;

	m_iBulletHeight = iSize;
	m_iBulletWidth = iSize;
	m_pBulletImage = pG->createNewImage(m_sBulletImage.c_str(), pBytes, sMime,
										bNoAuto ? 0 : pG->tdu(m_iBulletWidth),
										bNoAuto ? 0 : pG->tdu(m_iBulletHeight));
	if (bNoAuto && m_pBulletImage)
	{
		UT_sint32 iNativeW = pG->tlu(m_pBulletImage->getDisplayWidth());
		UT_sint32 iNativeH = pG->tlu(m_pBulletImage->getDisplayHeight());
		if (iNativeW > 0)
			m_iBulletWidth = iNativeW;
		if (iNativeH > 0)
			m_iBulletHeight = iNativeH;
	}
}

void fp_FieldListLabelRun::_draw(dg_DrawArgs* pDA)
{
	_ensureBulletImage(pDA->pG);
	if (!m_pBulletImage)
	{
		_defaultDraw(pDA);
		return;
	}

	GR_Painter painter(pDA->pG);
	UT_sint32 yDraw = pDA->yoff - getAscent();
	painter.drawImage(m_pBulletImage, pDA->xoff, yDraw);
}

void fp_FieldListLabelRun::_lookupProperties(const PP_AttrProp * pSpanAP,
											 const PP_AttrProp * pBlockAP,
											 const PP_AttrProp * pSectionAP,
											 GR_Graphics * pG)
{
  fp_FieldRun::_lookupProperties (pSpanAP, pBlockAP, pSectionAP,pG) ;

	const gchar * pszImage = nullptr;
	if (pBlockAP)
		pBlockAP->getProperty("list-bullet-image", pszImage);
	if ((!pszImage || !*pszImage) && getBlock())
		pszImage = getBlock()->getProperty("list-bullet-image", true);

	std::string sNew = (pszImage && *pszImage) ? pszImage : "";
	if (sNew != m_sBulletImage)
	{
		m_sBulletImage = sNew;
		DELETEP(m_pBulletImage);
		markWidthDirty();
	}
}

bool fp_FieldListLabelRun::_recalcWidth(void)
{
	if (m_sBulletImage.empty())
		return fp_FieldRun::_recalcWidth();

	_ensureBulletImage(getGraphics());
	UT_sint32 iNewWidth = m_iBulletWidth;
	if (iNewWidth <= 0)
		iNewWidth = getAscent() + getDescent();
	if (iNewWidth != getWidth())
	{
		clearScreen();
		markAsDirty();
		if (getLine())
			getLine()->setNeedsRedraw();
		if (getBlock())
			getBlock()->setNeedsRedraw();
		_setWidth(iNewWidth);
		return true;
	}
	return false;
}
