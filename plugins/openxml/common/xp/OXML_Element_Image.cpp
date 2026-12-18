/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 * 
 * Copyright (C) 2008 Firat Kiyak <firatkiyak@gmail.com>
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

// Class definition include
#include "OXML_Element_Image.h"

// AbiWord includes
#include "ut_std_string.h"
#include "ut_types.h"
#include "ut_string.h"
#include "ut_units.h"
#include "pd_Document.h"

#include <algorithm>
#include <cstring>

static double abi_dim_to_inches(const std::string& dim, double fallback)
{
	if (dim.empty())
		return fallback;
	if (UT_hasDimensionComponent(dim.c_str()))
		return UT_convertToInches(dim.c_str());
	double v = UT_convertDimensionless(dim.c_str());
	return v > 0.0 ? v : fallback;
}

static std::string abi_format_inches(double inches)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.6f", inches);
	std::string s(buf);
	s += "in";
	return s;
}

OXML_Element_Image::OXML_Element_Image(const std::string & id) : 
	OXML_Element(id, IMG_TAG, IMAGE),
	m_forceInline(false),
	m_hasAnchorLayout(false),
	m_hasHOffset(false),
	m_hOffsetIn(0.0),
	m_hasVOffset(false),
	m_vOffsetIn(0.0)
{
}

void OXML_Element_Image::setAnchorLayout(const std::string& hFrom, const std::string& vFrom,
										 const std::string& hAlign, const std::string& vAlign,
										 bool hasHOffset, double hOffsetIn,
										 bool hasVOffset, double vOffsetIn)
{
	m_hasAnchorLayout = true;
	m_hFrom = hFrom;
	m_vFrom = vFrom;
	m_hAlign = hAlign;
	m_vAlign = vAlign;
	m_hasHOffset = hasHOffset;
	m_hOffsetIn = hOffsetIn;
	m_hasVOffset = hasVOffset;
	m_vOffsetIn = vOffsetIn;
}

void OXML_Element_Image::_resolveAnchorGeometry(OXML_Document* doc)
{
	if (!m_hasAnchorLayout)
		return;

	const double pageW = doc ? abi_dim_to_inches(doc->getPageWidth(), 8.5) : 8.5;
	const double pageH = doc ? abi_dim_to_inches(doc->getPageHeight(), 11.0) : 11.0;
	const double marginL = doc ? abi_dim_to_inches(doc->getPageMarginLeft(), 1.0) : 1.0;
	const double marginR = doc ? abi_dim_to_inches(doc->getPageMarginRight(), 1.0) : 1.0;
	const double marginT = doc ? abi_dim_to_inches(doc->getPageMarginTop(), 1.0) : 1.0;
	const double marginB = doc ? abi_dim_to_inches(doc->getPageMarginBottom(), 1.0) : 1.0;
	const double colW = std::max(0.5, pageW - marginL - marginR);
	const double colH = std::max(0.5, pageH - marginT - marginB);

	const gchar* szW = nullptr;
	const gchar* szH = nullptr;
	getProperty("frame-width", szW);
	getProperty("frame-height", szH);
	const double imgW = (szW && *szW) ? UT_convertToInches(szW) : 1.0;
	const double imgH = (szH && *szH) ? UT_convertToInches(szH) : 1.0;

	// Resolve horizontal position in page coordinates first.
	double refX = marginL;
	double refW = colW;
	if (m_hFrom == "page")
	{
		refX = 0.0;
		refW = pageW;
	}
	else if (m_hFrom == "leftMargin")
	{
		refX = 0.0;
		refW = marginL;
	}
	else if (m_hFrom == "rightMargin")
	{
		refX = pageW - marginR;
		refW = marginR;
	}

	double pageX = refX;
	if (!m_hAlign.empty())
	{
		if (m_hAlign == "center")
			pageX = refX + std::max(0.0, (refW - imgW) * 0.5);
		else if (m_hAlign == "right" || m_hAlign == "outside")
			pageX = refX + std::max(0.0, refW - imgW);
		else // "left", "inside"
			pageX = refX;
	}
	else if (m_hasHOffset)
	{
		pageX = refX + m_hOffsetIn;
	}

	// Pick AbiWord position-to mode from vertical anchor reference.
	const bool vIsPage = (m_vFrom == "page" || m_vFrom == "topMargin" || m_vFrom == "bottomMargin");
	const bool vIsColumn = (m_vFrom == "margin" || m_vFrom == "insideMargin" || m_vFrom == "outsideMargin");

	if (vIsPage)
	{
		double refY = 0.0;
		double refH = pageH;
		if (m_vFrom == "topMargin")
		{
			refY = 0.0;
			refH = marginT;
		}
		else if (m_vFrom == "bottomMargin")
		{
			refY = pageH - marginB;
			refH = marginB;
		}
		double pageY = refY;
		if (!m_vAlign.empty())
		{
			if (m_vAlign == "center")
				pageY = refY + std::max(0.0, (refH - imgH) * 0.5);
			else if (m_vAlign == "bottom" || m_vAlign == "outside")
				pageY = refY + std::max(0.0, refH - imgH);
			else
				pageY = refY;
		}
		else if (m_hasVOffset)
		{
			pageY = refY + m_vOffsetIn;
		}

		setProperty("position-to", "page-above-text");
		setProperty("frame-page-xpos", abi_format_inches(pageX));
		setProperty("frame-page-ypos", abi_format_inches(pageY));
	}
	else if (vIsColumn)
	{
		double colY = 0.0;
		if (!m_vAlign.empty())
		{
			if (m_vAlign == "center")
				colY = std::max(0.0, (colH - imgH) * 0.5);
			else if (m_vAlign == "bottom" || m_vAlign == "outside")
				colY = std::max(0.0, colH - imgH);
			else
				colY = 0.0;
		}
		else if (m_hasVOffset)
		{
			colY = m_vOffsetIn;
		}

		setProperty("position-to", "column-above-text");
		setProperty("frame-col-xpos", abi_format_inches(pageX - marginL));
		setProperty("frame-col-ypos", abi_format_inches(colY));
	}
	else
	{
		// Anchored to paragraph / line (default Word anchor).
		const double relX = pageX - marginL;
		const double relY = m_hasVOffset ? m_vOffsetIn : 0.0;
		setProperty("position-to", "block-above-text");
		setProperty("xpos", abi_format_inches(relX));
		setProperty("ypos", abi_format_inches(relY));
		setProperty("frame-col-xpos", abi_format_inches(relX));
	}
}

OXML_Element_Image::~OXML_Element_Image()
{

}

bool OXML_Element_Image::isAnchoredFrame() const
{
	if (m_forceInline || getId().empty())
		return false;
	const gchar* szValue = nullptr;
	if (getProperty("height", szValue) == UT_OK && szValue && *szValue)
		return false;
	return true;
}

UT_Error OXML_Element_Image::serialize(IE_Exp_OpenXML* exporter)
{
	UT_Error err = UT_OK;
	const gchar* szValue = nullptr;
	const gchar* height = "1.0in";
	const gchar* width = "1.0in";
	const gchar* xpos = "0.0in";
	const gchar* ypos = "0.0in";
	const gchar* wrapMode = nullptr;
	bool bPositionedImage = false;

	bPositionedImage = (getAttribute("strux-image-dataid", szValue) == UT_OK);

	if (!bPositionedImage && (getAttribute("dataid", szValue) != UT_OK || !szValue))
	{
		return UT_OK;
	}
	if (!szValue)
	{
		return UT_OK;
	}

	std::string sEscValue = UT_escapeXML(szValue);

	std::string filename("");
	filename += sEscValue;

	std::string extension;
	if(!exporter->getDoc()->getDataItemFileExtension(szValue, extension))
		extension = ".png";
	filename += extension;

	// rId1..rId5 are taken by styles, numbering, settings and the notes
	// parts. An element id in that range gave two relationships one Id.
	std::string relId("rIdImg");
	relId += getId();

	err = exporter->setImageRelation(filename.c_str(), relId.c_str());
	if(err != UT_OK)
		return err;

	if(bPositionedImage)
	{
		// The layout reads a different pair for each anchor. A column
		// image has no xpos/ypos until it is dragged, so writing those
		// defaults put it at the origin.
		const gchar* positionTo = nullptr;
		// ST_RelFromH has no "paragraph" value; Word rejects the file.
		const char* relativeH = "column";
		const char* relativeV = "paragraph";
		const char* xName = "xpos";
		const char* yName = "ypos";
		getProperty("position-to", positionTo);
		if(positionTo && !strcmp(positionTo, "column-above-text"))
		{
			relativeH = "column";
			relativeV = "margin";
			xName = "frame-col-xpos";
			yName = "frame-col-ypos";
		}
		else if(positionTo && !strcmp(positionTo, "page-above-text"))
		{
			relativeH = "page";
			relativeV = "page";
			xName = "frame-page-xpos";
			yName = "frame-page-ypos";
		}
		xpos = "0.0in";
		ypos = "0.0in";
		const gchar* storedX = nullptr;
		const gchar* storedY = nullptr;
		if(getProperty(xName, storedX) == UT_OK && storedX && *storedX)
			xpos = storedX;
		if(getProperty(yName, storedY) == UT_OK && storedY && *storedY)
			ypos = storedY;
		getProperty("wrap-mode", wrapMode);
		getProperty("frame-height", height);
		getProperty("frame-width", width);
		err = exporter->setPositionedImage(getId().c_str(), relId.c_str(), filename.c_str(), width, height, xpos, ypos, wrapMode, relativeH, relativeV, TARGET);
		if(err != UT_OK)
			return err;
	}
	else
	{
		// inline image
		getProperty("height", height);
		getProperty("width", width);
		err = exporter->setImage(getId().c_str(), relId.c_str(), filename.c_str(), width, height, TARGET);
		if(err != UT_OK)
			return err;
	}
	return UT_OK;
}

UT_Error OXML_Element_Image::addToPT(PD_Document * pDocument)
{
	OXML_Document* doc = OXML_Document::getInstance();
	if(!doc)
	{
		return UT_OK;
	}
	OXML_SharedImage sImage = doc->getImageById(getId());
	if(!sImage)
	{
		if(!getChildren().empty())
			return this->addChildrenToPT(pDocument);
		UT_DEBUGMSG(("SERHAT: Skipping image element in import, since fail occurred in import of image data previously\n"));
		return UT_OK;
	}

	UT_Error ret = UT_OK;
	bool bInline = m_forceInline;
	const gchar* szValue = nullptr;

	if(!bInline)
	{
		ret = getProperty("height", szValue);
		if(ret == UT_OK && szValue && *szValue)
		{
			bInline = true;
		}
	}

	if(bInline)
	{
		const gchar* szWidth = nullptr;
		if(getProperty("width", szWidth) != UT_OK || !szWidth || !*szWidth)
		{
			const gchar* szFrameWidth = nullptr;
			if(getProperty("frame-width", szFrameWidth) == UT_OK && szFrameWidth && *szFrameWidth)
				setProperty("width", szFrameWidth);
		}
		const gchar* szHeight = nullptr;
		if(getProperty("height", szHeight) != UT_OK || !szHeight || !*szHeight)
		{
			const gchar* szFrameHeight = nullptr;
			if(getProperty("frame-height", szFrameHeight) == UT_OK && szFrameHeight && *szFrameHeight)
				setProperty("height", szFrameHeight);
		}
		const gchar* szRot = nullptr;
		if (getProperty("image-rotate", szRot) == UT_OK && szRot && *szRot)
		{
			int rot = ((atoi(szRot) % 360) + 360) % 360;
			if ((rot >= 45 && rot < 135) || (rot >= 225 && rot < 315))
			{
				const gchar* curW = nullptr;
				const gchar* curH = nullptr;
				if (getProperty("width", curW) == UT_OK && curW && *curW &&
					getProperty("height", curH) == UT_OK && curH && *curH)
				{
					std::string oldW(curW);
					std::string oldH(curH);
					setProperty("width", oldH);
					setProperty("height", oldW);
				}
			}
		}
	}
	else
	{
		const gchar* szRot = nullptr;
		if (getProperty("image-rotate", szRot) == UT_OK && szRot && *szRot)
		{
			int rot = ((atoi(szRot) % 360) + 360) % 360;
			if ((rot >= 45 && rot < 135) || (rot >= 225 && rot < 315))
			{
				const gchar* curW = nullptr;
				const gchar* curH = nullptr;
				if (getProperty("frame-width", curW) == UT_OK && curW && *curW &&
					getProperty("frame-height", curH) == UT_OK && curH && *curH)
				{
					std::string oldW(curW);
					std::string oldH(curH);
					setProperty("frame-width", oldH);
					setProperty("frame-height", oldW);
				}
			}
		}
		_resolveAnchorGeometry(doc);
		ret = setProperty("frame-type", "image");
		if(ret != UT_OK)
			return ret;
		// Positioned DOCX images have no border unless explicitly styled.
		const gchar* szExisting = nullptr;
		if(getProperty("top-style", szExisting) != UT_OK || !szExisting)
			setProperty("top-style", "none");
		if(getProperty("bot-style", szExisting) != UT_OK || !szExisting)
			setProperty("bot-style", "none");
		if(getProperty("left-style", szExisting) != UT_OK || !szExisting)
			setProperty("left-style", "none");
		if(getProperty("right-style", szExisting) != UT_OK || !szExisting)
			setProperty("right-style", "none");
		if(getProperty("xpad", szExisting) != UT_OK || !szExisting)
			setProperty("xpad", "0in");
		if(getProperty("ypad", szExisting) != UT_OK || !szExisting)
			setProperty("ypad", "0in");
	}

	if(getId().empty())
	{
		if(!getChildren().empty())
			return this->addChildrenToPT(pDocument);
		return UT_OK;
	}

	if(bInline)
	{
		ret = setAttribute("dataid", getId().c_str());
		if(ret != UT_OK)
			return ret;
	}
	else
	{
		ret = setAttribute("strux-image-dataid", getId().c_str());
		if(ret != UT_OK)
			return ret;
	}

	const PP_PropertyVector atts = getAttributesWithProps();

	if(bInline)
	{
		if(!pDocument->appendObject(PTO_Image, atts))
			return UT_ERROR;
		if(!getChildren().empty())
			return this->addChildrenToPT(pDocument);
	}
	else
	{
		ret = pDocument->appendStrux(PTX_SectionFrame, atts) ? UT_OK : UT_ERROR;
		if(ret != UT_OK)
			return ret;

		ret = this->addChildrenToPT(pDocument);
		if(ret != UT_OK)
			return ret;

		ret = pDocument->appendStrux(PTX_EndFrame, PP_NOPROPS) ? UT_OK : UT_ERROR;
		if(ret != UT_OK)
			return ret;
	}
	return UT_OK;
}
