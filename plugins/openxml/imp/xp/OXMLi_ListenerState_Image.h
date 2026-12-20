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

#ifndef _OXMLI_LISTENERSTATE_IMAGE_H_
#define _OXMLI_LISTENERSTATE_IMAGE_H_

// Internal includes
#include <OXMLi_ListenerState.h>
#include <OXMLi_Types.h>
#include <OXML_Types.h>
#include <OXML_Element_Image.h>

#include <string>
#include <vector>

/* \class OXMLi_ListenerState_Image
 * \brief This ListenerState parses the Images.
*/
class OXMLi_ListenerState_Image : public OXMLi_ListenerState
{
public:
	explicit OXMLi_ListenerState_Image(bool forceInline = false);
	virtual void startElement (OXMLi_StartElementRequest * rqst) override;
	virtual void endElement (OXMLi_EndElementRequest * rqst) override;
	virtual void charData (OXMLi_CharDataRequest * rqst) override;

	struct VmlGroup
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
		VmlGroup()
			: widthIn(0.0), heightIn(0.0), coordW(1000.0), coordH(1000.0),
			  marginLeftIn(0.0), marginTopIn(0.0),
			  hasWidth(false), hasHeight(false),
			  hasMarginLeft(false), hasMarginTop(false)
		{
		}
	};

private:
	bool addImage(const std::string & rawId, const std::string & storedId);
	void placeAnchoredImage(OXML_SharedElement img);
	std::string m_style;
	std::string m_hFrom;
	std::string m_vFrom;
	std::string m_hAlign;
	std::string m_vAlign;
	std::string m_charBuf;
	std::string m_pendingExtW;
	std::string m_pendingExtH;
	std::string m_picLnColor;
	OXML_SharedElement m_activePicElem;
	double m_hOffsetIn;
	double m_vOffsetIn;
	double m_picLnWidthPt;
	bool m_inPicLn;
	bool m_picLnNoFill;
	bool m_hasHOffset;
	bool m_hasVOffset;
	bool m_hasWpExtentW;
	bool m_hasWpExtentH;
	bool m_behindDoc;
	bool m_useSimplePos;
	bool m_hasWrapMode;
	bool m_isInlineImage;
	bool m_forceInline;
	bool m_vmlImagedataPushed;
	bool m_vmlFillPushed;
	bool m_vmlImagePushed;
	std::string m_vmlWrapMode;
	std::vector<VmlGroup> m_vmlGroups;
};

#endif //_OXMLI_LISTENERSTATE_IMAGE_H_

