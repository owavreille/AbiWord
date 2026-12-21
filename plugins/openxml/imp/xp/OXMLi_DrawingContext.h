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

#ifndef _OXMLI_DRAWINGCONTEXT_H_
#define _OXMLI_DRAWINGCONTEXT_H_

#include <string>

// Current wp:drawing anchor, shared by the image and text box listeners.
// ECMA-376 places a wpg child from the group anchor plus the child transform.
struct OXMLi_DrawingContext
{
	bool active;
	bool inlineDrawing;
	bool behindDoc;
	bool hasWrap;
	bool inGroup;
	bool inGroupProps;
	bool inShapeProps;
	bool shapeNoFill;
	bool shapeNoLine;
	bool hasShapeBox;
	std::string wrapMode;
	std::string hFrom;
	std::string vFrom;
	std::string hAlign;
	std::string vAlign;
	bool hasHOffset;
	bool hasVOffset;
	double hOffsetIn;
	double vOffsetIn;
	double extentWIn;
	double extentHIn;
	double distLIn;
	double distRIn;
	double distTIn;
	double distBIn;
	bool hasInset;
	double insetLIn;
	double insetRIn;
	double insetTIn;
	double insetBIn;
	double grpOffX;
	double grpOffY;
	double grpExtX;
	double grpExtY;
	double grpChOffX;
	double grpChOffY;
	double grpChExtX;
	double grpChExtY;
	double shapeOffX;
	double shapeOffY;
	double shapeExtX;
	double shapeExtY;

	OXMLi_DrawingContext()
	{
		reset();
	}

	void reset()
	{
		active = false;
		inlineDrawing = false;
		behindDoc = false;
		hasWrap = false;
		inGroup = false;
		inGroupProps = false;
		inShapeProps = false;
		shapeNoFill = false;
		shapeNoLine = false;
		hasShapeBox = false;
		wrapMode.clear();
		hFrom.clear();
		vFrom.clear();
		hAlign.clear();
		vAlign.clear();
		hasHOffset = false;
		hasVOffset = false;
		hOffsetIn = 0.0;
		vOffsetIn = 0.0;
		extentWIn = 0.0;
		extentHIn = 0.0;
		distLIn = 0.0;
		distRIn = 0.0;
		distTIn = 0.0;
		distBIn = 0.0;
		hasInset = false;
		insetLIn = 0.0;
		insetRIn = 0.0;
		insetTIn = 0.0;
		insetBIn = 0.0;
		grpOffX = grpOffY = 0.0;
		grpExtX = grpExtY = 0.0;
		grpChOffX = grpChOffY = 0.0;
		grpChExtX = grpChExtY = 0.0;
		shapeOffX = shapeOffY = 0.0;
		shapeExtX = shapeExtY = 0.0;
	}

	void childOffsetInches(double & xIn, double & yIn) const
	{
		xIn = 0.0;
		yIn = 0.0;
		if (!inGroup || !hasShapeBox)
			return;
		const double scaleX = (grpChExtX > 0.0 && grpExtX > 0.0) ? (grpExtX / grpChExtX) : 1.0;
		const double scaleY = (grpChExtY > 0.0 && grpExtY > 0.0) ? (grpExtY / grpChExtY) : 1.0;
		xIn = (grpOffX + (shapeOffX - grpChOffX) * scaleX) / 914400.0;
		yIn = (grpOffY + (shapeOffY - grpChOffY) * scaleY) / 914400.0;
	}

	void childSizeInches(double & wIn, double & hIn) const
	{
		wIn = extentWIn;
		hIn = extentHIn;
		if (!hasShapeBox)
			return;
		const double scaleX = (inGroup && grpChExtX > 0.0 && grpExtX > 0.0) ? (grpExtX / grpChExtX) : 1.0;
		const double scaleY = (inGroup && grpChExtY > 0.0 && grpExtY > 0.0) ? (grpExtY / grpChExtY) : 1.0;
		if (shapeExtX > 0.0)
			wIn = (shapeExtX * scaleX) / 914400.0;
		if (shapeExtY > 0.0)
			hIn = (shapeExtY * scaleY) / 914400.0;
	}
};

OXMLi_DrawingContext & OXMLi_drawingContext();

#endif
