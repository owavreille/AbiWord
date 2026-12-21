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

#include "OXML_AnchorLayout.h"
#include "OXML_Document.h"

#include "ut_units.h"

#include <algorithm>
#include <glib.h>

static double abi_dim_to_inches(const std::string & dim, double fallback)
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

void OXML_resolveAnchorGeometry(OXML_Element * elem, OXML_Document * doc,
								const std::string & hFrom, const std::string & vFrom,
								const std::string & hAlign, const std::string & vAlign,
								bool hasHOffset, double hOffsetIn,
								bool hasVOffset, double vOffsetIn)
{
	if (!elem)
		return;

	const double pageW = doc ? abi_dim_to_inches(doc->getPageWidth(), 8.5) : 8.5;
	const double pageH = doc ? abi_dim_to_inches(doc->getPageHeight(), 11.0) : 11.0;
	const double marginL = doc ? abi_dim_to_inches(doc->getPageMarginLeft(), 1.0) : 1.0;
	const double marginR = doc ? abi_dim_to_inches(doc->getPageMarginRight(), 1.0) : 1.0;
	const double marginT = doc ? abi_dim_to_inches(doc->getPageMarginTop(), 1.0) : 1.0;
	const double marginB = doc ? abi_dim_to_inches(doc->getPageMarginBottom(), 1.0) : 1.0;
	const double colW = std::max(0.5, pageW - marginL - marginR);
	const double colH = std::max(0.5, pageH - marginT - marginB);

	const gchar * szW = nullptr;
	const gchar * szH = nullptr;
	elem->getProperty("frame-width", szW);
	elem->getProperty("frame-height", szH);
	const double imgW = (szW && *szW) ? UT_convertToInches(szW) : 1.0;
	const double imgH = (szH && *szH) ? UT_convertToInches(szH) : 1.0;

	double refX = marginL;
	double refW = colW;
	if (hFrom == "page")
	{
		refX = 0.0;
		refW = pageW;
	}
	else if (hFrom == "leftMargin")
	{
		refX = 0.0;
		refW = marginL;
	}
	else if (hFrom == "rightMargin")
	{
		refX = pageW - marginR;
		refW = marginR;
	}

	double pageX = refX;
	if (!hAlign.empty())
	{
		if (hAlign == "center")
			pageX = refX + std::max(0.0, (refW - imgW) * 0.5);
		else if (hAlign == "right" || hAlign == "outside")
			pageX = refX + std::max(0.0, refW - imgW);
		else
			pageX = refX;
	}
	else if (hasHOffset)
	{
		pageX = refX + hOffsetIn;
	}

	const bool vIsPage = (vFrom == "page" || vFrom == "topMargin" || vFrom == "bottomMargin");
	const bool vIsColumn = (vFrom == "margin" || vFrom == "insideMargin" || vFrom == "outsideMargin");

	if (vIsPage)
	{
		double refY = 0.0;
		double refH = pageH;
		if (vFrom == "topMargin")
		{
			refY = 0.0;
			refH = marginT;
		}
		else if (vFrom == "bottomMargin")
		{
			refY = pageH - marginB;
			refH = marginB;
		}
		double pageY = refY;
		if (!vAlign.empty())
		{
			if (vAlign == "center")
				pageY = refY + std::max(0.0, (refH - imgH) * 0.5);
			else if (vAlign == "bottom" || vAlign == "outside")
				pageY = refY + std::max(0.0, refH - imgH);
			else
				pageY = refY;
		}
		else if (hasVOffset)
		{
			pageY = refY + vOffsetIn;
		}

		elem->setProperty("position-to", "page-above-text");
		elem->setProperty("frame-page-xpos", abi_format_inches(pageX));
		elem->setProperty("frame-page-ypos", abi_format_inches(pageY));
	}
	else if (vIsColumn)
	{
		double colY = 0.0;
		if (!vAlign.empty())
		{
			if (vAlign == "center")
				colY = std::max(0.0, (colH - imgH) * 0.5);
			else if (vAlign == "bottom" || vAlign == "outside")
				colY = std::max(0.0, colH - imgH);
			else
				colY = 0.0;
		}
		else if (hasVOffset)
		{
			colY = vOffsetIn;
		}

		elem->setProperty("position-to", "column-above-text");
		elem->setProperty("frame-col-xpos", abi_format_inches(pageX - marginL));
		elem->setProperty("frame-col-ypos", abi_format_inches(colY));
	}
	else
	{
		// ECMA-376 ST_RelFromV: line is the anchor line, paragraph is the anchor paragraph.
		// AbiWord places both with block-above-text, matching a paragraph-relative frame.
		const double relX = pageX - marginL;
		const double relY = hasVOffset ? vOffsetIn : 0.0;
		elem->setProperty("position-to", "block-above-text");
		elem->setProperty("xpos", abi_format_inches(relX));
		elem->setProperty("ypos", abi_format_inches(relY));
		elem->setProperty("frame-col-xpos", abi_format_inches(relX));
	}
}

void OXML_applyWrapDistance(OXML_Element * elem)
{
	if (!elem)
		return;

	const gchar * existing = nullptr;
	if (elem->getProperty("bounding-space", existing) == UT_OK && existing && *existing)
		return;

	double pad = -1.0;
	const gchar * xpad = nullptr;
	const gchar * ypad = nullptr;
	if (elem->getProperty("xpad", xpad) == UT_OK && xpad && *xpad)
		pad = std::max(pad, UT_convertToInches(xpad));
	if (elem->getProperty("ypad", ypad) == UT_OK && ypad && *ypad)
		pad = std::max(pad, UT_convertToInches(ypad));
	if (pad < 0.0)
		return;

	elem->setProperty("bounding-space", abi_format_inches(pad));
}
