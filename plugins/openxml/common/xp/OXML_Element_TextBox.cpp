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
#include "OXML_Element_TextBox.h"
#include "OXML_AnchorLayout.h"
#include "OXML_Document.h"

// AbiWord includes
#include "ut_types.h"
#include "ut_misc.h"
#include "pd_Document.h"

#include <cstring>

// External includes
#include <string>

OXML_Element_TextBox::OXML_Element_TextBox(const std::string & id) : 
	OXML_Element(id, TXTBX_TAG, TEXTBOX),
	m_hasAnchorLayout(false),
	m_hasHOffset(false),
	m_hOffsetIn(0.0),
	m_hasVOffset(false),
	m_vOffsetIn(0.0)
{
	//Intentionally empty
}

void OXML_Element_TextBox::setAnchorLayout(const std::string& hFrom, const std::string& vFrom,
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

void OXML_Element_TextBox::_resolveAnchorGeometry()
{
	if (!m_hasAnchorLayout)
		return;
	OXML_resolveAnchorGeometry(this, OXML_Document::getInstance(),
							   m_hFrom, m_vFrom, m_hAlign, m_vAlign,
							   m_hasHOffset, m_hOffsetIn, m_hasVOffset, m_vOffsetIn);
}

OXML_Element_TextBox::~OXML_Element_TextBox()
{

}

UT_Error OXML_Element_TextBox::serialize(IE_Exp_OpenXML* exporter)
{
	UT_Error err = UT_OK;

	std::string tbId = "textboxId";
	tbId += getId();

	err = exporter->startTextBox(TARGET, tbId.c_str());
	if(err != UT_OK)
		return err;

	err = this->serializeProperties(exporter);
	if(err != UT_OK)
		return err;

	err = exporter->startTextBoxContent(TARGET);
	if(err != UT_OK)
		return err;

	err = this->serializeChildren(exporter);
	if(err != UT_OK)
		return err;

	err = exporter->finishTextBoxContent(TARGET);
	if(err != UT_OK)
		return err;

	return exporter->finishTextBox(TARGET);
}

UT_Error OXML_Element_TextBox::serializeProperties(IE_Exp_OpenXML* exporter)
{
	//TODO: Add all the property serializations here
	UT_Error err = UT_OK;
	const gchar* szValue = nullptr;

	err = exporter->startTextBoxProperties(TARGET);
	if(err != UT_OK)
		return err;

	if(getProperty("frame-width", szValue) == UT_OK)
	{
		err = exporter->setTextBoxWidth(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("frame-height", szValue) == UT_OK)
	{
		err = exporter->setTextBoxHeight(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	return exporter->finishTextBoxProperties(TARGET);
}

UT_Error OXML_Element_TextBox::addToPT(PD_Document* pDocument)
{
	UT_Error ret = UT_OK;

	const gchar* skipFrame = nullptr;
	if(getProperty("docx-skip-frame", skipFrame) == UT_OK && skipFrame && !strcmp(skipFrame, "1"))
		return UT_OK;

	ret = setProperty("frame-type", "textbox");
	if(ret != UT_OK)
		return ret;

	_resolveAnchorGeometry();
	OXML_applyWrapDistance(this);

	const gchar* szExisting = nullptr;
	if(getProperty("position-to", szExisting) != UT_OK || !szExisting || !*szExisting)
	{
		ret = setProperty("position-to", "column-above-text");
		if(ret != UT_OK)
			return ret;
	}

	if(getProperty("wrap-mode", szExisting) != UT_OK || !szExisting || !*szExisting)
	{
		ret = setProperty("wrap-mode", "wrapped-both");
		if(ret != UT_OK)
			return ret;
	}

	if(getProperty("background-color", szExisting) != UT_OK || !szExisting || !*szExisting)
	{
		ret = setProperty("background-color", "ffffff");
		if(ret != UT_OK)
			return ret;
	}

	if(getProperty("bg-style", szExisting) != UT_OK || !szExisting || !*szExisting)
	{
		ret = setProperty("bg-style", "1");
		if(ret != UT_OK)
			return ret;
	}

	const PP_PropertyVector attr = this->getAttributesWithProps();
	ret = pDocument->appendStrux(PTX_SectionFrame, attr) ? UT_OK : UT_ERROR;
	if(ret != UT_OK)
		return ret;

	ret = this->addChildrenToPT(pDocument);
	if(ret != UT_OK)
		return ret;

	ret = pDocument->appendStrux(PTX_EndFrame, PP_NOPROPS) ? UT_OK : UT_ERROR;
	return ret;
}

