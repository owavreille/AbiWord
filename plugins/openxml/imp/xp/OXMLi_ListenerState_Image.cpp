/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t -*- */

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
#include "OXMLi_ListenerState_Image.h"

// Internal includes
#include "OXML_Document.h"
#include "OXML_FontManager.h"
#include "OXML_Element_Text.h"
#include "OXMLi_PackageManager.h"

// AbiWord includes
#include "ut_assert.h"
#include "ut_misc.h"
#include "ut_units.h"
#include "ie_impGraphic.h"
#include "fg_GraphicRaster.h"

// External includes
#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <string>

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

static std::string abi_qualify_image_id(const std::string & rawId)
{
	OXMLi_PackageManager * mgr = OXMLi_PackageManager::getInstance();
	std::string part = mgr ? mgr->getActivePartName() : std::string();
	if (part.empty() || part == "document.xml" ||
		(part.size() > 13 && part.compare(part.size() - 13, 13, "/document.xml") == 0))
	{
		return rawId;
	}
	std::string prefix;
	prefix.reserve(part.size());
	for (char c : part)
	{
		if (std::isalnum(static_cast<unsigned char>(c)) || c == '_')
			prefix += c;
		else
			prefix += '_';
	}
	while (!prefix.empty() && prefix[0] == '_')
		prefix.erase(prefix.begin());
	if (prefix.empty())
		return rawId;
	return prefix + "_" + rawId;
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

static std::string abi_vml_style_value(const std::string & style, const char * wanted)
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

// Word writes child sizes inside v:group in the group's coordinate space,
// without a unit. Scale those values by the group's displayed size.
static std::string abi_vml_length_to_display(const std::string & value, bool horizontal,
											 const OXMLi_ListenerState_Image::VmlGroup * group)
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

static void abi_read_vml_group(const gchar * style, const gchar * coordsize,
							   const OXMLi_ListenerState_Image::VmlGroup * parent,
							   OXMLi_ListenerState_Image::VmlGroup & group)
{
	group = OXMLi_ListenerState_Image::VmlGroup();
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
	const std::string width = abi_vml_length_to_display(abi_vml_style_value(styleText, "width"), true, parent);
	const std::string height = abi_vml_length_to_display(abi_vml_style_value(styleText, "height"), false, parent);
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
	const std::string marginLeft = abi_vml_length_to_display(abi_vml_style_value(styleText, "margin-left"), true, parent);
	const std::string marginTop = abi_vml_length_to_display(abi_vml_style_value(styleText, "margin-top"), false, parent);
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

static std::string abi_lower_copy(std::string value)
{
	for (char & c : value)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return value;
}

static bool abi_vml_style_is_absolute(const std::string & style)
{
	return abi_lower_copy(abi_vml_style_value(style, "position")) == "absolute";
}

static const char * abi_vml_wrap_to_mode(const std::string & wrapType)
{
	const std::string type = abi_lower_copy(wrapType);
	if (type == "none")
		return "above-text";
	if (type == "topandbottom" || type == "top-and-bottom")
		return "wrapped-topbot";
	return "wrapped-both";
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
									const OXMLi_ListenerState_Image::VmlGroup * group)
{
	if (value.empty())
		return 0.0;
	const std::string display = abi_vml_length_to_display(value, horizontal, group);
	return display.empty() ? 0.0 : UT_convertToInches(display.c_str());
}

static std::string abi_vml_inches_prop(double inches)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.6f", inches);
	std::string s(buf);
	s += "in";
	return s;
}

static void abi_position_vml_image(OXML_Element_Image * img,
								   const std::string & shapeStyle,
								   const OXMLi_ListenerState_Image::VmlGroup * group,
								   const std::string & wrapMode)
{
	if (!img)
		return;

	const std::string & anchorStyle = (group && !group->style.empty()) ? group->style : shapeStyle;
	std::string hFrom = abi_map_vml_h_relative(abi_vml_style_value(anchorStyle, "mso-position-horizontal-relative"));
	std::string vFrom = abi_map_vml_v_relative(abi_vml_style_value(anchorStyle, "mso-position-vertical-relative"));
	std::string hAlign = abi_lower_copy(abi_vml_style_value(anchorStyle, "mso-position-horizontal"));
	std::string vAlign = abi_lower_copy(abi_vml_style_value(anchorStyle, "mso-position-vertical"));
	if (hAlign == "absolute")
		hAlign.clear();
	if (vAlign == "absolute")
		vAlign.clear();

	double hOffset = 0.0;
	double vOffset = 0.0;
	bool hasHOffset = false;
	bool hasVOffset = false;
	if (group)
	{
		if (group->hasMarginLeft)
		{
			hOffset = group->marginLeftIn;
			hasHOffset = true;
		}
		if (group->hasMarginTop)
		{
			vOffset = group->marginTopIn;
			hasVOffset = true;
		}
		hOffset += abi_vml_offset_inches(abi_vml_style_value(shapeStyle, "left"), true, group);
		vOffset += abi_vml_offset_inches(abi_vml_style_value(shapeStyle, "top"), false, group);
		if (!abi_vml_style_value(shapeStyle, "left").empty())
			hasHOffset = true;
		if (!abi_vml_style_value(shapeStyle, "top").empty())
			hasVOffset = true;
	}
	else
	{
		const std::string marginLeft = abi_vml_style_value(shapeStyle, "margin-left");
		const std::string marginTop = abi_vml_style_value(shapeStyle, "margin-top");
		const std::string left = abi_vml_style_value(shapeStyle, "left");
		const std::string top = abi_vml_style_value(shapeStyle, "top");
		if (!marginLeft.empty() || !left.empty())
		{
			hOffset = abi_vml_offset_inches(!marginLeft.empty() ? marginLeft : left, true, nullptr);
			hasHOffset = true;
		}
		if (!marginTop.empty() || !top.empty())
		{
			vOffset = abi_vml_offset_inches(!marginTop.empty() ? marginTop : top, false, nullptr);
			hasVOffset = true;
		}
	}

	img->setForceInline(false);
	img->setAnchorLayout(hFrom, vFrom, hAlign, vAlign, hasHOffset, hOffset, hasVOffset, vOffset);
	img->setProperty("wrap-mode", wrapMode.empty() ? "wrapped-both" : wrapMode.c_str());

	const std::string distL = abi_vml_style_value(anchorStyle, "mso-wrap-distance-left");
	const std::string distR = abi_vml_style_value(anchorStyle, "mso-wrap-distance-right");
	const std::string distT = abi_vml_style_value(anchorStyle, "mso-wrap-distance-top");
	const std::string distB = abi_vml_style_value(anchorStyle, "mso-wrap-distance-bottom");
	if (!distL.empty() || !distR.empty())
	{
		const double xpad = std::max(abi_vml_offset_inches(distL, true, nullptr),
									 abi_vml_offset_inches(distR, true, nullptr));
		img->setProperty("xpad", abi_vml_inches_prop(xpad));
	}
	if (!distT.empty() || !distB.empty())
	{
		const double ypad = std::max(abi_vml_offset_inches(distT, false, nullptr),
									 abi_vml_offset_inches(distB, false, nullptr));
		img->setProperty("ypad", abi_vml_inches_prop(ypad));
	}
}

static void abi_apply_vml_style(const OXML_SharedElement & imgElem, const std::string & style,
								const OXMLi_ListenerState_Image::VmlGroup * group,
								bool asFrame)
{
	if (!imgElem || style.empty())
		return;
	const std::string width = abi_vml_length_to_display(abi_vml_style_value(style, "width"), true, group);
	const std::string height = abi_vml_length_to_display(abi_vml_style_value(style, "height"), false, group);
	if (!width.empty())
		imgElem->setProperty(asFrame ? "frame-width" : "width", width);
	if (!height.empty())
		imgElem->setProperty(asFrame ? "frame-height" : "height", height);
}

static std::string abi_xml_local_name(const std::string& name)
{
	std::string::size_type colon = name.rfind(':');
	if (colon == std::string::npos)
		return name;
	return name.substr(colon + 1);
}

static void abi_append_drawing_note(OXMLi_ElementStack* stck, const std::string& note)
{
	if (!stck || stck->empty() || note.empty())
		return;
	OXML_SharedElement top = stck->top();
	OXML_SharedElement parent = top;
	if (top && top->getTag() == IMG_TAG && stck->size() >= 2)
	{
		stck->pop();
		parent = stck->top();
		stck->push(top);
	}
	if (!parent)
		return;
	parent->appendElement(OXML_SharedElement(new OXML_Element_Text(note.c_str(), static_cast<int>(note.size()))));
}

OXMLi_ListenerState_Image::OXMLi_ListenerState_Image(bool forceInline)
  : OXMLi_ListenerState(),
	m_style(""),
	m_hOffsetIn(0.0),
	m_vOffsetIn(0.0),
	m_picLnWidthPt(0.75),
	m_inPicLn(false),
	m_picLnNoFill(false),
	m_hasHOffset(false),
	m_hasVOffset(false),
	m_hasWpExtentW(false),
	m_hasWpExtentH(false),
	m_behindDoc(false),
	m_useSimplePos(false),
	m_hasWrapMode(false),
	m_isInlineImage(false),
	m_forceInline(forceInline),
	m_vmlImagedataPushed(false),
	m_vmlFillPushed(false),
	m_vmlImagePushed(false),
	m_vmlWrapMode("")
{

}

static const char* abi_wrap_text_to_mode(const gchar* wrapText)
{
	if (!wrapText || !*wrapText || !strcmp(wrapText, "bothSides") || !strcmp(wrapText, "largest"))
		return "wrapped-both";
	if (!strcmp(wrapText, "right"))
		return "wrapped-to-right";
	if (!strcmp(wrapText, "left"))
		return "wrapped-to-left";
	return "wrapped-both";
}

static double abi_emu_attr_to_inches(const gchar* val)
{
	if (!val || !*val)
		return 0.0;
	return UT_convertDimensionless(val) / 914400.0;
}

static std::string abi_inches_str(double inches)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.6f", inches);
	std::string s(buf);
	s += "in";
	return s;
}

static std::string abi_pt_str(double pt)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), "%.2f", pt);
	std::string s(buf);
	s += "pt";
	return s;
}

static int abi_ooxml_pct_1000(const gchar* val)
{
	if (!val || !*val)
		return 0;
	std::string s(val);
	if (!s.empty() && s.back() == '%')
	{
		double pct = UT_convertDimensionless(s.substr(0, s.size() - 1).c_str());
		return static_cast<int>(pct >= 0.0 ? (pct + 0.5) : (pct - 0.5));
	}
	double v = UT_convertDimensionless(val);
	return static_cast<int>(v >= 0.0 ? (v / 1000.0 + 0.5) : (v / 1000.0 - 0.5));
}

static int abi_vml_crop_pct(const gchar* val)
{
	if (!val || !*val)
		return 0;
	std::string s = abi_trim_ws(val);
	if (s.empty())
		return 0;
	double pct = 0.0;
	if (s.back() == '%')
	{
		pct = UT_convertDimensionless(s.substr(0, s.size() - 1).c_str());
	}
	else if (s.back() == 'f' || s.back() == 'F')
	{
		pct = (UT_convertDimensionless(s.substr(0, s.size() - 1).c_str()) / 65536.0) * 100.0;
	}
	else
	{
		double v = UT_convertDimensionless(s.c_str());
		pct = (v <= 1.0 && v >= -1.0) ? (v * 100.0) : v;
	}
	int ipct = static_cast<int>(pct + 0.5);
	if (ipct < 0) ipct = 0;
	if (ipct > 99) ipct = 99;
	return ipct;
}

void OXMLi_ListenerState_Image::startElement (OXMLi_StartElementRequest * rqst)
{
	if(nameMatches(rqst->pName, NS_W_KEY, "object"))
	{
		rqst->handled = true;
	}

	if(nameMatches(rqst->pName, NS_W_KEY, "drawing"))
	{
		m_activePicElem.reset();
		m_pendingExtW.clear();
		m_pendingExtH.clear();
		m_hasWpExtentW = false;
		m_hasWpExtentH = false;
		m_behindDoc = false;
		m_useSimplePos = false;
		m_hasWrapMode = false;
		m_hFrom.clear();
		m_vFrom.clear();
		m_hAlign.clear();
		m_vAlign.clear();
		m_charBuf.clear();
		m_hasHOffset = false;
		m_hasVOffset = false;
		m_hOffsetIn = 0.0;
		m_vOffsetIn = 0.0;
		OXML_Element_Image * rawImg = new OXML_Element_Image("");
		if(m_forceInline)
			rawImg->setForceInline(true);
		OXML_SharedElement imgElem(rawImg);
		rqst->stck->push(imgElem);
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_PIC_KEY, "pic"))
	{
		m_activePicElem.reset();
		m_pendingExtW.clear();
		m_pendingExtH.clear();
		m_inPicLn = false;
		m_picLnNoFill = false;
		m_picLnColor.clear();
		m_picLnWidthPt = 0.75;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "xfrm"))
	{
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		if (contextMatches(contextTag, NS_PIC_KEY, "spPr") && m_activePicElem && rqst->ppAtts)
		{
			const gchar* rot = attrMatches(NS_A_KEY, "rot", rqst->ppAtts);
			if (rot && *rot)
			{
				double degD = UT_convertDimensionless(rot) / 60000.0;
				int deg = static_cast<int>(degD >= 0.0 ? (degD + 0.5) : (degD - 0.5));
				deg = ((deg % 360) + 360) % 360;
				if (deg != 0)
					m_activePicElem->setProperty("image-rotate", std::to_string(deg));
			}
			const gchar* flipH = attrMatches(NS_A_KEY, "flipH", rqst->ppAtts);
			if (flipH && (!strcmp(flipH, "1") || !strcmp(flipH, "true")))
				m_activePicElem->setProperty("image-flip-h", "1");
			const gchar* flipV = attrMatches(NS_A_KEY, "flipV", rqst->ppAtts);
			if (flipV && (!strcmp(flipV, "1") || !strcmp(flipV, "true")))
				m_activePicElem->setProperty("image-flip-v", "1");
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "srcRect"))
	{
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		if (contextMatches(contextTag, NS_PIC_KEY, "blipFill") && m_activePicElem && rqst->ppAtts)
		{
			const gchar* l = attrMatches(NS_A_KEY, "l", rqst->ppAtts);
			const gchar* r = attrMatches(NS_A_KEY, "r", rqst->ppAtts);
			const gchar* t = attrMatches(NS_A_KEY, "t", rqst->ppAtts);
			const gchar* b = attrMatches(NS_A_KEY, "b", rqst->ppAtts);
			int il = std::max(0, std::min(99, abi_ooxml_pct_1000(l)));
			int ir = std::max(0, std::min(99, abi_ooxml_pct_1000(r)));
			int it = std::max(0, std::min(99, abi_ooxml_pct_1000(t)));
			int ib = std::max(0, std::min(99, abi_ooxml_pct_1000(b)));
			if (il > 0) m_activePicElem->setProperty("crop-left", std::to_string(il));
			if (ir > 0) m_activePicElem->setProperty("crop-right", std::to_string(ir));
			if (it > 0) m_activePicElem->setProperty("crop-top", std::to_string(it));
			if (ib > 0) m_activePicElem->setProperty("crop-bottom", std::to_string(ib));
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "alphaModFix"))
	{
		if (m_activePicElem && rqst->ppAtts)
		{
			const gchar* amt = attrMatches(NS_A_KEY, "amt", rqst->ppAtts);
			if (amt && *amt)
			{
				int opacity = std::max(0, std::min(100, abi_ooxml_pct_1000(amt)));
				if (opacity < 100)
					m_activePicElem->setProperty("opacity", std::to_string(opacity));
			}
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "lum"))
	{
		if (m_activePicElem && rqst->ppAtts)
		{
			const gchar* bright = attrMatches(NS_A_KEY, "bright", rqst->ppAtts);
			if (bright && *bright)
			{
				int bval = std::max(-100, std::min(100, abi_ooxml_pct_1000(bright)));
				if (bval != 0)
					m_activePicElem->setProperty("brightness", std::to_string(bval));
			}
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "ln"))
	{
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		if (contextMatches(contextTag, NS_PIC_KEY, "spPr") && m_activePicElem)
		{
			m_inPicLn = true;
			m_picLnNoFill = false;
			m_picLnColor.clear();
			m_picLnWidthPt = 0.75;
			const gchar* w = rqst->ppAtts ? attrMatches(NS_A_KEY, "w", rqst->ppAtts) : nullptr;
			if (w && UT_convertDimensionless(w) > 0.0)
				m_picLnWidthPt = UT_convertDimensionless(w) / 12700.0;
			rqst->handled = true;
		}
	}
	else if(m_inPicLn && nameMatches(rqst->pName, NS_A_KEY, "noFill"))
	{
		m_picLnNoFill = true;
		rqst->handled = true;
	}
	else if(m_inPicLn && nameMatches(rqst->pName, NS_A_KEY, "srgbClr"))
	{
		const gchar* val = rqst->ppAtts ? attrMatches(NS_A_KEY, "val", rqst->ppAtts) : nullptr;
		if (val && *val)
			m_picLnColor = val;
		rqst->handled = true;
	}
	else if(abi_xml_local_name(rqst->pName) == "svgBlip")
	{
		if (!rqst->stck->empty())
		{
			OXML_SharedElement imgElem = rqst->stck->top();
			if (imgElem && imgElem->getTag() == IMG_TAG && imgElem->getId().empty() && rqst->ppAtts)
			{
				const gchar* id = attrMatches(NS_R_KEY, "embed", rqst->ppAtts);
				if (!id)
					id = attrMatches(NS_R_KEY, "link", rqst->ppAtts);
				if (id && *id)
				{
					std::string rawId(id);
					std::string storedId = abi_qualify_image_id(rawId);
					imgElem->setId(storedId);
					if (addImage(rawId, storedId))
						m_activePicElem = imgElem;
				}
			}
		}
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "ext"))
	{
		std::string contextTag = !rqst->context->empty() ? rqst->context->back() : "";
		if(contextMatches(contextTag, NS_A_KEY, "xfrm"))
		{
			const gchar * cx = attrMatches(NS_A_KEY, "cx", rqst->ppAtts);
			const gchar * cy = attrMatches(NS_A_KEY, "cy", rqst->ppAtts);
			std::string w, h;
			if(cx && UT_convertDimensionless(cx) > 0.0)
			{
				w = _EmusToInches(cx);
				w += "in";
			}
			if(cy && UT_convertDimensionless(cy) > 0.0)
			{
				h = _EmusToInches(cy);
				h += "in";
			}
			if(m_activePicElem)
			{
				const bool isExtra = (!rqst->stck || rqst->stck->empty() || m_activePicElem != rqst->stck->top());
				const bool inlineProp = m_isInlineImage || m_forceInline || isExtra;
				// ECMA-376: wp:extent is the authoritative display size for the primary drawing;
				// only fall back to a:xfrm/a:ext when wp:extent was missing (or for extra grouped pics).
				if(!w.empty() && (isExtra || !m_hasWpExtentW))
					m_activePicElem->setProperty(inlineProp ? "width" : "frame-width", w);
				if(!h.empty() && (isExtra || !m_hasWpExtentH))
					m_activePicElem->setProperty(inlineProp ? "height" : "frame-height", h);
			}
			else
			{
				if(!w.empty())
					m_pendingExtW = w;
				if(!h.empty())
					m_pendingExtH = h;
			}
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "inline"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}
		std::string contextTag = "";
		if(!rqst->context->empty())
		{
			contextTag = rqst->context->back();
		}
		int drawing = contextMatches(contextTag, NS_W_KEY, "drawing");
		if(drawing)
		{
			m_isInlineImage = true;
			if (OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(rqst->stck->top().get()))
				img->setForceInline(true);
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "anchor"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}
		std::string contextTag = "";
		if(!rqst->context->empty())
		{
			contextTag = rqst->context->back();
		}
		int drawing = contextMatches(contextTag, NS_W_KEY, "drawing");
		if(drawing)
		{
			const gchar* behind = rqst->ppAtts ? attrMatches(NS_WP_KEY, "behindDoc", rqst->ppAtts) : nullptr;
			m_behindDoc = (behind && (!strcmp(behind, "1") || !strcmp(behind, "true")));
			const gchar* simple = rqst->ppAtts ? attrMatches(NS_WP_KEY, "simplePos", rqst->ppAtts) : nullptr;
			m_useSimplePos = (simple && (!strcmp(simple, "1") || !strcmp(simple, "true")));
			m_hasWrapMode = false;

			// Inside table cells, AbiWord does not wrap cell text around nested
			// PTX_SectionFrame containers; keep foreground anchored images inline
			// so cell text is never obscured.
			bool inTableCell = false;
			if (!m_forceInline && !m_behindDoc && rqst->context)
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
			m_isInlineImage = m_forceInline || inTableCell;
			if (m_isInlineImage)
			{
				if (OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(rqst->stck->top().get()))
					img->setForceInline(true);
			}

			if (!m_isInlineImage && rqst->ppAtts)
			{
				OXML_SharedElement imgElem = rqst->stck->top();
				const gchar* distL = attrMatches(NS_WP_KEY, "distL", rqst->ppAtts);
				const gchar* distR = attrMatches(NS_WP_KEY, "distR", rqst->ppAtts);
				const gchar* distT = attrMatches(NS_WP_KEY, "distT", rqst->ppAtts);
				const gchar* distB = attrMatches(NS_WP_KEY, "distB", rqst->ppAtts);
				if (imgElem && (distL || distR))
				{
					double xpad = std::max(abi_emu_attr_to_inches(distL), abi_emu_attr_to_inches(distR));
					if (xpad >= 0.0)
						imgElem->setProperty("xpad", abi_inches_str(xpad));
				}
				if (imgElem && (distT || distB))
				{
					double ypad = std::max(abi_emu_attr_to_inches(distT), abi_emu_attr_to_inches(distB));
					if (ypad >= 0.0)
						imgElem->setProperty("ypad", abi_inches_str(ypad));
				}
			}
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "simplePos"))
	{
		if (m_useSimplePos && !m_isInlineImage && rqst->ppAtts)
		{
			const gchar* x = attrMatches(NS_WP_KEY, "x", rqst->ppAtts);
			const gchar* y = attrMatches(NS_WP_KEY, "y", rqst->ppAtts);
			if (x && *x)
			{
				m_hFrom = "page";
				m_hOffsetIn = abi_emu_attr_to_inches(x);
				m_hasHOffset = true;
			}
			if (y && *y)
			{
				m_vFrom = "page";
				m_vOffsetIn = abi_emu_attr_to_inches(y);
				m_hasVOffset = true;
			}
		}
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "positionH"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}
		std::string contextTag = "";
		if(!rqst->context->empty())
		{
			contextTag = rqst->context->back();
		}
		int anchor = contextMatches(contextTag, NS_WP_KEY, "anchor");
		if(anchor)
		{
			const gchar* from = rqst->ppAtts ? attrMatches(NS_WP_KEY, "relativeFrom", rqst->ppAtts) : nullptr;
			m_hFrom = from ? from : "";
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "positionV"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}
		std::string contextTag = "";
		if(!rqst->context->empty())
		{
			contextTag = rqst->context->back();
		}
		int anchor = contextMatches(contextTag, NS_WP_KEY, "anchor");
		if(anchor)
		{
			const gchar* from = rqst->ppAtts ? attrMatches(NS_WP_KEY, "relativeFrom", rqst->ppAtts) : nullptr;
			m_vFrom = from ? from : "";
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "posOffset") ||
			nameMatches(rqst->pName, NS_WP_KEY, "align"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}
		std::string contextTag = "";
		if(!rqst->context->empty())
		{
			contextTag = rqst->context->back();
		}
		int positionH = contextMatches(contextTag, NS_WP_KEY, "positionH");
		int positionV = contextMatches(contextTag, NS_WP_KEY, "positionV");
		if(positionH || positionV)
		{
			m_charBuf.clear();
			rqst->handled = true;
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "extent"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem)
			return;

		const gchar * cx = attrMatches(NS_WP_KEY, "cx", rqst->ppAtts); //width
		if(cx && UT_convertDimensionless(cx) > 0.0)
		{
			std::string width(_EmusToInches(cx));
			width += "in";
			m_hasWpExtentW = true;
			if(m_isInlineImage)
			{
				if(imgElem->setProperty("width", width) != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT:OpenXML importer inline image width property can't be set\n"));
				}
			}
			else
			{
				if(imgElem->setProperty("frame-width", width) != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT:OpenXML importer positioned image width property can't be set\n"));
				}
			}
		}

		const gchar * cy = attrMatches(NS_WP_KEY, "cy", rqst->ppAtts); //height
		if(cy && UT_convertDimensionless(cy) > 0.0)
		{
			std::string height(_EmusToInches(cy));
			height += "in";
			m_hasWpExtentH = true;
			if(m_isInlineImage)
			{
				if(imgElem->setProperty("height", height) != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT:OpenXML importer inline image height property can't be set\n"));
				}
			}
			else
			{
				if(imgElem->setProperty("frame-height", height) != UT_OK)
				{
					UT_DEBUGMSG(("SERHAT:OpenXML importer positioned image height property can't be set\n"));
				}
			}
		}

		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "wrapSquare"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem)
			return;

		const gchar * wrapText = rqst->ppAtts ? attrMatches(NS_WP_KEY, "wrapText", rqst->ppAtts) : nullptr;
		imgElem->setProperty("wrap-mode", abi_wrap_text_to_mode(wrapText));
		m_hasWrapMode = true;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "wrapTight") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapThrough"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem)
			return;

		const gchar * wrapText = rqst->ppAtts ? attrMatches(NS_WP_KEY, "wrapText", rqst->ppAtts) : nullptr;
		imgElem->setProperty("wrap-mode", abi_wrap_text_to_mode(wrapText));
		imgElem->setProperty("tight-wrap", "1");
		m_hasWrapMode = true;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "wrapTopAndBottom"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem)
			return;

		imgElem->setProperty("wrap-mode", "wrapped-topbot");
		m_hasWrapMode = true;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "wrapNone"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem)
			return;

		imgElem->setProperty("wrap-mode", m_behindDoc ? "below-text" : "above-text");
		m_hasWrapMode = true;
		rqst->handled = true;
	}
	else if (nameMatches(rqst->pName, NS_A_KEY, "blip"))
	{
		if(rqst->stck->empty())
		{
			rqst->handled = false;
			rqst->valid = false;
			return;
		}

		OXML_SharedElement imgElem = rqst->stck->top();
		if(!imgElem || imgElem->getTag() != IMG_TAG)
			return;

		const gchar * id = attrMatches(NS_R_KEY, "embed", rqst->ppAtts);
		if(!id)
			id = attrMatches(NS_R_KEY, "link", rqst->ppAtts);
		if(id && *id)
		{
			std::string rawId(id);
			std::string storedId = abi_qualify_image_id(rawId);
			if(imgElem->getId().empty())
			{
				imgElem->setId(storedId);
				rqst->handled = addImage(rawId, storedId);
				if(rqst->handled)
				{
					m_activePicElem = imgElem;
					const bool inlineProp = m_isInlineImage || m_forceInline;
					if(!m_pendingExtW.empty() && !m_hasWpExtentW)
						imgElem->setProperty(inlineProp ? "width" : "frame-width", m_pendingExtW);
					if(!m_pendingExtH.empty() && !m_hasWpExtentH)
						imgElem->setProperty(inlineProp ? "height" : "frame-height", m_pendingExtH);
					m_pendingExtW.clear();
					m_pendingExtH.clear();
				}
			}
			else if(addImage(rawId, storedId))
			{
				OXML_Element_Image * extra = new OXML_Element_Image(storedId);
				extra->setForceInline(true);
				OXML_SharedElement extraElem(extra);
				if(!m_pendingExtW.empty())
					extraElem->setProperty("width", m_pendingExtW);
				if(!m_pendingExtH.empty())
					extraElem->setProperty("height", m_pendingExtH);
				m_pendingExtW.clear();
				m_pendingExtH.clear();
				imgElem->appendElement(extraElem);
				m_activePicElem = extraElem;
				rqst->handled = true;
			}
		}
	}	
	else if(nameMatches(rqst->pName, NS_V_KEY, "group"))
	{
		const gchar* style = attrMatches(NS_V_KEY, "style", rqst->ppAtts);
		const gchar* coordsize = attrMatches(NS_V_KEY, "coordsize", rqst->ppAtts);
		VmlGroup group;
		const VmlGroup * parent = m_vmlGroups.empty() ? nullptr : &m_vmlGroups.back();
		abi_read_vml_group(style, coordsize, parent, group);
		if (!m_vmlWrapMode.empty())
			group.wrapMode = m_vmlWrapMode;
		m_vmlGroups.push_back(group);
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_W10_KEY, "wrap"))
	{
		const gchar* type = rqst->ppAtts ? attrMatches(NS_W10_KEY, "type", rqst->ppAtts) : nullptr;
		m_vmlWrapMode = abi_vml_wrap_to_mode(type ? type : "square");
		if (!m_vmlGroups.empty())
			m_vmlGroups.back().wrapMode = m_vmlWrapMode;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "shape") ||
			nameMatches(rqst->pName, NS_V_KEY, "rect") ||
			nameMatches(rqst->pName, NS_V_KEY, "roundrect") ||
			nameMatches(rqst->pName, NS_V_KEY, "oval"))
	{
		const gchar* style = attrMatches(NS_V_KEY, "style", rqst->ppAtts);
		if(style)
		{
			m_style = style;
		}
		//don't handle the request here in case shape contains some other structure, ex: textbox
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "imagedata") ||
			nameMatches(rqst->pName, NS_V_KEY, "fill") ||
			nameMatches(rqst->pName, NS_V_KEY, "image"))
	{
		const bool isFill = nameMatches(rqst->pName, NS_V_KEY, "fill");
		const bool isVmlImage = nameMatches(rqst->pName, NS_V_KEY, "image");
		const gchar* id = attrMatches(NS_R_KEY, "id", rqst->ppAtts);
		if(!id)
			id = attrMatches(NS_O_KEY, "relid", rqst->ppAtts);
		if(!id)
			id = attrMatches(NS_R_KEY, "embed", rqst->ppAtts);
		if(id && *id)
		{
			std::string rawId(id);
			std::string storedId = abi_qualify_image_id(rawId);
			OXML_Element_Image * rawImg = new OXML_Element_Image(storedId);
			const VmlGroup * group = m_vmlGroups.empty() ? nullptr : &m_vmlGroups.back();
			const gchar* ownStyle = isVmlImage ? attrMatches(NS_V_KEY, "style", rqst->ppAtts) : nullptr;
			const std::string shapeStyle = (ownStyle && *ownStyle) ? std::string(ownStyle) : m_style;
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
			const bool absolute = abi_vml_style_is_absolute(shapeStyle) ||
				(group && abi_vml_style_is_absolute(group->style));
			const bool positioned = !m_forceInline && !inTableCell && absolute;
			rawImg->setForceInline(!positioned);
			OXML_SharedElement imgElem(rawImg);
			rqst->stck->push(imgElem);
			if(isFill)
				m_vmlFillPushed = true;
			else if(isVmlImage)
				m_vmlImagePushed = true;
			else
				m_vmlImagedataPushed = true;

			if(addImage(rawId, storedId))
			{
				abi_apply_vml_style(imgElem, shapeStyle, group, positioned);
				if (positioned)
				{
					std::string wrapMode = m_vmlWrapMode;
					if (group && !group->wrapMode.empty())
						wrapMode = group->wrapMode;
					abi_position_vml_image(rawImg, shapeStyle, group, wrapMode);
				}
				if (rqst->ppAtts)
				{
					int cl = abi_vml_crop_pct(attrMatches(NS_V_KEY, "cropleft", rqst->ppAtts));
					int cr = abi_vml_crop_pct(attrMatches(NS_V_KEY, "cropright", rqst->ppAtts));
					int ct = abi_vml_crop_pct(attrMatches(NS_V_KEY, "croptop", rqst->ppAtts));
					int cb = abi_vml_crop_pct(attrMatches(NS_V_KEY, "cropbottom", rqst->ppAtts));
					if (cl > 0) imgElem->setProperty("crop-left", std::to_string(cl));
					if (cr > 0) imgElem->setProperty("crop-right", std::to_string(cr));
					if (ct > 0) imgElem->setProperty("crop-top", std::to_string(ct));
					if (cb > 0) imgElem->setProperty("crop-bottom", std::to_string(cb));
				}
			}
			rqst->handled = true;
		}
	}
	else if (abi_xml_local_name(rqst->pName) == "chart" ||
			 abi_xml_local_name(rqst->pName) == "relIds")
	{
		const gchar* id = attrMatches(NS_R_KEY, "id", rqst->ppAtts);
		if (!id)
			id = attrMatches(NS_R_KEY, "dm", rqst->ppAtts);
		if (id)
		{
			OXMLi_PackageManager* mgr = OXMLi_PackageManager::getInstance();
			UT_ConstByteBufPtr preview = mgr ? mgr->parseRelatedImage(id) : UT_ConstByteBufPtr();
			bool importedPreview = false;
			if (preview && rqst->stck && !rqst->stck->empty())
			{
				FG_ConstGraphicPtr pFG;
				if (IE_ImpGraphic::loadGraphic(preview, IEGFT_Unknown, pFG) == UT_OK && pFG)
				{
					std::string storedId = abi_qualify_image_id(std::string("chart_") + id);
					OXML_Document * doc = OXML_Document::getInstance();
					if (doc)
					{
						OXML_Image* img = new OXML_Image();
						img->setId(storedId.c_str());
						img->setGraphic(std::move(pFG));
						if (doc->addImage(OXML_SharedImage(img)) == UT_OK)
						{
							OXML_SharedElement top = rqst->stck->top();
							if (top && top->getTag() == IMG_TAG && top->getId().empty())
							{
								top->setId(storedId);
								importedPreview = true;
							}
						}
					}
				}
			}
			if (!importedPreview)
			{
				std::string text = mgr ? mgr->readPartText(id) : std::string();
				if (!text.empty())
					abi_append_drawing_note(rqst->stck, text);
			}
		}
		rqst->handled = true;
	}
	else if (nameMatches(rqst->pName, NS_O_KEY, "OLEObject") ||
			 abi_xml_local_name(rqst->pName) == "OLEObject")
	{
		const gchar* prog = attrMatches(NS_O_KEY, "ProgID", rqst->ppAtts);
		if (!prog && rqst->ppAtts)
		{
			std::map<std::string, std::string>::iterator it = rqst->ppAtts->find("ProgID");
			if (it != rqst->ppAtts->end())
				prog = it->second.c_str();
		}
		bool alreadyHasImage = false;
		if (rqst->stck && !rqst->stck->empty())
		{
			OXML_SharedElement top = rqst->stck->top();
			alreadyHasImage = top && top->getTag() == IMG_TAG && !top->getId().empty();
		}
		if (!alreadyHasImage)
		{
			std::string note = "OLE";
			if (prog && *prog)
			{
				note += ": ";
				note += prog;
			}
			abi_append_drawing_note(rqst->stck, note);
		}
		rqst->handled = true;
	}

	//TODO: more coming here
}

void OXMLi_ListenerState_Image::endElement (OXMLi_EndElementRequest * rqst)
{
	if(nameMatches(rqst->pName, NS_W_KEY, "object"))
	{
		rqst->handled = true;
		return;
	}

	if(nameMatches(rqst->pName, NS_W_KEY, "drawing"))
	{
		//image is done
		m_activePicElem.reset();
		m_pendingExtW.clear();
		m_pendingExtH.clear();
		rqst->handled = (_flushTopLevel(rqst->stck, rqst->sect_stck) == UT_OK);
	}
	else if(nameMatches(rqst->pName, NS_PIC_KEY, "pic"))
	{
		m_activePicElem.reset();
		m_pendingExtW.clear();
		m_pendingExtH.clear();
		m_inPicLn = false;
		m_picLnNoFill = false;
		m_picLnColor.clear();
		m_picLnWidthPt = 0.75;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "imagedata"))
	{
		if(m_vmlImagedataPushed)
		{
			m_vmlImagedataPushed = false;
			rqst->handled = (_flushTopLevel(rqst->stck, rqst->sect_stck) == UT_OK);
		}
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "fill"))
	{
		if(m_vmlFillPushed)
		{
			m_vmlFillPushed = false;
			rqst->handled = (_flushTopLevel(rqst->stck, rqst->sect_stck) == UT_OK);
		}
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "image"))
	{
		if(m_vmlImagePushed)
		{
			m_vmlImagePushed = false;
			rqst->handled = (_flushTopLevel(rqst->stck, rqst->sect_stck) == UT_OK);
		}
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "posOffset"))
	{
		if (!m_isInlineImage && !m_useSimplePos && !m_charBuf.empty() && rqst->context && !rqst->context->empty())
		{
			const std::string& parent = rqst->context->back();
			const std::string trimmed = abi_trim_ws(m_charBuf);
			if (!trimmed.empty())
			{
				const double valIn = UT_convertDimensionless(trimmed.c_str()) / 914400.0;
				if (contextMatches(parent, NS_WP_KEY, "positionH"))
				{
					m_hOffsetIn = valIn;
					m_hasHOffset = true;
				}
				else if (contextMatches(parent, NS_WP_KEY, "positionV"))
				{
					m_vOffsetIn = valIn;
					m_hasVOffset = true;
				}
			}
		}
		m_charBuf.clear();
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "align"))
	{
		if (!m_useSimplePos && !m_charBuf.empty() && rqst->context && !rqst->context->empty())
		{
			const std::string& parent = rqst->context->back();
			const std::string trimmed = abi_trim_ws(m_charBuf);
			if (!trimmed.empty())
			{
				if (contextMatches(parent, NS_WP_KEY, "positionH"))
					m_hAlign = trimmed;
				else if (contextMatches(parent, NS_WP_KEY, "positionV"))
					m_vAlign = trimmed;
			}
		}
		m_charBuf.clear();
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "ln") && m_inPicLn)
	{
		if (!m_picLnNoFill && !m_picLnColor.empty() && m_activePicElem && !m_isInlineImage && !m_forceInline)
		{
			std::string thick = abi_pt_str(m_picLnWidthPt);
			m_activePicElem->setProperty("top-style", "solid");
			m_activePicElem->setProperty("bot-style", "solid");
			m_activePicElem->setProperty("left-style", "solid");
			m_activePicElem->setProperty("right-style", "solid");
			m_activePicElem->setProperty("top-color", m_picLnColor);
			m_activePicElem->setProperty("bot-color", m_picLnColor);
			m_activePicElem->setProperty("left-color", m_picLnColor);
			m_activePicElem->setProperty("right-color", m_picLnColor);
			m_activePicElem->setProperty("top-thickness", thick);
			m_activePicElem->setProperty("bot-thickness", thick);
			m_activePicElem->setProperty("left-thickness", thick);
			m_activePicElem->setProperty("right-thickness", thick);
		}
		m_inPicLn = false;
		m_picLnNoFill = false;
		m_picLnColor.clear();
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_A_KEY, "blip") ||
			nameMatches(rqst->pName, NS_A_KEY, "xfrm") ||
			nameMatches(rqst->pName, NS_A_KEY, "srcRect") ||
			nameMatches(rqst->pName, NS_A_KEY, "alphaModFix") ||
			nameMatches(rqst->pName, NS_A_KEY, "lum") ||
			nameMatches(rqst->pName, NS_WP_KEY, "extent") ||
			nameMatches(rqst->pName, NS_WP_KEY, "simplePos") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapSquare") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapTight") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapThrough") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapTopAndBottom") ||
			nameMatches(rqst->pName, NS_WP_KEY, "wrapNone") ||
			nameMatches(rqst->pName, NS_WP_KEY, "positionH") ||
			nameMatches(rqst->pName, NS_WP_KEY, "positionV"))
	{
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "anchor"))
	{
		if(rqst->stck && !rqst->stck->empty())
		{
			OXML_SharedElement top = rqst->stck->top();
			if (!m_isInlineImage)
			{
				if (top && !m_hasWrapMode)
					top->setProperty("wrap-mode", m_behindDoc ? "below-text" : "above-text");
				placeAnchoredImage(top);
			}
			else if (m_forceInline && !m_hAlign.empty())
			{
				if (OXML_Element_Image* img = dynamic_cast<OXML_Element_Image*>(top.get()))
					img->setHAlign(m_hAlign);
			}
		}
		m_hFrom.clear();
		m_vFrom.clear();
		m_hAlign.clear();
		m_vAlign.clear();
		m_hasHOffset = false;
		m_hasVOffset = false;
		m_hOffsetIn = 0.0;
		m_vOffsetIn = 0.0;
		m_behindDoc = false;
		m_useSimplePos = false;
		m_hasWrapMode = false;
		m_isInlineImage = false;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_WP_KEY, "inline"))
	{
		m_hFrom.clear();
		m_vFrom.clear();
		m_isInlineImage = false;
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "group"))
	{
		if (!m_vmlGroups.empty())
			m_vmlGroups.pop_back();
		if (m_vmlGroups.empty())
			m_vmlWrapMode.clear();
		rqst->handled = true;
	}
	else if(nameMatches(rqst->pName, NS_V_KEY, "shape") ||
			nameMatches(rqst->pName, NS_V_KEY, "rect") ||
			nameMatches(rqst->pName, NS_V_KEY, "roundrect") ||
			nameMatches(rqst->pName, NS_V_KEY, "oval"))
	{
		m_style = "";
	}
	//TODO: more coming here
}

void OXMLi_ListenerState_Image::charData (OXMLi_CharDataRequest * rqst)
{
	if(!rqst)
	{
		UT_DEBUGMSG(("SERHAT: OpenXML importer invalid NULL request in OXMLi_ListenerState_Image.charData\n"));
		return;
	}
	if(!rqst->stck || rqst->stck->empty())
	{
		rqst->handled = false;
		rqst->valid = false;
		return;
	}

	std::string contextTag = "";
	if(!rqst->context->empty())
	{
		contextTag = rqst->context->back();
	}
	int posOffset = contextMatches(contextTag, NS_WP_KEY, "posOffset");
	int align = contextMatches(contextTag, NS_WP_KEY, "align");
	if(((posOffset && !m_isInlineImage) || align) && rqst->buffer != nullptr && rqst->length > 0)
	{
		m_charBuf.append(rqst->buffer, static_cast<size_t>(rqst->length));
		rqst->handled = true;
	}
}


void OXMLi_ListenerState_Image::placeAnchoredImage(OXML_SharedElement img)
{
	if(!img)
		return;
	if (OXML_Element_Image* imgElem = dynamic_cast<OXML_Element_Image*>(img.get()))
	{
		imgElem->setAnchorLayout(m_hFrom, m_vFrom, m_hAlign, m_vAlign,
								 m_hasHOffset, m_hOffsetIn, m_hasVOffset, m_vOffsetIn);
	}
}

//helper functions
bool OXMLi_ListenerState_Image::addImage(const std::string & rawId, const std::string & storedId)
{
	UT_Error err = UT_OK;
	FG_ConstGraphicPtr pFG;
		
	OXMLi_PackageManager * mgr = OXMLi_PackageManager::getInstance();
	UT_ConstByteBufPtr imageData = mgr ? mgr->parseImageStream(rawId.c_str()) : UT_ConstByteBufPtr();

	if (!imageData)
		return false;

	err = IE_ImpGraphic::loadGraphic(imageData, IEGFT_Unknown, pFG);
	if ((err != UT_OK) || !pFG)
	{
		UT_DEBUGMSG(("FRT:OpenXML importer can't import the picture with id:%s\n", rawId.c_str()));
		return false;
	}

	OXML_Document * doc = OXML_Document::getInstance();
	if(!doc)
		return false;

	OXML_Image* img = new OXML_Image();
	img->setId(storedId.c_str());
	img->setGraphic(std::move(pFG));

	OXML_SharedImage shrImg(img);

	return doc->addImage(shrImg) == UT_OK;
}
