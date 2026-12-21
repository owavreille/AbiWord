/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 * 
 * Copyright (C) 2009 Firat Kiyak <firatkiyak@gmail.com>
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
#include "OXMLi_ListenerState_Textbox.h"

// Internal includes
#include "OXML_Document.h"
#include "OXML_Types.h"
#include "OXMLi_VmlStyle.h"
#include "OXMLi_DrawingContext.h"
#include "ut_units.h"

// AbiWord includes
#include "ut_assert.h"
#include "ut_misc.h"

// External includes
#include <algorithm>
#include <string>

OXMLi_ListenerState_Textbox::OXMLi_ListenerState_Textbox():
	OXMLi_ListenerState(), m_style(""), m_wpsTextBoxStarted(false)
{

}

bool OXMLi_ListenerState_Textbox::isVmlShape(const std::string & name)
{
	return nameMatches(name, NS_V_KEY, "shape") ||
		   nameMatches(name, NS_V_KEY, "rect") ||
		   nameMatches(name, NS_V_KEY, "roundrect") ||
		   nameMatches(name, NS_V_KEY, "oval");
}

static std::string abi_ctx_inches(double inches)
{
	return OXMLi_vmlInchesProp(inches);
}

static void abi_apply_drawing_textbox(OXML_Element_TextBox * rawBox, OXML_SharedElement & textboxElem)
{
	OXMLi_DrawingContext & ctx = OXMLi_drawingContext();
	double wIn = 0.0;
	double hIn = 0.0;
	ctx.childSizeInches(wIn, hIn);
	if (wIn > 0.0)
		textboxElem->setProperty("frame-width", abi_ctx_inches(wIn));
	if (hIn > 0.0)
		textboxElem->setProperty("frame-height", abi_ctx_inches(hIn));

	double childX = 0.0;
	double childY = 0.0;
	ctx.childOffsetInches(childX, childY);
	if (!ctx.inlineDrawing)
	{
		rawBox->setAnchorLayout(ctx.hFrom, ctx.vFrom, ctx.hAlign, ctx.vAlign,
								ctx.hasHOffset || childX != 0.0, ctx.hOffsetIn + childX,
								ctx.hasVOffset || childY != 0.0, ctx.vOffsetIn + childY);
		std::string wrapMode = ctx.hasWrap ? ctx.wrapMode : (ctx.behindDoc ? "below-text" : "above-text");
		if (ctx.behindDoc)
			wrapMode = "below-text";
		textboxElem->setProperty("wrap-mode", wrapMode.c_str());
		const double xpad = ctx.distLIn > ctx.distRIn ? ctx.distLIn : ctx.distRIn;
		const double ypad = ctx.distTIn > ctx.distBIn ? ctx.distTIn : ctx.distBIn;
		const double wrap = xpad > ypad ? xpad : ypad;
		if (wrap > 0.0)
			textboxElem->setProperty("bounding-space", abi_ctx_inches(wrap));
	}
	// bodyPr insets are the text margins inside the shape. Wrap distances stay outside.
	if (ctx.hasInset)
	{
		const double insetX = ctx.insetLIn > ctx.insetRIn ? ctx.insetLIn : ctx.insetRIn;
		const double insetY = ctx.insetTIn > ctx.insetBIn ? ctx.insetTIn : ctx.insetBIn;
		textboxElem->setProperty("xpad", abi_ctx_inches(insetX));
		textboxElem->setProperty("ypad", abi_ctx_inches(insetY));
	}
	if (ctx.shapeNoFill)
		textboxElem->setProperty("bg-style", "0");
	if (ctx.shapeNoLine)
	{
		textboxElem->setProperty("top-style", "none");
		textboxElem->setProperty("bot-style", "none");
		textboxElem->setProperty("left-style", "none");
		textboxElem->setProperty("right-style", "none");
	}
}

// A drawing keeps its image placeholder on the stack until </w:drawing>.
// Grouped captions must be attached beside that image, not inside it:
// AbiWord does not lay out a text box nested in an image frame.
static UT_Error abi_flush_drawing_textbox(OXMLi_ElementStack * stck,
										  OXMLi_SectionStack * sect_stck)
{
	if (!stck || !sect_stck || stck->empty())
		return UT_ERROR;

	OXML_SharedElement elem = stck->top();
	stck->pop();
	if (!stck->empty())
	{
		OXML_SharedElement parent = stck->top();
		if (parent && parent->getTag() == IMG_TAG && stck->size() >= 2)
		{
			stck->pop();
			OXML_SharedElement host = stck->top();
			stck->push(parent);
			if (!host)
				return UT_ERROR;
			return host->appendElement(elem);
		}
		if (!parent)
			return UT_ERROR;
		return parent->appendElement(elem);
	}

	if (sect_stck->empty())
		return UT_ERROR;
	return sect_stck->top()->appendElement(elem);
}

void OXMLi_ListenerState_Textbox::startElement (OXMLi_StartElementRequest * rqst)
{
	if(nameMatches(rqst->pName, NS_W_KEY, "drawing"))
	{
		m_wpsTextBoxStarted = false;
	}
	else if(nameMatches(rqst->pName, NS_WPS_KEY, "wsp"))
	{
		m_wpsTextBoxStarted = false;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "group"))
	{
		const gchar* style = attrMatches(NS_V_KEY, "style", rqst->ppAtts);
		const gchar* coordsize = attrMatches(NS_V_KEY, "coordsize", rqst->ppAtts);
		OXMLi_VmlGroup group;
		const OXMLi_VmlGroup * parent = m_vmlGroups.empty() ? nullptr : &m_vmlGroups.back();
		OXMLi_readVmlGroup(style, coordsize, parent, group);
		if (!m_wrapMode.empty())
			group.wrapMode = m_wrapMode;
		m_vmlGroups.push_back(group);
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_W10_KEY, "wrap"))
	{
		const gchar* type = rqst->ppAtts ? attrMatches(NS_W10_KEY, "type", rqst->ppAtts) : nullptr;
		m_wrapMode = OXMLi_vmlWrapToMode(type ? type : "square");
		if (!m_vmlGroups.empty())
			m_vmlGroups.back().wrapMode = m_wrapMode;
		rqst->handled = true;
	}
	else if(isVmlShape(rqst->pName))
	{
		const gchar* style = attrMatches(NS_V_KEY, "style", rqst->ppAtts);
		if(style)
		{
			m_style = style;
		}
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "textbox") ||
			nameMatches(rqst->pName, NS_WPS_KEY, "txbx"))
	{
		OXML_Element_TextBox * rawBox = new OXML_Element_TextBox("");
		OXML_SharedElement textboxElem(rawBox);
		const OXMLi_VmlGroup * group = m_vmlGroups.empty() ? nullptr : &m_vmlGroups.back();

		if(nameMatches(rqst->pName, NS_WPS_KEY, "txbx"))
		{
			m_wpsTextBoxStarted = true;
			OXMLi_DrawingContext & ctx = OXMLi_drawingContext();
			if (ctx.behindDoc && ctx.shapeNoFill && ctx.shapeNoLine)
				textboxElem->setProperty("docx-skip-frame", "1");
			else
				abi_apply_drawing_textbox(rawBox, textboxElem);
		}
		else if(!m_style.empty())
		{
			const std::string width = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(m_style, "width"), true, group);
			const std::string height = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(m_style, "height"), false, group);
			if(!width.empty())
				textboxElem->setProperty("frame-width", width);
			if(!height.empty())
				textboxElem->setProperty("frame-height", height);

			bool inTableCell = false;
			if (rqst->context)
			{
				for (const std::string& ctx : *rqst->context)
				{
					if (contextMatches(ctx, NS_W_KEY, "tc"))
					{
						inTableCell = true;
						break;
					}
				}
			}
			const bool absolute = OXMLi_vmlStyleIsAbsolute(m_style) ||
				(group && OXMLi_vmlStyleIsAbsolute(group->style));
			if (!inTableCell && absolute)
			{
				std::string wrapMode = m_wrapMode;
				if (group && !group->wrapMode.empty())
					wrapMode = group->wrapMode;
				OXMLi_VmlAnchor anchor;
				OXMLi_computeVmlAnchor(m_style, group, wrapMode, anchor);
				rawBox->setAnchorLayout(anchor.hFrom, anchor.vFrom, anchor.hAlign, anchor.vAlign,
										anchor.hasHOffset, anchor.hOffsetIn,
										anchor.hasVOffset, anchor.vOffsetIn);
				textboxElem->setProperty("wrap-mode", anchor.wrapMode.c_str());
				if (anchor.hasXPad || anchor.hasYPad)
				{
					const double pad = std::max(anchor.hasXPad ? anchor.xpadIn : 0.0,
												anchor.hasYPad ? anchor.ypadIn : 0.0);
					textboxElem->setProperty("bounding-space", OXMLi_vmlInchesProp(pad));
				}
			}
		}

		rqst->stck->push(textboxElem);
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_W_KEY, "txbxContent"))
	{
		rqst->handled = true;
	}
}

void OXMLi_ListenerState_Textbox::endElement (OXMLi_EndElementRequest * rqst)
{
	if(nameMatches(rqst->pName, NS_V_KEY, "group"))
	{
		if (!m_vmlGroups.empty())
			m_vmlGroups.pop_back();
		if (m_vmlGroups.empty())
			m_wrapMode.clear();
		rqst->handled = true;
	}
	else if(isVmlShape(rqst->pName))
	{
		m_style = "";
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WPS_KEY, "wsp"))
	{
		OXMLi_DrawingContext & ctx = OXMLi_drawingContext();
		const bool invisible = ctx.behindDoc && ctx.shapeNoFill && ctx.shapeNoLine;
		if (!m_wpsTextBoxStarted && ctx.active && !ctx.inlineDrawing && !invisible && ctx.hasShapeBox)
		{
			OXML_Element_TextBox * rawBox = new OXML_Element_TextBox("");
			OXML_SharedElement textboxElem(rawBox);
			abi_apply_drawing_textbox(rawBox, textboxElem);
			rqst->stck->push(textboxElem);
			rqst->handled = (abi_flush_drawing_textbox(rqst->stck, rqst->sect_stck) == UT_OK);
		}
		else
			rqst->handled = true;
		m_wpsTextBoxStarted = false;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "textbox") ||
			nameMatches(rqst->pName, NS_WPS_KEY, "txbx"))
	{
		rqst->handled = (abi_flush_drawing_textbox(rqst->stck, rqst->sect_stck) == UT_OK);
	}
	else if(nameMatches(rqst->pName, NS_W_KEY, "txbxContent"))
	{
		rqst->handled = true;
	}
}

void OXMLi_ListenerState_Textbox::charData (OXMLi_CharDataRequest * /*rqst*/)
{
	//don't do anything here
}
