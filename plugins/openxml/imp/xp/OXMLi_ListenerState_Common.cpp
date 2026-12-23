/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 * 
 * Copyright (C) 2007 Philippe Milot <PhilMilot@gmail.com>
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
#include "OXMLi_ListenerState_Common.h"

// Internal includes
#include "OXMLi_Types.h"
#include "OXMLi_PackageManager.h"
#include "OXML_Document.h"
#include "OXML_Element.h"
#include "OXML_Element_Comment.h"
#include "OXML_Element_Run.h"
#include "OXML_Element_Text.h"
#include "OXML_Element_Field.h"
#include "OXML_Types.h"
#include "OXML_Theme.h"
#include "OXML_Style.h"
#include "OXML_Section.h"
#include "OXML_FontManager.h"

// AbiWord includes
#include "ut_unicode.h"
#include "ut_units.h"
#include "ut_misc.h"
#include "ut_debugmsg.h"
#include "ut_assert.h"

// External includes
#include <cstring>
#include <cstdio>

OXMLi_ListenerState_Common::OXMLi_ListenerState_Common() : 
	OXMLi_ListenerState(), 
	m_pendingSectBreak(false),
	m_pendingSectBreakType(NEXTPAGE_BREAK),
	m_eqField(false),
	m_pageNumberField(false),
	m_fldChar(false),
	m_skipFieldResult(false),
	m_nextRevision(0),
	m_nextControl(0)
{

}

void OXMLi_ListenerState_Common::_applyRevision(OXML_Element* elem)
{
	if (elem && !m_revisions.empty())
		elem->setAttribute("revision", m_revisions.top().token.c_str());
}

void OXMLi_ListenerState_Common::_applyControl(OXML_Element* elem, bool block)
{
	if (!elem || m_controls.empty())
		return;
	const OXMLi_ContentControl& ctrl = m_controls.top();
	if (!ctrl.inContent || ctrl.block != block || ctrl.id.empty())
		return;
	elem->setAttribute("sdt-id", ctrl.id.c_str());
	if (!ctrl.alias.empty())
		elem->setAttribute("sdt-alias", ctrl.alias.c_str());
	if (!ctrl.tag.empty())
		elem->setAttribute("sdt-tag", ctrl.tag.c_str());
}

OXMLi_ListenerState_Common::~OXMLi_ListenerState_Common()
{
}

void OXMLi_ListenerState_Common::startElement (OXMLi_StartElementRequest * rqst)
{
	UT_return_if_fail( this->_error_if_fail(rqst != nullptr) );

	if(nameMatches(rqst->pName, NS_W_KEY, "instrText"))
	{
		rqst->handled = true;
	} else if(nameMatches(rqst->pName, NS_W_KEY, "fldChar")) {
		const gchar* fldCharType = attrMatches(NS_W_KEY, "fldCharType", rqst->ppAtts);
		if(!fldCharType)
		{
			UT_DEBUGMSG(("SERHAT: fldChar tag without fldCharType attribute\n"));
			return;
		}
		if(!strcmp(fldCharType, "begin"))
		{
			if(m_fldChar)
			{
				FieldState outer;
				outer.eqField = m_eqField;
				outer.pageNumberField = m_pageNumberField;
				outer.fldChar = m_fldChar;
				outer.skipFieldResult = m_skipFieldResult;
				outer.fieldInstr = m_fieldInstr;
				m_fieldStack.push(outer);
			}
			m_eqField = false;
			m_pageNumberField = false;
			m_fldChar = true;
			m_skipFieldResult = false;
			m_fieldInstr.clear();
		}
		else if(!strcmp(fldCharType, "separate"))
		{
			if(m_fldChar && !m_eqField && !m_pageNumberField && !m_fieldInstr.empty())
			{
				OXML_Element_Field probe("", m_fieldInstr, "");
				if(probe.getFieldType() != fd_Field::FD_None)
				{
					OXML_SharedElement fieldElem(new OXML_Element_Field("", m_fieldInstr, ""));
					rqst->stck->push(fieldElem);
					m_skipFieldResult = true;
					UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
				}
			}
		}
		else if(!strcmp(fldCharType, "end"))
		{
			if(m_fldChar && !m_eqField && !m_pageNumberField && !m_skipFieldResult && !m_fieldInstr.empty())
			{
				OXML_Element_Field probe("", m_fieldInstr, "");
				if(probe.getFieldType() != fd_Field::FD_None)
				{
					OXML_SharedElement fieldElem(new OXML_Element_Field("", m_fieldInstr, ""));
					rqst->stck->push(fieldElem);
					UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
				}
			}
			if(!m_fieldStack.empty())
			{
				const FieldState outer = m_fieldStack.top();
				m_fieldStack.pop();
				m_eqField = outer.eqField;
				m_pageNumberField = outer.pageNumberField;
				m_fldChar = outer.fldChar;
				m_skipFieldResult = outer.skipFieldResult;
				m_fieldInstr = outer.fieldInstr;
			}
			else
			{
				m_eqField = false;
				m_pageNumberField = false;
				m_fldChar = false;
				m_skipFieldResult = false;
				m_fieldInstr.clear();
			}
		}
	} else if(nameMatches(rqst->pName, NS_W_KEY, "p")) {
		//New paragraph...
		OXML_SharedElement elem(new OXML_Element_Paragraph(""));
		_applyControl(elem.get(), true);
		rqst->stck->push(elem);

		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "r")) {
		//New text run...
		OXML_SharedElement elem(new OXML_Element_Run(""));
		_applyRevision(elem.get());
		_applyControl(elem.get(), false);
		rqst->stck->push(elem);

		rqst->handled = true;

	} else if (nameMatches(rqst->pName, NS_W_KEY, "t") ||
			   nameMatches(rqst->pName, NS_W_KEY, "delText")) {
		if(m_fldChar && (m_pageNumberField || m_skipFieldResult))
		{
			rqst->handled = true;
			return;
		}
		//New text...
		if (!rqst->stck->empty())
			_applyRevision(rqst->stck->top().get());
		OXML_SharedElement elem(new OXML_Element_Text("", 0));
		_applyRevision(elem.get());
		rqst->stck->push(elem);
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "ins") ||
			   nameMatches(rqst->pName, NS_W_KEY, "del") ||
			   nameMatches(rqst->pName, NS_W_KEY, "moveTo") ||
			   nameMatches(rqst->pName, NS_W_KEY, "moveFrom")) {
		const bool deletion = nameMatches(rqst->pName, NS_W_KEY, "del") ||
			nameMatches(rqst->pName, NS_W_KEY, "moveFrom");
		const gchar* id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		OXMLi_RevisionMark mark;
		mark.token = deletion ? "-" : "+";
		if (id && *id)
			mark.token += id;
		else
		{
			char buf[16];
			snprintf(buf, sizeof buf, "%d", ++m_nextRevision);
			mark.token += buf;
		}
		m_revisions.push(mark);
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdt")) {
		OXMLi_ContentControl ctrl;
		ctrl.inProperties = false;
		ctrl.inContent = false;
		char buf[16];
		snprintf(buf, sizeof buf, "%d", ++m_nextControl);
		ctrl.id = buf;
		std::string parent = rqst->context->empty() ? std::string() : rqst->context->back();
		ctrl.block = !(contextMatches(parent, NS_W_KEY, "p") ||
			contextMatches(parent, NS_W_KEY, "hyperlink") ||
			contextMatches(parent, NS_W_KEY, "ins") ||
			contextMatches(parent, NS_W_KEY, "del") ||
			contextMatches(parent, NS_W_KEY, "moveTo") ||
			contextMatches(parent, NS_W_KEY, "moveFrom") ||
			contextMatches(parent, NS_W_KEY, "sdtContent"));
		m_controls.push(ctrl);
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdtPr")) {
		if (!m_controls.empty())
			m_controls.top().inProperties = true;
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdtContent")) {
		if (!m_controls.empty())
			m_controls.top().inContent = true;
		rqst->handled = true;
	} else if (!m_controls.empty() && m_controls.top().inProperties &&
			   (nameMatches(rqst->pName, NS_W_KEY, "alias") ||
			    nameMatches(rqst->pName, NS_W_KEY, "tag") ||
			    nameMatches(rqst->pName, NS_W_KEY, "id"))) {
		const gchar* val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
		if (val)
		{
			if (nameMatches(rqst->pName, NS_W_KEY, "alias"))
				m_controls.top().alias = val;
			else if (nameMatches(rqst->pName, NS_W_KEY, "tag"))
				m_controls.top().tag = val;
			else
				m_controls.top().id = val;
		}
		rqst->handled = true;

	} else if (nameMatches(rqst->pName, NS_W_KEY, "sectPr")) {
		//Verify the context...
		std::string contextTag = rqst->context->back();
		if (contextMatches(contextTag, NS_W_KEY, "pPr") || 
			contextMatches(contextTag, NS_W_KEY, "body")) {
			OXML_SharedElement dummy(new OXML_Element_Paragraph(""));
			rqst->stck->push(dummy);

			m_pendingSectBreak = true;
			rqst->handled = true;
		}

/********************************
 ****  PARAGRAPH FORMATTING  ****
 ********************************/
	} else if(nameMatches(rqst->pName, NS_W_KEY, "shd")) {
		std::string contextTag = rqst->context->back();

		if(!contextMatches(contextTag, NS_W_KEY, "pPr") && 
			!contextMatches(contextTag, NS_W_KEY, "rPr"))
			return;

		const gchar* fill = attrMatches(NS_W_KEY, "fill", rqst->ppAtts);

		OXML_SharedElement elem = rqst->stck->top();

		if(fill && strcmp(fill, "auto")) 
		{
			UT_Error err = UT_OK;
			if(contextMatches(contextTag, NS_W_KEY, "pPr"))
			{
				err = elem->setProperty("shading-pattern", "1");
				if(err == UT_OK)
					err = elem->setProperty("shading-foreground-color", fill);
				if(err == UT_OK)
					err = elem->setProperty("shading-background-color", fill);
			}
			else
			{
				err = elem->setProperty("bgcolor", fill);
			}
			if(err != UT_OK) {
				UT_DEBUGMSG(("FRT:OpenXML importer can't set background-color:%s\n", fill));	
			}
		}
		rqst->handled = true;

	} else if(nameMatches(rqst->pName, NS_W_KEY, "pBdr")) {
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		if(contextMatches(contextTag, NS_W_KEY, "pPr"))
		{
			rqst->handled = true;
		}
	} else if(!rqst->context->empty() &&
			  contextMatches(rqst->context->back(), NS_W_KEY, "pBdr") &&
			  (nameMatches(rqst->pName, NS_W_KEY, "top") ||
			   nameMatches(rqst->pName, NS_W_KEY, "bottom") ||
			   nameMatches(rqst->pName, NS_W_KEY, "left") ||
			   nameMatches(rqst->pName, NS_W_KEY, "right"))) {
		if(!rqst->stck->empty())
		{
			OXML_SharedElement elem = rqst->stck->top();
			std::string side = rqst->pName.substr(strlen(NS_W_KEY) + 1);
			if(side == "bottom")
				side = "bot";
			const gchar* val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			const gchar* color = attrMatches(NS_W_KEY, "color", rqst->ppAtts);
			const gchar* sz = attrMatches(NS_W_KEY, "sz", rqst->ppAtts);
			const gchar* space = attrMatches(NS_W_KEY, "space", rqst->ppAtts);

			std::string styleVal = "solid";
			if(val)
			{
				if(!strcmp(val, "none") || !strcmp(val, "nil"))
					styleVal = "none";
				else if(!strcmp(val, "dotted"))
					styleVal = "dotted";
				else if(!strcmp(val, "dashed") || !strcmp(val, "dashSmallGap") ||
						!strcmp(val, "dotDash") || !strcmp(val, "dotDotDash"))
					styleVal = "dashed";
			}
			elem->setProperty(side + "-style", styleVal);
			if(color && strcmp(color, "auto"))
				elem->setProperty(side + "-color", color);
			if(sz && *sz)
			{
				std::string thick(_EighthPointsToPoints(sz));
				thick += "pt";
				elem->setProperty(side + "-thickness", thick);
			}
			if(space && *space)
			{
				std::string sp(space);
				sp += "pt";
				elem->setProperty(side + "-space", sp);
			}
		}
		rqst->handled = true;

	} else if ( nameMatches(rqst->pName, NS_W_KEY, "pageBreakBefore")){
		OXML_ElementTag tag = PG_BREAK;
		OXML_SharedElement br ( new OXML_Element("", tag, SPAN) );
		rqst->stck->push(br);
		rqst->handled = true;

	} else if ( nameMatches(rqst->pName, NS_W_KEY, "tab")){
		//verify the context
		std::string contextTag = rqst->context->back();

		if (contextMatches(contextTag, NS_W_KEY, "r")) {
			//This is an actual tab to be inserted
			OXML_SharedElement tab ( new OXML_Element_Text("\t", 2) );
			rqst->stck->push(tab);
			rqst->handled = true;
		}
		else if(contextMatches(contextTag, NS_W_KEY, "tabs")){
			OXML_SharedElement para = rqst->stck->top();
			const gchar* val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			const gchar* pos = attrMatches(NS_W_KEY, "pos", rqst->ppAtts);
			const gchar* leadCh = attrMatches(NS_W_KEY, "leader", rqst->ppAtts);
			if(!val || !*val || !pos || !*pos)
				return;

			std::string value(val);
			std::string position(_TwipsToInches(pos));
			position += "in";
			std::string leader("0"); //no leader by default
			
			std::string tabstops("");
			const gchar* tabProp = nullptr;
			para->getProperty("tabstops", tabProp);	
			if(tabProp)
			{
				tabstops = tabProp;
				tabstops += ",";
			}

			tabstops += position;
			tabstops += "/";

			if(!value.compare("left"))
				tabstops += "L";
			else if(!value.compare("right"))
				tabstops += "R";
			else if(!value.compare("center"))
				tabstops += "C";
			else if(!value.compare("bar"))
				tabstops += "B";
			else if(!value.compare("decimal"))
				tabstops += "D";

			if(leadCh)
			{
				std::string leaderChar(leadCh);
				if(!leaderChar.compare("dot"))
					leader = "1";
				else if(!leaderChar.compare("heavy"))
					leader = "3";
				else if(!leaderChar.compare("hyphen"))
					leader = "2";
				else if(!leaderChar.compare("middleDot"))
					leader = "1";
				else if(!leaderChar.compare("underscore"))
					leader = "3";
			}
			tabstops += leader;
				
			para->setProperty("tabstops", tabstops);						
		}		
		rqst->handled = true;
	} else if ( nameMatches(rqst->pName, NS_W_KEY, "ilvl")){
		//verify the context
		std::string contextTag = rqst->context->back();
		if(contextMatches(contextTag, NS_W_KEY, "numPr")){
			OXML_SharedElement para = rqst->stck->top();
			const gchar* val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			if(!val || !*val)
				return;
			std::string level(val);
			para->setAttribute("level", level.c_str());	
		}		
		rqst->handled = true;
	} else if ( nameMatches(rqst->pName, NS_W_KEY, "numId")){
		//verify the context
		std::string contextTag = rqst->context->back();
		if(contextMatches(contextTag, NS_W_KEY, "numPr")){
			OXML_SharedElement para = rqst->stck->top();
			const gchar* val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			if(!val || !*val)
				return;
			std::string numId(val);
			if(numId == "0")
			{
				para->setAttribute("listid", "0");
				para->setAttribute("level", "0");
				para->setAttribute("parentid", "0");
			}
			else
			{
				OXML_Document* doc = OXML_Document::getInstance();
				std::string absNumId = doc->getMappedNumberingId(numId);
				if(!absNumId.empty())
					para->setAttribute("listid", absNumId.c_str());
				else
					para->setAttribute("level", "0");
			}
		}		
		rqst->handled = true;
	} else if ( nameMatches(rqst->pName, NS_W_KEY, "keepNext") ||
				nameMatches(rqst->pName, NS_W_KEY, "keepLines") ||
				nameMatches(rqst->pName, NS_W_KEY, "bidi")) {
		if (rqst->context->size() < 2)
			return;
		std::string contextTag = rqst->context->at(rqst->context->size() - 2);
		if (contextMatches(contextTag, NS_W_KEY, "p") ||
			contextMatches(contextTag, NS_W_KEY, "pPrDefault") ||
			contextMatches(contextTag, NS_W_KEY, "lvl") ||
			contextMatches(contextTag, NS_W_KEY, "style")) {
			OXML_SharedElement para = rqst->stck->top();
			const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			const bool on = (isOn == nullptr || (strcmp(isOn, "0") != 0 && strcmp(isOn, "false") != 0 && strcmp(isOn, "off") != 0));
			if (nameMatches(rqst->pName, NS_W_KEY, "keepNext"))
				para->setProperty("keep-with-next", on ? "yes" : "no");
			else if (nameMatches(rqst->pName, NS_W_KEY, "keepLines"))
				para->setProperty("keep-together", on ? "yes" : "no");
			else
				para->setProperty("dom-dir", on ? "rtl" : "ltr");
		}
		rqst->handled = true;
	} else if ( nameMatches(rqst->pName, NS_W_KEY, "jc") ||
				nameMatches(rqst->pName, NS_W_KEY, "ind") ||
				nameMatches(rqst->pName, NS_W_KEY, "spacing") ||
				nameMatches(rqst->pName, NS_W_KEY, "pStyle")) {
	//Verify the context...
	if (rqst->context->size() < 2)
		return;
	std::string contextTag = rqst->context->at(rqst->context->size() - 2);
	if (contextMatches(contextTag, NS_W_KEY, "p") ||
		contextMatches(contextTag, NS_W_KEY, "pPrDefault") ||
		contextMatches(contextTag, NS_W_KEY, "lvl") ||  
		contextMatches(contextTag, NS_W_KEY, "style")) { 

		OXML_SharedElement para = rqst->stck->top();

		if (nameMatches(rqst->pName, NS_W_KEY, "jc")) {
			const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);

			if (!val || !*val)
				return;

			const gchar * dir = nullptr;
			para->getProperty("dom-dir", dir);
			const bool rtl = dir && !strcmp(dir, "rtl");
			if (!strcmp(val, "left") || (!strcmp(val, "start") && !rtl) || (!strcmp(val, "end") && rtl)) {
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-align", "left") ));
			} else if (!strcmp(val, "center")) {
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-align", "center") ));
			} else if (!strcmp(val, "right") || (!strcmp(val, "end") && !rtl) || (!strcmp(val, "start") && rtl)) {
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-align", "right") ));
			} else if (!strcmp(val, "numTab")) {
				//Deprecated; align left
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-align", "left") ));
			} else {
				//We justify for the values of "both", "distribute", "thaiDistribute", and the kashida variants
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-align", "justify") ));
			}

		} else if (nameMatches(rqst->pName, NS_W_KEY, "ind")) {
			const gchar * left = attrMatches(NS_W_KEY, "left", rqst->ppAtts);
			const gchar * right = attrMatches(NS_W_KEY, "right", rqst->ppAtts);
			if (!left)
				left = attrMatches(NS_W_KEY, "start", rqst->ppAtts);
			if (!right)
				right = attrMatches(NS_W_KEY, "end", rqst->ppAtts);
			const gchar * fLine = attrMatches(NS_W_KEY, "firstLine", rqst->ppAtts);
			const gchar * hanging = attrMatches(NS_W_KEY, "hanging", rqst->ppAtts);

			std::string final = "";
			if (left != nullptr) {
				final = _TwipsToPoints(left); //convert to points
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("margin-left", final.c_str()) ));
			}
			if (right != nullptr) {
				final = _TwipsToPoints(right); //convert to points
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("margin-right", final.c_str()) ));
			}
			if (fLine != nullptr) {
				final = _TwipsToPoints(fLine); //convert to points
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-indent", final.c_str()) ));
			} else if (hanging != nullptr) {
				final = _TwipsToPoints(hanging); //convert to points
				//This is hanging, invert the sign
				if (final[0] == '-')
					final.erase(0,1);
				else
					final.insert(0,1,'-');
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("text-indent", final.c_str()) ));
			}

		} else if (nameMatches(rqst->pName, NS_W_KEY, "spacing")) {
			const gchar * before = attrMatches(NS_W_KEY, "before", rqst->ppAtts);
			const gchar * after = attrMatches(NS_W_KEY, "after", rqst->ppAtts);
			const gchar * lineRule = attrMatches(NS_W_KEY, "lineRule", rqst->ppAtts);

			std::string final = "";
			if (before != nullptr) {
				final = _TwipsToPoints(before); //convert to points
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("margin-top", final.c_str()) ));
			}
			if (after != nullptr) {
				final = _TwipsToPoints(after); //convert to points
				final += "pt";
				UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("margin-bottom", final.c_str()) ));
			}
			if (lineRule == nullptr || !strcmp(lineRule, "auto")) {
				//For now, we only handle "auto".
				const gchar * line = attrMatches(NS_W_KEY, "line", rqst->ppAtts);
				if (line != nullptr) {
					double ln_spc = UT_convertDimensionless(line) / 240;
					final = UT_convertToDimensionlessString(ln_spc);
					UT_return_if_fail( _error_if_fail( UT_OK == para->setProperty("line-height", final.c_str()) ));
				}
			}
		} else if (nameMatches(rqst->pName, NS_W_KEY, "pStyle")) {
			const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
			UT_return_if_fail( _error_if_fail(val != nullptr) );
			if (!strcmp(val, "Normal")) val = "_Normal"; //Cannot interfere with document defaults
			OXML_Document * doc = OXML_Document::getInstance();
			UT_return_if_fail( _error_if_fail(doc != nullptr) );
			OXML_SharedStyle ref = doc->getStyleById(val);
			if (ref.get() != nullptr && ref->getName().compare("")) {
				UT_return_if_fail( _error_if_fail( UT_OK == para->setAttribute(PT_STYLE_ATTRIBUTE_NAME, ref->getName().c_str()) ));
			}
			
		}

		rqst->handled = true;
	}

/******* END OF PARAGRAPH FORMATTING ********/

/**************************
 ****  RUN FORMATTING  ****
 **************************/
	} else if (	nameMatches(rqst->pName, NS_W_KEY, "b") || 
				nameMatches(rqst->pName, NS_W_KEY, "i") || 
				nameMatches(rqst->pName, NS_W_KEY, "u") ||
				nameMatches(rqst->pName, NS_W_KEY, "color") ||
				nameMatches(rqst->pName, NS_W_KEY, "vertAlign") || // for subscript and superscript
				nameMatches(rqst->pName, NS_W_KEY, "highlight") ||
				nameMatches(rqst->pName, NS_W_KEY, "strike") ||
				nameMatches(rqst->pName, NS_W_KEY, "dstrike") ||
				nameMatches(rqst->pName, NS_W_KEY, "rFonts") ||
				nameMatches(rqst->pName, NS_W_KEY, "lang") ||
				nameMatches(rqst->pName, NS_W_KEY, "noProof") ||
				nameMatches(rqst->pName, NS_W_KEY, "vanish") ||
				nameMatches(rqst->pName, NS_W_KEY, "sz") ||
				nameMatches(rqst->pName, NS_W_KEY, "caps") ||
				nameMatches(rqst->pName, NS_W_KEY, "smallCaps") ||
				nameMatches(rqst->pName, NS_W_KEY, "rtl") ) {
		//Verify the context...
		if (rqst->context->size() < 2)
			return;
		std::string contextTag = rqst->context->at(rqst->context->size() - 2);
		if (contextMatches(contextTag, NS_W_KEY, "r") ||
			contextMatches(contextTag, NS_W_KEY, "rPrDefault") || 
			contextMatches(contextTag, NS_W_KEY, "style")) {
			OXML_SharedElement run = rqst->stck->top();

			if (nameMatches(rqst->pName, NS_W_KEY, "b")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") ) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("font-weight", "bold") ));
				} else {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("font-weight", "normal") ));
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "i")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") ) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("font-style", "italic") ));
				} else {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("font-style", "normal") ));
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "vertAlign")) {
				const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (val == nullptr || !*val || !strcmp(val, "baseline")) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("text-position", "normal") ));
				} else if (!strcmp(val, "superscript")) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("text-position", "superscript") ));
				} else if (!strcmp(val, "subscript")) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("text-position", "subscript") ));
				}
				
			} else if (nameMatches(rqst->pName, NS_W_KEY, "u")) {
				const gchar * newVal = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if(!newVal)
				{
					newVal = "single";
				}
				std::string final_val = "";
				const gchar * previousVal = nullptr;
				if (UT_OK == run->getProperty("text-decoration", previousVal)) {
					final_val = previousVal;
				}
				if ( !strcmp(newVal, "none") ) { 
					final_val += " ";
					final_val += "none";
				} else { //if NOT "none", we add underline (no matter the underline style, we only support single line)
					final_val += " ";
					final_val += "underline";
				}
				UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("text-decoration", final_val.c_str()) ));

			} else if (nameMatches(rqst->pName, NS_W_KEY, "color")) {
				const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (val != nullptr) {
					if (!strcmp(val, "auto")) val = "#000000";
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("color", val)));
				} else {
					val = attrMatches(NS_W_KEY, "themeColor", rqst->ppAtts);
					UT_return_if_fail( this->_error_if_fail(val != nullptr) );
					std::string color = "#000000"; //default color in case of illegal themeColor value.
					OXML_Document * doc = OXML_Document::getInstance();
					UT_return_if_fail( this->_error_if_fail(doc != nullptr) );
					OXML_SharedTheme theme = doc->getTheme();
					if (!strcmp(val,"accent1")) {
						color = theme->getColor(ACCENT1);
					} else if (!strcmp(val,"accent2")) {
						color = theme->getColor(ACCENT2);
					} else if (!strcmp(val,"accent3")) {
						color = theme->getColor(ACCENT3);
					} else if (!strcmp(val,"accent4")) {
						color = theme->getColor(ACCENT4);
					} else if (!strcmp(val,"accent5")) {
						color = theme->getColor(ACCENT5);
					} else if (!strcmp(val,"accent6")) {
						color = theme->getColor(ACCENT6);
					} else if (!strcmp(val,"dark1")) {
						color = theme->getColor(DARK1);
					} else if (!strcmp(val,"dark2")) {
						color = theme->getColor(DARK2);
					} else if (!strcmp(val,"light1")) {
						color = theme->getColor(LIGHT1);
					} else if (!strcmp(val,"light2")) {
						color = theme->getColor(LIGHT2);
					} else if (!strcmp(val,"hlink")) {
						color = theme->getColor(HYPERLINK);
					} else if (!strcmp(val,"folHlink")) {
						color = theme->getColor(FOLLOWED_HYPERLINK);
					} else if (!strcmp(val,"none")) {
						color = "#000000";
					}
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("color", color.c_str())));
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "highlight")) {
				const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(val != nullptr) );
				const char * highlight = UT_docx_highlight(val);
				if (highlight && UT_ascii_eq(highlight, "transparent")) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("bgcolor", highlight)));
				} else {
					if (highlight)
						val = highlight;
					std::string hex = "";
					for (size_t i = 0, len = strlen(val); i < len; i++) {
						hex += static_cast<char>(tolower(static_cast<unsigned char>(val[i])));
					}
					UT_HashColor conv;
					const gchar * colorVal = conv.setColor(hex.c_str());
					if (colorVal != nullptr) {
						UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("bgcolor", colorVal)));
					}
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "strike") || 
					   nameMatches(rqst->pName, NS_W_KEY, "dstrike")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				std::string final_val = "";
				const gchar * previousVal = nullptr;
				if (UT_OK == run->getProperty("text-decoration", previousVal)) {
					final_val = previousVal;
				}
				if ( isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true")  ) {
					final_val += " ";
					final_val += "line-through";
				} else {
					final_val += " ";
					final_val += "none";
				}
				UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("text-decoration", final_val.c_str()) ));

			} else if (nameMatches(rqst->pName, NS_W_KEY, "rFonts")) {
				OXML_Document * doc = OXML_Document::getInstance();
				UT_return_if_fail( this->_error_if_fail(doc != nullptr) );
				OXML_SharedFontManager fmgr = doc->getFontManager();
				UT_return_if_fail( this->_error_if_fail(fmgr.get() != nullptr) );

				std::string fontName;
				OXML_FontLevel level = UNKNOWN_LEVEL;
				OXML_CharRange range = UNKNOWN_RANGE;

				const gchar * ascii = nullptr;
				const gchar * eastAsia = nullptr;
				const gchar * bidi = nullptr;
				const gchar * hAnsi = nullptr;
				if (nullptr != (ascii = attrMatches(NS_W_KEY, "asciiTheme", rqst->ppAtts))) {
					this->getFontLevelRange(ascii, level, range);
					fontName = fmgr->getValidFont(level, range); //Retrieve valid font name from Theme
				} else if (nullptr != (ascii = attrMatches(NS_W_KEY, "ascii", rqst->ppAtts))) {
					fontName = fmgr->getValidFont(ascii); //Make sure the name is valid
				} else if (nullptr != (eastAsia = attrMatches(NS_W_KEY, "eastAsiaTheme", rqst->ppAtts))) {
					this->getFontLevelRange(eastAsia, level, range);
					fontName = fmgr->getValidFont(level, range); //Retrieve valid font name from Theme
				} else if (nullptr != (eastAsia = attrMatches(NS_W_KEY, "eastAsia", rqst->ppAtts))) {
					fontName = fmgr->getValidFont(eastAsia); //Make sure the name is valid
				} else if (nullptr != (bidi = attrMatches(NS_W_KEY, "csTheme", rqst->ppAtts))) {
					this->getFontLevelRange(bidi, level, range);
					fontName = fmgr->getValidFont(level, range); //Retrieve valid font name from Theme
				} else if (nullptr != (bidi = attrMatches(NS_W_KEY, "cs", rqst->ppAtts))) {
					fontName = fmgr->getValidFont(bidi); //Make sure the name is valid
				} else if (nullptr != (hAnsi = attrMatches(NS_W_KEY, "hAnsiTheme", rqst->ppAtts))) {
					this->getFontLevelRange(hAnsi, level, range);
					fontName = fmgr->getValidFont(level, range); //Retrieve valid font name from Theme
				} else if (nullptr != (hAnsi = attrMatches(NS_W_KEY, "hAnsi", rqst->ppAtts))) {
					fontName = fmgr->getValidFont(hAnsi); //Make sure the name is valid
				} else {
					fontName = fmgr->getDefaultFont();
				}
				UT_return_if_fail( _error_if_fail( UT_OK == run->setProperty("font-family", fontName.c_str()) ));

			} else if (nameMatches(rqst->pName, NS_W_KEY, "lang")) {
				const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				const gchar * eastAsia = attrMatches(NS_W_KEY, "eastAsia", rqst->ppAtts);
				const gchar * bidi = attrMatches(NS_W_KEY, "bidi", rqst->ppAtts);
				const gchar * previousVal = nullptr;
				if (UT_OK == run->getProperty("lang", previousVal)) {
					if ( 0 != strcmp(previousVal, "-none-"))
						val = previousVal;
				}
				const gchar * lang = UT_docx_lang(val, eastAsia, bidi);
				if (lang != nullptr)
				{
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("lang", lang) ));
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "noProof")) {
				//noProof has priority over lang, so no need to check for previous values
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") )
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("lang", "-none-") ));

			} else if (nameMatches(rqst->pName, NS_W_KEY, "vanish")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") ) {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("display", "none") ));
				} else {
					UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("display", "inline") ));
				}

			} else if (nameMatches(rqst->pName, NS_W_KEY, "sz")) {
				const gchar * szStr = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(szStr != nullptr) );
				double sz = UT_convertDimensionless(szStr) / 2;
				UT_return_if_fail( this->_error_if_fail(sz > 0) );
				std::string pt_value = UT_convertToDimensionlessString(sz);
				pt_value += "pt";
				UT_return_if_fail( this->_error_if_fail( UT_OK == run->setProperty("font-size", pt_value.c_str()) ));
			} else if (nameMatches(rqst->pName, NS_W_KEY, "caps")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") )
					run->setProperty("text-transform", "uppercase");
				else
					run->setProperty("text-transform", "none");
			} else if (nameMatches(rqst->pName, NS_W_KEY, "smallCaps")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") )
					run->setProperty("font-variant", "small-caps");
				else
					run->setProperty("font-variant", "normal");
			} else if (nameMatches(rqst->pName, NS_W_KEY, "rtl")) {
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				if (isOn == nullptr || !strcmp(isOn, "on") || !strcmp(isOn, "1") || !strcmp(isOn, "true") )
					run->setProperty("dir-override", "rtl");
				else
					run->setProperty("dir-override", "ltr");
			}
			rqst->handled = true;
		}

/******* END OF RUN FORMATTING ********/

/******************************
 ****  SECTION FORMATTING  ****
 ******************************/

	} else if (	nameMatches(rqst->pName, NS_W_KEY, "type") ||
				nameMatches(rqst->pName, NS_W_KEY, "footerReference") ||
				nameMatches(rqst->pName, NS_W_KEY, "headerReference") ||
				nameMatches(rqst->pName, NS_W_KEY, "cols") ||
				nameMatches(rqst->pName, NS_W_KEY, "titlePg")) {
		//Verify the context...
		std::string contextTag = rqst->context->back();
		if (contextMatches(contextTag, NS_W_KEY, "sectPr")) {
			if (nameMatches(rqst->pName, NS_W_KEY, "titlePg")) {
				if (rqst->sect_stck->empty()) {
					rqst->handled = true;
					return;
				}
				OXML_SharedSection last = rqst->sect_stck->top();
				const gchar * isOn = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				const bool on = (isOn == nullptr || (strcmp(isOn, "0") != 0 && strcmp(isOn, "false") != 0 && strcmp(isOn, "off") != 0));
				if (last)
					last->setTitlePage(on);
				rqst->handled = true;
			} else if (nameMatches(rqst->pName, NS_W_KEY, "type")) {
				const gchar * val = attrMatches(NS_W_KEY, "val", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(val != nullptr) );

				UT_ASSERT(m_pendingSectBreak == true);
				if (!strcmp(val, "continuous")) {
					m_pendingSectBreakType = CONTINUOUS_BREAK;
				} else if (!strcmp(val, "evenPage")) {
					m_pendingSectBreakType = EVENPAGE_BREAK;
				} else if (!strcmp(val, "oddPage")) {
					m_pendingSectBreakType = ODDPAGE_BREAK;
				} else { //nextPage and nextColumn
					m_pendingSectBreakType = NEXTPAGE_BREAK;
				}
				rqst->handled = true;

			} else if (nameMatches(rqst->pName, NS_W_KEY, "footerReference")) {
				const gchar * id = attrMatches(NS_R_KEY, "id", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(id != nullptr) );
				if (rqst->sect_stck->empty()) {
					rqst->handled = true;
					return;
				}
				OXML_SharedSection last = rqst->sect_stck->top();

				OXMLi_PackageManager * mgr = OXMLi_PackageManager::getInstance();
				if (UT_OK != mgr->parseDocumentHdrFtr(id))
				{
					UT_DEBUGMSG(("OpenXML import: missing or unreadable footer %s\n", id));
					rqst->handled = true;
					return;
				}

				OXML_Document * doc = OXML_Document::getInstance();
				UT_return_if_fail(_error_if_fail(doc != nullptr));
				const gchar * type = attrMatches(NS_W_KEY, "type", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(type != nullptr) );

				if (!strcmp(type, "default")) {
					last->setFooterId(id, DEFAULT_HDRFTR);
					type = "footer";
				} else if (!strcmp(type, "even")) {
					last->setFooterId(id, EVENPAGE_HDRFTR);
					type = "footer-even";
				} else {
					last->setFooterId(id, FIRSTPAGE_HDRFTR);
					type = "footer-first";
				}

				OXML_SharedSection ftr = doc->getFooter(id);
				if (!ftr)
					return;
				UT_return_if_fail(_error_if_fail( UT_OK == ftr->setAttribute("type", type) ));

			} else if (nameMatches(rqst->pName, NS_W_KEY, "headerReference")) {
				const gchar * id = attrMatches(NS_R_KEY, "id", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(id != nullptr) );
				if (rqst->sect_stck->empty()) {
					rqst->handled = true;
					return;
				}
				OXML_SharedSection last = rqst->sect_stck->top();

				OXMLi_PackageManager * mgr = OXMLi_PackageManager::getInstance();
				if (UT_OK != mgr->parseDocumentHdrFtr(id))
				{
					UT_DEBUGMSG(("OpenXML import: missing or unreadable header %s\n", id));
					rqst->handled = true;
					return;
				}

				OXML_Document * doc = OXML_Document::getInstance();
				UT_return_if_fail(_error_if_fail(doc != nullptr));
				const gchar * type = attrMatches(NS_W_KEY, "type", rqst->ppAtts);
				UT_return_if_fail( this->_error_if_fail(type != nullptr) );

				if (!strcmp(type, "default")) {
					last->setHeaderId(id, DEFAULT_HDRFTR);
					type = "header";
				} else if (!strcmp(type, "even")) {
					last->setHeaderId(id, EVENPAGE_HDRFTR);
					type = "header-even";
				} else {
					last->setHeaderId(id, FIRSTPAGE_HDRFTR);
					type = "header-first";
				}

				OXML_SharedSection hdr = doc->getHeader(id);
				if (!hdr)
					return;
				UT_return_if_fail(_error_if_fail( UT_OK == hdr->setAttribute("type", type) ));
			}
			else if (nameMatches(rqst->pName, NS_W_KEY, "cols")) {
				const gchar * num = attrMatches(NS_W_KEY, "num", rqst->ppAtts);
				const gchar * sep = attrMatches(NS_W_KEY, "sep", rqst->ppAtts);

				if(!num || atoi(num)<1)
					num = "1";

				if(!sep)
					sep = "off";

				if (rqst->sect_stck->empty()) {
					rqst->handled = true;
					return;
				}
				OXML_SharedSection last = rqst->sect_stck->top();
				last->setProperty("columns", num);
				last->setProperty("column-line", sep);
			}
		}

	} else if (nameMatches(rqst->pName, NS_W_KEY, "footnoteReference")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		bool pushed = false;
		if(id)
		{
			OXML_SharedElement footnote(new OXML_Element_Field(id, fd_Field::FD_Footnote_Ref, ""));
			rqst->stck->push(footnote);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;

	} else if (nameMatches(rqst->pName, NS_W_KEY, "endnoteReference")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		bool pushed = false;
		if(id)
		{
			OXML_SharedElement endnote(new OXML_Element_Field(id, fd_Field::FD_Endnote_Ref, ""));
			rqst->stck->push(endnote);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;		

	} else if (nameMatches(rqst->pName, NS_W_KEY, "hyperlink")) {
		const gchar * id = attrMatches(NS_R_KEY, "id", rqst->ppAtts);
		const gchar * anchor = attrMatches(NS_W_KEY, "anchor", rqst->ppAtts);
		bool pushed = false;
		if(id)
		{
			OXMLi_PackageManager * mgr = OXMLi_PackageManager::getInstance();
			std::string target = mgr->getPartName(id);
			if(!target.empty())
			{
				OXML_Element_Hyperlink* hyperlink = new OXML_Element_Hyperlink("");
				hyperlink->setHyperlinkTarget(target);
				OXML_SharedElement elem(hyperlink);
				rqst->stck->push(elem);
				pushed = true;
			}
		}
		else if(anchor)
		{
			std::string bookmarkAnchor("#");
			bookmarkAnchor += anchor;
			OXML_Element_Hyperlink* hyperlink = new OXML_Element_Hyperlink("");
			hyperlink->setHyperlinkTarget(bookmarkAnchor);				
			OXML_SharedElement elem(hyperlink);
			rqst->stck->push(elem);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;

	} else if (nameMatches(rqst->pName, NS_W_KEY, "bookmarkStart")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		const gchar * name = attrMatches(NS_W_KEY, "name", rqst->ppAtts);
		bool pushed = false;
		if(id && name)
		{
			std::string bookmarkId(id);
			std::string bookmarkName(name);
			OXML_Element_Bookmark* bookmark = new OXML_Element_Bookmark(bookmarkId);
			bookmark->setType("start");		
			bookmark->setName(bookmarkName);		
			OXML_SharedElement elem(bookmark);
			rqst->stck->push(elem);
			pushed = true;
			OXML_Document* pDoc = OXML_Document::getInstance();
			if(!pDoc->setBookmarkName(bookmarkId, bookmarkName))
			{
				m_pushedInlineStack.push(pushed);
				return;
			}
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;

	} else if (nameMatches(rqst->pName, NS_W_KEY, "commentRangeStart")
		|| nameMatches(rqst->pName, NS_W_KEY, "commentReference")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		bool pushed = false;
		if (id)
		{
			OXML_Element_Comment* comment = new OXML_Element_Comment(id);
			comment->setType(nameMatches(rqst->pName, NS_W_KEY, "commentRangeStart") ? "start" : "reference");
			OXML_SharedElement elem(comment);
			rqst->stck->push(elem);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "commentRangeEnd")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		bool pushed = false;
		if (id)
		{
			OXML_Element_Comment* comment = new OXML_Element_Comment(id);
			comment->setType("end");
			OXML_SharedElement elem(comment);
			rqst->stck->push(elem);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "bookmarkEnd")) {
		const gchar * id = attrMatches(NS_W_KEY, "id", rqst->ppAtts);
		bool pushed = false;
		if(id)
		{
			std::string bookmarkId(id);
			OXML_Element_Bookmark* bookmark = new OXML_Element_Bookmark(bookmarkId);
			bookmark->setType("end");				
			OXML_Document* pDoc = OXML_Document::getInstance();
			bookmark->setName(pDoc->getBookmarkName(bookmarkId));
			OXML_SharedElement elem(bookmark);
			rqst->stck->push(elem);
			pushed = true;
		}
		m_pushedInlineStack.push(pushed);
		rqst->handled = true;

/******* END OF SECTION FORMATTING ********/
		
	} else if (nameMatches(rqst->pName, NS_W_KEY, "br")) {
		const gchar * type = attrMatches(NS_W_KEY, "type", rqst->ppAtts);
// The optional attribute can be missing. In that case a default 
// value is implied.
//		UT_return_if_fail( this->_error_if_fail(type != nullptr) );

		OXML_ElementTag tag;
		if (type && !strcmp(type, "column")) {
			tag = CL_BREAK;
		} else if (type && !strcmp(type, "page")) {
			tag = PG_BREAK;
		} else { //textWrapping
			tag = LN_BREAK;
		}
		OXML_SharedElement br ( new OXML_Element("", tag, SPAN) );
		rqst->stck->push(br);

		rqst->handled = true;
	}
}

void OXMLi_ListenerState_Common::endElement (OXMLi_EndElementRequest * rqst)
{
	UT_return_if_fail( this->_error_if_fail(rqst != nullptr) );

	if (nameMatches(rqst->pName, NS_W_KEY, "p")) {
		//Paragraph is done, appending it.
		if (rqst->stck->size() == 1) { //Only the paragraph is on the stack, append to section
			OXML_SharedElement elem = rqst->stck->top();
			UT_return_if_fail( this->_error_if_fail(elem.get() != nullptr) );
			if (rqst->sect_stck->empty()) {
				rqst->stck->pop();
				rqst->handled = true;
				return;
			}
			OXML_SharedSection sect = rqst->sect_stck->top();
			UT_return_if_fail( this->_error_if_fail(sect.get() != nullptr) );
			UT_return_if_fail( this->_error_if_fail(UT_OK == sect->appendElement(elem) ) );
			rqst->stck->pop();
		} else { //Append to next element on the stack
			UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		}

		//Perform the section break if any
		if (m_pendingSectBreak) {
			OXML_Document * doc = OXML_Document::getInstance();
			UT_return_if_fail(_error_if_fail(doc != nullptr));
			OXML_SharedSection sect(new OXML_Section());
			sect->setBreakType(m_pendingSectBreakType);
			m_pendingSectBreakType = NEXTPAGE_BREAK;
			rqst->sect_stck->push(sect);
			m_pendingSectBreak = false;
		}

		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "r")) {
		//Run is done, appending it.
		UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );

		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "ins") ||
			   nameMatches(rqst->pName, NS_W_KEY, "del") ||
			   nameMatches(rqst->pName, NS_W_KEY, "moveTo") ||
			   nameMatches(rqst->pName, NS_W_KEY, "moveFrom")) {
		if (!m_revisions.empty())
			m_revisions.pop();
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdt")) {
		if (!m_controls.empty())
			m_controls.pop();
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdtPr")) {
		if (!m_controls.empty())
			m_controls.top().inProperties = false;
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sdtContent")) {
		if (!m_controls.empty())
			m_controls.top().inContent = false;
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "t") ||
			   nameMatches(rqst->pName, NS_W_KEY, "delText")) {
		if(m_fldChar && (m_pageNumberField || m_skipFieldResult))
		{
			rqst->handled = true;
			return;
		}
		//Text is done, appending it.
		UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		rqst->handled = true;
	} else if(nameMatches(rqst->pName, NS_W_KEY, "instrText")) {
		if(m_eqField || m_pageNumberField || m_skipFieldResult)
		{
			//instrText including equation or page number field is done, appending it.
			UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		}
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "sectPr")) {
		std::string contextTag = rqst->context->back();
		if (contextMatches(contextTag, NS_W_KEY, "pPr") ||
			contextMatches(contextTag, NS_W_KEY, "body")) {
			if (rqst->sect_stck->empty() || rqst->stck->empty()) {
				rqst->handled = true;
				return;
			}
			OXML_SharedSection sect = rqst->sect_stck->top();
			UT_return_if_fail(_error_if_fail(sect.get() != nullptr));
			OXML_SharedElement dummy = rqst->stck->top();
			PP_PropertyVector atts = dummy->getAttributes();
			if (!atts.empty()) {
				UT_return_if_fail(_error_if_fail(UT_OK == sect->appendAttributes(atts)));
			}
			atts = dummy->getProperties();
			if (!atts.empty()) {
				UT_return_if_fail(_error_if_fail(UT_OK == sect->appendProperties(atts)));
			}
			rqst->stck->pop();

			rqst->handled = true;
		}
	} else if (	nameMatches(rqst->pName, NS_W_KEY, "jc") || 
				nameMatches(rqst->pName, NS_W_KEY, "ind") ||
				nameMatches(rqst->pName, NS_W_KEY, "spacing") ||
				nameMatches(rqst->pName, NS_W_KEY, "keepNext") ||
				nameMatches(rqst->pName, NS_W_KEY, "keepLines") ||
				nameMatches(rqst->pName, NS_W_KEY, "bidi") ) {
		rqst->handled = true;
	} else if (	nameMatches(rqst->pName, NS_W_KEY, "b") || 
				nameMatches(rqst->pName, NS_W_KEY, "i") || 
				nameMatches(rqst->pName, NS_W_KEY, "u") ||
				nameMatches(rqst->pName, NS_W_KEY, "color") ||
				nameMatches(rqst->pName, NS_W_KEY, "vertAlign") ||
				nameMatches(rqst->pName, NS_W_KEY, "highlight") ||
				nameMatches(rqst->pName, NS_W_KEY, "strike") ||
				nameMatches(rqst->pName, NS_W_KEY, "dstrike") ||
				nameMatches(rqst->pName, NS_W_KEY, "rFonts") ||
				nameMatches(rqst->pName, NS_W_KEY, "lang") ||
				nameMatches(rqst->pName, NS_W_KEY, "noProof") ||
				nameMatches(rqst->pName, NS_W_KEY, "vanish") ||
				nameMatches(rqst->pName, NS_W_KEY, "fldChar") ||
				nameMatches(rqst->pName, NS_W_KEY, "sz") ||
				nameMatches(rqst->pName, NS_W_KEY, "caps") ||
				nameMatches(rqst->pName, NS_W_KEY, "smallCaps") ||
				nameMatches(rqst->pName, NS_W_KEY, "rtl") ) {
		rqst->handled = true;
	} else if (	nameMatches(rqst->pName, NS_W_KEY, "type") ||
				nameMatches(rqst->pName, NS_W_KEY, "footerReference") ||
				nameMatches(rqst->pName, NS_W_KEY, "headerReference") ||
				nameMatches(rqst->pName, NS_W_KEY, "cols") ||
				nameMatches(rqst->pName, NS_W_KEY, "titlePg")) {
		std::string contextTag = rqst->context->back();
		if (contextMatches(contextTag, NS_W_KEY, "sectPr")) {
			rqst->handled = true;
		}
	} else if (nameMatches(rqst->pName, NS_W_KEY, "tab")) {
		std::string contextTag = rqst->context->back();
		if (contextMatches(contextTag, NS_W_KEY, "r")) {
			UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
			rqst->handled = true;
		}
		else if(contextMatches(contextTag, NS_W_KEY, "tabs"))
			rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "br")) {
		UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "footnoteReference") || 
			   nameMatches(rqst->pName, NS_W_KEY, "endnoteReference") ||
			   nameMatches(rqst->pName, NS_W_KEY, "hyperlink") ||
			   nameMatches(rqst->pName, NS_W_KEY, "bookmarkStart") ||
			   nameMatches(rqst->pName, NS_W_KEY, "bookmarkEnd") ||
			   nameMatches(rqst->pName, NS_W_KEY, "commentRangeStart") ||
			   nameMatches(rqst->pName, NS_W_KEY, "commentRangeEnd") ||
			   nameMatches(rqst->pName, NS_W_KEY, "commentReference")) {
		bool shouldFlush = false;
		if (!m_pushedInlineStack.empty()) {
			shouldFlush = UT_end_flushes(m_pushedInlineStack.top());
			m_pushedInlineStack.pop();
		}
		if (shouldFlush) {
			UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		}
		rqst->handled = true;		
	} else if (nameMatches(rqst->pName, NS_W_KEY, "pageBreakBefore")) {
		UT_return_if_fail( this->_error_if_fail( UT_OK == _flushTopLevel(rqst->stck, rqst->sect_stck) ) );
		rqst->handled = true;
	} else if (nameMatches(rqst->pName, NS_W_KEY, "shd")) {
		std::string contextTag = rqst->context->back();
		rqst->handled = contextMatches(contextTag, NS_W_KEY, "pPr") || contextMatches(contextTag, NS_W_KEY, "rPr");
	} else if (nameMatches(rqst->pName, NS_W_KEY, "pBdr")) {
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		rqst->handled = contextMatches(contextTag, NS_W_KEY, "pPr");
	} else if (!rqst->context->empty() &&
			   contextMatches(rqst->context->back(), NS_W_KEY, "pBdr") &&
			   (nameMatches(rqst->pName, NS_W_KEY, "top") ||
				nameMatches(rqst->pName, NS_W_KEY, "bottom") ||
				nameMatches(rqst->pName, NS_W_KEY, "left") ||
				nameMatches(rqst->pName, NS_W_KEY, "right"))) {
		rqst->handled = true;
	}
}

void OXMLi_ListenerState_Common::charData (OXMLi_CharDataRequest * rqst)
{
	if(!rqst)
	{
		UT_DEBUGMSG(("FRT: OpenXML importer invalid NULL request in OXMLi_ListenerState_Common.charData\n"));
		return;
	}
	
	if(rqst->stck->empty())
		return;

	std::string contextTag = "";
	if(!rqst->context->empty())
	{
		contextTag = rqst->context->back();
	}
	int instrText = contextMatches(contextTag, NS_W_KEY, "instrText");
	if(instrText)
	{
		UT_ASSERT(rqst->buffer != nullptr);
		OXML_SharedElement run = rqst->stck->top();
		OXML_SharedElement sharedElem(new OXML_Element_Text("", 0));
		std::string overline = "\\to";
		std::string underline = "\\bo";
		std::string eq = "EQ";
		if(rqst->buffer && rqst->length > 0 && m_fieldInstr.size() < 1024 * 1024)
		{
			const size_t room = 1024 * 1024 - m_fieldInstr.size();
			const size_t take = static_cast<size_t>(rqst->length) < room ? static_cast<size_t>(rqst->length) : room;
			m_fieldInstr.append(rqst->buffer, take);
		}
		std::string v(m_fieldInstr);
		std::string value = "";
		size_t isOverline = v.find(overline);
		size_t isUnderline = v.find(underline);
		size_t isEQ = v.find(eq);
		size_t isPageNumber = std::string::npos;
		const char* const pageTokens[] = { "NUMPAGES", "PAGE" };
		for (const char* tok : pageTokens)
		{
			const size_t tokLen = strlen(tok);
			for (size_t pos = v.find(tok); pos != std::string::npos; pos = v.find(tok, pos + tokLen))
			{
				bool beforeOk = (pos == 0 || v[pos - 1] == ' ' || v[pos - 1] == '\t');
				bool afterOk = (pos + tokLen == v.size() || v[pos + tokLen] == ' ' || v[pos + tokLen] == '\t' || v[pos + tokLen] == '\\');
				if (beforeOk && afterOk)
				{
					isPageNumber = pos;
					break;
				}
			}
			if (isPageNumber != std::string::npos)
				break;
		}
		size_t openingParenthesis;
		size_t closingParenthesis;
		UT_Error err;
		if(m_eqField)
		{
			rqst->handled = true;
			return;
		}
		if(isEQ != std::string::npos && v.find("SEQ") == std::string::npos) // handle EQ fields
		{
			if(isOverline != std::string::npos && isUnderline == std::string::npos)
			{
				// if starts with "EQ \x \to", then overline property is used
				err = run->setProperty("text-decoration", "overline");
				if(err != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT: Could not set overline property!\n"));
					return;
				}
			}
			else if(isUnderline != std::string::npos && isOverline == std::string::npos)
			{
				// if starts with "EQ \x \bo", then underline property is used
				err = run->setProperty("text-decoration", "underline");
				if(err != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT: Could not set underline property!\n"));
					return;
				}
			}
			rqst->stck->push(sharedElem);
			m_eqField = true;
			m_pageNumberField = false;
			openingParenthesis = v.find("(");
			closingParenthesis = v.find(")");
			if (openingParenthesis != std::string::npos &&
				closingParenthesis != std::string::npos &&
				closingParenthesis > openingParenthesis)
			{
				value = v.substr(openingParenthesis + 1, closingParenthesis - openingParenthesis - 1); // the string between parentheses is extracted
			}
			OXML_Element* elem = sharedElem.get();
			OXML_Element_Text* textElement = static_cast<OXML_Element_Text*>(elem);
			textElement->setText(value.c_str(), value.size());
		}
		else if(isPageNumber != std::string::npos) // handle page number fields
		{
			if(!m_pageNumberField)
			{
				m_pageNumberField = true;
				m_eqField = false;
				OXML_SharedElement fieldElem(new OXML_Element_Field("", v, ""));
				rqst->stck->push(fieldElem);
			}
		}
		else
		{
			m_eqField = false;
			m_pageNumberField = false;
		}
	}
	else
	{
		OXML_SharedElement sharedElem = rqst->stck->top();
		OXML_Element* elem = sharedElem.get();

		if(!elem || (elem->getTag() != T_TAG))
			return;

		OXML_Element_Text* textElement = static_cast<OXML_Element_Text*>(elem);
		textElement->setText(rqst->buffer, rqst->length);
	}
}
