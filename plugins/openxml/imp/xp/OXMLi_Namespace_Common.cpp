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

// Class definition include
#include <OXMLi_Namespace_Common.h>

// Internal includes
#include <OXMLi_Types.h>

#include <cstring>
#include <string_view>

OXMLi_Namespace_Common::OXMLi_Namespace_Common()
{
	reset();
}

OXMLi_Namespace_Common::~OXMLi_Namespace_Common()
{

}

void OXMLi_Namespace_Common::reset()
{
	m_nsToURI.clear();
	m_uriToKey.clear();
	m_nsToKey.clear();
	m_attsMap.clear();
	m_scopeStack.clear();

	static constexpr struct {
		const char* key;
		const char* uri;
	} kBuiltins[] = {
		{ NS_R_KEY, NS_R_URI },
		{ NS_V_KEY, NS_V_URI },
		{ NS_WX_KEY, NS_WX_URI },
		{ NS_WP_KEY, NS_WP_URI },
		{ NS_A_KEY, NS_A_URI },
		{ NS_W_KEY, NS_W_URI },
		{ NS_VE_KEY, NS_VE_URI },
		{ NS_O_KEY, NS_O_URI },
		{ NS_M_KEY, NS_M_URI },
		{ NS_W10_KEY, NS_W10_URI },
		{ NS_WNE_KEY, NS_WNE_URI },
		{ NS_PIC_KEY, NS_PIC_URI },
		{ NS_XML_KEY, NS_XML_URI },
		{ NS_W14_KEY, NS_W14_URI },
		{ NS_W15_KEY, NS_W15_URI },
		{ NS_WPS_KEY, NS_WPS_URI },
		{ NS_WPG_KEY, NS_WPG_URI },
	};

	// ISO/IEC 29500 Strict uses purl.oclc.org URIs for the same vocabularies.
	static constexpr struct {
		const char* key;
		const char* uri;
	} kStrictAliases[] = {
		{ NS_R_KEY, "http://purl.oclc.org/ooxml/officeDocument/relationships" },
		{ NS_WP_KEY, "http://purl.oclc.org/ooxml/drawingml/wordprocessingDrawing" },
		{ NS_A_KEY, "http://purl.oclc.org/ooxml/drawingml/main" },
		{ NS_W_KEY, "http://purl.oclc.org/ooxml/wordprocessingml/main" },
		{ NS_M_KEY, "http://purl.oclc.org/ooxml/officeDocument/math" },
		{ NS_PIC_KEY, "http://purl.oclc.org/ooxml/drawingml/picture" },
	};

	for (const auto& entry : kBuiltins)
	{
		m_nsToURI.emplace(entry.key, entry.uri);
		m_uriToKey.emplace(entry.uri, entry.key);
		m_nsToKey.emplace(entry.key, entry.key);
	}
	for (const auto& entry : kStrictAliases)
		m_uriToKey.emplace(entry.uri, entry.key);
}

void OXMLi_Namespace_Common::addNamespace(const char* ns, char* uri)
{
	if(!ns || !uri)
	{
		UT_DEBUGMSG(("FRT:OpenMXL importer invalid namespace or uri\n"));
		return;
	}

	auto res = m_nsToURI.emplace(ns, uri);
	if (res.second)
	{
		auto keyIt = m_uriToKey.find(std::string_view(uri));
		if (keyIt != m_uriToKey.end())
		{
			m_nsToKey.emplace(res.first->first, keyIt->second);
		}
	}
}

bool OXMLi_Namespace_Common::isPrefixSupported(const std::string& prefix) const
{
	if (prefix.empty())
		return false;
	auto it = m_nsToKey.find(prefix);
	if (it == m_nsToKey.end())
		return false;
	// ECMA-376 Part 3: a Choice is used when every Requires prefix is understood.
	// wps and wpg are mapped, and their pictures, groups and text boxes are imported.
	return true;
}

std::string OXMLi_Namespace_Common::processName(const char* name)
{
	const char* colon = strchr(name, ':');
	if (colon && colon[1] != '\0')
	{
		std::string_view ns(name, static_cast<size_t>(colon - name));
		auto iter = m_nsToKey.find(ns);
		if (iter != m_nsToKey.end())
		{
			const char* tag = colon + 1;
			const size_t tagLen = strlen(tag);
			std::string pName;
			pName.reserve(iter->second.size() + 1 + tagLen);
			pName.append(iter->second);
			pName.push_back(':');
			pName.append(tag, tagLen);
			return pName;
		}
		UT_DEBUGMSG(("FRT:OpenXML importer unhandled namespace:%.*s\n", static_cast<int>(ns.size()), ns.data()));
	}
	else if (name && *name)
	{
		auto iter = m_nsToKey.find(std::string_view());
		if (iter == m_nsToKey.end())
			iter = m_nsToKey.find("");
		if (iter != m_nsToKey.end())
		{
			std::string pName;
			pName.reserve(iter->second.size() + 1 + strlen(name));
			pName.append(iter->second);
			pName.push_back(':');
			pName.append(name);
			return pName;
		}
	}
	return std::string(name);
}

std::map<std::string, std::string>* OXMLi_Namespace_Common::processAttributes(const char* tag, const char** atts)
{
	m_attsMap.clear();
	if (!atts || !*atts)
		return &m_attsMap;

	bool tagNsResolved = false;
	std::string_view tagNs;

	for (const char ** pp = atts; *pp; pp += 2)
	{
		const char* rawName = pp[0];
		const char* colon = strchr(rawName, ':');
		std::string_view ns;
		std::string_view attrName;

		if (!strcmp(rawName, "xmlns"))
		{
			auto keyIt = m_uriToKey.find(std::string_view(pp[1]));
			if (keyIt != m_uriToKey.end())
			{
				m_nsToURI[""] = pp[1];
				m_nsToKey[""] = keyIt->second;
			}
			continue;
		}

		if (!colon || colon[1] == '\0')
		{
			//attribute doesn't have a namespace prefix
			//try to use tag's namespace
			if (!tagNsResolved)
			{
				tagNsResolved = true;
				const char* tagColon = tag ? strchr(tag, ':') : nullptr;
				if (tagColon && tagColon[1] != '\0')
					tagNs = std::string_view(tag, static_cast<size_t>(tagColon - tag));
			}
			if (tagNs.empty())
			{
				auto def = m_nsToKey.find("");
				if (def != m_nsToKey.end())
					tagNs = std::string_view();
				else
				{
					UT_DEBUGMSG(("FRT:OpenXML importer unhandled attribute:%s\n", rawName));
					continue;
				}
			}
			ns = tagNs;
			attrName = rawName;
		}
		else
		{
			//attribute has a namespace prefix, let's extract it
			ns = std::string_view(rawName, static_cast<size_t>(colon - rawName));
			attrName = colon + 1;
		}

		if (ns == "xmlns")
		{
			auto res = m_nsToURI.emplace(std::string(attrName), pp[1]);
			if (res.second)
			{
				auto keyIt = m_uriToKey.find(std::string_view(pp[1]));
				if (keyIt != m_uriToKey.end())
				{
					m_nsToKey.emplace(res.first->first, keyIt->second);
				}
			}
		}
		else
		{
			auto iter = ns.empty() ? m_nsToKey.find("") : m_nsToKey.find(ns);
			if (iter == m_nsToKey.end())
			{
				UT_DEBUGMSG(("FRT:OpenXML importer unhandled namespace:%.*s\n", static_cast<int>(ns.size()), ns.data()));
				continue;
			}

			std::string pName;
			pName.reserve(iter->second.size() + 1 + attrName.size());
			pName.append(iter->second);
			pName.push_back(':');
			pName.append(attrName.data(), attrName.size());
			m_attsMap.emplace(std::move(pName), pp[1]);
		}
	}

	return &m_attsMap;
}

void OXMLi_Namespace_Common::pushScope()
{
	Scope scope;
	scope.nsToURI = m_nsToURI;
	scope.nsToKey = m_nsToKey;
	m_scopeStack.push_back(scope);
}

void OXMLi_Namespace_Common::popScope()
{
	if (m_scopeStack.empty())
		return;
	m_nsToURI = m_scopeStack.back().nsToURI;
	m_nsToKey = m_scopeStack.back().nsToKey;
	m_scopeStack.pop_back();
}
