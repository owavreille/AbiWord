/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 *
 * Copyright (C) 2026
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

#ifndef _OXMLI_VMLSTYLE_H_
#define _OXMLI_VMLSTYLE_H_

#include <string>

struct OXMLi_VmlGroup
{
	double widthIn;
	double heightIn;
	double coordW;
	double coordH;
	double marginLeftIn;
	double marginTopIn;
	bool hasWidth;
	bool hasHeight;
	bool hasMarginLeft;
	bool hasMarginTop;
	std::string style;
	std::string wrapMode;
	OXMLi_VmlGroup()
		: widthIn(0.0), heightIn(0.0), coordW(1000.0), coordH(1000.0),
		  marginLeftIn(0.0), marginTopIn(0.0),
		  hasWidth(false), hasHeight(false),
		  hasMarginLeft(false), hasMarginTop(false)
	{
	}
};

struct OXMLi_VmlAnchor
{
	std::string hFrom;
	std::string vFrom;
	std::string hAlign;
	std::string vAlign;
	std::string wrapMode;
	double hOffsetIn;
	double vOffsetIn;
	double xpadIn;
	double ypadIn;
	bool hasHOffset;
	bool hasVOffset;
	bool hasXPad;
	bool hasYPad;
	OXMLi_VmlAnchor()
		: hOffsetIn(0.0), vOffsetIn(0.0), xpadIn(0.0), ypadIn(0.0),
		  hasHOffset(false), hasVOffset(false), hasXPad(false), hasYPad(false)
	{
	}
};

std::string OXMLi_vmlStyleValue(const std::string & style, const char * wanted);
std::string OXMLi_vmlLengthToDisplay(const std::string & value, bool horizontal,
									 const OXMLi_VmlGroup * group);
void OXMLi_readVmlGroup(const char * style, const char * coordsize,
						const OXMLi_VmlGroup * parent, OXMLi_VmlGroup & group);
bool OXMLi_vmlStyleIsAbsolute(const std::string & style);
const char * OXMLi_vmlWrapToMode(const std::string & wrapType);
void OXMLi_computeVmlAnchor(const std::string & shapeStyle,
							const OXMLi_VmlGroup * group,
							const std::string & wrapMode,
							OXMLi_VmlAnchor & anchor);
std::string OXMLi_vmlInchesProp(double inches);

#endif
