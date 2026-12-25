/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 * 
 * Copyright (C) 2007 Philippe Milot <PhilMilot@gmail.com>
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
#include "OXMLi_PackageManager.h"

// Internal includes
#include "OXML_Types.h"
#include "OXML_Document.h"
#include "OXMLi_StreamListener.h"
#include "OXMLi_ListenerState.h"
#include "OXML_Section.h"

// AbiWord includes
#include "ut_types.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_xml.h"
#include "ut_go_file.h"
#include "ut_bytebuf.h"

#include <vector>
#include <string>
#include <glib/gstdio.h>
#ifndef G_OS_WIN32
#include <cstdlib>
#endif

OXMLi_PackageManager* OXMLi_PackageManager::s_pInst = nullptr;

OXMLi_PackageManager* OXMLi_PackageManager::getNewInstance()
{
	OXMLi_PackageManager::destroyInstance();
	return OXMLi_PackageManager::getInstance();
}

OXMLi_PackageManager* OXMLi_PackageManager::getInstance()
{
	if (s_pInst == nullptr) {
		try {
			s_pInst = new OXMLi_PackageManager();
		} catch(...) {
			UT_DEBUGMSG(("Could not allocate memory!\n"));
			return nullptr;
		}
	}
	return s_pInst;
}

void OXMLi_PackageManager::destroyInstance()
{
	DELETEP(s_pInst);
}

namespace {
constexpr gsf_off_t kOxmlMaxStreamBytes = 256 * 1024 * 1024;
constexpr guint64 kOxmlMaxTotalDecompressedBytes = 512ULL * 1024 * 1024;
constexpr size_t kOxmlMaxPartsRead = 4096;
} // namespace

OXMLi_PackageManager::OXMLi_PackageManager() :
	m_pPkg(nullptr),
	m_pDocPart(nullptr),
	m_pActivePart(nullptr),
	m_totalDecompressedBytes(0),
	m_totalPartsRead(0)
{
}

bool OXMLi_PackageManager::_accountDecompressedBytes(gsf_off_t streamSize)
{
	if (streamSize < 0 || streamSize > kOxmlMaxStreamBytes)
		return false;
	if (m_totalPartsRead >= kOxmlMaxPartsRead)
		return false;
	const guint64 bytes = static_cast<guint64>(streamSize);
	if (bytes > kOxmlMaxTotalDecompressedBytes - m_totalDecompressedBytes)
		return false;
	m_totalDecompressedBytes += bytes;
	++m_totalPartsRead;
	return true;
}

OXMLi_PackageManager::~OXMLi_PackageManager()
{
	if (m_pPkg) {
		g_object_unref (G_OBJECT(m_pPkg));
	}
	if (m_pDocPart) {
		g_object_unref (G_OBJECT(m_pDocPart));
	}
	m_pActivePart = nullptr;
	m_parsedParts.clear();
}

void OXMLi_PackageManager::setContainer(GsfInfile * pPkg)
{
	if (m_pPkg) {
		g_object_unref (G_OBJECT(m_pPkg));
	}
	if (m_pDocPart) {
		g_object_unref (G_OBJECT(m_pDocPart));
		m_pDocPart = nullptr;
	}
	m_totalDecompressedBytes = 0;
	m_totalPartsRead = 0;
	m_pActivePart = nullptr;
	m_pPkg = pPkg;
}

void OXMLi_PackageManager::setSourceName(const char * name)
{
	m_sourceName = name ? name : "";
}

UT_Error OXMLi_PackageManager::parseDocumentStream()
{
	OXMLi_StreamListener listener; 
	listener.setupStates(DOCUMENT_PART);
	return _parseStream( _getDocumentStream(), &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentHdrFtr( const char * id )
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(HEADER_PART, id); //Doesn't matter whether it's header or footer
	return parseChildById(doc, id, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentStyles()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(STYLES_PART);
	return parseChildByType(doc, STYLES_PART, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentTheme()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(THEME_PART);
	UT_Error err = parseChildByType(doc, THEME_PART, &listener); 
	//themes are optional in .docx files
	if(err != UT_OK){
		UT_DEBUGMSG(("FRT: OpenXML Theme Part is not found\n"));
	}
	return UT_OK;
}

UT_Error OXMLi_PackageManager::parseDocumentSettings()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(DOCSETTINGS_PART);
	return parseChildByType(doc, DOCSETTINGS_PART, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentNumbering()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(NUMBERING_PART);
	return parseChildByType(doc, NUMBERING_PART, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentFootnotes()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(FOOTNOTES_PART);
	return parseChildByType(doc, FOOTNOTES_PART, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentEndnotes()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(ENDNOTES_PART);
	return parseChildByType(doc, ENDNOTES_PART, &listener); 
}

UT_Error OXMLi_PackageManager::parseDocumentComments()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(COMMENTS_PART);
	return parseChildByType(doc, COMMENTS_PART, &listener);
}

UT_Error OXMLi_PackageManager::parseDocumentCommentsExtended()
{
	GsfInput * doc = _getDocumentStream();
	UT_return_val_if_fail(doc != nullptr, UT_ERROR);
	OXMLi_StreamListener listener;
	listener.setupStates(COMMENTSEX_PART);
	return parseChildByType(doc, COMMENTSEX_PART, &listener);
}

GsfInput* OXMLi_PackageManager::getChildById( GsfInput * parent, const char * id )
{
	return gsf_open_pkg_open_rel_by_id(parent, id, nullptr);
}

GsfInput* OXMLi_PackageManager::getChildByType( GsfInput * parent, OXML_PartType type )
{
	const char * fulltype = _getFullType(type);
	UT_return_val_if_fail(fulltype != nullptr, nullptr);
	GsfInput * child = gsf_open_pkg_open_rel_by_type(parent, fulltype, nullptr);
	if (!child)
	{
		const char * strictType = _getStrictType(type);
		if (strictType)
			child = gsf_open_pkg_open_rel_by_type(parent, strictType, nullptr);
	}
	return child;
}

UT_Error OXMLi_PackageManager::parseChildById( GsfInput * parent, const char * id, OXMLi_StreamListener * pListener)
{
	GsfInput * pInput = getChildById(parent, id);
	UT_return_val_if_fail(pInput != nullptr, UT_ERROR);
	auto error = _parseStream( pInput, pListener);
	g_object_unref(pInput);
	return error;
}

UT_Error OXMLi_PackageManager::parseChildByType( GsfInput * parent, OXML_PartType type, OXMLi_StreamListener * pListener)
{
	GsfInput * pInput = getChildByType(parent, type);
	if(!pInput)
		return UT_ERROR;

	auto error =  _parseStream( pInput, pListener);
	g_object_unref(pInput);
	return error;
}

const char * OXMLi_PackageManager::_getFullType( OXML_PartType type )
{	//There's probably a better way to do this...
	const char * ret;
	switch (type)
	{
	case ALTERNATEFORMAT_PART:
		ret = ALTERNATEFORMAT_REL_TYPE;
		break;
	case COMMENTS_PART:
		ret = COMMENTS_REL_TYPE;
		break;
	case COMMENTSEX_PART:
		ret = COMMENTSEX_REL_TYPE;
		break;
	case DOCSETTINGS_PART:
		ret = DOCSETTINGS_REL_TYPE;
		break;
	case DOCUMENT_PART:
		ret = DOCUMENT_REL_TYPE;
		break;
	case ENDNOTES_PART:
		ret = ENDNOTES_REL_TYPE;
		break;
	case FONTTABLE_PART:
		ret = FONTTABLE_REL_TYPE;
		break;
	case FOOTER_PART:
		ret = FOOTER_REL_TYPE;
		break;
	case FOOTNOTES_PART:
		ret = FOOTNOTES_REL_TYPE;
		break;
	case GLOSSARY_PART:
		ret = GLOSSARY_REL_TYPE;
		break;
	case HEADER_PART:
		ret = HEADER_REL_TYPE;
		break;
	case NUMBERING_PART:
		ret = NUMBERING_REL_TYPE;
		break;
	case STYLES_PART:
		ret = STYLES_REL_TYPE;
		break;
	case WEBSETTINGS_PART:
		ret = WEBSETTINGS_REL_TYPE;
		break;
	case IMAGE_PART:
		ret = IMAGE_REL_TYPE;
		break;
	case THEME_PART:
		ret = THEME_REL_TYPE;
		break;
	default:
		ret = nullptr;
	}
	return ret;
}

const char * OXMLi_PackageManager::_getStrictType( OXML_PartType type )
{
	switch (type)
	{
	case ALTERNATEFORMAT_PART: return ALTERNATEFORMAT_REL_TYPE_STRICT;
	case COMMENTS_PART: return COMMENTS_REL_TYPE_STRICT;
	case DOCSETTINGS_PART: return DOCSETTINGS_REL_TYPE_STRICT;
	case DOCUMENT_PART: return DOCUMENT_REL_TYPE_STRICT;
	case ENDNOTES_PART: return ENDNOTES_REL_TYPE_STRICT;
	case FONTTABLE_PART: return FONTTABLE_REL_TYPE_STRICT;
	case FOOTER_PART: return FOOTER_REL_TYPE_STRICT;
	case FOOTNOTES_PART: return FOOTNOTES_REL_TYPE_STRICT;
	case GLOSSARY_PART: return GLOSSARY_REL_TYPE_STRICT;
	case HEADER_PART: return HEADER_REL_TYPE_STRICT;
	case NUMBERING_PART: return NUMBERING_REL_TYPE_STRICT;
	case STYLES_PART: return STYLES_REL_TYPE_STRICT;
	case WEBSETTINGS_PART: return WEBSETTINGS_REL_TYPE_STRICT;
	case IMAGE_PART: return IMAGE_REL_TYPE_STRICT;
	case THEME_PART: return THEME_REL_TYPE_STRICT;
	default: return nullptr;
	}
}

GsfInput * OXMLi_PackageManager::_getDocumentStream()
{
	UT_return_val_if_fail(m_pPkg != nullptr, nullptr);

	if (m_pDocPart == nullptr)
		m_pDocPart = getChildByType ( GSF_INPUT (m_pPkg), DOCUMENT_PART );
	if (m_pDocPart == nullptr)
		m_pDocPart = _openPackagePath("word/document.xml");
	return m_pDocPart;
}

UT_Error OXMLi_PackageManager::_parseStream( GsfInput * stream, OXMLi_StreamListener * pListener)
{
	UT_return_val_if_fail(stream != nullptr && pListener != nullptr , UT_ERROR);

	//First, we check if this stream has already been parsed before
	const char* sname = gsf_input_name(stream);
	std::string part_name(sname ? sname : ""); //TODO: determine if part names are truly unique
	std::map<std::string, bool>::iterator it;
	it = m_parsedParts.find(part_name);
	if (!part_name.empty() && it != m_parsedParts.end() && it->second) {
		//this stream has already been parsed successfully
		return UT_OK;
	}

	struct ActivePartScope {
		GsfInput*& ref;
		GsfInput* prev;
		ActivePartScope(GsfInput*& r, GsfInput* next) : ref(r), prev(r) { ref = next; }
		~ActivePartScope() { ref = prev; }
	} activeScope(m_pActivePart, stream);

	UT_Error ret = UT_OK;
	guint8 const *data = nullptr;
	const char * cdata = nullptr;
	size_t len = 0;

	UT_XML reader;
	reader.setListener(pListener);

	if (!_accountDecompressedBytes(gsf_input_size(stream)))
		return UT_ERROR;
	if (gsf_input_size (stream) > 0) {
		len = gsf_input_remaining (stream);
		if (len > 0) {
			data = gsf_input_read (stream, len, nullptr);
			if (nullptr == data) {
				// The caller owns stream. parseDocumentStream stores it in
				// m_pDocPart, and parseChildById releases it after this return.
				return UT_ERROR;
			}
			cdata = (const char *)data;
			ret = reader.parse (cdata, len);
		}
	}

	//There are two error codes to check here.  
	if (ret == UT_OK && pListener->getStatus() == UT_OK && !part_name.empty())
		m_parsedParts[part_name] = true;

	//We prioritize the one from UT_XML when returning.
	return ret == UT_OK ? pListener->getStatus() : ret;
}

std::string OXMLi_PackageManager::getActivePartName() const
{
	if (!m_pActivePart)
		return std::string();
	const char * name = gsf_input_name(m_pActivePart);
	return name ? std::string(name) : std::string();
}

static int abi_hex_val(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

static std::string abi_percent_decode(const std::string & s)
{
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] == '%' && i + 2 < s.size())
		{
			int hi = abi_hex_val(s[i + 1]);
			int lo = abi_hex_val(s[i + 2]);
			if (hi >= 0 && lo >= 0)
			{
				out.push_back(static_cast<char>((hi << 4) | lo));
				i += 2;
				continue;
			}
		}
		out.push_back(s[i]);
	}
	return out;
}

GsfInput * OXMLi_PackageManager::_openPackagePath(const std::string & path) const
{
	if (!m_pPkg || path.empty())
		return nullptr;

	// Normalize separators and collapse '.' / '..' segments.
	std::vector<std::string> segments;
	size_t pos = 0;
	while (pos < path.size())
	{
		size_t sep = path.find_first_of("/\\", pos);
		std::string seg = (sep == std::string::npos) ? path.substr(pos) : path.substr(pos, sep - pos);
		pos = (sep == std::string::npos) ? path.size() : sep + 1;
		if (seg.empty() || seg == ".")
			continue;
		if (seg == "..")
		{
			if (!segments.empty())
				segments.pop_back();
			continue;
		}
		segments.push_back(seg);
	}
	if (segments.empty())
		return nullptr;

	GsfInfile * dir = m_pPkg;
	std::vector<GsfInput *> opened;
	GsfInput * result = nullptr;
	for (size_t i = 0; i < segments.size(); ++i)
	{
		GsfInput * child = gsf_infile_child_by_name(dir, segments[i].c_str());
		if (!child && segments[i].find('%') != std::string::npos)
		{
			std::string decoded = abi_percent_decode(segments[i]);
			if (decoded != segments[i])
				child = gsf_infile_child_by_name(dir, decoded.c_str());
		}
		if (!child)
			break;
		if (i + 1 == segments.size())
		{
			result = child;
			break;
		}
		if (!GSF_IS_INFILE(child))
		{
			g_object_unref(G_OBJECT(child));
			break;
		}
		opened.push_back(child);
		dir = GSF_INFILE(child);
	}
	for (GsfInput * p : opened)
		g_object_unref(G_OBJECT(p));
	return result;
}

/**
 * Parses the image stream and returns the image data
 */
UT_ConstByteBufPtr OXMLi_PackageManager::parseImageStream(const char * id)
{
	if (!id || !*id)
		return UT_ConstByteBufPtr();
	GsfInput * stream = nullptr;
	GsfInput * docPart = _getDocumentStream();
	GsfInput * lookupPart = m_pActivePart ? m_pActivePart : docPart;
	if (lookupPart)
	{
		stream = getChildById(lookupPart, id);
		if (!stream)
		{
			GsfOpenPkgRel const * rel = gsf_open_pkg_lookup_rel_by_id(lookupPart, id);
			const char * target = rel ? gsf_open_pkg_rel_get_target(rel) : nullptr;
			if (target && *target && gsf_open_pkg_rel_is_extern(rel))
			{
				return _loadExternalImage(target);
			}
			if (target && *target && !gsf_open_pkg_rel_is_extern(rel))
			{
				std::string norm(target);
				for (char & c : norm)
				{
					if (c == '\\')
						c = '/';
				}
				if (!norm.empty() && norm[0] == '/')
				{
					stream = _openPackagePath(norm);
				}
				else
				{
					// Resolve relative to active part directory when available, else word/.
					std::string baseDir;
					const char * partName = gsf_input_name(lookupPart);
					if (partName)
					{
						std::string p(partName);
						size_t slash = p.rfind('/');
						if (slash != std::string::npos)
							baseDir = p.substr(0, slash + 1);
					}
					if (!baseDir.empty())
						stream = _openPackagePath(baseDir + norm);
					if (!stream)
						stream = _openPackagePath(std::string("word/") + norm);
					if (!stream)
						stream = _openPackagePath(norm);
				}
			}
		}
	}
	if (!stream)
		return UT_ConstByteBufPtr();
	if (!_accountDecompressedBytes(gsf_input_size(stream)))
	{
		g_object_unref(G_OBJECT(stream));
		return UT_ConstByteBufPtr();
	}

	const char * raw_name = gsf_input_name(stream);
	std::string part_name = raw_name ? raw_name : "";

	gsf_input_seek(stream, 0, G_SEEK_SET);
	UT_ByteBufPtr buffer(new UT_ByteBuf);
	buffer->insertFromInput(0, stream);
	g_object_unref (G_OBJECT (stream));

	if (!part_name.empty())
		m_parsedParts[part_name] = true;

	return buffer;
}

static gchar * abi_real_path(const char * path)
{
	if (!path || !*path)
		return nullptr;
#ifdef G_OS_WIN32
	return g_canonicalize_filename(path, nullptr);
#else
	char * resolved = realpath(path, nullptr);
	if (!resolved)
		return nullptr;
	gchar * copy = g_strdup(resolved);
	free(resolved);
	return copy;
#endif
}

static bool abi_path_inside_dir(const char * filePath, const char * dirPath)
{
	if (!filePath || !dirPath || !*filePath || !*dirPath)
		return false;
	const size_t dirLen = strlen(dirPath);
	if (strncmp(filePath, dirPath, dirLen) != 0)
		return false;
	return filePath[dirLen] == G_DIR_SEPARATOR;
}

UT_ConstByteBufPtr OXMLi_PackageManager::_loadExternalImage(const char * target)
{
	if (!target || !*target || m_sourceName.empty())
		return UT_ConstByteBufPtr();

	std::string spec(target);
	if (spec.compare(0, 7, "http://") == 0 || spec.compare(0, 8, "https://") == 0)
		return UT_ConstByteBufPtr();

	gchar * sourcePath = nullptr;
	if (m_sourceName.compare(0, 5, "file:") == 0)
		sourcePath = UT_go_filename_from_uri(m_sourceName.c_str());
	else
		sourcePath = g_strdup(m_sourceName.c_str());
	if (!sourcePath)
		return UT_ConstByteBufPtr();

	gchar * filename = nullptr;
	if (spec.compare(0, 5, "file:") == 0)
		filename = UT_go_filename_from_uri(spec.c_str());
	else if (g_path_is_absolute(spec.c_str()))
		filename = g_strdup(spec.c_str());
	else
	{
		gchar * dir = g_path_get_dirname(sourcePath);
		filename = g_build_filename(dir, spec.c_str(), nullptr);
		g_free(dir);
	}

	gchar * sourceDir = g_path_get_dirname(sourcePath);
	g_free(sourcePath);
	gchar * canonDir = abi_real_path(sourceDir);
	g_free(sourceDir);

	if (!filename || !canonDir || !g_file_test(filename, G_FILE_TEST_IS_REGULAR))
	{
		g_free(filename);
		g_free(canonDir);
		return UT_ConstByteBufPtr();
	}

	gchar * canonFile = abi_real_path(filename);
	g_free(filename);
	if (!canonFile || !abi_path_inside_dir(canonFile, canonDir))
	{
		g_free(canonFile);
		g_free(canonDir);
		return UT_ConstByteBufPtr();
	}
	g_free(canonDir);

	GStatBuf st;
	if (g_stat(canonFile, &st) != 0 || st.st_size <= 0 ||
		static_cast<guint64>(st.st_size) > 256ull * 1024ull * 1024ull)
	{
		g_free(canonFile);
		return UT_ConstByteBufPtr();
	}

	UT_ByteBufPtr buffer(new UT_ByteBuf);
	const bool ok = buffer->insertFromFile(0, canonFile);
	g_free(canonFile);
	if (!ok || buffer->getLength() == 0 || buffer->getLength() > 256u * 1024u * 1024u)
		return UT_ConstByteBufPtr();
	return buffer;
}

/**
 * This function is needed for external targets. Ex: hyperlinks, bookmarks.
 */
static std::string abi_local_name(const std::string& name)
{
	std::string::size_type colon = name.rfind(':');
	if (colon == std::string::npos)
		return name;
	return name.substr(colon + 1);
}

static std::string abi_extract_chart_text(const std::string& xml)
{
	std::string result;
	for (std::string::size_type i = 0; i < xml.size(); ++i)
	{
		if (xml[i] != '<')
			continue;
		if (i + 1 < xml.size() && (xml[i + 1] == '/' || xml[i + 1] == '?' || xml[i + 1] == '!'))
			continue;
		std::string::size_type name_start = i + 1;
		std::string::size_type name_end = name_start;
		while (name_end < xml.size() && xml[name_end] != ' ' && xml[name_end] != '\t' &&
			   xml[name_end] != '\n' && xml[name_end] != '\r' && xml[name_end] != '>' && xml[name_end] != '/')
			++name_end;
		std::string local = abi_local_name(xml.substr(name_start, name_end - name_start));
		std::string::size_type tag_end = xml.find('>', name_end);
		if (tag_end == std::string::npos)
			break;
		bool empty = tag_end > name_start && xml[tag_end - 1] == '/';
		i = tag_end;
		if (empty || (local != "t" && local != "v"))
			continue;
		std::string::size_type text_end = xml.find('<', tag_end + 1);
		if (text_end == std::string::npos)
			break;
		std::string piece = xml.substr(tag_end + 1, text_end - tag_end - 1);
		std::string clean;
		for (std::string::size_type c = 0; c < piece.size(); ++c)
		{
			if (piece.compare(c, 5, "&amp;") == 0) { clean += '&'; c += 4; }
			else if (piece.compare(c, 4, "&lt;") == 0) { clean += '<'; c += 3; }
			else if (piece.compare(c, 4, "&gt;") == 0) { clean += '>'; c += 3; }
			else if (piece.compare(c, 6, "&quot;") == 0) { clean += '"'; c += 5; }
			else if (piece.compare(c, 6, "&apos;") == 0) { clean += '\''; c += 5; }
			else if (piece[c] == '\n' || piece[c] == '\r' || piece[c] == '\t') clean += ' ';
			else clean += piece[c];
		}
		std::string::size_type a = 0;
		std::string::size_type b = clean.size();
		while (a < b && clean[a] == ' ') ++a;
		while (b > a && clean[b - 1] == ' ') --b;
		if (a == b)
			continue;
		if (!result.empty())
			result += " ";
		result.append(clean, a, b - a);
		if (result.size() > 4000)
			break;
		i = text_end - 1;
	}
	return result;
}

std::string OXMLi_PackageManager::readPartText(const char * id)
{
	if (!id || !*id)
		return std::string();
	GsfInput * stream = nullptr;
	if (m_pActivePart)
		stream = getChildById(m_pActivePart, id);
	if (!stream)
	{
		GsfInput * parent = _getDocumentStream();
		if (!parent)
			return std::string();
		stream = getChildById(parent, id);
	}
	if (!stream)
		return std::string();
	const gsf_off_t cap = 2 * 1024 * 1024;
	const gsf_off_t sz = gsf_input_size(stream);
	if (sz <= 0 || sz > cap || !_accountDecompressedBytes(sz))
	{
		g_object_unref(G_OBJECT(stream));
		return std::string();
	}
	gsf_input_seek(stream, 0, G_SEEK_SET);
	UT_ByteBufPtr buffer(new UT_ByteBuf);
	buffer->insertFromInput(0, stream);
	g_object_unref(G_OBJECT(stream));
	if (!buffer->getLength())
		return std::string();
	std::string xml(reinterpret_cast<const char*>(buffer->getPointer(0)), buffer->getLength());
	return abi_extract_chart_text(xml);
}

std::string OXMLi_PackageManager::getPartName(const char * id)
{
	if (!id || !*id)
		return std::string();
	GsfOpenPkgRel const * rel = nullptr;
	if (m_pActivePart)
		rel = gsf_open_pkg_lookup_rel_by_id(m_pActivePart, id);
	if (!rel)
	{
		GsfInput * parent = _getDocumentStream();
		if (!parent)
			return std::string();
		rel = gsf_open_pkg_lookup_rel_by_id(parent, id);
	}
	if (!rel)
		return std::string();
	const char* target = gsf_open_pkg_rel_get_target(rel);
	if (!target)
		return std::string();
	std::string part(target);
	std::string decoded = abi_percent_decode(part);
	if (part.find("..") != std::string::npos || decoded.find("..") != std::string::npos)
		return std::string();
	if (part.compare(0, 5, "file:") == 0 || decoded.compare(0, 5, "file:") == 0)
		return std::string();
	return decoded;
}

UT_ConstByteBufPtr OXMLi_PackageManager::parseRelatedImage(const char * id)
{
	if (!id || !*id)
		return UT_ConstByteBufPtr();
	GsfInput * part = nullptr;
	if (m_pActivePart)
		part = getChildById(m_pActivePart, id);
	if (!part)
	{
		GsfInput * parent = _getDocumentStream();
		if (parent)
			part = getChildById(parent, id);
	}
	if (!part)
		return UT_ConstByteBufPtr();

	GsfInput * image = getChildByType(part, IMAGE_PART);
	g_object_unref(G_OBJECT(part));
	if (!image)
		return UT_ConstByteBufPtr();
	const gsf_off_t imgSize = gsf_input_size(image);
	if (imgSize <= 0 || !_accountDecompressedBytes(imgSize))
	{
		g_object_unref(G_OBJECT(image));
		return UT_ConstByteBufPtr();
	}
	gsf_input_seek(image, 0, G_SEEK_SET);
	UT_ByteBufPtr buffer(new UT_ByteBuf);
	buffer->insertFromInput(0, image);
	g_object_unref(G_OBJECT(image));
	return buffer;
}

