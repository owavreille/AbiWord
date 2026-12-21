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

#ifndef _OXML_ELEMENT_TEXTBOX_H_
#define _OXML_ELEMENT_TEXTBOX_H_

// Internal includes
#include "OXML_Element.h"
#include "ie_exp_OpenXML.h"

// AbiWord includes
#include "ut_types.h"
#include "pd_Document.h"

// External includes
#include <string>

class OXML_Element_TextBox : public OXML_Element
{
public:
	OXML_Element_TextBox(const std::string & id);
	virtual ~OXML_Element_TextBox();

	void setAnchorLayout(const std::string& hFrom, const std::string& vFrom,
						 const std::string& hAlign, const std::string& vAlign,
						 bool hasHOffset, double hOffsetIn,
						 bool hasVOffset, double vOffsetIn);

	virtual UT_Error serialize(IE_Exp_OpenXML* exporter) override;
	virtual UT_Error addToPT(PD_Document * pDocument) override;

private:
	virtual UT_Error serializeProperties(IE_Exp_OpenXML* exporter);
	void _resolveAnchorGeometry();

	bool m_hasAnchorLayout;
	std::string m_hFrom;
	std::string m_vFrom;
	std::string m_hAlign;
	std::string m_vAlign;
	bool m_hasHOffset;
	double m_hOffsetIn;
	bool m_hasVOffset;
	double m_vOffsetIn;
};

#endif //_OXML_ELEMENT_TEXTBOX_H_

