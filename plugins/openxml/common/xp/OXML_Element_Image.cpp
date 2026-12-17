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
#include "pd_Document.h"

#include <cstring>

OXML_Element_Image::OXML_Element_Image(const std::string & id) : 
	OXML_Element(id, IMG_TAG, IMAGE),
	m_forceInline(false)
{
}

OXML_Element_Image::~OXML_Element_Image()
{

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
	}
	else
	{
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
