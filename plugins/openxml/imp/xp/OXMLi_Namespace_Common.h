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

#ifndef _OXMLI_NAMESPACE_COMMON_H_
#define _OXMLI_NAMESPACE_COMMON_H_

// Internal includes
#include "OXML_Types.h"

//abiword includes
#include "ut_hash.h"

#include <functional>
#include <map>
#include <string>
#include <vector>


//defines
#define NS_R_URI "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
#define NS_V_URI "urn:schemas-microsoft-com:vml"
#define NS_WX_URI "http://schemas.microsoft.com/office/word/2003/auxHint"
#define NS_WP_URI "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"
#define NS_A_URI "http://schemas.openxmlformats.org/drawingml/2006/main"
#define NS_W_URI "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
#define NS_VE_URI "http://schemas.openxmlformats.org/markup-compatibility/2006"
#define NS_O_URI "urn:schemas-microsoft-com:office:office"
#define NS_M_URI "http://schemas.openxmlformats.org/officeDocument/2006/math"
#define NS_W10_URI "urn:schemas-microsoft-com:office:word"
#define NS_WNE_URI "http://schemas.microsoft.com/office/word/2006/wordml"
#define NS_PIC_URI "http://schemas.openxmlformats.org/drawingml/2006/picture"
#define NS_XML_URI "NO_URI_FOR_XML_NAMESPACE"
#define NS_W14_URI "http://schemas.microsoft.com/office/word/2010/wordml"
#define NS_W15_URI "http://schemas.microsoft.com/office/word/2012/wordml"
#define NS_WPS_URI "http://schemas.microsoft.com/office/word/2010/wordprocessingShape"
#define NS_WPG_URI "http://schemas.microsoft.com/office/word/2010/wordprocessingGroup"
//more to come here

#define NS_R_KEY "R"
#define NS_V_KEY "V"
#define NS_WX_KEY "WX"
#define NS_WP_KEY "WP"
#define NS_A_KEY "A"
#define NS_W_KEY "W"
#define NS_VE_KEY "VE"
#define NS_O_KEY "O"
#define NS_M_KEY "M"
#define NS_W10_KEY "W10"
#define NS_WNE_KEY "WNE"
#define NS_PIC_KEY "PIC"
#define NS_XML_KEY "xml"
#define NS_W14_KEY "W14"
#define NS_W15_KEY "W15"
#define NS_WPS_KEY "WPS"
#define NS_WPG_KEY "WPG"
//more to come here


class OXMLi_Namespace_Common
{
public:
	OXMLi_Namespace_Common();
	virtual ~OXMLi_Namespace_Common();
	void reset(); //should be called when we start parsing a new xml file
	void addNamespace(const char* ns, char* uri);
	bool isPrefixSupported(const std::string& prefix) const;
	std::string processName(const char* name);
	std::map<std::string, std::string>* processAttributes(const char* tag, const char** attributes);
	void pushScope();
	void popScope();


private:
	struct Scope
	{
		std::map<std::string, std::string, std::less<>> nsToURI;
		std::map<std::string, std::string, std::less<>> nsToKey;
	};
	std::map<std::string, std::string, std::less<>> m_nsToURI;
	std::map<std::string, std::string, std::less<>> m_uriToKey;
	std::map<std::string, std::string, std::less<>> m_nsToKey;
	std::map<std::string, std::string> m_attsMap;
	std::vector<Scope> m_scopeStack;

};

#endif //_OXMLI_NAMESPACE_COMMON_H_

