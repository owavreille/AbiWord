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
#include "OXML_Element_Paragraph.h"
#include "OXML_Element_Image.h"
#include "OXML_Document.h"
#include "OXML_Types.h"

// AbiWord includes
#include "ut_types.h"
#include "ut_string.h"
#include "ut_units.h"
#include "pd_Document.h"

#include <algorithm>
#include <vector>

OXML_Element_Paragraph::OXML_Element_Paragraph(const std::string & id) : 
	OXML_Element(id, P_TAG, BLOCK), pageBreak(false), m_section(nullptr)
{
}

OXML_Element_Paragraph::~OXML_Element_Paragraph()
{

}

UT_Error OXML_Element_Paragraph::serialize(IE_Exp_OpenXML* exporter)
{
	UT_Error err = UT_OK;
	const gchar* sdtId = nullptr;
	const gchar* sdtAlias = nullptr;
	const gchar* sdtTag = nullptr;
	bool contentControl = getAttribute("sdt-id", sdtId) == UT_OK && sdtId && *sdtId;
	if (contentControl)
	{
		getAttribute("sdt-alias", sdtAlias);
		getAttribute("sdt-tag", sdtTag);
		err = exporter->startContentControl(TARGET, sdtId, sdtAlias, sdtTag, true);
		if (err != UT_OK)
			return err;
	}

	err = exporter->startParagraph(TARGET);
	if(err != UT_OK)
		return err;

	err = this->serializeProperties(exporter); // Paragraph properties
	if(err != UT_OK)
		return err;

	err = this->serializeChildren(exporter);
	if(err != UT_OK)
		return err;

	err = exporter->finishParagraph(TARGET);
	if (err != UT_OK)
		return err;
	if (contentControl)
		return exporter->finishContentControl(TARGET);
	return UT_OK;
}

UT_Error OXML_Element_Paragraph::serializeChildren(IE_Exp_OpenXML* exporter)
{
	UT_Error ret = UT_OK;

	bool includesList = false;

	OXML_ElementVector::size_type i;
	OXML_ElementVector children = getChildren();
	for (i = 0; i < children.size(); i++)
	{
		// LIST children are handled in serializeProperties function
		if(children[i]->getType() != LIST)
		{	
			if(includesList)
				children[i]->setType(LIST);
			ret = children[i]->serialize(exporter);
			if(ret != UT_OK)
				return ret;
		}
		else 
			includesList = true;
	}

	return ret;
}

UT_Error OXML_Element_Paragraph::serializeProperties(IE_Exp_OpenXML* exporter)
{
	//TODO: Add all the property serializations here
	UT_Error err = UT_OK;
	const gchar* szValue = nullptr;

	err = exporter->startParagraphProperties(TARGET);
	if(err != UT_OK)
		return err;

	if(pageBreak)
	{
		err = exporter->setPageBreak(TARGET);
		if(err != UT_OK)
			return err;	
	}

	if(getAttribute(PT_STYLE_ATTRIBUTE_NAME, szValue) == UT_OK)
	{
		err = exporter->setParagraphStyle(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("widows", szValue) == UT_OK)
	{
		err = exporter->setWidows(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("text-align", szValue) == UT_OK)
	{
		if(!strcmp(szValue, "justify"))
		{
			err = exporter->setTextAlignment(TARGET, "both");
		}
		else if(!strcmp(szValue, "center"))
		{
			err = exporter->setTextAlignment(TARGET, "center");
		}
		else if(!strcmp(szValue, "right"))
		{
			err = exporter->setTextAlignment(TARGET, "right");
		}
		else if(!strcmp(szValue, "left"))
		{
			err = exporter->setTextAlignment(TARGET, "left");
		}

		if(err != UT_OK)
			return err;
	}

	if(getProperty("text-indent", szValue) == UT_OK)
	{
		err = exporter->setTextIndentation(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("margin-left", szValue) == UT_OK)
	{
		err = exporter->setParagraphLeftMargin(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("margin-right", szValue) == UT_OK)
	{
		err = exporter->setParagraphRightMargin(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("margin-bottom", szValue) == UT_OK)
	{
		err = exporter->setParagraphBottomMargin(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("margin-top", szValue) == UT_OK)
	{
		err = exporter->setParagraphTopMargin(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("line-height", szValue) == UT_OK)
	{
		err = exporter->setLineHeight(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("tabstops", szValue) == UT_OK)
	{
		err = exporter->setTabstops(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	if(getProperty("bgcolor", szValue) == UT_OK)
	{
		err = exporter->setBackgroundColor(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	//serialize List here if any list appended to the paragraph since we need properties of
	//list to be included in paragraph properties section
	//also inherit the properties

	OXML_ElementVector::size_type i;
	OXML_ElementVector children = getChildren();
	for (i = 0; i < children.size(); i++)
	{
		children[i]->inheritProperties(this);
		if(children[i]->getType() == LIST)
		{
			err = children[i]->serialize(exporter);
			if(err != UT_OK)
				return err;
		}
	}

	if(m_section)
	{
		err = m_section->serializeProperties(exporter, this); // Section properties
		if(err != UT_OK)
			return err;
	}

	return exporter->finishParagraphProperties(TARGET);
}


UT_Error OXML_Element_Paragraph::addToPT(PD_Document * pDocument)
{
	UT_Error ret = UT_OK;

	if (pDocument == nullptr)
		return UT_ERROR;

	//update list id and parent id here
	const gchar* pListId = getListId();
	const gchar* pListLevel = getListLevel();
	if(pListId && pListLevel && strcmp(pListId, "0") != 0)
	{
		std::string listid(pListId);
		std::string level(pListLevel);
		std::string parentid(pListId);
		const int iLevel = atoi(pListLevel);
		char padded[8];
		g_snprintf(padded, sizeof(padded), "%02d", iLevel < 0 ? 0 : iLevel);
		listid += padded;
		if(iLevel <= 0)
		{	
			parentid = "0";		
		}
		else
		{
			char parentPadded[8];
			g_snprintf(parentPadded, sizeof(parentPadded), "%02d", iLevel - 1);
			parentid += parentPadded;
		}
		
		ret = setAttribute("level", pListLevel);
		if(ret != UT_OK)
			return ret;
	
		ret = setAttribute("listid", listid.c_str());
		if(ret != UT_OK)
			return ret;

		ret = setAttribute("parentid", parentid.c_str());
		if(ret != UT_OK)
			return ret; 	

		//now copy over properties from the corresponding OXML_List object
		OXML_Document* doc = OXML_Document::getInstance();
		if(doc)
		{
			OXML_SharedList sList = doc->getListById(atoi(listid.c_str()));
			if(sList)
			{
				ret = setProperties(sList->getProperties());
				if(ret != UT_OK)
					return ret; 	
			}
		}

	}

	if(pageBreak)
	{
		UT_UCS4Char ucs = UCS_FF;
		ret = pDocument->appendSpan(&ucs, 1) ? UT_OK : UT_ERROR;
		if(ret != UT_OK) 
		{
			return ret;
		}

	}

	// Partition children so positioned frames (PTX_SectionFrame) are emitted
	// AFTER this PTX_Block instead of splitting the block with a spurious empty <p/>.
	// Also handle forced-inline header/footer images that carried wp:align="right" or "center".
	OXML_ElementVector inlineChildren;
	OXML_ElementVector deferredFrames;
	OXML_ElementVector rightAlignedHdrImages;
	bool hasNonImageInline = false;
	std::string soleImageHAlign;
	size_t forcedInlineAlignedCount = 0;

	const OXML_ElementVector& allChildren = getChildren();
	for (const OXML_SharedElement& child : allChildren)
	{
		if (!child)
			continue;
		if (child->getTag() == TXTBX_TAG)
		{
			deferredFrames.push_back(child);
			continue;
		}
		if (child->getTag() == IMG_TAG)
		{
			OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(child.get());
			if (img && img->isAnchoredFrame())
			{
				deferredFrames.push_back(child);
				continue;
			}
			if (img && img->isForceInline() && !img->getHAlign().empty())
			{
				++forcedInlineAlignedCount;
				soleImageHAlign = img->getHAlign();
				if (img->getHAlign() == "right")
				{
					rightAlignedHdrImages.push_back(child);
					continue;
				}
			}
			inlineChildren.push_back(child);
			continue;
		}
		if (child->getTag() == R_TAG)
		{
			const OXML_ElementVector& runChildren = child->getChildren();
			bool hasAnchored = false;
			bool hasRightHdrImg = false;
			bool hasOther = false;
			for (const OXML_SharedElement& rc : runChildren)
			{
				if (!rc) continue;
				if (rc->getTag() == TXTBX_TAG)
				{
					hasAnchored = true;
				}
				else if (rc->getTag() == IMG_TAG)
				{
					OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(rc.get());
					if (img && img->isAnchoredFrame())
					{
						hasAnchored = true;
					}
					else if (img && img->isForceInline() && !img->getHAlign().empty())
					{
						++forcedInlineAlignedCount;
						soleImageHAlign = img->getHAlign();
						if (img->getHAlign() == "right")
							hasRightHdrImg = true;
						else
							hasOther = true;
					}
					else
					{
						hasOther = true;
					}
				}
				else
				{
					hasOther = true;
					hasNonImageInline = true;
				}
			}
			if (hasAnchored || hasRightHdrImg)
			{
				for (const OXML_SharedElement& rc : runChildren)
				{
					if (!rc) continue;
					if (rc->getTag() == TXTBX_TAG)
						deferredFrames.push_back(rc);
					else
					{
						OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(rc.get());
						if (img && img->isAnchoredFrame())
							deferredFrames.push_back(rc);
						else if (img && img->isForceInline() && img->getHAlign() == "right")
							rightAlignedHdrImages.push_back(rc);
					}
				}
				if (!hasOther)
					continue;
			}
			inlineChildren.push_back(child);
			continue;
		}
		hasNonImageInline = true;
		inlineChildren.push_back(child);
	}

	const bool useRightTabForHdrImg = !rightAlignedHdrImages.empty() && hasNonImageInline;
	if (useRightTabForHdrImg)
	{
		const gchar* existingTabs = nullptr;
		if (getProperty("tabstops", existingTabs) != UT_OK || !existingTabs || !*existingTabs)
		{
			OXML_Document* doc = OXML_Document::getInstance();
			double pageW = 8.5, marginL = 1.0, marginR = 1.0;
			if (doc)
			{
				if (!doc->getPageWidth().empty())
					pageW = UT_hasDimensionComponent(doc->getPageWidth().c_str())
						? UT_convertToInches(doc->getPageWidth().c_str())
						: UT_convertDimensionless(doc->getPageWidth().c_str());
				if (!doc->getPageMarginLeft().empty())
					marginL = UT_convertToInches(doc->getPageMarginLeft().c_str());
				if (!doc->getPageMarginRight().empty())
					marginR = UT_convertToInches(doc->getPageMarginRight().c_str());
			}
			double colW = std::max(0.5, pageW - marginL - marginR);
			char buf[G_ASCII_DTOSTR_BUF_SIZE];
			g_ascii_formatd(buf, sizeof(buf), "%.4f", colW);
			std::string tabstop(buf);
			tabstop += "in/R0";
			setProperty("tabstops", tabstop);
		}
	}
	else if (!hasNonImageInline && forcedInlineAlignedCount > 0 && (soleImageHAlign == "right" || soleImageHAlign == "center"))
	{
		const gchar* existingAlign = nullptr;
		if (getProperty("text-align", existingAlign) != UT_OK || !existingAlign || !*existingAlign)
			setProperty("text-align", soleImageHAlign);
	}

	const PP_PropertyVector atts = getAttributesWithProps();

	if (!atts.empty()) {
		ret = pDocument->appendStrux(PTX_Block, atts) ? UT_OK : UT_ERROR;
		if(ret != UT_OK) {
			UT_ASSERT_HARMLESS(ret == UT_OK);
			return ret;
		}
	} else {
		ret = pDocument->appendStrux(PTX_Block, PP_NOPROPS) ? UT_OK : UT_ERROR;
	}


	if(pListId && pListLevel)
	{
		ret = setAttribute("type", "list_label");
		if(ret != UT_OK)
			return ret;

		const PP_PropertyVector ppAttr = getAttributesWithProps();

		if(!pDocument->appendObject(PTO_Field, ppAttr))
			return ret;

		pDocument->appendFmt(ppAttr);

		UT_UCS4String string = "\t";
		pDocument->appendSpan(string.ucs4_str(), string.size());
	}

	for (const OXML_SharedElement& child : inlineChildren)
	{
		UT_Error temp = child->addToPT(pDocument);
		if (temp != UT_OK)
			ret = temp;
	}

	if (!rightAlignedHdrImages.empty())
	{
		if (useRightTabForHdrImg)
		{
			UT_UCS4Char tab = UCS_TAB;
			pDocument->appendSpan(&tab, 1);
		}
		for (const OXML_SharedElement& img : rightAlignedHdrImages)
		{
			UT_Error temp = img->addToPT(pDocument);
			if (temp != UT_OK)
				ret = temp;
		}
	}

	for (const OXML_SharedElement& frame : deferredFrames)
	{
		UT_Error temp = frame->addToPT(pDocument);
		if (temp != UT_OK)
			ret = temp;
	}

	return ret;
}

const gchar* OXML_Element_Paragraph::getListLevel()
{
	UT_Error err = UT_OK;
	const gchar* szValue;

	err = getAttribute("level", szValue);
	if(err != UT_OK)
	{
		return nullptr;
	}
	return szValue;
}

const gchar* OXML_Element_Paragraph::getListId()
{
	UT_Error err = UT_OK;
	const gchar* szValue;

	err = getAttribute("listid", szValue);
	if(err != UT_OK)
	{
		return nullptr;
	}
	return szValue;
}

void OXML_Element_Paragraph::setPageBreak()
{
	pageBreak = true;
}

bool OXML_Element_Paragraph::isNumberedList()
{
	UT_Error err = UT_OK;
	const gchar* szValue;

	err = getProperty("list-style", szValue);
	if(err != UT_OK)
	{
		return false;
	}
	if(!strcmp(szValue, "Numbered List"))
	{
		return true;
	}
	return false;
}

void OXML_Element_Paragraph::setSection(OXML_Section* section)
{
	m_section = section;
}

