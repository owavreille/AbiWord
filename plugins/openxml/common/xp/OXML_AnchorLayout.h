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

#ifndef _OXML_ANCHORLAYOUT_H_
#define _OXML_ANCHORLAYOUT_H_

#include "OXML_Element.h"

#include <string>

class OXML_Document;

void OXML_resolveAnchorGeometry(OXML_Element * elem, OXML_Document * doc,
								const std::string & hFrom, const std::string & vFrom,
								const std::string & hAlign, const std::string & vAlign,
								bool hasHOffset, double hOffsetIn,
								bool hasVOffset, double vOffsetIn);

// Layout uses bounding-space for wrapSquare clearances. Older imports stored
// those distances as xpad/ypad, so copy them across when bounding-space is unset.
void OXML_applyWrapDistance(OXML_Element * elem);

#endif
