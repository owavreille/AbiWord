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

#include "OXMLi_VmlStyle.h"

#include "ut_units.h"

#include <algorithm>
#include <cctype>
#include <glib.h>

static std::string abi_trim_ws(const std::string & s)
{
	size_t start = 0;
	while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
		++start;
	size_t end = s.size();
	while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
		--end;
	return s.substr(start, end - start);
}

static std::string abi_lower_copy(std::string value)
{
	for (char & c : value)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return value;
}

static bool abi_vml_length_has_unit(const std::string & value)
{
	char * end = nullptr;
	g_ascii_strtod(value.c_str(), &end);
	if (!end || end == value.c_str())
		return false;
	while (*end && std::isspace(static_cast<unsigned char>(*end)))
		++end;
	return *end != '\0';
}

static std::string abi_map_vml_h_relative(const std::string & relative)
{
	const std::string rel = abi_lower_copy(relative);
	if (rel == "page")
		return "page";
	if (rel == "text" || rel == "char" || rel == "column")
		return "column";
	return "margin";
}

static std::string abi_map_vml_v_relative(const std::string & relative)
{
	const std::string rel = abi_lower_copy(relative);
	if (rel == "page")
		return "page";
	if (rel == "margin")
		return "margin";
	if (rel == "line")
		return "line";
	return "paragraph";
}

static double abi_vml_offset_inches(const std::string & value, bool horizontal,
									const OXMLi_VmlGroup * group)
{
	if (value.empty())
		return 0.0;
	const std::string display = OXMLi_vmlLengthToDisplay(value, horizontal, group);
	return display.empty() ? 0.0 : UT_convertToInches(display.c_str());
}

std::string OXMLi_vmlStyleValue(const std::string & style, const char * wanted)
{
	if (style.empty() || !wanted)
		return std::string();
	size_t attrStart = 0;
	while (attrStart < style.length())
	{
		size_t attrEnd = style.find(';', attrStart);
		if (attrEnd == std::string::npos)
			attrEnd = style.length();
		std::string pair = style.substr(attrStart, attrEnd - attrStart);
		size_t sep = pair.find(':');
		if (sep != std::string::npos)
		{
			std::string attrName = abi_trim_ws(pair.substr(0, sep));
			for (char & c : attrName)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			if (attrName == wanted)
				return abi_trim_ws(pair.substr(sep + 1));
		}
		attrStart = attrEnd + 1;
	}
	return std::string();
}

std::string OXMLi_vmlLengthToDisplay(const std::string & value, bool horizontal,
									 const OXMLi_VmlGroup * group)
{
	if (value.empty() || abi_vml_length_has_unit(value) || !group)
		return value;
	const double coord = horizontal ? group->coordW : group->coordH;
	const bool hasDisplay = horizontal ? group->hasWidth : group->hasHeight;
	const double displayIn = horizontal ? group->widthIn : group->heightIn;
	if (!hasDisplay || coord <= 0.0 || displayIn <= 0.0)
		return value;
	const double inches = displayIn * UT_convertDimensionless(value.c_str()) / coord;
	if (inches <= 0.0)
		return value;
	std::string out(UT_convertToDimensionlessString(inches));
	out += "in";
	return out;
}

void OXMLi_readVmlGroup(const char * style, const char * coordsize,
						const OXMLi_VmlGroup * parent, OXMLi_VmlGroup & group)
{
	group = OXMLi_VmlGroup();
	if (coordsize && *coordsize)
	{
		const std::string cs(coordsize);
		const size_t comma = cs.find(',');
		if (comma != std::string::npos)
		{
			const double coordW = UT_convertDimensionless(abi_trim_ws(cs.substr(0, comma)).c_str());
			const double coordH = UT_convertDimensionless(abi_trim_ws(cs.substr(comma + 1)).c_str());
			if (coordW > 0.0)
				group.coordW = coordW;
			if (coordH > 0.0)
				group.coordH = coordH;
		}
	}
	if (!style || !*style)
		return;
	group.style = style;
	const std::string styleText(style);
	const std::string width = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(styleText, "width"), true, parent);
	const std::string height = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(styleText, "height"), false, parent);
	if (!width.empty())
	{
		group.widthIn = UT_convertToInches(width.c_str());
		group.hasWidth = group.widthIn > 0.0;
	}
	if (!height.empty())
	{
		group.heightIn = UT_convertToInches(height.c_str());
		group.hasHeight = group.heightIn > 0.0;
	}
	const std::string marginLeft = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(styleText, "margin-left"), true, parent);
	const std::string marginTop = OXMLi_vmlLengthToDisplay(OXMLi_vmlStyleValue(styleText, "margin-top"), false, parent);
	if (!marginLeft.empty())
	{
		group.marginLeftIn = UT_convertToInches(marginLeft.c_str());
		group.hasMarginLeft = true;
	}
	if (!marginTop.empty())
	{
		group.marginTopIn = UT_convertToInches(marginTop.c_str());
		group.hasMarginTop = true;
	}
}

bool OXMLi_vmlStyleIsAbsolute(const std::string & style)
{
	return abi_lower_copy(OXMLi_vmlStyleValue(style, "position")) == "absolute";
}

const char * OXMLi_vmlWrapToMode(const std::string & wrapType)
{
	const std::string type = abi_lower_copy(wrapType);
	if (type == "none")
		return "above-text";
	if (type == "topandbottom" || type == "top-and-bottom")
		return "wrapped-topbot";
	return "wrapped-both";
}

void OXMLi_computeVmlAnchor(const std::string & shapeStyle,
							const OXMLi_VmlGroup * group,
							const std::string & wrapMode,
							OXMLi_VmlAnchor & anchor)
{
	anchor = OXMLi_VmlAnchor();
	const std::string & anchorStyle = (group && !group->style.empty()) ? group->style : shapeStyle;
	anchor.hFrom = abi_map_vml_h_relative(OXMLi_vmlStyleValue(anchorStyle, "mso-position-horizontal-relative"));
	anchor.vFrom = abi_map_vml_v_relative(OXMLi_vmlStyleValue(anchorStyle, "mso-position-vertical-relative"));
	anchor.hAlign = abi_lower_copy(OXMLi_vmlStyleValue(anchorStyle, "mso-position-horizontal"));
	anchor.vAlign = abi_lower_copy(OXMLi_vmlStyleValue(anchorStyle, "mso-position-vertical"));
	if (anchor.hAlign == "absolute")
		anchor.hAlign.clear();
	if (anchor.vAlign == "absolute")
		anchor.vAlign.clear();

	if (group)
	{
		if (group->hasMarginLeft)
		{
			anchor.hOffsetIn = group->marginLeftIn;
			anchor.hasHOffset = true;
		}
		if (group->hasMarginTop)
		{
			anchor.vOffsetIn = group->marginTopIn;
			anchor.hasVOffset = true;
		}
		anchor.hOffsetIn += abi_vml_offset_inches(OXMLi_vmlStyleValue(shapeStyle, "left"), true, group);
		anchor.vOffsetIn += abi_vml_offset_inches(OXMLi_vmlStyleValue(shapeStyle, "top"), false, group);
		if (!OXMLi_vmlStyleValue(shapeStyle, "left").empty())
			anchor.hasHOffset = true;
		if (!OXMLi_vmlStyleValue(shapeStyle, "top").empty())
			anchor.hasVOffset = true;
	}
	else
	{
		const std::string marginLeft = OXMLi_vmlStyleValue(shapeStyle, "margin-left");
		const std::string marginTop = OXMLi_vmlStyleValue(shapeStyle, "margin-top");
		const std::string left = OXMLi_vmlStyleValue(shapeStyle, "left");
		const std::string top = OXMLi_vmlStyleValue(shapeStyle, "top");
		if (!marginLeft.empty() || !left.empty())
		{
			anchor.hOffsetIn = abi_vml_offset_inches(!marginLeft.empty() ? marginLeft : left, true, nullptr);
			anchor.hasHOffset = true;
		}
		if (!marginTop.empty() || !top.empty())
		{
			anchor.vOffsetIn = abi_vml_offset_inches(!marginTop.empty() ? marginTop : top, false, nullptr);
			anchor.hasVOffset = true;
		}
	}

	anchor.wrapMode = wrapMode.empty() ? "wrapped-both" : wrapMode;
	// MS-OI29500: a negative z-index places the VML shape behind the document text.
	const std::string zIndex = OXMLi_vmlStyleValue(anchorStyle, "z-index");
	if (!zIndex.empty() && UT_convertDimensionless(zIndex.c_str()) < 0.0)
		anchor.wrapMode = "below-text";

	const std::string distL = OXMLi_vmlStyleValue(anchorStyle, "mso-wrap-distance-left");
	const std::string distR = OXMLi_vmlStyleValue(anchorStyle, "mso-wrap-distance-right");
	const std::string distT = OXMLi_vmlStyleValue(anchorStyle, "mso-wrap-distance-top");
	const std::string distB = OXMLi_vmlStyleValue(anchorStyle, "mso-wrap-distance-bottom");
	if (!distL.empty() || !distR.empty())
	{
		anchor.xpadIn = std::max(abi_vml_offset_inches(distL, true, nullptr),
								 abi_vml_offset_inches(distR, true, nullptr));
		anchor.hasXPad = true;
	}
	if (!distT.empty() || !distB.empty())
	{
		anchor.ypadIn = std::max(abi_vml_offset_inches(distT, false, nullptr),
								 abi_vml_offset_inches(distB, false, nullptr));
		anchor.hasYPad = true;
	}
}

std::string OXMLi_vmlInchesProp(double inches)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.6f", inches);
	std::string s(buf);
	s += "in";
	return s;
}
