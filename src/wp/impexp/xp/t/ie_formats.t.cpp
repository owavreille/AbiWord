/* AbiWord
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <glib.h>
#include <zlib.h>
#include <gsf/gsf-infile.h>
#include <gsf/gsf-infile-msole.h>
#include <gsf/gsf-infile-zip.h>
#include <gsf/gsf-input-stdio.h>
#include <gsf/gsf-outfile.h>
#include <gsf/gsf-outfile-msole.h>
#include <gsf/gsf-outfile-zip.h>
#include <gsf/gsf-output-memory.h>
#include <gsf/gsf-output-stdio.h>
#include <gsf/gsf-output.h>

#include "tf_test.h"
#include "pd_Document.h"
#include "ut_bytebuf.h"
#include "pt_PieceTable.h"
#include "pf_Frag_Strux.h"
#include "pf_Frag_Text.h"
#include "ie_exp.h"
#include "ie_imp.h"
#include "ut_path.h"
#include "ut_string_class.h"
#include "ut_unicode.h"
#include "pf_Frag_Object.h"
#include "pp_AttrProp.h"
#include "xap_ModuleManager.h"
#include "ut_units.h"
#include "fl_AutoNum.h"
#include "fp_types.h"

#define TFSUITE "core.wp.impexp.formats"

namespace {

static const char MARKER[] = "AbiFmtRegression";
static const char MARKER_NEXT[] = "AbiFmtSecond";

static std::string document_text(PD_Document * doc)
{
	std::string text;
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return text;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Text)
			continue;
		text += static_cast<pf_Frag_Text *>(frag)->toString();
	}
	return text;
}

static bool load_text(const std::string & path, std::string & text)
{
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	const bool ok = TFPASS(UT_IS_IE_SUCCESS(err));
	if (ok)
		text = document_text(doc);
	doc->unref();
	return ok;
}

static bool exporter_known(const char * suffix)
{
	const IEFileType type = IE_Exp::fileTypeForSuffix(suffix);
	return type != IEFT_Unknown && type != IEFT_Bogus;
}

static bool try_load_plugin(const std::string & path)
{
	if (path.empty() || !g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR))
		return false;
	return XAP_ModuleManager::instance().loadModule(path.c_str());
}

static void ensure_plugin(const char * suffix, const char * name)
{
	if (exporter_known(suffix))
		return;

	const char * exts[] = { ".so", ".dylib", ".dll", nullptr };
	std::string roots[3];
	roots[0] = std::string("../../../plugins/") + name + "/.libs/" + name;
	const char * extra = std::getenv("ABI_TEST_PLUGIN_DIR");
	if (extra && *extra)
	{
		roots[1] = std::string(extra) + "/" + name + "/.libs/" + name;
		roots[2] = std::string(extra) + "/" + name;
	}

	for (size_t root = 0; root < G_N_ELEMENTS(roots); ++root)
	{
		if (roots[root].empty())
			continue;
		for (const char ** ext = exts; *ext; ++ext)
		{
			if (try_load_plugin(roots[root] + *ext))
				return;
		}
	}
}

static PT_DocPosition first_block_content(PD_Document * doc)
{
	pt_PieceTable * table = doc->getPieceTable();
	if (!table)
		return 2;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(frag)->getStruxType() == PTX_Block)
			return frag->getPos() + frag->getLength();
	}
	return 2;
}

static PD_Document * sample_document()
{
	PD_Document * doc = new PD_Document();
	if (doc->newDocument() != UT_OK)
	{
		doc->unref();
		return nullptr;
	}

	const PT_DocPosition at = first_block_content(doc);
	if (!doc->insertSpan(at, std::string(MARKER)))
	{
		doc->unref();
		return nullptr;
	}
	const PT_DocPosition split = at + static_cast<PT_DocPosition>(std::strlen(MARKER));
	if (!doc->insertStrux(split, PTX_Block) ||
		!doc->insertSpan(split + 1, std::string(MARKER_NEXT)))
	{
		doc->unref();
		return nullptr;
	}
	return doc;
}

static unsigned le16(const std::string & bytes, std::string::size_type at)
{
	if (at + 2 > bytes.size())
		return 0xffffffffu;
	return static_cast<unsigned char>(bytes[at]) |
		(static_cast<unsigned char>(bytes[at + 1]) << 8);
}

static unsigned le32(const std::string & bytes, std::string::size_type at)
{
	if (at + 4 > bytes.size())
		return 0xffffffffu;
	return le16(bytes, at) | (le16(bytes, at + 2) << 16);
}

static std::string utf16_ascii(const char * ascii)
{
	std::string out;
	for (const char * p = ascii; *p; ++p)
	{
		out.push_back(*p);
		out.push_back('\0');
	}
	return out;
}

static std::string ole_read(GsfInfile * ole, const char * name)
{
	GsfInput * in = gsf_infile_child_by_name(ole, name);
	std::string text;
	if (!in)
		return text;
	const gsf_off_t size = gsf_input_size(in);
	if (size > 0)
	{
		const guint8 * bytes = gsf_input_read(in, static_cast<size_t>(size), nullptr);
		if (bytes)
			text.assign(reinterpret_cast<const char *>(bytes), static_cast<size_t>(size));
	}
	g_object_unref(in);
	return text;
}

// A Word 97 file Word will open: real section properties, a paragraph
// Papx that names a style, a non-extended font table, and Unicode text.
static bool is_office_doc(const std::string & path)
{
	GError * error = nullptr;
	GsfInput * input = gsf_input_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfInfile * ole = input ? gsf_infile_msole_new(input, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(ole != nullptr))
	{
		if (input)
			g_object_unref(input);
		return false;
	}

	const std::string word = ole_read(ole, "WordDocument");
	const std::string table = ole_read(ole, "1Table");
	g_object_unref(ole);
	g_object_unref(input);
	if (!TFPASS(word.size() >= 900 && !table.empty()))
		return false;

	const unsigned fcMin = le32(word, 0x18);
	const unsigned fcMac = le32(word, 0x1C);
	const unsigned ccp = le32(word, 0x4C);
	const unsigned pairs = le16(word, 0x98);
	const bool fib =
		le16(word, 0x00) == 0xA5EC &&
		le16(word, 0x02) == 0x00C1 &&
		le16(word, 0x0C) == 0x00BF &&
		(le16(word, 0x0A) & 0x1200) == 0x1200 &&
		(le16(word, 0x0A) & 0x0004) == 0 &&
		le16(word, 0x20) == 0x000E &&
		le16(word, 0x3E) == 0x0016 &&
		pairs == 93 &&
		le16(word, 0x9A + pairs * 8) == 0 &&
		fcMin == 0x800 && fcMac > fcMin && ((fcMac - fcMin) % 2) == 0 &&
		ccp == (fcMac - fcMin) / 2 &&
		le32(word, 0x40) == word.size();

	const std::string main = word.substr(fcMin, fcMac - fcMin);
	const bool text = main.find(utf16_ascii(MARKER)) != std::string::npos &&
		main.find(utf16_ascii(MARKER_NEXT)) != std::string::npos;

	const unsigned stshAt = le32(word, 0x9A + 1 * 8);
	const unsigned stshLen = le32(word, 0x9A + 1 * 8 + 4);
	bool styles = stshAt + stshLen <= table.size() && stshLen >= 4;
	if (styles)
	{
		const unsigned cbStshi = le16(table, stshAt);
		const unsigned cstd = le16(table, stshAt + 2);
		const unsigned stdAt = stshAt + 2 + cbStshi;
		styles = cstd >= 15 && stdAt + 2 <= table.size();
		if (styles)
		{
			const unsigned cbStd = le16(table, stdAt);
			styles = cbStd >= 8 && stdAt + 2 + cbStd <= table.size() &&
				le16(table, stdAt + 2 + 6) == cbStd;
		}
	}

	const unsigned sedAt = le32(word, 0x9A + 6 * 8);
	const unsigned sedLen = le32(word, 0x9A + 6 * 8 + 4);
	bool section = sedLen >= 20 && sedAt + sedLen <= table.size();
	if (section)
	{
		const unsigned fcSepx = le32(table, sedAt + 10);
		section = le32(table, sedAt) == 0 && le32(table, sedAt + 4) == ccp &&
			fcSepx + 2 < word.size();
		if (section)
		{
			const unsigned cb = le16(word, fcSepx);
			const std::string::size_type sprm = fcSepx + 2;
			section = cb >= 24 && sprm + cb <= word.size() &&
				word.find(std::string("\x1f\xb0", 2), sprm) != std::string::npos &&
				word.find(std::string("\x1f\xb0", 2), sprm) < sprm + cb;
		}
	}

	const unsigned papAt = le32(word, 0x9A + 13 * 8);
	const unsigned papLen = le32(word, 0x9A + 13 * 8 + 4);
	bool paragraphs = papLen >= 12 && (papLen - 4) % 8 == 0 && papAt + papLen <= table.size();
	if (paragraphs)
	{
		const unsigned runs = (papLen - 4) / 8;
		const unsigned pn = le32(table, papAt + (runs + 1) * 4);
		paragraphs = pn != 0 && (pn + 1) * 512 <= word.size();
		if (paragraphs)
		{
			const std::string::size_type page = static_cast<std::string::size_type>(pn) * 512;
			const unsigned cpara = static_cast<unsigned char>(word[page + 511]);
			const unsigned bx = (cpara + 1) * 4;
			paragraphs = cpara >= 1 && page + bx < page + 512;
			if (paragraphs)
			{
				const unsigned offset = static_cast<unsigned char>(word[page + bx]);
				const std::string::size_type papx = page + static_cast<std::string::size_type>(offset) * 2;
				paragraphs = offset != 0 && papx + 3 <= word.size() &&
					static_cast<unsigned char>(word[papx]) != 0 &&
					le16(word, papx + 1) < 15;
			}
		}
	}

	const unsigned fontAt = le32(word, 0x9A + 15 * 8);
	const unsigned fontLen = le32(word, 0x9A + 15 * 8 + 4);
	const bool fonts = fontLen >= 4 && fontAt + fontLen <= table.size() &&
		le16(table, fontAt) >= 1 && le16(table, fontAt) != 0xFFFF &&
		le16(table, fontAt + 2) == 0;

	const unsigned clxAt = le32(word, 0x9A + 33 * 8);
	const unsigned clxLen = le32(word, 0x9A + 33 * 8 + 4);
	bool piece = clxLen >= 13 && clxAt + clxLen <= table.size() &&
		static_cast<unsigned char>(table[clxAt]) == 0x02;
	if (piece)
	{
		const unsigned plc = le32(table, clxAt + 1);
		piece = plc + 5 == clxLen && le32(table, clxAt + 5) == 0 &&
			le32(table, clxAt + 9) == ccp &&
			(le32(table, clxAt + 15) & 0x40000000u) == 0 &&
			(le32(table, clxAt + 15) & 0x3fffffffu) == fcMin;
	}

	return TFPASS(fib) && TFPASS(text) && TFPASS(styles) && TFPASS(section) &&
		TFPASS(paragraphs) && TFPASS(fonts) && TFPASS(piece);
}

static bool text_has_markers(const std::string & text)
{
	return text.find(MARKER) != std::string::npos &&
		text.find(MARKER_NEXT) != std::string::npos;
}

static GsfInput * zip_open(GsfInfile * root, const std::string & path)
{
	GsfInfile * folder = root;
	GsfInput * owned = nullptr;
	std::string rest = path;
	while (!rest.empty())
	{
		const std::string::size_type slash = rest.find('/');
		const std::string name = slash == std::string::npos ? rest : rest.substr(0, slash);
		rest = slash == std::string::npos ? std::string() : rest.substr(slash + 1);
		if (!GSF_IS_INFILE(folder))
		{
			if (owned)
				g_object_unref(owned);
			return nullptr;
		}
		GsfInput * child = gsf_infile_child_by_name(folder, name.c_str());
		if (owned)
			g_object_unref(owned);
		if (!child)
			return nullptr;
		owned = child;
		folder = GSF_INFILE(child);
	}
	return owned;
}

static bool zip_has(GsfInfile * root, const std::string & path)
{
	GsfInput * in = zip_open(root, path);
	if (!in)
		return false;
	g_object_unref(in);
	return true;
}

static std::string zip_read(GsfInfile * root, const std::string & path)
{
	GsfInput * in = zip_open(root, path);
	std::string text;
	if (in)
	{
		const gsf_off_t size = gsf_input_size(in);
		if (size > 0)
		{
			const guint8 * bytes = gsf_input_read(in, static_cast<size_t>(size), nullptr);
			if (bytes)
				text.assign(reinterpret_cast<const char *>(bytes), static_cast<size_t>(size));
		}
		g_object_unref(in);
	}
	return text;
}

static bool quoted_uint(const std::string & tag, const char * attr)
{
	const std::string key = std::string(attr) + "=\"";
	std::string::size_type at = tag.find(key);
	if (at == std::string::npos)
		return false;
	at += key.size();
	if (at >= tag.size() || tag[at] == '"')
		return false;
	for (; at < tag.size() && tag[at] != '"'; ++at)
	{
		if (tag[at] < '0' || tag[at] > '9')
			return false;
	}
	return true;
}

static bool targets_exist(GsfInfile * zip, const std::string & rels, const std::string & base)
{
	std::string::size_type at = 0;
	while ((at = rels.find("<Relationship ", at)) != std::string::npos)
	{
		const std::string::size_type end = rels.find("/>", at);
		if (end == std::string::npos)
			return false;
		const std::string tag = rels.substr(at, end - at);
		at = end + 2;
		if (tag.find("TargetMode=\"External\"") != std::string::npos)
			continue;
		const std::string key = "Target=\"";
		const std::string::size_type value = tag.find(key);
		if (value == std::string::npos)
			return false;
		const std::string::size_type start = value + key.size();
		const std::string::size_type quote = tag.find('"', start);
		if (quote == std::string::npos)
			return false;
		const std::string target = tag.substr(start, quote - start);
		if (target.empty())
			return false;
		const std::string path = target[0] == '/' ? target.substr(1) : base + target;
		if (!zip_has(zip, path))
			return false;
	}
	return true;
}

static bool is_office_docx(const std::string & path)
{
	GError * error = nullptr;
	GsfInput * input = gsf_input_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfInfile * zip = input ? gsf_infile_zip_new(input, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (input)
			g_object_unref(input);
		return false;
	}

	const std::string types = zip_read(zip, "[Content_Types].xml");
	const std::string rels = zip_read(zip, "_rels/.rels");
	const std::string wordRels = zip_read(zip, "word/_rels/document.xml.rels");
	const std::string document = zip_read(zip, "word/document.xml");
	const std::string styles = zip_read(zip, "word/styles.xml");
	const std::string settings = zip_read(zip, "word/settings.xml");
	const std::string core = zip_read(zip, "docProps/core.xml");
	const std::string app = zip_read(zip, "docProps/app.xml");

	bool parts = types.find("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml") != std::string::npos;
	std::string::size_type at = 0;
	const std::string partKey = "PartName=\"";
	while (parts && (at = types.find(partKey, at)) != std::string::npos)
	{
		at += partKey.size();
		const std::string::size_type quote = types.find('"', at);
		if (quote == std::string::npos || types[at] != '/')
		{
			parts = false;
			break;
		}
		parts = zip_has(zip, types.substr(at + 1, quote - at - 1));
		at = quote + 1;
	}

	const std::string::size_type page = document.find("<w:pgSz");
	const std::string::size_type pageEnd = page == std::string::npos ? std::string::npos : document.find("/>", page);
	const std::string pageTag = (page != std::string::npos && pageEnd != std::string::npos)
		? document.substr(page, pageEnd - page) : std::string();
	const std::string endSect = "</w:sectPr>";
	const std::string endBody = "</w:body>";
	const std::string::size_type sect = document.rfind(endSect);
	const std::string::size_type body = document.rfind(endBody);
	bool sectLast = sect != std::string::npos && body != std::string::npos && sect < body;
	if (sectLast)
	{
		for (std::string::size_type i = sect + endSect.size(); i < body; ++i)
		{
			if (!std::isspace(static_cast<unsigned char>(document[i])))
				sectLast = false;
		}
	}

	const std::string::size_type runDefault = styles.find("<w:rPrDefault>");
	const std::string::size_type paraDefault = styles.find("<w:pPrDefault>");
	const std::string::size_type tabStop = settings.find("<w:defaultTabStop");
	const std::string::size_type compat = settings.find("<w:compat>");
	const std::string::size_type even = settings.find("<w:evenAndOddHeaders");

	const bool ok =
		TFPASS(parts) &&
		TFPASS(targets_exist(zip, rels, "")) &&
		TFPASS(targets_exist(zip, wordRels, "word/")) &&
		TFPASS(text_has_markers(document)) &&
		TFPASS(document.find("xmlns:w14=") != std::string::npos) &&
		TFPASS(document.find("mc:Ignorable=") != std::string::npos) &&
		TFPASS(document.find("w:val=\"continuous\"") == std::string::npos) &&
		TFPASS(sectLast) &&
		TFPASS(quoted_uint(pageTag, "w:w") && quoted_uint(pageTag, "w:h")) &&
		TFPASS(runDefault != std::string::npos && paraDefault != std::string::npos && runDefault < paraDefault) &&
		TFPASS(styles.find("Current Settings") == std::string::npos) &&
		TFPASS(styles.find("w:val=\"None\"") == std::string::npos) &&
		TFPASS(styles.find("w:type=\"P\"") == std::string::npos) &&
		TFPASS(styles.find("w:styleId=\"Normal\"") != std::string::npos) &&
		TFPASS(tabStop != std::string::npos && compat != std::string::npos && tabStop < compat) &&
		TFPASS(even == std::string::npos || (tabStop < even && even < compat)) &&
		TFPASS(settings.find("compatibilityMode") != std::string::npos) &&
		TFPASS(core.find("<dc:creator>AbiWord</dc:creator>") != std::string::npos) &&
		TFPASS(app.find("<Application>AbiWord</Application>") != std::string::npos);

	g_object_unref(zip);
	g_object_unref(input);
	return ok;
}

static bool odt_picture_hrefs(GsfInfile * zip, const std::string & xml, const std::string & manifest)
{
	const std::string key = "xlink:href=\"Pictures/";
	std::string::size_type at = 0;
	while ((at = xml.find(key, at)) != std::string::npos)
	{
		const std::string::size_type start = at + key.size();
		const std::string::size_type end = xml.find('"', start);
		if (end == std::string::npos || end == start)
			return false;
		const std::string path = "Pictures/" + xml.substr(start, end - start);
		if (!zip_has(zip, path))
			return false;
		if (manifest.find("manifest:full-path=\"" + path + "\"") == std::string::npos)
			return false;
		at = end;
	}
	return true;
}

static bool is_office_odt(const std::string & path)
{
	GError * error = nullptr;
	GsfInput * input = gsf_input_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfInfile * zip = input ? gsf_infile_zip_new(input, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (input)
			g_object_unref(input);
		return false;
	}

	const std::string content = zip_read(zip, "content.xml");
	const std::string styles = zip_read(zip, "styles.xml");
	const std::string meta = zip_read(zip, "meta.xml");
	const std::string manifest = zip_read(zip, "META-INF/manifest.xml");
	const bool thumbInZip = zip_has(zip, "Thumbnails/thumbnail.png");
	const bool thumbNonEmpty = !thumbInZip || !zip_read(zip, "Thumbnails/thumbnail.png").empty();
	const bool thumbInManifest = manifest.find("Thumbnails/thumbnail.png") != std::string::npos;
	const bool ok =
		TFPASS(content.find("<office:document-content") != std::string::npos) &&
		TFPASS(content.find("<style:page-layout") == std::string::npos) &&
		TFPASS(styles.find("<office:document-styles") != std::string::npos) &&
		TFPASS(meta.find("<office:document-meta") != std::string::npos) &&
		TFPASS(manifest.find("application/vnd.oasis.opendocument.text") != std::string::npos) &&
		TFPASS(thumbNonEmpty) &&
		TFPASS(thumbInZip == thumbInManifest) &&
		TFPASS(odt_picture_hrefs(zip, content, manifest)) &&
		TFPASS(odt_picture_hrefs(zip, styles, manifest)) &&
		TFPASS(styles.find("fo:min-height=\"-") == std::string::npos) &&
		TFPASS(styles.find("svg:height=\"-") == std::string::npos);

	g_object_unref(zip);
	g_object_unref(input);
	return ok;
}

static PT_DocPosition first_strux(PD_Document * doc, PTStruxType kind)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return 0;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(frag)->getStruxType() == kind)
			return frag->getPos();
	}
	return 0;
}

static PT_DocPosition document_end(PD_Document * doc)
{
	pf_Frag * last = doc ? doc->getLastFrag() : nullptr;
	if (!last)
		return 0;
	return last->getPos() + last->getLength();
}

static UT_ConstByteBufPtr tiny_png()
{
	static const unsigned char bytes[] = {
		137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1,
		0, 0, 0, 1, 8, 2, 0, 0, 0, 144, 119, 83, 222, 0, 0, 0, 12, 73, 68, 65, 84,
		120, 156, 99, 248, 207, 192, 0, 0, 3, 1, 1, 0, 201, 254, 146, 239, 0, 0, 0,
		0, 73, 69, 78, 68, 174, 66, 96, 130
	};
	UT_ByteBufPtr buf(new UT_ByteBuf);
	buf->append(bytes, static_cast<UT_uint32>(sizeof bytes));
	return buf;
}

static bool round_trip(const char * suffix, const char * plugin)
{
	if (plugin && *plugin)
		ensure_plugin(suffix, plugin);
	if (!TFPASS(exporter_known(suffix)))
		return false;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return false;

	std::string path = UT_createTmpFile("fmt", suffix);
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return false;
	}

	UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return false;
	}
	if (std::strcmp(suffix, ".doc") == 0 && !is_office_doc(path))
	{
		std::remove(path.c_str());
		return false;
	}
	if (std::strcmp(suffix, ".docx") == 0 && !is_office_docx(path))
	{
		std::remove(path.c_str());
		return false;
	}
	if (std::strcmp(suffix, ".odt") == 0 && !is_office_odt(path))
	{
		std::remove(path.c_str());
		return false;
	}

	std::string text;
	bool ok = load_text(path, text) && TFPASS(text_has_markers(text));
	if (!ok)
	{
		std::remove(path.c_str());
		return false;
	}

	PD_Document * again = new PD_Document();
	err = again->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		again->unref();
		return false;
	}

	std::string second_path = UT_createTmpFile("fmt2", suffix);
	if (!TFPASS(!second_path.empty()))
	{
		again->unref();
		return false;
	}
	err = again->AD_Document::saveAs(second_path.c_str(), IEFT_Unknown, false, nullptr);
	again->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(second_path.c_str());
		return false;
	}

	if (std::strcmp(suffix, ".doc") == 0 && !is_office_doc(second_path))
	{
		std::remove(second_path.c_str());
		return false;
	}
	if (std::strcmp(suffix, ".docx") == 0 && !is_office_docx(second_path))
	{
		std::remove(second_path.c_str());
		return false;
	}
	if (std::strcmp(suffix, ".odt") == 0 && !is_office_odt(second_path))
	{
		std::remove(second_path.c_str());
		return false;
	}

	text.clear();
	ok = load_text(second_path, text) && TFPASS(text_has_markers(text));
	std::remove(second_path.c_str());
	return ok;
}

// Cairo writes page content with kerning, so "EntetePdf" is stored as
// (E)(nt)(e)(t)(e)(P)(df). Joining the literal strings rebuilds the word.
static std::string pdf_literals(const std::string & bytes)
{
	std::string text;
	for (std::string::size_type i = 0; i < bytes.size(); ++i)
	{
		if (bytes[i] != '(')
			continue;
		std::string literal;
		bool escaped = false;
		for (++i; i < bytes.size(); ++i)
		{
			const unsigned char c = static_cast<unsigned char>(bytes[i]);
			if (escaped)
			{
				escaped = false;
				if (c >= '0' && c <= '7')
				{
					int value = c - '0';
					for (int n = 0; n < 2 && i + 1 < bytes.size(); ++n)
					{
						const unsigned char d = static_cast<unsigned char>(bytes[i + 1]);
						if (d < '0' || d > '7')
							break;
						value = (value << 3) + (d - '0');
						++i;
					}
					literal.push_back(static_cast<char>(value));
				}
				else if (c == 'n')
					literal.push_back('\n');
				else if (c == 'r')
					literal.push_back('\r');
				else if (c == 't')
					literal.push_back('\t');
				else
					literal.push_back(static_cast<char>(c));
				continue;
			}
			if (c == '\\')
			{
				escaped = true;
				continue;
			}
			if (c == ')')
				break;
			literal.push_back(static_cast<char>(c));
		}
		text += literal;
	}
	return text;
}

static std::string pdf_inflate_streams(const std::string & bytes)
{
	std::string text;
	for (std::string::size_type i = 0; i < bytes.size();)
	{
		const std::string::size_type marker = bytes.find("stream", i);
		if (marker == std::string::npos)
			break;
		// A compressed stream can contain these six bytes by chance. A real
		// keyword is the one that follows the dictionary and a newline.
		std::string::size_type before = marker;
		while (before > 0 && (bytes[before - 1] == ' ' || bytes[before - 1] == '\t' ||
				      bytes[before - 1] == '\r' || bytes[before - 1] == '\n'))
			--before;
		const bool keyword = before >= 2 && bytes[before - 1] == '>' && bytes[before - 2] == '>';
		std::string::size_type start = marker + 6;
		const bool newline = start < bytes.size() && (bytes[start] == '\n' || bytes[start] == '\r');
		if (!keyword || !newline)
		{
			i = marker + 1;
			continue;
		}
		if (start + 1 < bytes.size() && bytes[start] == '\r' && bytes[start + 1] == '\n')
			start += 2;
		else
			start += 1;
		const std::string::size_type end = bytes.find("endstream", start);
		if (end == std::string::npos)
			break;
		std::string raw = bytes.substr(start, end - start);
		while (!raw.empty() && (raw.back() == '\n' || raw.back() == '\r'))
			raw.pop_back();
		z_stream stream;
		std::memset(&stream, 0, sizeof(stream));
		if (inflateInit(&stream) == Z_OK)
		{
			if (!raw.empty())
			{
				stream.next_in = reinterpret_cast<Bytef *>(&raw[0]);
				stream.avail_in = static_cast<uInt>(raw.size());
			}
			std::string inflated;
			int status = Z_OK;
			unsigned char buffer[4096];
			while (status == Z_OK)
			{
				stream.next_out = buffer;
				stream.avail_out = sizeof(buffer);
				status = inflate(&stream, Z_NO_FLUSH);
				const std::size_t produced = sizeof(buffer) - stream.avail_out;
				if (produced)
					inflated.append(reinterpret_cast<char *>(buffer), produced);
			}
			inflateEnd(&stream);
			if (status == Z_STREAM_END)
				text += inflated;
			else
				text += raw;
		}
		else
			text += raw;
		i = end + 9;
	}
	return text;
}

static int pdf_page_count(const std::string & bytes)
{
	int pages = 0;
	for (std::string::size_type i = 0; i < bytes.size();)
	{
		const std::string::size_type at = bytes.find("/Type", i);
		if (at == std::string::npos)
			break;
		std::string::size_type name = at + 5;
		while (name < bytes.size() && (bytes[name] == ' ' || bytes[name] == '\t' || bytes[name] == '\r' || bytes[name] == '\n'))
			++name;
		if (name < bytes.size() && bytes[name] == '/')
			++name;
		if (bytes.compare(name, 4, "Page") == 0 && (name + 4 >= bytes.size() || bytes[name + 4] != 's'))
			++pages;
		i = name + 4;
	}
	return pages;
}

static int pdf_declared_pages(const std::string & bytes)
{
	int declared = -1;
	for (std::string::size_type i = 0; i < bytes.size();)
	{
		const std::string::size_type at = bytes.find("/Type", i);
		if (at == std::string::npos)
			break;
		std::string::size_type name = at + 5;
		while (name < bytes.size() && (bytes[name] == ' ' || bytes[name] == '\t' || bytes[name] == '\r' || bytes[name] == '\n'))
			++name;
		if (name < bytes.size() && bytes[name] == '/')
			++name;
		if (bytes.compare(name, 5, "Pages") != 0)
		{
			i = name + 4;
			continue;
		}
		const std::string::size_type end = bytes.find(">>", name);
		const std::string::size_type count = bytes.find("/Count", name);
		if (count != std::string::npos && (end == std::string::npos || count < end))
		{
			std::string::size_type n = count + 6;
			while (n < bytes.size() && (bytes[n] == ' ' || bytes[n] == '\t' || bytes[n] == '\r' || bytes[n] == '\n'))
				++n;
			if (n < bytes.size() && bytes[n] >= '0' && bytes[n] <= '9')
			{
				int value = 0;
				while (n < bytes.size() && bytes[n] >= '0' && bytes[n] <= '9')
				{
					value = value * 10 + (bytes[n] - '0');
					++n;
				}
				if (value > declared)
					declared = value;
			}
		}
		i = name + 5;
	}
	return declared;
}

static bool pdf_has_text(const std::string & bytes, const char * marker)
{
	const std::string decoded = pdf_inflate_streams(bytes);
	const std::string joined = pdf_literals(bytes) + pdf_literals(decoded);
	return bytes.find(marker) != std::string::npos
		|| decoded.find(marker) != std::string::npos
		|| joined.find(marker) != std::string::npos;
}

// FibRgLw97 starts at 0x40. ie_exp_MsWord_97.cpp stores ccpText at 0x4C;
// ccpFtn is the next dword and ccpHdd follows ccpFtn.
static const unsigned FMT_CCP_TEXT = 0x4C;
static const unsigned FMT_CCP_HDD = FMT_CCP_TEXT + 8;

static PD_Document * header_footer_document(const char * body, const char * header, const char * footer)
{
	PD_Document * doc = new PD_Document();
	if (doc->newDocument() != UT_OK)
	{
		doc->unref();
		return nullptr;
	}

	const PT_DocPosition bodyAt = first_block_content(doc);
	if (!doc->insertSpan(bodyAt, std::string(body)))
	{
		doc->unref();
		return nullptr;
	}

	const PP_PropertyVector sectionAtts = {"header", "1", "footer", "2"};
	const PP_PropertyVector sectionProps = {
		"page-margin-top", "1in",
		"page-margin-header", "0.5in",
		"page-margin-bottom", "1in",
		"page-margin-footer", "0.5in"
	};
	if (!doc->changeStruxFmt(PTC_AddFmt, first_strux(doc, PTX_Section), first_strux(doc, PTX_Section),
		sectionAtts, sectionProps, PTX_Section))
	{
		doc->unref();
		return nullptr;
	}

	pf_Frag_Strux * hdr = nullptr;
	const PP_PropertyVector headerAtts = {"type", "header", "id", "1"};
	if (!doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &hdr) ||
		!hdr)
	{
		doc->unref();
		return nullptr;
	}
	const PT_DocPosition headerAt = hdr->getPos() + hdr->getLength();
	if (!doc->insertStrux(headerAt, PTX_Block) ||
		!doc->insertSpan(headerAt + 1, std::string(header)))
	{
		doc->unref();
		return nullptr;
	}

	pf_Frag_Strux * ftr = nullptr;
	const PP_PropertyVector footerAtts = {"type", "footer", "id", "2"};
	if (!doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, footerAtts, PP_NOPROPS, &ftr) ||
		!ftr)
	{
		doc->unref();
		return nullptr;
	}
	const PT_DocPosition footerAt = ftr->getPos() + ftr->getLength();
	if (!doc->insertStrux(footerAt, PTX_Block) ||
		!doc->insertSpan(footerAt + 1, std::string(footer)))
	{
		doc->unref();
		return nullptr;
	}
	return doc;
}

template <typename Factory>
static GsfInfile * package_open(const std::string & path, GsfInput *& input, Factory factory)
{
	input = nullptr;
	GError * error = nullptr;
	input = gsf_input_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfInfile * container = input ? factory(input, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!container && input)
	{
		g_object_unref(input);
		input = nullptr;
	}
	return container;
}

static void package_close(GsfInput * input, GsfInfile * container)
{
	if (container)
		g_object_unref(container);
	if (input)
		g_object_unref(input);
}

static bool markup_next(const std::string & xml, std::string::size_type from, std::string::size_type limit,
			std::string & name, bool & closing, bool & self_closing,
			std::string::size_type & start, std::string::size_type & end)
{
	std::string::size_type i = from;
	while (i < limit)
	{
		const std::string::size_type lt = xml.find('<', i);
		if (lt == std::string::npos || lt >= limit)
			return false;
		if (xml.compare(lt, 4, "<!--") == 0)
		{
			const std::string::size_type comment = xml.find("-->", lt + 4);
			const std::string::size_type next = comment == std::string::npos ? limit : comment + 3;
			i = next > limit ? limit : next;
			continue;
		}
		if (lt + 1 < xml.size() && xml[lt + 1] == '?')
		{
			const std::string::size_type pi = xml.find("?>", lt + 2);
			const std::string::size_type next = pi == std::string::npos ? limit : pi + 2;
			i = next > limit ? limit : next;
			continue;
		}
		if (xml.compare(lt, 9, "<![CDATA[") == 0)
		{
			const std::string::size_type data = xml.find("]]>", lt + 9);
			const std::string::size_type next = data == std::string::npos ? limit : data + 3;
			i = next > limit ? limit : next;
			continue;
		}
		if (lt + 1 < xml.size() && xml[lt + 1] == '!')
		{
			const std::string::size_type decl = xml.find('>', lt + 2);
			const std::string::size_type next = decl == std::string::npos ? limit : decl + 1;
			i = next > limit ? limit : next;
			continue;
		}

		std::string::size_type cursor = lt + 1;
		closing = false;
		if (cursor < xml.size() && xml[cursor] == '/')
		{
			closing = true;
			++cursor;
		}
		const std::string::size_type name_at = cursor;
		while (cursor < xml.size())
		{
			const unsigned char c = static_cast<unsigned char>(xml[cursor]);
			if (std::isalnum(c) || c == ':' || c == '_' || c == '-' || c == '.')
				++cursor;
			else
				break;
		}
		if (cursor == name_at)
		{
			i = lt + 1;
			continue;
		}

		bool in_quote = false;
		char quote = 0;
		std::string::size_type gt = cursor;
		for (; gt < xml.size(); ++gt)
		{
			const char c = xml[gt];
			if (in_quote)
			{
				if (c == quote)
					in_quote = false;
				continue;
			}
			if (c == '"' || c == '\'')
			{
				in_quote = true;
				quote = c;
				continue;
			}
			if (c == '>')
				break;
		}
		if (gt >= xml.size() || gt >= limit)
			return false;

		name = xml.substr(name_at, cursor - name_at);
		std::string::size_type slash = gt;
		while (slash > cursor && std::isspace(static_cast<unsigned char>(xml[slash - 1])))
			--slash;
		self_closing = !closing && slash > cursor && xml[slash - 1] == '/';
		start = lt;
		end = gt + 1;
		return true;
	}
	return false;
}

static bool markup_inner(const std::string & xml, const char * wanted, std::string::size_type from,
			 std::string & inner, std::string::size_type & after)
{
	std::string::size_type i = from;
	while (i < xml.size())
	{
		std::string name;
		bool closing = false;
		bool self_closing = false;
		std::string::size_type start = 0;
		std::string::size_type end = 0;
		if (!markup_next(xml, i, xml.size(), name, closing, self_closing, start, end))
			return false;
		if (!closing && name == wanted)
		{
			if (self_closing)
			{
				inner.clear();
				after = end;
				return true;
			}
			int depth = 1;
			const std::string::size_type inner_at = end;
			std::string::size_type j = end;
			while (depth > 0)
			{
				if (!markup_next(xml, j, xml.size(), name, closing, self_closing, start, end))
					return false;
				if (name == wanted)
				{
					if (closing)
						--depth;
					else if (!self_closing)
						++depth;
				}
				j = end;
				if (depth == 0)
				{
					inner = xml.substr(inner_at, start - inner_at);
					after = end;
					return true;
				}
			}
		}
		i = end;
	}
	return false;
}

static bool docx_final_body_sectpr(const std::string & document, std::string & markup)
{
	std::string body;
	std::string::size_type after = 0;
	if (!markup_inner(document, "w:body", 0, body, after))
		return false;

	std::string last_name;
	std::string::size_type last_start = 0;
	std::string::size_type last_end = 0;
	bool have = false;
	int depth = 0;
	std::string::size_type i = 0;
	while (i < body.size())
	{
		std::string name;
		bool closing = false;
		bool self_closing = false;
		std::string::size_type start = 0;
		std::string::size_type end = 0;
		if (!markup_next(body, i, body.size(), name, closing, self_closing, start, end))
			break;
		if (!closing && !self_closing)
		{
			if (depth == 0)
			{
				last_name = name;
				last_start = start;
				have = true;
			}
			++depth;
		}
		else if (!closing && self_closing)
		{
			if (depth == 0)
			{
				last_name = name;
				last_start = start;
				last_end = end;
				have = true;
			}
		}
		else if (closing)
		{
			if (depth == 1 && have)
				last_end = end;
			if (depth > 0)
				--depth;
		}
		i = end;
	}
	if (!have || last_name != "w:sectPr" || last_end <= last_start)
		return false;
	markup = body.substr(last_start, last_end - last_start);
	return true;
}

static bool docx_run_before_paragraph_defaults(const std::string & styles)
{
	std::string defaults;
	std::string::size_type after = 0;
	if (!markup_inner(styles, "w:docDefaults", 0, defaults, after))
		return false;
	const std::string::size_type run = defaults.find("<w:rPrDefault");
	const std::string::size_type para = defaults.find("<w:pPrDefault");
	return run != std::string::npos && para != std::string::npos && run < para;
}

static std::string docx_relation_target(const std::string & rels, const char * type_tail)
{
	const std::string tail(type_tail);
	std::string::size_type at = 0;
	while ((at = rels.find("<Relationship ", at)) != std::string::npos)
	{
		const std::string::size_type end = rels.find("/>", at);
		if (end == std::string::npos)
			return std::string();
		const std::string tag = rels.substr(at, end - at);
		at = end + 2;
		if (tag.find("TargetMode=\"External\"") != std::string::npos)
			continue;
		const std::string type_key = "Type=\"";
		const std::string::size_type type_at = tag.find(type_key);
		if (type_at == std::string::npos)
			continue;
		const std::string::size_type type_start = type_at + type_key.size();
		const std::string::size_type type_end = tag.find('"', type_start);
		if (type_end == std::string::npos)
			continue;
		const std::string type = tag.substr(type_start, type_end - type_start);
		if (type.size() < tail.size() || type.compare(type.size() - tail.size(), tail.size(), tail) != 0)
			continue;
		const std::string target_key = "Target=\"";
		const std::string::size_type value = tag.find(target_key);
		if (value == std::string::npos)
			continue;
		const std::string::size_type start = value + target_key.size();
		const std::string::size_type quote = tag.find('"', start);
		if (quote == std::string::npos)
			continue;
		return tag.substr(start, quote - start);
	}
	return std::string();
}

static std::string docx_target_path(const std::string & target)
{
	if (target.empty())
		return target;
	if (target[0] == '/')
		return target.substr(1);
	return std::string("word/") + target;
}

static bool frames_are_in_paragraphs(const std::string & region)
{
	int depth = 0;
	std::string::size_type i = 0;
	while (i < region.size())
	{
		std::string name;
		bool closing = false;
		bool self_closing = false;
		std::string::size_type start = 0;
		std::string::size_type end = 0;
		if (!markup_next(region, i, region.size(), name, closing, self_closing, start, end))
			break;
		if (name == "text:p")
		{
			if (closing)
			{
				if (depth > 0)
					--depth;
			}
			else if (!self_closing)
				++depth;
		}
		else if (!closing && name == "draw:frame" && depth <= 0)
			return false;
		i = end;
	}
	return true;
}

static bool odt_header_footer_frames_in_paragraphs(const std::string & styles)
{
	const char * elements[] = {"style:header", "style:footer", nullptr};
	for (const char ** element = elements; *element; ++element)
	{
		std::string inner;
		std::string::size_type from = 0;
		while (markup_inner(styles, *element, from, inner, from))
		{
			if (!frames_are_in_paragraphs(inner))
				return false;
		}
	}
	return true;
}

static bool markup_has_text(const std::string & xml)
{
	bool in_tag = false;
	for (std::string::size_type i = 0; i < xml.size(); ++i)
	{
		const char c = xml[i];
		if (in_tag)
		{
			if (c == '>')
				in_tag = false;
			continue;
		}
		if (c == '<')
		{
			in_tag = true;
			continue;
		}
		if (!std::isspace(static_cast<unsigned char>(c)))
			return true;
	}
	return false;
}

static PD_Document * import_bytes(const std::string & bytes, const char * extension)
{
	const std::string path = UT_createTmpFile("imp", extension);
	if (path.empty())
		return nullptr;
	FILE * out = std::fopen(path.c_str(), "wb");
	if (!out)
	{
		std::remove(path.c_str());
		return nullptr;
	}
	const size_t wrote = std::fwrite(bytes.data(), 1, bytes.size(), out);
	std::fclose(out);
	if (wrote != bytes.size())
	{
		std::remove(path.c_str());
		return nullptr;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!UT_IS_IE_SUCCESS(err))
	{
		doc->unref();
		return nullptr;
	}
	return doc;
}

static std::string first_href(PD_Document * doc)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Object)
			continue;
		pf_Frag_Object * object = static_cast<pf_Frag_Object *>(frag);
		if (object->getObjectType() != PTO_Hyperlink)
			continue;
		const PP_AttrProp * props = nullptr;
		const gchar * href = nullptr;
		if (doc->getAttrProp(object->getIndexAP(), &props) && props &&
			props->getAttribute("xlink:href", href) && href)
			return href;
	}
	return std::string();
}

static std::string file_contents(const std::string & path)
{
	gchar * contents = nullptr;
	gsize length = 0;
	GError * error = nullptr;
	if (!g_file_get_contents(path.c_str(), &contents, &length, &error))
	{
		if (error)
			g_error_free(error);
		return std::string();
	}
	std::string text(contents, length);
	g_free(contents);
	return text;
}

static std::string frag_value(PD_Document * doc, pf_Frag * frag, const char * name)
{
	const PP_AttrProp * ap = nullptr;
	if (!doc->getAttrProp(frag->getIndexAP(), &ap) || !ap)
		return std::string();
	const gchar * value = nullptr;
	if (ap->getProperty(name, value) && value)
		return value;
	if (ap->getAttribute(name, value) && value)
		return value;
	return std::string();
}

static std::string text_property(PD_Document * doc, const char * needle, const char * name)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Text)
			continue;
		if (static_cast<pf_Frag_Text *>(frag)->toString().find(needle) == std::string::npos)
			continue;
		return frag_value(doc, frag, name);
	}
	return std::string();
}

static std::string block_value_for_text(PD_Document * doc, const char * needle, const char * name)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	pf_Frag * block = nullptr;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux &&
			static_cast<pf_Frag_Strux *>(frag)->getStruxType() == PTX_Block)
			block = frag;
		if (frag->getType() != pf_Frag::PFT_Text || !block)
			continue;
		if (static_cast<pf_Frag_Text *>(frag)->toString().find(needle) == std::string::npos)
			continue;
		return frag_value(doc, block, name);
	}
	return std::string();
}

static std::string first_strux_value(PD_Document * doc, PTStruxType kind, const char * name)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(frag)->getStruxType() != kind)
			continue;
		return frag_value(doc, frag, name);
	}
	return std::string();
}

static std::string cell_property(PD_Document * doc, const char * top, const char * name)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(frag)->getStruxType() != PTX_SectionCell)
			continue;
		if (frag_value(doc, frag, "top-attach") != top)
			continue;
		return frag_value(doc, frag, name);
	}
	return std::string();
}

static int count_strux(PD_Document * doc, PTStruxType kind)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	int count = 0;
	if (!table)
		return 0;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux &&
			static_cast<pf_Frag_Strux *>(frag)->getStruxType() == kind)
			++count;
	}
	return count;
}

static int count_text(const std::string & hay, const char * needle)
{
	const std::string::size_type step = std::strlen(needle);
	int count = 0;
	if (step == 0)
		return 0;
	for (std::string::size_type at = 0; (at = hay.find(needle, at)) != std::string::npos; at += step)
		++count;
	return count;
}

static bool zip_store(GsfOutfile * parent, const char * name, const std::string & bytes)
{
	GsfOutput * child = gsf_outfile_new_child(parent, name, FALSE);
	if (!child)
		return false;
	const bool wrote = gsf_output_write(child, bytes.size(),
		reinterpret_cast<const guint8 *>(bytes.data())) && gsf_output_close(child);
	g_object_unref(child);
	return wrote;
}

static GsfOutfile * zip_dir(GsfOutfile * parent, const char * name)
{
	GsfOutput * child = gsf_outfile_new_child(parent, name, TRUE);
	return child ? GSF_OUTFILE(child) : nullptr;
}

static bool write_docx(const std::string & path, const std::string & document)
{
	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!sink)
		return false;
	GsfOutfile * zip = gsf_outfile_zip_new(sink, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!zip)
	{
		g_object_unref(sink);
		return false;
	}

	const char * types =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const char * rels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const char * docrels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"/>";

	bool ok = zip_store(zip, "[Content_Types].xml", types);
	GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr;
	if (reldir)
	{
		ok = zip_store(reldir, ".rels", rels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;

	GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr;
	if (word)
	{
		ok = zip_store(word, "document.xml", document) && ok;
		GsfOutfile * wordrels = ok ? zip_dir(word, "_rels") : nullptr;
		if (wordrels)
		{
			ok = zip_store(wordrels, "document.xml.rels", docrels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wordrels)) && ok;
			g_object_unref(wordrels);
		}
		else
			ok = false;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	ok = gsf_output_close(sink) && ok;
	g_object_unref(sink);
	return ok;
}

static bool write_docx_parts(const std::string & path,
	const std::string & content_types,
	const std::string & root_rels,
	const std::string & document,
	const std::string & document_rels,
	const std::string & extra_name,
	const std::string & extra_xml,
	const std::string & extra_name2 = std::string(),
	const std::string & extra_xml2 = std::string(),
	const std::string & extra_name3 = std::string(),
	const std::string & extra_xml3 = std::string(),
	const std::string & extra_name4 = std::string(),
	const std::string & extra_xml4 = std::string())
{
	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!sink)
		return false;
	GsfOutfile * zip = gsf_outfile_zip_new(sink, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!zip)
	{
		g_object_unref(sink);
		return false;
	}

	bool ok = zip_store(zip, "[Content_Types].xml", content_types);
	GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr;
	if (reldir)
	{
		ok = zip_store(reldir, ".rels", root_rels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;

	GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr;
	if (word)
	{
		ok = zip_store(word, "document.xml", document) && ok;
		GsfOutfile * wordrels = ok ? zip_dir(word, "_rels") : nullptr;
		if (wordrels)
		{
			ok = zip_store(wordrels, "document.xml.rels", document_rels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wordrels)) && ok;
			g_object_unref(wordrels);
		}
		else
			ok = false;
		if (!extra_name.empty())
			ok = zip_store(word, extra_name.c_str(), extra_xml) && ok;
		if (!extra_name2.empty())
			ok = zip_store(word, extra_name2.c_str(), extra_xml2) && ok;
		if (!extra_name3.empty())
			ok = zip_store(word, extra_name3.c_str(), extra_xml3) && ok;
		if (!extra_name4.empty())
			ok = zip_store(word, extra_name4.c_str(), extra_xml4) && ok;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	ok = gsf_output_close(sink) && ok;
	g_object_unref(sink);
	return ok;
}

static bool write_odt(const std::string & path,
	const std::string & content,
	const std::string & styles = std::string(),
	const std::string & settings = std::string(),
	const std::string & picture = std::string(),
	const std::string & extra_name = std::string(),
	const std::string & extra_bytes = std::string())
{
	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!sink)
		return false;
	GsfOutfile * zip = gsf_outfile_zip_new(sink, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!zip)
	{
		g_object_unref(sink);
		return false;
	}

	std::string manifest =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
		"<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
		"<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>";
	if (!styles.empty())
		manifest += "<manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>";
	if (!settings.empty())
		manifest += "<manifest:file-entry manifest:full-path=\"settings.xml\" manifest:media-type=\"text/xml\"/>";
	if (!picture.empty())
		manifest += "<manifest:file-entry manifest:full-path=\"Pictures/tiny.png\" manifest:media-type=\"image/png\"/>";
	manifest += "</manifest:manifest>";

	bool ok = zip_store(zip, "mimetype", "application/vnd.oasis.opendocument.text");
	GsfOutfile * meta = ok ? zip_dir(zip, "META-INF") : nullptr;
	if (meta)
	{
		ok = zip_store(meta, "manifest.xml", manifest) && ok;
		ok = gsf_output_close(GSF_OUTPUT(meta)) && ok;
		g_object_unref(meta);
	}
	else
		ok = false;
	ok = zip_store(zip, "content.xml", content) && ok;
	if (!styles.empty())
		ok = zip_store(zip, "styles.xml", styles) && ok;
	if (!settings.empty())
		ok = zip_store(zip, "settings.xml", settings) && ok;
	if (!picture.empty())
	{
		GsfOutfile * pictures = ok ? zip_dir(zip, "Pictures") : nullptr;
		if (pictures)
		{
			ok = zip_store(pictures, "tiny.png", picture) && ok;
			ok = gsf_output_close(GSF_OUTPUT(pictures)) && ok;
			g_object_unref(pictures);
		}
		else
			ok = false;
	}
	if (!extra_name.empty())
		ok = zip_store(zip, extra_name.c_str(), extra_bytes) && ok;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	ok = gsf_output_close(sink) && ok;
	g_object_unref(sink);
	return ok;
}

static int count_images(PD_Document * doc)
{
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	int count = 0;
	if (!table)
		return 0;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Object &&
			static_cast<pf_Frag_Object *>(frag)->getObjectType() == PTO_Image)
			++count;
	}
	return count;
}

static bool insert_cell(PD_Document * doc, int left, int right, int top, int bot, const char * text, const char * botColor)
{
	PP_PropertyVector props = {
		"left-attach", std::to_string(left),
		"right-attach", std::to_string(right),
		"top-attach", std::to_string(top),
		"bot-attach", std::to_string(bot)
	};
	if (botColor)
	{
		props.push_back("bot-color");
		props.push_back(botColor);
		props.push_back("bot-style");
		props.push_back("1");
	}
	pf_Frag_Strux * cell = nullptr;
	return doc->insertStrux(document_end(doc), PTX_SectionCell, PP_NOPROPS, props, &cell) &&
		cell != nullptr &&
		doc->insertStrux(document_end(doc), PTX_Block) &&
		doc->insertSpan(document_end(doc), std::string(text)) &&
		doc->insertStrux(document_end(doc), PTX_EndCell);
}

static bool fo_min_height_non_negative(const std::string & xml)
{
	const std::string key = "fo:min-height=\"";
	std::string::size_type at = 0;
	while ((at = xml.find(key, at)) != std::string::npos)
	{
		at += key.size();
		while (at < xml.size() && std::isspace(static_cast<unsigned char>(xml[at])))
			++at;
		if (at < xml.size() && xml[at] == '-')
			return false;
	}
	return true;
}

}

TFTEST_MAIN("ABW, RTF, DOC, DOCX and ODT exporters are available")
{
	TFPASS(exporter_known(".abw"));
	TFPASS(exporter_known(".rtf"));
	TFPASS(exporter_known(".doc"));
	ensure_plugin(".docx", "openxml");
	ensure_plugin(".odt", "opendocument");
	TFPASS(exporter_known(".docx"));
	TFPASS(exporter_known(".odt"));
}

TFTEST_MAIN("Reference ABW, RTF, DOC and ODT files keep their text")
{
	std::string path;
	std::string text;

	TFPASS(TF_Test::ensure_test_data("/test/auto/hello.dat.1.abw", path));
	if (load_text(path, text))
		TFPASS(text.find("Hello World") != std::string::npos);

	TFPASS(TF_Test::ensure_test_data("/test/wp/rtftest.rtf", path));
	if (load_text(path, text))
		TFPASS(text.find("blah blah blah") != std::string::npos);

	TFPASS(TF_Test::ensure_test_data("/test/wp/Word97Test.doc", path));
	if (load_text(path, text))
		TFPASS(text.find("Richard Of York") != std::string::npos);

	ensure_plugin(".odt", "opendocument");
	TFPASS(TF_Test::ensure_test_data("/test/wp/odt/parawithid/document.odt", path));
	if (load_text(path, text))
	{
		TFPASS(text.find("This entire paragraph is linked") != std::string::npos);
		TFPASS(text.find("Barry") != std::string::npos);
	}

	TFPASS(TF_Test::ensure_test_data("/test/wp/odt/external/external.odt", path));
	if (load_text(path, text))
	{
		TFPASS(text.find("Both the Senarios and RDF data") != std::string::npos);
		TFPASS(text.find("Some extra matter at the end of document") != std::string::npos);
	}
}

TFTEST_MAIN("Plain text survives two round trips in ABW, RTF, DOC, DOCX and ODT")
{
	TFPASS(round_trip(".abw", nullptr));
	TFPASS(round_trip(".rtf", nullptr));
	TFPASS(round_trip(".doc", nullptr));
	TFPASS(round_trip(".docx", "openxml"));
	TFPASS(round_trip(".odt", "opendocument"));
}

TFTEST_MAIN("ODT header, footer and images share one package path")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	if (!TFPASS(doc->createDataItem("1", false, tiny_png(), "image/png", nullptr)) ||
		!TFPASS(doc->createDataItem("2", false, tiny_png(), "image/png", nullptr)))
	{
		doc->unref();
		return;
	}

	const PP_PropertyVector imageAtts = {"dataid", "1"};
	const PP_PropertyVector imageProps = {"width", "1in", "height", "1in"};
	const PT_DocPosition body = first_block_content(doc);
	if (!TFPASS(doc->insertObject(body, PTO_Image, imageAtts, imageProps)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * frame = nullptr;
	const PP_PropertyVector frameAtts = {"strux-image-dataid", "2"};
	const PP_PropertyVector frameProps = {
		"frame-type", "image",
		"frame-width", "1in",
		"frame-height", "1in",
		"position-to", "block-above-text",
		"xpos", "0in",
		"ypos", "0in"
	};
	if (!TFPASS(doc->insertStrux(first_strux(doc, PTX_Block), PTX_SectionFrame, frameAtts, frameProps, &frame)) ||
		!TFPASS(frame != nullptr) ||
		!TFPASS(doc->insertStrux(frame->getPos() + frame->getLength(), PTX_EndFrame)))
	{
		doc->unref();
		return;
	}

	const PP_PropertyVector sectionAtts = {"header", "1", "footer", "2"};
	const PP_PropertyVector sectionProps = {
		"page-margin-top", "1in",
		"page-margin-header", "0.5in",
		"page-margin-bottom", "1in",
		"page-margin-footer", "0.5in"
	};
	if (!TFPASS(doc->changeStruxFmt(PTC_AddFmt, first_strux(doc, PTX_Section), first_strux(doc, PTX_Section),
		sectionAtts, sectionProps, PTX_Section)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * header = nullptr;
	const PP_PropertyVector headerAtts = {"type", "header", "id", "1"};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &header)) ||
		!TFPASS(header != nullptr))
	{
		doc->unref();
		return;
	}
	const PT_DocPosition headerAt = header->getPos() + header->getLength();
	if (!TFPASS(doc->insertStrux(headerAt, PTX_Block)) ||
		!TFPASS(doc->insertSpan(headerAt + 1, std::string("EnteteImage"))) ||
		!TFPASS(doc->insertObject(headerAt + 1 + 11, PTO_Image, imageAtts, imageProps)))
	{
		doc->unref();
		return;
	}
	pf_Frag_Strux * headerFrame = nullptr;
	if (!TFPASS(doc->insertStrux(headerAt + 13, PTX_SectionFrame, frameAtts, frameProps, &headerFrame)) ||
		!TFPASS(headerFrame != nullptr) ||
		!TFPASS(doc->insertStrux(headerFrame->getPos() + headerFrame->getLength(), PTX_EndFrame)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * footer = nullptr;
	const PP_PropertyVector footerAtts = {"type", "footer", "id", "2"};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, footerAtts, PP_NOPROPS, &footer)) ||
		!TFPASS(footer != nullptr))
	{
		doc->unref();
		return;
	}
	const PT_DocPosition footerAt = footer->getPos() + footer->getLength();
	if (!TFPASS(doc->insertStrux(footerAt, PTX_Block)) ||
		!TFPASS(doc->insertSpan(footerAt + 1, std::string("PiedTexte"))))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtimg", ".odt");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK) || !is_office_odt(path))
	{
		std::remove(path.c_str());
		return;
	}

	GError * error = nullptr;
	GsfInput * input = gsf_input_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfInfile * zip = input ? gsf_infile_zip_new(input, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	const std::string content = zip ? zip_read(zip, "content.xml") : std::string();
	const std::string styles = zip ? zip_read(zip, "styles.xml") : std::string();
	const bool packaged =
		TFPASS(zip != nullptr) &&
		TFPASS(zip_has(zip, "Pictures/1.png")) &&
		TFPASS(zip_has(zip, "Pictures/2.png")) &&
		TFPASS(content.find("xlink:href=\"Pictures/1.png\"") != std::string::npos) &&
		TFPASS(content.find("xlink:href=\"Pictures/2.png\"") != std::string::npos) &&
		TFPASS(styles.find("<style:header>") != std::string::npos) &&
		TFPASS(styles.find("EnteteImage") != std::string::npos) &&
		TFPASS(styles.find("xlink:href=\"Pictures/1.png\"") != std::string::npos) &&
		TFPASS(styles.find("xlink:href=\"Pictures/2.png\"") != std::string::npos) &&
		TFPASS(styles.find("text:anchor-type=\"page\"") == std::string::npos) &&
		TFPASS(styles.find("<style:footer>") != std::string::npos) &&
		TFPASS(styles.find("PiedTexte") != std::string::npos) &&
		TFPASS(styles.find("fo:min-height=") != std::string::npos) &&
		TFPASS(styles.find("style:dynamic-spacing=\"true\"") != std::string::npos) &&
		TFPASS(odt_header_footer_frames_in_paragraphs(styles));
	if (zip)
		g_object_unref(zip);
	if (input)
		g_object_unref(input);
	std::remove(path.c_str());
	TFPASS(packaged);
}

TFTEST_MAIN("PDF export keeps header, body and footer on one page")
{
	if (!exporter_known(".pdf"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	const PT_DocPosition body = first_block_content(doc);
	if (!TFPASS(doc->insertSpan(body, std::string("CorpsPdf"))))
	{
		doc->unref();
		return;
	}

	const PP_PropertyVector sectionAtts = {"header", "1", "footer", "2"};
	const PP_PropertyVector sectionProps = {
		"page-margin-top", "1in",
		"page-margin-header", "0.5in",
		"page-margin-bottom", "1in",
		"page-margin-footer", "0.5in"
	};
	if (!TFPASS(doc->changeStruxFmt(PTC_AddFmt, first_strux(doc, PTX_Section), first_strux(doc, PTX_Section),
		sectionAtts, sectionProps, PTX_Section)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * header = nullptr;
	const PP_PropertyVector headerAtts = {"type", "header", "id", "1"};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &header)) ||
		!TFPASS(header != nullptr))
	{
		doc->unref();
		return;
	}
	const PT_DocPosition headerAt = header->getPos() + header->getLength();
	if (!TFPASS(doc->insertStrux(headerAt, PTX_Block)) ||
		!TFPASS(doc->insertSpan(headerAt + 1, std::string("EntetePdf"))))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * footer = nullptr;
	const PP_PropertyVector footerAtts = {"type", "footer", "id", "2"};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionHdrFtr, footerAtts, PP_NOPROPS, &footer)) ||
		!TFPASS(footer != nullptr))
	{
		doc->unref();
		return;
	}
	const PT_DocPosition footerAt = footer->getPos() + footer->getLength();
	if (!TFPASS(doc->insertStrux(footerAt, PTX_Block)) ||
		!TFPASS(doc->insertSpan(footerAt + 1, std::string("PiedPdf"))))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtpdf", ".pdf");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	gchar * contents = nullptr;
	gsize length = 0;
	GError * error = nullptr;
	const bool loaded = g_file_get_contents(path.c_str(), &contents, &length, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	const std::string bytes = loaded ? std::string(contents, length) : std::string();
	g_free(contents);
	std::remove(path.c_str());

	const std::string decoded = pdf_inflate_streams(bytes);
	int declared = pdf_declared_pages(decoded);
	if (declared < 0)
		declared = pdf_declared_pages(bytes);
	if (declared < 0)
	{
		const int pages = pdf_page_count(decoded);
		declared = pages > 0 ? pages : pdf_page_count(bytes);
	}
	TFPASS(bytes.compare(0, 5, "%PDF-") == 0);
	TFPASSEQ(declared, 1);
	TFPASS(pdf_has_text(bytes, "EntetePdf"));
	TFPASS(pdf_has_text(bytes, "CorpsPdf"));
	TFPASS(pdf_has_text(bytes, "PiedPdf"));
}

TFTEST_MAIN("DOCX export keeps header, body and footer in separate parts")
{
	ensure_plugin(".docx", "openxml");
	if (!exporter_known(".docx"))
		return;

	PD_Document * doc = header_footer_document("CorpsDocx", "EnteteDocx", "PiedDocx");
	if (!TFPASS(doc != nullptr))
		return;

	const std::string path = UT_createTmpFile("fmtdocx", ".docx");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}

	TFPASS(zip_has(zip, "[Content_Types].xml"));
	TFPASS(zip_has(zip, "word/document.xml"));
	TFPASS(zip_has(zip, "word/styles.xml"));
	TFPASS(zip_has(zip, "word/_rels/document.xml.rels"));

	const std::string document = zip_read(zip, "word/document.xml");
	const std::string styles = zip_read(zip, "word/styles.xml");
	const std::string rels = zip_read(zip, "word/_rels/document.xml.rels");
	std::string sect;
	const bool final_sect = docx_final_body_sectpr(document, sect);
	const std::string header_target = docx_relation_target(rels, "/header");
	const std::string footer_target = docx_relation_target(rels, "/footer");
	const std::string header_path = docx_target_path(header_target);
	const std::string footer_path = docx_target_path(footer_target);

	TFPASS(final_sect);
	TFPASS(final_sect && sect.find("w:val=\"continuous\"") == std::string::npos);
	TFPASS(docx_run_before_paragraph_defaults(styles));
	TFPASS(document.find("CorpsDocx") != std::string::npos);
	TFPASS(!header_target.empty() && zip_has(zip, header_path));
	TFPASS(!footer_target.empty() && zip_has(zip, footer_path));
	TFPASS(!header_path.empty() && zip_read(zip, header_path).find("EnteteDocx") != std::string::npos);
	TFPASS(!footer_path.empty() && zip_read(zip, footer_path).find("PiedDocx") != std::string::npos);

	package_close(input, zip);
	std::remove(path.c_str());
}

TFTEST_MAIN("ODT export keeps header and footer in the styles and the body in content")
{
	ensure_plugin(".odt", "opendocument");
	if (!exporter_known(".odt"))
		return;

	PD_Document * doc = header_footer_document("CorpsOdt", "EnteteOdt", "PiedOdt");
	if (!TFPASS(doc != nullptr))
		return;

	const std::string path = UT_createTmpFile("fmtodt", ".odt");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}

	const std::string content = zip_read(zip, "content.xml");
	const std::string styles = zip_read(zip, "styles.xml");
	std::string header;
	std::string footer;
	std::string::size_type header_after = 0;
	std::string::size_type footer_after = 0;
	const bool has_header = markup_inner(styles, "style:header", 0, header, header_after);
	const bool has_footer = markup_inner(styles, "style:footer", 0, footer, footer_after);

	TFPASS(zip_has(zip, "mimetype"));
	TFPASS(zip_has(zip, "content.xml"));
	TFPASS(zip_has(zip, "styles.xml"));
	TFPASS(zip_has(zip, "META-INF/manifest.xml"));
	TFPASS(content.find("CorpsOdt") != std::string::npos);
	TFPASS(has_header && header.find("EnteteOdt") != std::string::npos);
	TFPASS(has_footer && footer.find("PiedOdt") != std::string::npos);
	TFPASS(has_header && markup_has_text(header));
	TFPASS(fo_min_height_non_negative(styles));
	TFPASS(odt_header_footer_frames_in_paragraphs(styles));

	package_close(input, zip);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps the header text in WordDocument")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = header_footer_document("CorpsDoc", "EnteteDoc", "PiedDoc");
	if (!TFPASS(doc != nullptr))
		return;

	const std::string path = UT_createTmpFile("fmthdr", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}

	GsfInput * word_stream = gsf_infile_child_by_name(ole, "WordDocument");
	GsfInput * table_stream = gsf_infile_child_by_name(ole, "1Table");
	TFPASS(word_stream != nullptr);
	TFPASS(table_stream != nullptr);
	if (word_stream)
		g_object_unref(word_stream);
	if (table_stream)
		g_object_unref(table_stream);

	const std::string word = ole_read(ole, "WordDocument");
	const std::string table = ole_read(ole, "1Table");
	TFPASS(word.find(utf16_ascii("CorpsDoc")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("EnteteDoc")) != std::string::npos);
	const unsigned ccp_text = word.size() >= FMT_CCP_TEXT + 4 ? le32(word, FMT_CCP_TEXT) : 0;
	const unsigned ccp_hdd = word.size() >= FMT_CCP_HDD + 4 ? le32(word, FMT_CCP_HDD) : 0;
	TFPASS(ccp_hdd > 0);
	// MS-DOC 2.8.22 PlcfHdd: 12 stories => 14 CPs (56 bytes), penultimate CP == ccpHdd.
	const unsigned hdd_at = word.size() >= 0x9A + 12 * 8 ? le32(word, 0x9A + 11 * 8) : 0;
	const unsigned hdd_len = word.size() >= 0x9A + 12 * 8 ? le32(word, 0x9A + 11 * 8 + 4) : 0;
	TFPASS(hdd_len == 14 * 4);
	TFPASS(hdd_at + hdd_len <= table.size() && le32(table, hdd_at + 12 * 4) == ccp_hdd);
	// MS-DOC 2.8.35 PlcPcd: last CP == ccpText + ccpHdd + 1 when ccpHdd > 0.
	const unsigned clx_at = word.size() >= 0x9A + 34 * 8 ? le32(word, 0x9A + 33 * 8) : 0;
	const unsigned clx_len = word.size() >= 0x9A + 34 * 8 ? le32(word, 0x9A + 33 * 8 + 4) : 0;
	TFPASS(clx_len >= 13 && clx_at + clx_len <= table.size() && le32(table, clx_at + 9) == ccp_text + ccp_hdd + 1);
	// fComplex is bit 2 of the FibBase flags word at 0x0A.
	TFPASS(word.size() >= 0x0C && (le16(word, 0x0A) & 0x0004u) == 0);

	package_close(input, ole);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps a table grid and the document fonts")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	const PT_DocPosition body = first_block_content(doc);
	const std::string styled = "PoliceCourier";
	if (!TFPASS(doc->insertSpan(body, styled)))
	{
		doc->unref();
		return;
	}
	const PP_PropertyVector spanProps = {"font-family", "Courier New"};
	if (!TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + static_cast<PT_DocPosition>(styled.size()),
		PP_NOPROPS, spanProps)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * table = nullptr;
	const PP_PropertyVector tableProps = {
		"table-column-props", "2in/3in/"
	};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable, PP_NOPROPS, tableProps, &table)) ||
		!TFPASS(table != nullptr))
	{
		doc->unref();
		return;
	}
	for (int r = 0; r < 2; ++r)
	{
		for (int c = 0; c < 2; ++c)
		{
			pf_Frag_Strux * cell = nullptr;
			const PP_PropertyVector cellProps = {
				"left-attach", std::to_string(c),
				"right-attach", std::to_string(c + 1),
				"top-attach", std::to_string(r),
				"bot-attach", std::to_string(r + 1)
			};
			const std::string label = (r == 0 && c == 0) ? std::string("CelluleA") : std::string("Cellule");
			if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell, PP_NOPROPS, cellProps, &cell)) ||
				!TFPASS(cell != nullptr) ||
				!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
				!TFPASS(doc->insertSpan(document_end(doc), label)) ||
				!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)))
			{
				doc->unref();
				return;
			}
		}
	}
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtdoctable", ".doc");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}
	const std::string word = ole_read(ole, "WordDocument");
	const std::string fontTable = ole_read(ole, "1Table");
	const unsigned fcMin = word.size() >= 0x20 ? le32(word, 0x18) : 0;
	const unsigned fcMac = word.size() >= 0x20 ? le32(word, 0x1C) : 0;
	const std::string main = (fcMac > fcMin && fcMac <= word.size()) ? word.substr(fcMin, fcMac - fcMin) : std::string();
	TFPASS(main.find(utf16_ascii("CelluleA")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("CelluleA") + std::string("\x07\x00", 2)) != std::string::npos);
	TFPASS(fontTable.find(utf16_ascii("Courier New")) != std::string::npos);
	const std::string::size_type tdef = word.find(std::string("\x08\xD6", 2));
	TFPASS(tdef != std::string::npos && tdef + 4 <= word.size());
	// MS-DOC 2.9.299 TDefTableOperand: cb = 1 + (1 + (n+1)*2 + n*20) = 48 for 2 columns.
	if (tdef != std::string::npos && tdef + 4 <= word.size())
		TFPASSEQ(le16(word, static_cast<unsigned>(tdef + 2)), 48u);
	TFPASS(word.find(std::string("\x4F\x4A", 2)) != std::string::npos);
	const unsigned fontAt = word.size() >= 0x9A + 16 * 8 ? le32(word, 0x9A + 15 * 8) : 0;
	const unsigned fontLen = word.size() >= 0x9A + 16 * 8 ? le32(word, 0x9A + 15 * 8 + 4) : 0;
	TFPASS(fontLen >= 4 && fontAt + fontLen <= fontTable.size() &&
		le16(fontTable, fontAt) >= 2 && le16(fontTable, fontAt + 2) == 0);

	package_close(input, ole);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOCX export keeps a body image in word/media")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	const PP_PropertyVector imageAtts = {"dataid", "1"};
	const PP_PropertyVector imageProps = {"width", "1in", "height", "1in"};
	if (!TFPASS(doc->createDataItem("1", false, tiny_png(), "image/png", nullptr)) ||
		!TFPASS(doc->insertObject(first_block_content(doc), PTO_Image, imageAtts, imageProps)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtimg", ".docx");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}

	const std::string document = zip_read(zip, "word/document.xml");
	const std::string rels = zip_read(zip, "word/_rels/document.xml.rels");
	const std::string target = docx_relation_target(rels, "/image");
	TFPASS(document.find("a:blip") != std::string::npos);
	TFPASS(document.find("r:embed=") != std::string::npos);
	TFPASS(document.find("<a:stretch><a:fillRect/></a:stretch>") != std::string::npos);
	TFPASS(target.compare(0, 6, "media/") == 0);
	TFPASS(zip_has(zip, std::string("word/") + target));
	const std::string media = zip_read(zip, std::string("word/") + target);
	TFPASS(media.size() >= 8 && static_cast<unsigned char>(media[0]) == 137 && media.compare(1, 3, "PNG") == 0);

	package_close(input, zip);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOCX export keeps the position of a body image")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	if (!TFPASS(doc->createDataItem("1", false, tiny_png(), "image/png", nullptr)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * columnFrame = nullptr;
	const PP_PropertyVector columnAtts = {"strux-image-dataid", "1"};
	const PP_PropertyVector columnProps = {
		"frame-type", "image",
		"frame-width", "1in",
		"frame-height", "1in",
		"position-to", "column-above-text",
		"frame-col-xpos", "1.5in",
		"frame-col-ypos", "2in",
		"wrap-mode", "wrapped-both"
	};
	pf_Frag_Strux * blockFrame = nullptr;
	const PP_PropertyVector blockProps = {
		"frame-type", "image",
		"frame-width", "1in",
		"frame-height", "1in",
		"position-to", "block-above-text",
		"xpos", "0.5in",
		"ypos", "-0.25in",
		"wrap-mode", "wrapped-both"
	};
	if (!TFPASS(doc->insertStrux(first_strux(doc, PTX_Block), PTX_SectionFrame, columnAtts, columnProps, &columnFrame)) ||
		!TFPASS(columnFrame != nullptr) ||
		!TFPASS(doc->insertStrux(columnFrame->getPos() + columnFrame->getLength(), PTX_EndFrame)) ||
		!TFPASS(doc->insertStrux(first_strux(doc, PTX_Block), PTX_SectionFrame, columnAtts, blockProps, &blockFrame)) ||
		!TFPASS(blockFrame != nullptr) ||
		!TFPASS(doc->insertStrux(blockFrame->getPos() + blockFrame->getLength(), PTX_EndFrame)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtpos", ".docx");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}

	const std::string document = zip_read(zip, "word/document.xml");
	// 1.5in and 2in from the column, and 0.5in / -0.25in from the paragraph.
	TFPASS(document.find("relativeFrom=\"column\"") != std::string::npos);
	TFPASS(document.find("relativeFrom=\"margin\"") != std::string::npos);
	TFPASS(document.find("relativeFrom=\"paragraph\"") != std::string::npos);
	TFPASS(document.find(">1371600<") != std::string::npos);
	TFPASS(document.find(">1828800<") != std::string::npos);
	TFPASS(document.find(">457200<") != std::string::npos);
	TFPASS(document.find(">-228600<") != std::string::npos);

	package_close(input, zip);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps the header text and an inline image")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = header_footer_document("CorpsImage", "EnteteImage", "PiedImage");
	if (!TFPASS(doc != nullptr))
		return;
	if (!TFPASS(doc->createDataItem("imgbody", false, tiny_png(), "image/png", nullptr)) ||
		!TFPASS(doc->createDataItem("imghdr", false, tiny_png(), "image/png", nullptr)))
	{
		doc->unref();
		return;
	}

	PT_DocPosition header_at = 0;
	pt_PieceTable * table = doc->getPieceTable();
	bool seen_header = false;
	for (pf_Frag * frag = table ? table->getFragments().getFirst() : nullptr; frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		pf_Frag_Strux * strux = static_cast<pf_Frag_Strux *>(frag);
		if (strux->getStruxType() == PTX_SectionHdrFtr)
			seen_header = true;
		else if (seen_header && strux->getStruxType() == PTX_Block)
		{
			header_at = strux->getPos() + strux->getLength();
			break;
		}
	}
	const PP_PropertyVector bodyAtts = {"dataid", "imgbody"};
	const PP_PropertyVector headerAtts = {"dataid", "imghdr"};
	const PP_PropertyVector imageProps = {"width", "1in", "height", "1in"};
	if (!TFPASS(header_at != 0) ||
		!TFPASS(doc->insertObject(header_at, PTO_Image, headerAtts, imageProps)) ||
		!TFPASS(doc->insertObject(first_block_content(doc), PTO_Image, bodyAtts, imageProps)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtimg", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}

	const std::string word = ole_read(ole, "WordDocument");
	const std::string table_bytes = ole_read(ole, "1Table");
	const std::string data = ole_read(ole, "Data");
	TFPASS(word.find(utf16_ascii("EnteteImage")) != std::string::npos);
	TFPASS(word.size() >= FMT_CCP_HDD + 4 && le32(word, FMT_CCP_HDD) > 0);
	TFPASS(word.size() >= 0x0C && (le16(word, 0x0A) & 0x0004u) == 0);

	const unsigned ccp_text = le32(word, FMT_CCP_TEXT);
	const unsigned ccp_hdd = le32(word, FMT_CCP_HDD);
	unsigned image_chars = 0;
	if (word.size() >= 0x800 + (ccp_text + ccp_hdd) * 2)
	{
		for (unsigned i = 0; i < ccp_text + ccp_hdd; ++i)
		{
			if (le16(word, 0x800 + i * 2) == 0x0001)
				++image_chars;
		}
	}
	TFPASS(image_chars >= 2);

	const unsigned sed_at = le32(word, 0x9A + 6 * 8);
	const unsigned fc_sepx = le32(table_bytes, sed_at + 10);
	const unsigned sepx_len = le16(word, fc_sepx);
	bool header_flag = false;
	if (fc_sepx + 2 + sepx_len <= word.size())
	{
		for (unsigned i = 0; i + 3 <= sepx_len; ++i)
		{
			if (le16(word, fc_sepx + 2 + i) != 0x3014)
				continue;
			const unsigned flags = static_cast<unsigned char>(word[fc_sepx + 4 + i]);
			header_flag = (flags & 0x0A) == 0x0A;
			break;
		}
	}
	TFPASS(header_flag);

	TFPASS(data.size() >= 0x44 && le16(data, 4) == 0x44 && le16(data, 6) == 0x64);
	const std::string::size_type first_png = data.find("\x89PNG");
	const std::string::size_type second_png = first_png == std::string::npos ? std::string::npos : data.find("\x89PNG", first_png + 4);
	TFPASS(second_png != std::string::npos);

	package_close(input, ole);
	std::remove(path.c_str());
}

TFTEST_MAIN("ODT export writes valid table styles, positioned images, text formatting and ISO dates")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	doc->setMetaDataProp(PD_META_KEY_DATE, "Sun Nov 22 17:00:00 2026\n");
	doc->setMetaDataProp(PD_META_KEY_DATE_LAST_CHANGED, "Mon Nov 23 08:15:30 2026");

	if (!TFPASS(doc->createDataItem("img1", false, tiny_png(), "image/png", nullptr)))
	{
		doc->unref();
		return;
	}

	// Floating image before first paragraph (mirrors AbiWord's piece table order).
	pf_Frag_Strux * frame = nullptr;
	const PP_PropertyVector frameAtts = {"strux-image-dataid", "img1"};
	const PP_PropertyVector frameProps = {
		"frame-type", "image",
		"frame-width", "1.5in",
		"frame-height", "1in",
		"position-to", "column-above-text",
		"frame-col-xpos", "1.25in",
		"frame-col-ypos", "0.75in",
		"wrap-mode", "wrapped-both"
	};
	if (!TFPASS(doc->insertStrux(first_strux(doc, PTX_Block), PTX_SectionFrame, frameAtts, frameProps, &frame)) ||
		!TFPASS(frame != nullptr) ||
		!TFPASS(doc->insertStrux(frame->getPos() + frame->getLength(), PTX_EndFrame)))
	{
		doc->unref();
		return;
	}

	const PT_DocPosition body = first_block_content(doc);
	const std::string text = "SurligneSouligne";
	if (!TFPASS(doc->insertSpan(body, text)))
	{
		doc->unref();
		return;
	}
	const PP_PropertyVector spanProps = {
		"bgcolor", "ffff00",
		"text-decoration", "underline line-through"
	};
	if (!TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + static_cast<PT_DocPosition>(text.size()),
		PP_NOPROPS, spanProps)))
	{
		doc->unref();
		return;
	}

	// Insert a 2x2 table with explicit column widths and cell background.
	pf_Frag_Strux * table = nullptr;
	const PP_PropertyVector tableProps = {
		"table-column-props", "2in/3in/",
		"table-row-heights", "0.5in/0.5in/"
	};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable, PP_NOPROPS, tableProps, &table)) ||
		!TFPASS(table != nullptr))
	{
		doc->unref();
		return;
	}
	for (int r = 0; r < 2; ++r)
	{
		for (int c = 0; c < 2; ++c)
		{
			pf_Frag_Strux * cell = nullptr;
			const PP_PropertyVector cellProps = {
				"left-attach", std::to_string(c),
				"right-attach", std::to_string(c + 1),
				"top-attach", std::to_string(r),
				"bot-attach", std::to_string(r + 1),
				"background-color", "eeeeee"
			};
			if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell, PP_NOPROPS, cellProps, &cell)) ||
				!TFPASS(cell != nullptr) ||
				!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
				!TFPASS(doc->insertSpan(document_end(doc), std::string("Cell"))) ||
				!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)))
			{
				doc->unref();
				return;
			}
		}
	}
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtodtfull", ".odt");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK) || !is_office_odt(path))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}

	const std::string content = zip_read(zip, "content.xml");
	const std::string meta = zip_read(zip, "meta.xml");

	TFPASS(meta.find("<meta:creation-date>2026-11-22T17:00:00</meta:creation-date>") != std::string::npos);
	TFPASS(meta.find("<dc:date>2026-11-23T08:15:30</dc:date>") != std::string::npos);

	TFPASS(content.find("<text:section") == std::string::npos);
	TFPASS(content.find("fo:background-color=\"#ffff00\"") != std::string::npos);
	TFPASS(content.find("style:text-underline-type=\"single\"") != std::string::npos);
	TFPASS(content.find("style:text-underline-style=\"solid\"") != std::string::npos);
	TFPASS(content.find("style:text-line-through-type=\"single\"") != std::string::npos);
	TFPASS(content.find("style:text-line-through-style=\"solid\"") != std::string::npos);

	// Positioned image must declare from-left/from-top and page-content coordinates.
	TFPASS(content.find("style:horizontal-pos=\"from-left\"") != std::string::npos);
	TFPASS(content.find("style:vertical-pos=\"from-top\"") != std::string::npos);
	TFPASS(content.find("style:horizontal-rel=\"page-content\"") != std::string::npos);
	TFPASS(content.find("style:vertical-rel=\"page-content\"") != std::string::npos);
	TFPASS(content.find("style:wrap=\"parallel\"") != std::string::npos);
	TFPASS(content.find("svg:x=\"1.25in\"") != std::string::npos);
	TFPASS(content.find("svg:y=\"0.75in\"") != std::string::npos);

	// Table column/row/cell style names must match their NCName definitions.
	TFPASS(content.find("table:border-model=\"collapsing\"") != std::string::npos);
	TFPASS(content.find("style:name=\"Table1-col1\"") != std::string::npos);
	TFPASS(content.find("table:style-name=\"Table1-col1\"") != std::string::npos);
	TFPASS(content.find("style:name=\"Table1-row1\"") != std::string::npos);
	TFPASS(content.find("table:style-name=\"Table1-row1\"") != std::string::npos);
	TFPASS(content.find("style:name=\"Table1-col1-row1\"") != std::string::npos);
	TFPASS(content.find("table:style-name=\"Table1-col1-row1\"") != std::string::npos);
	TFPASS(content.find("table:style-name=\"Table1.col1\"") == std::string::npos);
	TFPASS(content.find("table:style-name=\"Table1_col1_row1\"") == std::string::npos);

	package_close(input, zip);
	std::remove(path.c_str());
}

TFTEST_MAIN("PDF export embeds images, textbox frames, metadata and flushes cleanly")
{
	if (!exporter_known(".pdf"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	doc->setMetaDataProp(PD_META_KEY_TITLE, "TitrePdf");
	doc->setMetaDataProp(PD_META_KEY_CREATOR, "AuteurPdf");
	doc->setMetaDataProp(PD_META_KEY_DATE, "Sun Nov 22 17:00:00 2026\n");

	if (!TFPASS(doc->createDataItem("pdfimg", false, tiny_png(), "image/png", nullptr)))
	{
		doc->unref();
		return;
	}

	const PT_DocPosition body = first_block_content(doc);
	const PP_PropertyVector imgAtts = {"dataid", "pdfimg"};
	const PP_PropertyVector imgProps = {"width", "1in", "height", "1in"};
	if (!TFPASS(doc->insertSpan(body, std::string("CorpsPdfImg"))) ||
		!TFPASS(doc->insertObject(body + 11, PTO_Image, imgAtts, imgProps)))
	{
		doc->unref();
		return;
	}

	pf_Frag_Strux * tb = nullptr;
	const PP_PropertyVector tbProps = {
		"frame-type", "textbox",
		"frame-width", "2in",
		"frame-height", "1in",
		"position-to", "column-above-text",
		"frame-col-xpos", "0.5in",
		"frame-col-ypos", "2in"
	};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionFrame, PP_NOPROPS, tbProps, &tb)) ||
		!TFPASS(tb != nullptr) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("CadrePdf"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndFrame)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtpdfimg", ".pdf");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	gchar * contents = nullptr;
	gsize length = 0;
	GError * error = nullptr;
	const bool loaded = g_file_get_contents(path.c_str(), &contents, &length, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	const std::string bytes = loaded ? std::string(contents, length) : std::string();
	g_free(contents);
	std::remove(path.c_str());

	const std::string decoded = pdf_inflate_streams(bytes);
	int declared = pdf_declared_pages(decoded);
	if (declared < 0)
		declared = pdf_declared_pages(bytes);
	if (declared < 0)
	{
		const int pages = pdf_page_count(decoded);
		declared = pages > 0 ? pages : pdf_page_count(bytes);
	}

	TFPASS(bytes.compare(0, 5, "%PDF-") == 0);
	TFPASS(bytes.find("%%EOF") != std::string::npos);
	TFPASSEQ(declared, 1);
	TFPASS(bytes.find("/Subtype /Image") != std::string::npos || decoded.find("/Subtype /Image") != std::string::npos);
	TFPASS(pdf_has_text(bytes, "CorpsPdfImg"));
	TFPASS(pdf_has_text(bytes, "CadrePdf"));
}

TFTEST_MAIN("DOC export keeps footnotes, annotations and a second section")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("CorpsNote"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionFootnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("NotePied"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndFootnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionEndnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("NoteFin"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndEndnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionAnnotation)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("NoteMarge"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndAnnotation)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Section)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("SectionB"))))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtnote", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}

	const std::string word = ole_read(ole, "WordDocument");
	const std::string table = ole_read(ole, "1Table");
	const unsigned ccp_text = word.size() >= 0x50 ? le32(word, 0x4C) : 0;
	const unsigned ccp_ftn = word.size() >= 0x54 ? le32(word, 0x50) : 0;
	const unsigned ccp_hdd = word.size() >= 0x58 ? le32(word, 0x54) : 0;
	const unsigned ccp_atn = word.size() >= 0x60 ? le32(word, 0x5C) : 0;
	const unsigned ccp_edn = word.size() >= 0x64 ? le32(word, 0x60) : 0;
	const std::string main = (word.size() >= 0x800 + ccp_text * 2)
		? word.substr(0x800, ccp_text * 2) : std::string();

	TFPASS(word.find(utf16_ascii("NotePied")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("NoteFin")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("NoteMarge")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("CorpsNote")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("SectionB")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("NotePied")) == std::string::npos);
	TFPASS(main.find(std::string("\x02\x00", 2)) != std::string::npos);
	TFPASS(main.find(std::string("\x05\x00", 2)) != std::string::npos);
	TFPASS(ccp_text > 0 && ccp_ftn > 0 && ccp_atn > 0 && ccp_edn > 0 && ccp_hdd == 0);
	// One note: (1 + 1) CPs and one 2-byte FRD, or one 30-byte ATRD.
	TFPASS(word.size() >= 0x9A + 3 * 8 && le32(word, 0x9A + 2 * 8 + 4) == 10);
	// One footnote: n+2 CPs in PlcffndTxt.
	TFPASS(word.size() >= 0x9A + 4 * 8 && le32(word, 0x9A + 3 * 8 + 4) == 12);
	TFPASS(word.size() >= 0x9A + 5 * 8 && le32(word, 0x9A + 4 * 8 + 4) == 38);
	TFPASS(word.size() >= 0x9A + 47 * 8 && le32(word, 0x9A + 46 * 8 + 4) == 10);
	// Two sections: 3 CPs and 2 SED entries of 12 bytes.
	TFPASS(word.size() >= 0x9A + 7 * 8 && le32(word, 0x9A + 6 * 8 + 4) == 36);
	const unsigned clx_at = word.size() >= 0x9A + 34 * 8 ? le32(word, 0x9A + 33 * 8) : 0;
	TFPASS(clx_at + 13 <= table.size() &&
		le32(table, clx_at + 9) == ccp_text + ccp_ftn + ccp_atn + ccp_edn + 1);

	package_close(input, ole);
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps a TOC field, frame text and a margin note")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("CorpsToc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTOC)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("EntreeToc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTOC)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionFrame)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("CadreTexte"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndFrame)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionMarginnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("NoteMargeSeule"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndMarginnote)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmttoc", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}

	const std::string word = ole_read(ole, "WordDocument");
	const unsigned ccp_text = word.size() >= 0x50 ? le32(word, 0x4C) : 0;
	const unsigned ccp_ftn = word.size() >= 0x54 ? le32(word, 0x50) : 0;
	const unsigned ccp_hdd = word.size() >= 0x58 ? le32(word, 0x54) : 0;
	const unsigned ccp_atn = word.size() >= 0x60 ? le32(word, 0x5C) : 0;
	const unsigned ccp_edn = word.size() >= 0x64 ? le32(word, 0x60) : 0;
	const unsigned fc_min = word.size() >= 0x20 ? le32(word, 0x18) : 0;
	const unsigned fc_mac = word.size() >= 0x20 ? le32(word, 0x1C) : 0;
	const std::string main = (word.size() >= fc_min + ccp_text * 2)
		? word.substr(fc_min, ccp_text * 2) : std::string();

	TFPASS(main.find(utf16_ascii("CorpsToc")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("TOC")) != std::string::npos);
	TFPASS(main.find(std::string("\x13\x00", 2)) != std::string::npos);
	TFPASS(main.find(std::string("\x15\x00", 2)) != std::string::npos);
	TFPASS(main.find(utf16_ascii("CadreTexte")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("NoteMargeSeule")) != std::string::npos);
	TFPASS(main.find(utf16_ascii("NoteMargeSeule")) == std::string::npos);
	TFPASS(main.find(std::string("\x02\x00", 2)) == std::string::npos);
	TFPASS(main.find(std::string("\x05\x00", 2)) != std::string::npos);
	TFPASS(ccp_text > 0 && ccp_ftn == 0 && ccp_hdd == 0 && ccp_atn > 0 && ccp_edn == 0);
	// The annotation story follows the body, then one guard paragraph mark.
	TFPASS(fc_mac > fc_min && (fc_mac - fc_min) / 2 == ccp_text + ccp_atn + 1);

	package_close(input, ole);
	std::remove(path.c_str());
}

TFTEST_MAIN("HTML export escapes markup in the body")
{
	if (!exporter_known(".html"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("Prix<10>&C"))))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmthtml", ".html");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	gchar * contents = nullptr;
	gsize length = 0;
	GError * error = nullptr;
	const bool loaded = g_file_get_contents(path.c_str(), &contents, &length, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	const std::string html = loaded ? std::string(contents, length) : std::string();
	g_free(contents);
	std::remove(path.c_str());

	TFPASS(html.find("Prix&lt;10&gt;&amp;C") != std::string::npos);
	TFPASS(html.find("Prix<10>") == std::string::npos);
}

TFTEST_MAIN("RTF import keeps unicode, an escaped brace and a spaced hyperlink")
{
	PD_Document * accent = import_bytes("{\\rtf1\\ansi\\uc1 \\u233?\\par}", ".rtf");
	if (TFPASS(accent != nullptr))
	{
		TFPASS(document_text(accent).find("\xc3\xa9") != std::string::npos);
		accent->unref();
	}

	PD_Document * emoji = import_bytes("{\\rtf1\\ansi\\uc1 \\u-10179?\\u-8704?\\par}", ".rtf");
	if (TFPASS(emoji != nullptr))
	{
		TFPASS(document_text(emoji).find("\xf0\x9f\x98\x80") != std::string::npos);
		emoji->unref();
	}

	PD_Document * skipped = import_bytes("{\\rtf1\\ansi{\\nonshppict \\{hidden}kept\\par}", ".rtf");
	if (TFPASS(skipped != nullptr))
	{
		const std::string text = document_text(skipped);
		TFPASS(text.find("kept") != std::string::npos);
		TFPASS(text.find("hidden") == std::string::npos);
		skipped->unref();
	}

	PD_Document * link = import_bytes(
		"{\\rtf1\\ansi\\uc1{\\field{\\*\\fldinst HYPERLINK \"http://exemple.fr/caf\\u233? au lait\"}{\\fldrslt lien}}\\par}",
		".rtf");
	if (TFPASS(link != nullptr))
	{
		TFPASS(first_href(link) == "http://exemple.fr/caf\xc3\xa9 au lait");
		link->unref();
	}
}

TFTEST_MAIN("RTF export writes an emoji as a unicode pair")
{
	if (!exporter_known(".rtf"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	const UT_UCS4Char chars[] = { 0xE9, 0x1F600 };
	if (!TFPASS(doc->insertSpan(first_block_content(doc), chars, 2)))
	{
		doc->unref();
		return;
	}
	const std::string path = UT_createTmpFile("fmtrtf", ".rtf");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string rtf = file_contents(path);
	std::remove(path.c_str());
	TFPASS(rtf.find("\\'e9") != std::string::npos);
	// The body writer emits a signed surrogate pair and a hex fallback.
	TFPASS(rtf.find("\\u-10179") != std::string::npos);
	TFPASS(rtf.find("\\u-8704") != std::string::npos);
	TFPASS(rtf.find("\\'3f") != std::string::npos);
}

TFTEST_MAIN("ABW import keeps a margin note")
{
	const char * abw =
		"<?xml version=\"1.0\"?>\n"
		"<abiword version=\"1.0\">\n"
		"<section>\n"
		"<p><c>corps</c></p>\n"
		"<margin><p><c>note</c></p></margin>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * doc = import_bytes(abw, ".abw");
	if (!TFPASS(doc != nullptr))
		return;
	TFPASS(first_strux(doc, PTX_SectionMarginnote) != 0);
	const std::string text = document_text(doc);
	doc->unref();
	TFPASS(text.find("corps") != std::string::npos);
	TFPASS(text.find("note") != std::string::npos);
}

TFTEST_MAIN("ABW export splits a math CDATA end")
{
	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	const char payload[] = "a]]>b]]";
	UT_ByteBufPtr bytes(new UT_ByteBuf);
	bytes->append(reinterpret_cast<const UT_Byte *>(payload), static_cast<UT_uint32>(sizeof payload - 1));
	const PP_PropertyVector atts = {"dataid", "eq1"};
	if (!TFPASS(doc->createDataItem("eq1", false, bytes, "application/mathml+xml", nullptr)) ||
		!TFPASS(doc->insertObject(first_block_content(doc), PTO_Math, atts, PP_NOPROPS)))
	{
		doc->unref();
		return;
	}
	const std::string path = UT_createTmpFile("fmtmath", ".abw");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string saved = file_contents(path);
	std::remove(path.c_str());
	TFPASS(saved.find("a]]]]><![CDATA[>b]]") != std::string::npos);
	TFPASS(saved.find("application/mathml+xml") != std::string::npos);
}

TFTEST_MAIN("DOCX import keeps val language, a transparent highlight and a stopped merge")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:body>"
		"<w:p><w:r><w:rPr>"
		"<w:highlight w:val=\"none\"/>"
		"<w:lang w:val=\"fr-FR\" w:eastAsia=\"ja-JP\" w:bidi=\"ar-SA\"/>"
		"</w:rPr><w:t>bonjour</w:t></w:r></w:p>"
		"<w:p><w:r><w:rPr>"
		"<w:highlight w:val=\"darkYellow\"/>"
		"<w:lang w:eastAsia=\"ja-JP\"/>"
		"</w:rPr><w:t>asie</w:t></w:r></w:p>"
		"<w:p><w:r><w:rPr>"
		"<w:lang w:bidi=\"ar-SA\"/>"
		"</w:rPr><w:t>arabe</w:t></w:r></w:p>"
		"<w:tbl>"
		"<w:tr><w:tc><w:tcPr><w:vMerge w:val=\"restart\"/></w:tcPr>"
		"<w:p><w:r><w:t>haut</w:t></w:r></w:p></w:tc></w:tr>"
		"<w:tr><w:tc><w:tcPr><w:vMerge w:val=\"continue\"/></w:tcPr>"
		"<w:p><w:r><w:t>bas</w:t></w:r></w:p></w:tc></w:tr>"
		"</w:tbl>"
		"</w:body></w:document>";

	const std::string path = UT_createTmpFile("fmtlang", ".docx");
	if (!TFPASS(!path.empty()) || !TFPASS(write_docx(path, document)))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}

	TFPASS(text_property(doc, "bonjour", "lang") == "fr-FR");
	TFPASS(text_property(doc, "bonjour", "bgcolor") == "transparent");
	TFPASS(text_property(doc, "asie", "lang") == "ja-JP");
	TFPASS(text_property(doc, "asie", "bgcolor") == "#808000");
	TFPASS(text_property(doc, "arabe", "lang") == "ar-SA");
	TFPASS(cell_property(doc, "0", "bot-attach") == "2");
	TFPASS(count_strux(doc, PTX_SectionCell) == 1);
	const std::string text = document_text(doc);
	doc->unref();
	TFPASS(text.find("bonjour") != std::string::npos);
	TFPASS(text.find("haut") != std::string::npos);
}

TFTEST_MAIN("DOCX export stops a vertical merge after two rows")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	pf_Frag_Strux * table = nullptr;
	const PP_PropertyVector tableProps = {"table-column-props", "1in/1in/"};
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable, PP_NOPROPS, tableProps, &table)) ||
		!TFPASS(table != nullptr) ||
		!TFPASS(insert_cell(doc, 0, 1, 0, 2, "Fusion", "abcdef")) ||
		!TFPASS(insert_cell(doc, 1, 2, 0, 1, "A", nullptr)) ||
		!TFPASS(insert_cell(doc, 1, 2, 1, 2, "B", nullptr)) ||
		!TFPASS(insert_cell(doc, 0, 1, 2, 3, "C", nullptr)) ||
		!TFPASS(insert_cell(doc, 1, 2, 2, 3, "D", nullptr)) ||
		!TFPASS(insert_cell(doc, 0, 1, 3, 4, "E", nullptr)) ||
		!TFPASS(insert_cell(doc, 1, 2, 3, 4, "F", nullptr)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtmerge", ".docx");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	if (!TFPASS(zip != nullptr))
	{
		package_close(input, zip);
		std::remove(path.c_str());
		return;
	}
	const std::string xml = zip_read(zip, "word/document.xml");
	package_close(input, zip);
	std::remove(path.c_str());
	TFPASS(xml.find("Fusion") != std::string::npos);
	// A two-row merge in a four-row table writes one restart and one continue.
	// The copied bottom border is emitted only by that continuation.
	TFPASS(count_text(xml, "<w:vMerge") == 2);
	TFPASS(count_text(xml, "w:val=\"restart\"") == 1);
	TFPASS(count_text(xml, "w:val=\"continue\"") == 1);
	TFPASS(count_text(xml, "w:color=\"abcdef\"") == 1);
}

TFTEST_MAIN("Text import reads UTF-8 past the first block, skips a BOM and rewrites a control")
{
	std::string longAscii(4096, 'a');
	longAscii += "\xc3\xa9";
	PD_Document * accent = import_bytes(longAscii, ".txt");
	if (!TFPASS(accent != nullptr))
		return;
	const std::string accentText = document_text(accent);
	accent->unref();
	TFPASS(accentText.find("\xc3\xa9") != std::string::npos);

	PD_Document * bom = import_bytes(std::string("\xef\xbb\xbf") + "bonjour", ".txt");
	if (!TFPASS(bom != nullptr))
		return;
	const std::string bomText = document_text(bom);
	bom->unref();
	TFPASS(bomText.find("bonjour") != std::string::npos);
	TFPASS(bomText.find('?') == std::string::npos);

	PD_Document * later = import_bytes(std::string("a\xef\xbb\xbf") + "b", ".txt");
	if (!TFPASS(later != nullptr))
		return;
	const std::string laterText = document_text(later);
	later->unref();
	TFPASS(laterText.find("a") != std::string::npos);
	TFPASS(laterText.find("b") != std::string::npos);
	TFPASS(laterText.find("\xef\xbb\xbf") != std::string::npos);
	TFPASS(laterText.find('?') == std::string::npos);

	const char controlBytes[] = { 'a', '\x01', 'b' };
	PD_Document * control = import_bytes(std::string(controlBytes, sizeof(controlBytes)), ".txt");
	if (!TFPASS(control != nullptr))
		return;
	const std::string controlText = document_text(control);
	control->unref();
	TFPASS(controlText.find("a?b") != std::string::npos);

	const char utf16[] = { '\xff', '\xfe', 'A', '\0' };
	PD_Document * wide = import_bytes(std::string(utf16, sizeof(utf16)), ".txt");
	if (!TFPASS(wide != nullptr))
		return;
	const std::string wideText = document_text(wide);
	wide->unref();
	TFPASS(wideText.find("A") != std::string::npos);
	TFPASS(wideText.find('?') == std::string::npos);
}

TFTEST_MAIN("Word 97 export preserves TOC as a real field and writes margin notes")
{
	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	auto pushText = [doc](const char * utf8) {
		UT_UCS4String s(utf8);
		return doc->insertSpan(document_end(doc), s.ucs4_str(), s.size());
	};
	const PP_PropertyVector tocProps = { "toc-source-style1", "Heading 1", "toc-tab-leader1", "dot" };
	const PP_PropertyVector h1Attrs = { "style", "Heading 1" };
	if (!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTOC, PP_NOPROPS, tocProps)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTOC)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block, h1Attrs, PP_NOPROPS)) ||
		!TFPASS(pushText("Chapitre Un")) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(pushText("Texte principal")) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionMarginnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(pushText("Note en marge")) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndMarginnote)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmttocmn", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * loaded = new PD_Document();
	const UT_Error loadErr = loaded->readFromFile(path.c_str(), IEFT_Unknown);
	std::remove(path.c_str());
	if (!TFPASS(loadErr == UT_OK))
	{
		loaded->unref();
		return;
	}
	const unsigned tocCount = count_strux(loaded, PTX_SectionTOC);
	const std::string text = document_text(loaded);
	loaded->unref();
	TFPASS(tocCount >= 1);
	TFPASS(text.find("Chapitre Un") != std::string::npos);
	TFPASS(text.find("Note en marge") != std::string::npos);
}

TFTEST_MAIN("DOCX import renders anchored and VML header images inline without rId collision")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const UT_ConstByteBufPtr png = tiny_png();
	if (!TFPASS(png && png->getLength() > 0))
		return;
	const std::string pngBytes(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());

	const std::string path = UT_createTmpFile("fmthdrimg", ".docx");
	if (!TFPASS(!path.empty()))
		return;

	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfOutfile * zip = sink ? gsf_outfile_zip_new(sink, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (sink)
			g_object_unref(sink);
		std::remove(path.c_str());
		return;
	}

	const std::string contentTypes =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Default Extension=\"png\" ContentType=\"image/png\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"<Override PartName=\"/word/header1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>"
		"</Types>";
	const std::string rootRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const std::string docRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/body.png\"/>"
		"<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"header1.xml\"/>"
		"</Relationships>";
	const std::string hdrRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/hdr_anchor.png\"/>"
		"<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/hdr_vml.png\"/>"
		"<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/hdr_grp1.png\"/>"
		"<Relationship Id=\"rId4\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/hdr_grp2.png\"/>"
		"</Relationships>";
	const std::string documentXml =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
		"xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
		"xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
		"xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<w:body>"
		"<w:p><w:r><w:t>Body</w:t></w:r><w:r><w:drawing>"
		"<wp:inline><wp:extent cx=\"914400\" cy=\"457200\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill></pic:pic>"
		"</a:graphicData></a:graphic></wp:inline>"
		"</w:drawing></w:r></w:p>"
		"<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rId2\"/>"
		"<w:pgSz w:w=\"12240\" w:h=\"15840\"/>"
		"<w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\"/>"
		"</w:sectPr>"
		"</w:body></w:document>";
	const std::string headerXml =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:hdr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
		"xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
		"xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
		"xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" "
		"xmlns:v=\"urn:schemas-microsoft-com:vml\">"
		"<w:p><w:r><w:drawing>"
		"<wp:anchor simplePos=\"0\" relativeHeight=\"0\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
		"<wp:positionH relativeFrom=\"column\"><wp:posOffset>0</wp:posOffset></wp:positionH>"
		"<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>"
		"<wp:extent cx=\"1828800\" cy=\"914400\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill></pic:pic>"
		"</a:graphicData></a:graphic></wp:anchor>"
		"</w:drawing></w:r>"
		"<w:r><w:pict><v:shape style=\" width: 60pt; height: 24pt\"><v:imagedata r:id=\"rId2\"/></v:shape></w:pict></w:r>"
		"</w:p>"
		"<w:p><w:r><w:drawing>"
		"<wp:anchor simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
		"<wp:extent cx=\"3657600\" cy=\"914400\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
		"<wpg:wgp xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId3\"/></pic:blipFill>"
		"<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"914400\" cy=\"457200\"/></a:xfrm></pic:spPr></pic:pic>"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId4\"/></pic:blipFill>"
		"<pic:spPr><a:xfrm><a:off x=\"914400\" y=\"0\"/><a:ext cx=\"1371600\" cy=\"457200\"/></a:xfrm></pic:spPr></pic:pic>"
		"</wpg:wgp></a:graphicData></a:graphic></wp:anchor>"
		"</w:drawing></w:r></w:p></w:hdr>";

	bool ok = zip_store(zip, "[Content_Types].xml", contentTypes);
	if (GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr)
	{
		ok = zip_store(reldir, ".rels", rootRels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;

	if (GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr)
	{
		ok = zip_store(word, "document.xml", documentXml) && ok;
		ok = zip_store(word, "header1.xml", headerXml) && ok;
		if (GsfOutfile * wreldir = ok ? zip_dir(word, "_rels") : nullptr)
		{
			ok = zip_store(wreldir, "document.xml.rels", docRels) && ok;
			ok = zip_store(wreldir, "header1.xml.rels", hdrRels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wreldir)) && ok;
			g_object_unref(wreldir);
		}
		else
			ok = false;
		if (GsfOutfile * media = ok ? zip_dir(word, "media") : nullptr)
		{
			ok = zip_store(media, "body.png", pngBytes) && ok;
			ok = zip_store(media, "hdr_anchor.png", pngBytes) && ok;
			ok = zip_store(media, "hdr_vml.png", pngBytes) && ok;
			ok = zip_store(media, "hdr_grp1.png", pngBytes) && ok;
			ok = zip_store(media, "hdr_grp2.png", pngBytes) && ok;
			ok = gsf_output_close(GSF_OUTPUT(media)) && ok;
			g_object_unref(media);
		}
		else
			ok = false;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	g_object_unref(sink);
	if (!TFPASS(ok))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * loaded = new PD_Document();
	const UT_Error loadErr = loaded->readFromFile(path.c_str(), IEFT_Unknown);
	std::remove(path.c_str());
	if (!TFPASS(loadErr == UT_OK))
	{
		loaded->unref();
		return;
	}

	bool inHdrFtr = false;
	int hdrFrames = 0;
	int hdrImages = 0;
	int bodyImages = 0;
	std::string bodyDataId;
	std::vector<std::string> hdrDataIds;
	bool allHaveSizeAndData = true;

	pt_PieceTable * table = loaded->getPieceTable();
	for (pf_Frag * frag = table ? table->getFragments().getFirst() : nullptr; frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType st = static_cast<pf_Frag_Strux *>(frag)->getStruxType();
			if (st == PTX_SectionHdrFtr)
				inHdrFtr = true;
			else if (st == PTX_Section)
				inHdrFtr = false;
			else if (inHdrFtr && st == PTX_SectionFrame)
				++hdrFrames;
		}
		else if (frag->getType() == pf_Frag::PFT_Object)
		{
			pf_Frag_Object * obj = static_cast<pf_Frag_Object *>(frag);
			if (obj->getObjectType() != PTO_Image)
				continue;
			const PP_AttrProp * ap = nullptr;
			const gchar * dataId = nullptr;
			const gchar * w = nullptr;
			const gchar * h = nullptr;
			if (!loaded->getAttrProp(obj->getIndexAP(), &ap) || !ap ||
				!ap->getAttribute("dataid", dataId) || !dataId || !*dataId)
			{
				allHaveSizeAndData = false;
				continue;
			}
			ap->getProperty("width", w);
			ap->getProperty("height", h);
			UT_ConstByteBufPtr data;
			if (!w || !*w || !h || !*h ||
				!loaded->getDataItemDataByName(dataId, data, nullptr, nullptr) ||
				!data || data->getLength() == 0)
			{
				allHaveSizeAndData = false;
			}
			if (inHdrFtr)
			{
				++hdrImages;
				hdrDataIds.push_back(dataId);
			}
			else
			{
				++bodyImages;
				bodyDataId = dataId;
			}
		}
	}

	loaded->unref();

	TFPASS(hdrFrames == 0);
	TFPASS(bodyImages == 1);
	TFPASS(hdrImages == 4);
	TFPASS(allHaveSizeAndData);
	TFPASS(!bodyDataId.empty());
	TFPASS(hdrDataIds.size() == 4);
	for (size_t i = 0; i < hdrDataIds.size(); ++i)
	{
		TFPASS(hdrDataIds[i] != bodyDataId);
		for (size_t j = i + 1; j < hdrDataIds.size(); ++j)
			TFPASS(hdrDataIds[i] != hdrDataIds[j]);
	}
}

TFTEST_MAIN("DOCX import keeps the displayed size of a grouped image")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const UT_ConstByteBufPtr png = tiny_png();
	if (!TFPASS(png && png->getLength() > 0))
		return;
	const std::string pngBytes(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());

	const std::string path = UT_createTmpFile("fmtvmlgrp", ".docx");
	if (!TFPASS(!path.empty()))
		return;

	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfOutfile * zip = sink ? gsf_outfile_zip_new(sink, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (sink)
			g_object_unref(sink);
		std::remove(path.c_str());
		return;
	}

	const std::string contentTypes =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Default Extension=\"png\" ContentType=\"image/png\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const std::string rootRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const std::string docRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/image1.png\"/>"
		"</Relationships>";
	const std::string documentXml =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
		"xmlns:v=\"urn:schemas-microsoft-com:vml\" "
		"xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" "
		"xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
		"xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
		"xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" "
		"xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" "
		"xmlns:w10=\"urn:schemas-microsoft-com:office:word\">"
		"<w:body><w:p><w:r>"
		"<mc:AlternateContent>"
		"<mc:Choice Requires=\"wpg\"><w:drawing>"
		"<wp:anchor>"
		"<wp:positionH relativeFrom=\"margin\"><wp:posOffset>3289935</wp:posOffset></wp:positionH>"
		"<wp:positionV relativeFrom=\"line\"><wp:posOffset>163830</wp:posOffset></wp:positionV>"
		"<wp:extent cx=\"2794000\" cy=\"2082666\"/>"
		"<wp:wrapSquare wrapText=\"bothSides\" distL=\"152400\" distR=\"152400\" distT=\"152400\" distB=\"152400\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
		"<wpg:wgp><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2794000\" cy=\"2082666\"/>"
		"<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"2794000\" cy=\"2082666\"/></a:xfrm></wpg:grpSpPr>"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill>"
		"<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2794000\" cy=\"1667986\"/></a:xfrm></pic:spPr></pic:pic>"
		"</wpg:wgp></a:graphicData></a:graphic></wp:anchor>"
		"</w:drawing></mc:Choice>"
		"<mc:Fallback><w:pict>"
		"<v:group style=\"position:absolute;margin-left:259.0pt;margin-top:12.9pt;width:220.0pt;height:164.0pt;mso-position-horizontal-relative:margin;mso-position-vertical-relative:line;mso-wrap-distance-left:12.0pt;mso-wrap-distance-right:12.0pt;mso-wrap-distance-top:12.0pt;mso-wrap-distance-bottom:12.0pt\" coordsize=\"2794000,2082666\">"
		"<w10:wrap type=\"square\" side=\"bothSides\" anchorx=\"margin\"/>"
		"<v:shape style=\"position:absolute;left:0;top:0;width:2794000;height:1667986;\">"
		"<v:imagedata r:id=\"rId1\"/>"
		"</v:shape></v:group>"
		"</w:pict></mc:Fallback>"
		"</mc:AlternateContent>"
		"</w:r></w:p></w:body></w:document>";

	bool ok = zip_store(zip, "[Content_Types].xml", contentTypes);
	if (GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr)
	{
		ok = zip_store(reldir, ".rels", rootRels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;

	if (GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr)
	{
		ok = zip_store(word, "document.xml", documentXml) && ok;
		if (GsfOutfile * wreldir = ok ? zip_dir(word, "_rels") : nullptr)
		{
			ok = zip_store(wreldir, "document.xml.rels", docRels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wreldir)) && ok;
			g_object_unref(wreldir);
		}
		else
			ok = false;
		if (GsfOutfile * media = ok ? zip_dir(word, "media") : nullptr)
		{
			ok = zip_store(media, "image1.png", pngBytes) && ok;
			ok = gsf_output_close(GSF_OUTPUT(media)) && ok;
			g_object_unref(media);
		}
		else
			ok = false;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	g_object_unref(sink);
	if (!TFPASS(ok))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * loaded = new PD_Document();
	const UT_Error loadErr = loaded->readFromFile(path.c_str(), IEFT_Unknown);
	std::remove(path.c_str());
	if (!TFPASS(loadErr == UT_OK))
	{
		loaded->unref();
		return;
	}

	const gchar * width = nullptr;
	const gchar * height = nullptr;
	const gchar * xpos = nullptr;
	const gchar * ypos = nullptr;
	std::string wrap;
	int frames = 0;
	int inlineImages = 0;
	pt_PieceTable * table = loaded->getPieceTable();
	for (pf_Frag * frag = table ? table->getFragments().getFirst() : nullptr; frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Object)
		{
			pf_Frag_Object * obj = static_cast<pf_Frag_Object *>(frag);
			if (obj->getObjectType() == PTO_Image)
				++inlineImages;
			continue;
		}
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		pf_Frag_Strux * sx = static_cast<pf_Frag_Strux *>(frag);
		if (sx->getStruxType() != PTX_SectionFrame)
			continue;
		const PP_AttrProp * ap = nullptr;
		const gchar * dataId = nullptr;
		if (!loaded->getAttrProp(sx->getIndexAP(), &ap) || !ap)
			continue;
		ap->getAttribute("strux-image-dataid", dataId);
		if (!dataId || !*dataId)
			continue;
		ap->getProperty("frame-width", width);
		ap->getProperty("frame-height", height);
		ap->getProperty("xpos", xpos);
		ap->getProperty("ypos", ypos);
		const gchar * wrapMode = nullptr;
		ap->getProperty("wrap-mode", wrapMode);
		if (wrapMode)
			wrap = wrapMode;
		++frames;
	}

	const double widthIn = width ? UT_convertToInches(width) : 0.0;
	const double heightIn = height ? UT_convertToInches(height) : 0.0;
	const double xposIn = xpos ? UT_convertToInches(xpos) : -1.0;
	const double yposIn = ypos ? UT_convertToInches(ypos) : -1.0;
	const double expectW = 2794000.0 / 914400.0;
	const double expectH = 1667986.0 / 914400.0;
	const double expectX = 3289935.0 / 914400.0;
	const double expectY = 163830.0 / 914400.0;
	loaded->unref();

	TFPASS(inlineImages == 0);
	TFPASS(frames == 1);
	TFPASS(widthIn > expectW - 0.01 && widthIn < expectW + 0.01);
	TFPASS(heightIn > expectH - 0.01 && heightIn < expectH + 0.01);
	TFPASS(xposIn > expectX - 0.01 && xposIn < expectX + 0.01);
	TFPASS(yposIn > expectY - 0.01 && yposIn < expectY + 0.01);
	TFPASS(wrap == "wrapped-both");
}

TFTEST_MAIN("DOCX import places VML textboxes from margin offsets and group coordinates")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const UT_ConstByteBufPtr png = tiny_png();
	if (!TFPASS(png && png->getLength() > 0))
		return;
	const std::string pngBytes(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());

	const std::string path = UT_createTmpFile("fmtvmltbx", ".docx");
	if (!TFPASS(!path.empty()))
		return;

	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfOutfile * zip = sink ? gsf_outfile_zip_new(sink, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (sink)
			g_object_unref(sink);
		std::remove(path.c_str());
		return;
	}

	const std::string contentTypes =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Default Extension=\"png\" ContentType=\"image/png\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const std::string rootRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const std::string docRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/image1.png\"/>"
		"</Relationships>";
	const std::string documentXml =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
		"xmlns:v=\"urn:schemas-microsoft-com:vml\" "
		"xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" "
		"xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
		"xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
		"xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" "
		"xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" "
		"xmlns:w10=\"urn:schemas-microsoft-com:office:word\">"
		"<w:body>"
		"<w:p><w:r>"
		"<mc:AlternateContent>"
		"<mc:Choice Requires=\"wps\"><w:drawing><wp:anchor>"
		"<wp:positionH relativeFrom=\"column\"><wp:posOffset>5414645</wp:posOffset></wp:positionH>"
		"<wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>"
		"<wp:extent cx=\"1346835\" cy=\"427990\"/><wp:wrapSquare wrapText=\"bothSides\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">"
		"<wps:wsp><wps:txbx><w:txbxContent><w:p><w:r><w:t>Choice</w:t></w:r></w:p></w:txbxContent></wps:txbx></wps:wsp>"
		"</a:graphicData></a:graphic></wp:anchor></w:drawing></mc:Choice>"
		"<mc:Fallback><w:pict>"
		"<v:shape style=\"position:absolute;margin-left:426.35pt;margin-top:0;width:106.05pt;height:33.7pt;"
		"mso-position-horizontal:absolute;mso-position-horizontal-relative:text;"
		"mso-position-vertical:absolute;mso-position-vertical-relative:text\">"
		"<v:textbox><w:txbxContent><w:p><w:r><w:t>1ere demande</w:t></w:r></w:p></w:txbxContent></v:textbox>"
		"<w10:wrap type=\"square\"/>"
		"</v:shape></w:pict></mc:Fallback>"
		"</mc:AlternateContent>"
		"</w:r></w:p>"
		"<w:p><w:r>"
		"<mc:AlternateContent>"
		"<mc:Choice Requires=\"wpg\"><w:drawing><wp:anchor>"
		"<wp:positionH relativeFrom=\"margin\"><wp:posOffset>3289935</wp:posOffset></wp:positionH>"
		"<wp:positionV relativeFrom=\"line\"><wp:posOffset>163830</wp:posOffset></wp:positionV>"
		"<wp:extent cx=\"2794000\" cy=\"2082666\"/>"
		"<wp:wrapSquare wrapText=\"bothSides\" distL=\"152400\" distR=\"152400\" distT=\"152400\" distB=\"152400\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
		"<wpg:wgp><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2794000\" cy=\"2082666\"/>"
		"<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"2794000\" cy=\"2082666\"/></a:xfrm></wpg:grpSpPr>"
		"<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill>"
		"<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2794000\" cy=\"1667986\"/></a:xfrm></pic:spPr></pic:pic>"
		"<wps:wsp><wps:spPr><a:xfrm><a:off x=\"0\" y=\"1744186\"/><a:ext cx=\"2794000\" cy=\"338479\"/></a:xfrm>"
		"<a:noFill/><a:ln><a:noFill/></a:ln></wps:spPr>"
		"<wps:txbx><w:txbxContent><w:p><w:r><w:t>Fig. 2a</w:t></w:r></w:p></w:txbxContent></wps:txbx></wps:wsp>"
		"</wpg:wgp></a:graphicData></a:graphic></wp:anchor></w:drawing></mc:Choice>"
		"<mc:Fallback><w:pict>"
		"<v:group style=\"position:absolute;margin-left:259.0pt;margin-top:12.9pt;width:220.0pt;height:164.0pt;"
		"mso-position-horizontal-relative:margin;mso-position-vertical-relative:line;"
		"mso-wrap-distance-left:12.0pt;mso-wrap-distance-right:12.0pt;"
		"mso-wrap-distance-top:12.0pt;mso-wrap-distance-bottom:12.0pt\" coordsize=\"2794000,2082666\">"
		"<w10:wrap type=\"square\" side=\"bothSides\" anchorx=\"margin\"/>"
		"<v:shape style=\"position:absolute;left:0;top:0;width:2794000;height:1667986;\">"
		"<v:imagedata r:id=\"rId1\"/>"
		"</v:shape>"
		"<v:rect style=\"position:absolute;left:0;top:1744186;width:2794000;height:338479;\">"
		"<v:textbox><w:txbxContent><w:p><w:r><w:t>Fig. 2a</w:t></w:r></w:p></w:txbxContent></v:textbox>"
		"</v:rect></v:group>"
		"</w:pict></mc:Fallback>"
		"</mc:AlternateContent>"
		"</w:r></w:p>"
		"</w:body></w:document>";

	bool ok = zip_store(zip, "[Content_Types].xml", contentTypes);
	if (GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr)
	{
		ok = zip_store(reldir, ".rels", rootRels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;

	if (GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr)
	{
		ok = zip_store(word, "document.xml", documentXml) && ok;
		if (GsfOutfile * wreldir = ok ? zip_dir(word, "_rels") : nullptr)
		{
			ok = zip_store(wreldir, "document.xml.rels", docRels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wreldir)) && ok;
			g_object_unref(wreldir);
		}
		else
			ok = false;
		if (GsfOutfile * media = ok ? zip_dir(word, "media") : nullptr)
		{
			ok = zip_store(media, "image1.png", pngBytes) && ok;
			ok = gsf_output_close(GSF_OUTPUT(media)) && ok;
			g_object_unref(media);
		}
		else
			ok = false;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	g_object_unref(sink);
	if (!TFPASS(ok))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * loaded = new PD_Document();
	const UT_Error loadErr = loaded->readFromFile(path.c_str(), IEFT_Unknown);
	std::remove(path.c_str());
	if (!TFPASS(loadErr == UT_OK))
	{
		loaded->unref();
		return;
	}

	int imageFrames = 0;
	int textboxes = 0;
	int frameDepth = 0;
	int nestedFrames = 0;
	double boxX = -1.0;
	double boxW = 0.0;
	double captionX = -1.0;
	double captionY = -1.0;
	double captionW = 0.0;
	double captionH = 0.0;
	double imageWrap = -1.0;
	double captionWrap = -1.0;
	pt_PieceTable * table = loaded->getPieceTable();
	for (pf_Frag * frag = table ? table->getFragments().getFirst() : nullptr; frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Strux)
			continue;
		pf_Frag_Strux * sx = static_cast<pf_Frag_Strux *>(frag);
		if (sx->getStruxType() == PTX_EndFrame)
		{
			if (frameDepth > 0)
				--frameDepth;
			continue;
		}
		if (sx->getStruxType() != PTX_SectionFrame)
			continue;
		if (frameDepth > 0)
			++nestedFrames;
		++frameDepth;
		const PP_AttrProp * ap = nullptr;
		if (!loaded->getAttrProp(sx->getIndexAP(), &ap) || !ap)
			continue;
		const gchar * frameType = nullptr;
		ap->getProperty("frame-type", frameType);
		const gchar * width = nullptr;
		const gchar * height = nullptr;
		const gchar * xpos = nullptr;
		const gchar * ypos = nullptr;
		ap->getProperty("frame-width", width);
		ap->getProperty("frame-height", height);
		ap->getProperty("xpos", xpos);
		ap->getProperty("ypos", ypos);
		const gchar * bounding = nullptr;
		ap->getProperty("bounding-space", bounding);
		if (frameType && !strcmp(frameType, "image"))
		{
			++imageFrames;
			if (bounding)
				imageWrap = UT_convertToInches(bounding);
		}
		else if (frameType && !strcmp(frameType, "textbox"))
		{
			++textboxes;
			const double x = xpos ? UT_convertToInches(xpos) : -1.0;
			const double y = ypos ? UT_convertToInches(ypos) : -1.0;
			const double w = width ? UT_convertToInches(width) : 0.0;
			const double h = height ? UT_convertToInches(height) : 0.0;
			if (w > 2.0)
			{
				captionX = x;
				captionY = y;
				captionW = w;
				captionH = h;
				if (bounding)
					captionWrap = UT_convertToInches(bounding);
			}
			else
			{
				boxX = x;
				boxW = w;
			}
		}
	}
	const std::string importedText = document_text(loaded);
	loaded->unref();

	const double expectBoxX = 5414645.0 / 914400.0;
	const double expectBoxW = 1346835.0 / 914400.0;
	const double expectCaptionX = 3289935.0 / 914400.0;
	const double expectCaptionY = 163830.0 / 914400.0 + 1744186.0 / 914400.0;
	const double expectCaptionW = 2794000.0 / 914400.0;
	const double expectCaptionH = 338479.0 / 914400.0;

	TFPASS(imageFrames == 1);
	TFPASS(textboxes == 2);
	TFPASS(nestedFrames == 0);
	TFPASS(importedText.find("Fig. 2a") != std::string::npos);
	TFPASS(boxX > expectBoxX - 0.02 && boxX < expectBoxX + 0.02);
	TFPASS(boxW > expectBoxW - 0.02 && boxW < expectBoxW + 0.02);
	TFPASS(captionX > expectCaptionX - 0.02 && captionX < expectCaptionX + 0.02);
	TFPASS(captionY > expectCaptionY - 0.02 && captionY < expectCaptionY + 0.02);
	TFPASS(captionW > expectCaptionW - 0.02 && captionW < expectCaptionW + 0.02);
	TFPASS(captionH > expectCaptionH - 0.02 && captionH < expectCaptionH + 0.02);
	TFPASS(imageWrap > 12.0 / 72.0 - 0.01 && imageWrap < 12.0 / 72.0 + 0.01);
	TFPASS(captionWrap > 12.0 / 72.0 - 0.01 && captionWrap < 12.0 / 72.0 + 0.01);
}

TFTEST_MAIN("ABW 1.1 export writes fileformat, namespaces, UTF-8 and ignored words")
{
	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	doc->addIgnoredWord("AbiFmtIgnoreMe");
	const std::string path = UT_createTmpFile("fmtabw11", ".abw");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string saved = file_contents(path);
	std::remove(path.c_str());
	TFPASS(saved.find("fileformat=\"1.1\"") != std::string::npos);
	TFPASS(saved.find("xmlns=\"http://www.abisource.com/awml.dtd\"") != std::string::npos);
	TFPASS(saved.find("AWML 1.1 Strict") != std::string::npos);
	TFPASS(saved.find("encoding=\"UTF-8\"") != std::string::npos ||
		saved.find("encoding=\"utf-8\"") != std::string::npos);
	TFPASS(saved.find("<ignoredwords>") != std::string::npos);
	TFPASS(saved.find("<iw>AbiFmtIgnoreMe</iw>") != std::string::npos);
}

TFTEST_MAIN("ABW import keeps ignored words and still reads fileformat 1.0")
{
	const char * abw11 =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<abiword version=\"3.1.0\" fileformat=\"1.1\" xmlns=\"http://www.abisource.com/awml.dtd\">\n"
		"<ignoredwords><iw>AbiFmtIgnoreMe</iw></ignoredwords>\n"
		"<section>\n"
		"<p><c>caf\xc3\xa9 AbiFmtIgnoreMe</c></p>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * doc = import_bytes(abw11, ".abw");
	if (!TFPASS(doc != nullptr))
		return;
	TFPASS(doc->isIgnoredWord("AbiFmtIgnoreMe"));
	const std::string text = document_text(doc);
	doc->unref();
	TFPASS(text.find("caf") != std::string::npos);
	TFPASS(text.find("AbiFmtIgnoreMe") != std::string::npos);

	const char * abw10 =
		"<?xml version=\"1.0\"?>\n"
		"<abiword version=\"1.0\" fileformat=\"1.0\">\n"
		"<section>\n"
		"<p>Hello 1.0</p>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * old = import_bytes(abw10, ".abw");
	if (!TFPASS(old != nullptr))
		return;
	const std::string oldText = document_text(old);
	const std::string path = UT_createTmpFile("fmtabw10", ".abw");
	if (!TFPASS(!path.empty()))
	{
		old->unref();
		return;
	}
	const UT_Error err = old->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	old->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string saved = file_contents(path);
	std::remove(path.c_str());
	TFPASS(oldText.find("Hello 1.0") != std::string::npos);
	TFPASS(saved.find("fileformat=\"1.1\"") != std::string::npos);
	TFPASS(saved.find("fileformat=\"1.0\"") == std::string::npos);
}

TFTEST_MAIN("ABW gzip .zabw round trip keeps UTF-8 text")
{
	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	const std::string path = UT_createTmpFile("fmtzabw", ".zabw");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string packed = file_contents(path);
	TFPASS(packed.size() >= 2 &&
		static_cast<unsigned char>(packed[0]) == 0x1f &&
		static_cast<unsigned char>(packed[1]) == 0x8b);
	std::string text;
	const bool loaded = load_text(path, text);
	std::remove(path.c_str());
	TFPASS(loaded);
	TFPASS(text.find(MARKER) != std::string::npos);
}

TFTEST_MAIN("RTF import keeps caps, keep, landscape, unicode upr and facing headers")
{
	PD_Document * styled = import_bytes(
		"{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Times;}}"
		"{\\colortbl;\\red0\\green0\\blue0;\\red255\\green0\\blue0;}"
		"\\paperw16838\\paperh11906\\landscape"
		"\\pard\\keep\\keepn\\caps\\scaps\\expnd8\\charscalex80\\cf2 CapsKeep\\par}",
		".rtf");
	if (TFPASS(styled != nullptr))
	{
		TFPASS(document_text(styled).find("CapsKeep") != std::string::npos);
		TFPASS(text_property(styled, "CapsKeep", "text-transform") == "uppercase");
		TFPASS(text_property(styled, "CapsKeep", "font-variant") == "small-caps");
		TFPASS(text_property(styled, "CapsKeep", "font-scale") == "80%");
		TFPASS(first_strux_value(styled, PTX_Block, "keep-together") == "yes");
		TFPASS(first_strux_value(styled, PTX_Block, "keep-with-next") == "yes");
		TFPASS(!styled->m_docPageSize.isPortrait());
		styled->unref();
	}

	PD_Document * upr = import_bytes(
		"{\\rtf1\\ansi{\\upr{ANSI}{\\*\\ud{Unicode}}}\\par}",
		".rtf");
	if (TFPASS(upr != nullptr))
	{
		const std::string text = document_text(upr);
		TFPASS(text.find("Unicode") != std::string::npos);
		TFPASS(text.find("ANSI") == std::string::npos);
		upr->unref();
	}

	PD_Document * facing = import_bytes(
		"{\\rtf1\\ansi\\facingp\\titlepg"
		"{\\headerl LeftEven}{\\headerr RightOdd}{\\headerf FirstPage}"
		"\\pard BodyFacing\\par}",
		".rtf");
	if (TFPASS(facing != nullptr))
	{
		TFPASS(document_text(facing).find("BodyFacing") != std::string::npos);
		TFPASS(!first_strux_value(facing, PTX_Section, "header-even").empty());
		TFPASS(!first_strux_value(facing, PTX_Section, "header").empty() ||
			!first_strux_value(facing, PTX_Section, "header-first").empty());
		facing->unref();
	}

	PD_Document * emf = import_bytes(
		"{\\rtf1\\ansi\\pard BeforeEMF{\\pict\\emfblip 01020304}AfterEMF\\par}",
		".rtf");
	if (TFPASS(emf != nullptr))
	{
		const std::string text = document_text(emf);
		TFPASS(text.find("BeforeEMF") != std::string::npos);
		TFPASS(text.find("AfterEMF") != std::string::npos);
		emf->unref();
	}

	PD_Document * spaced = import_bytes(
		"{\\rtf1\\ansi\\pard\\contextualspace ContextSpace\\par}",
		".rtf");
	if (TFPASS(spaced != nullptr))
	{
		TFPASS(first_strux_value(spaced, PTX_Block, "contextual-spacing") == "yes");
		spaced->unref();
	}

	PD_Document * styleExp = import_bytes(
		"{\\rtf1\\ansi{\\stylesheet{\\s1\\expnd8\\charscalex80 StyleExp;}}\\pard\\s1 StyleExpText\\par}",
		".rtf");
	if (TFPASS(styleExp != nullptr))
	{
		const gchar * spacing = nullptr;
		const gchar * scale = nullptr;
		TFPASS(styleExp->getStyleProperty("StyleExp", "letter-spacing", spacing) &&
			spacing && std::strstr(spacing, "2") != nullptr);
		TFPASS(styleExp->getStyleProperty("StyleExp", "font-scale", scale) &&
			scale && std::strcmp(scale, "80%") == 0);
		styleExp->unref();
	}

	PD_Document * dib = import_bytes(
		"{\\rtf1\\ansi\\pard{\\pict\\dibitmap0\\picw1\\pich1 "
		"28000000010000000100000001001800000000000400000000000000000000000000000000000000ff000000}"
		"AfterDib\\par}",
		".rtf");
	if (TFPASS(dib != nullptr))
	{
		TFPASS(document_text(dib).find("AfterDib") != std::string::npos);
		TFPASS(count_images(dib) >= 1);
		dib->unref();
	}
}

TFTEST_MAIN("RTF reference files keep caps, keep and facing pages")
{
	std::string path;
	TFPASS(TF_Test::ensure_test_data("/test/wp/rtftest.rtf", path));
	PD_Document * sample = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(sample->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		const gchar * caps = nullptr;
		const gchar * keepn = nullptr;
		TFPASS(sample->getStyleProperty("heading 2", "text-transform", caps) &&
			caps && std::strcmp(caps, "uppercase") == 0);
		TFPASS(sample->getStyleProperty("heading 1", "keep-with-next", keepn) &&
			keepn && std::strcmp(keepn, "yes") == 0);
	}
	sample->unref();

	TFPASS(TF_Test::ensure_test_data("/test/wp/bugs/915.rtf", path));
	PD_Document * facing = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(facing->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		TFPASS(document_text(facing).find("One") != std::string::npos);
		TFPASS(!first_strux_value(facing, PTX_Section, "header-even").empty());
	}
	facing->unref();
}

TFTEST_MAIN("RTF export writes automatic colour, caps, keep and landscape")
{
	if (!exporter_known(".rtf"))
		return;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;

	const PT_DocPosition body = first_block_content(doc);
	const PP_PropertyVector spanProps = {
		"text-transform", "uppercase",
		"font-variant", "small-caps",
		"color", "ff0000"
	};
	const PP_PropertyVector blockProps = {
		"keep-together", "yes",
		"keep-with-next", "yes"
	};
	doc->m_docPageSize.setLandscape();
	if (!TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + static_cast<PT_DocPosition>(std::strlen(MARKER)),
			PP_NOPROPS, spanProps)) ||
		!TFPASS(doc->changeStruxFmt(PTC_AddFmt, body, body,
			PP_NOPROPS, blockProps, PTX_Block)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtrtf2", ".rtf");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}
	const std::string rtf = file_contents(path);
	TFPASS(rtf.find("{\\colortbl;") != std::string::npos);
	TFPASS(rtf.find("\\caps") != std::string::npos);
	TFPASS(rtf.find("\\scaps") != std::string::npos);
	TFPASS(rtf.find("\\keep") != std::string::npos);
	TFPASS(rtf.find("\\keepn") != std::string::npos);
	TFPASS(rtf.find("\\landscape") != std::string::npos);
	TFPASS(rtf.find("\\cf1") == std::string::npos || rtf.find("\\cf2") != std::string::npos);
	TFPASS(rtf.find("\\clcbpat0") == std::string::npos);

	PD_Document * again = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(again->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		TFPASS(document_text(again).find(MARKER) != std::string::npos);
		TFPASS(text_property(again, MARKER, "text-transform") == "uppercase");
		TFPASS(first_strux_value(again, PTX_Block, "keep-together") == "yes");
		TFPASS(!again->m_docPageSize.isPortrait());
	}
	again->unref();
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps lists, links, colours, headings and nested tables")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	const PT_DocPosition body = first_block_content(doc);
	const PP_PropertyVector spanProps = {
		"color", "ff0000",
		"text-decoration", "line-through",
		"text-position", "superscript",
		"text-transform", "uppercase",
		"font-variant", "small-caps"
	};
	const PP_PropertyVector headingAtts = {
		"style", "Heading 1"
	};
	fl_AutoNumPtr list(new fl_AutoNum(1, 0, NUMBERED_LIST, 1, "%L.", ".", doc, nullptr));
	doc->addList(list);
	const PP_PropertyVector listAtts = {
		"listid", "1",
		"level", "1",
		"parentid", "0"
	};
	const PP_PropertyVector href = {
		"xlink:href", "https://example.test/doc"
	};
	const PP_PropertyVector fieldAtts = {
		"type", "page_number"
	};
	const PP_PropertyVector annProps = {
		"annotation-author", "AliceDoc"
	};

	if (!TFPASS(doc->insertSpan(body, std::string("RougeDoc"))) ||
		!TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + 8, PP_NOPROPS, spanProps)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block, headingAtts, PP_NOPROPS)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("TitreDoc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block, listAtts, PP_NOPROPS)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("ListeDoc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Hyperlink, href, PP_NOPROPS)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("LienDoc"))) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Hyperlink, PP_NOPROPS, PP_NOPROPS)) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Field, fieldAtts, PP_NOPROPS)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionAnnotation, PP_NOPROPS, annProps)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("NoteAuteur"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndAnnotation)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("CelluleDoc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("ImbriqueDoc"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtdocplus", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}
	const std::string word = ole_read(ole, "WordDocument");
	const std::string table = ole_read(ole, "1Table");
	TFPASS(word.find(utf16_ascii("RougeDoc")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("TitreDoc")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("ListeDoc")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("LienDoc")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("HYPERLINK")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("PAGE")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("ImbriqueDoc")) != std::string::npos);
	TFPASS(table.find(utf16_ascii("heading 1")) != std::string::npos);
	TFPASS(table.find(utf16_ascii("AliceDoc")) != std::string::npos);
	TFPASS(word.size() >= 0x9A + 74 * 8 && le32(word, 0x9A + 73 * 8 + 4) > 0);
	TFPASS(word.size() >= 0x9A + 75 * 8 && le32(word, 0x9A + 74 * 8 + 4) > 0);
	package_close(input, ole);

	PD_Document * again = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(again->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		const std::string text = document_text(again);
		TFPASS(text.find("RougeDoc") != std::string::npos);
		TFPASS(text.find("TitreDoc") != std::string::npos);
		TFPASS(text.find("ListeDoc") != std::string::npos);
		TFPASS(text.find("LienDoc") != std::string::npos);
		TFPASS(text.find("ImbriqueDoc") != std::string::npos);
		TFPASS(text.find("NoteAuteur") != std::string::npos);
		TFPASS(first_strux_value(again, PTX_SectionAnnotation, "annotation-author") == "AliceDoc");
		TFPASS(text_property(again, "RougeDoc", "color") == "ff0000");
		TFPASS(text_property(again, "RougeDoc", "text-transform") == "uppercase");
		TFPASS(block_value_for_text(again, "TitreDoc", "style") == "Heading 1");
	}
	again->unref();
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export keeps lists, hyperlinks and fields inside notes")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	fl_AutoNumPtr list(new fl_AutoNum(1, 0, NUMBERED_LIST, 1, "%L.", ".", doc, nullptr));
	doc->addList(list);
	const PP_PropertyVector listAtts = {
		"listid", "1",
		"level", "1",
		"parentid", "0"
	};
	const PP_PropertyVector href = {
		"xlink:href", "https://example.test/note"
	};
	const PP_PropertyVector fieldAtts = {
		"type", "page_number"
	};
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("CorpsNoteFmt"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionFootnote)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block, listAtts, PP_NOPROPS)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("ListeNote"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Hyperlink, href, PP_NOPROPS)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("LienNote"))) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Hyperlink, PP_NOPROPS, PP_NOPROPS)) ||
		!TFPASS(doc->insertObject(document_end(doc), PTO_Field, fieldAtts, PP_NOPROPS)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndFootnote)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtnotefmt", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}
	const std::string word = ole_read(ole, "WordDocument");
	TFPASS(word.find(utf16_ascii("ListeNote")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("LienNote")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("HYPERLINK")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("PAGE")) != std::string::npos);
	package_close(input, ole);

	PD_Document * again = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(again->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		const std::string text = document_text(again);
		TFPASS(text.find("ListeNote") != std::string::npos);
		TFPASS(text.find("LienNote") != std::string::npos);
		TFPASS(!block_value_for_text(again, "ListeNote", "listid").empty());
		TFPASS(!first_strux_value(again, PTX_SectionFootnote, "footnote-id").empty());
	}
	again->unref();
	std::remove(path.c_str());
}

TFTEST_MAIN("DOC export flattens nested tables without Word 2000 itap")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("CorpsImbrique"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("CelluleExt"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_SectionCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_Block)) ||
		!TFPASS(doc->insertSpan(document_end(doc), std::string("CelluleInt"))) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndCell)) ||
		!TFPASS(doc->insertStrux(document_end(doc), PTX_EndTable)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtnest", ".doc");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(path, input, gsf_infile_msole_new);
	if (!TFPASS(ole != nullptr))
	{
		package_close(input, ole);
		std::remove(path.c_str());
		return;
	}
	const std::string word = ole_read(ole, "WordDocument");
	TFPASS(word.find(utf16_ascii("CelluleExt")) != std::string::npos);
	TFPASS(word.find(utf16_ascii("CelluleInt")) != std::string::npos);
	TFPASS(word.find(std::string("\x49\x66", 2)) == std::string::npos);
	package_close(input, ole);

	PD_Document * again = new PD_Document();
	if (TFPASS(UT_IS_IE_SUCCESS(again->readFromFile(path.c_str(), IEFT_Unknown, nullptr))))
	{
		const std::string text = document_text(again);
		TFPASS(text.find("CelluleExt") != std::string::npos);
		TFPASS(text.find("CelluleInt") != std::string::npos);
	}
	again->unref();
	std::remove(path.c_str());
}

TFTEST_MAIN("DOCX import keeps Strict alignment, keep, caps and section margins")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const char * types =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const char * rels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const char * docrels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"/>";
	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<document xmlns=\"http://purl.oclc.org/ooxml/wordprocessingml/main\">"
		"<body>"
		"<p><pPr><jc val=\"start\"/><keepNext/><keepLines/></pPr>"
		"<r><rPr><caps/><smallCaps/></rPr><t>StrictKeep</t></r></p>"
		"<p><pPr><jc val=\"end\"/><ind start=\"720\" end=\"360\"/></pPr>"
		"<r><t>StrictEnd</t></r></p>"
		"<sectPr><pgMar top=\"2880\" right=\"1440\" bottom=\"1440\" left=\"1440\" header=\"720\" footer=\"720\"/></sectPr>"
		"</body></document>";

	const std::string path = UT_createTmpFile("fmtstrict", ".docx");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_docx_parts(path, types, rels, document, docrels, "", "")))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("StrictKeep") != std::string::npos);
	TFPASS(block_value_for_text(doc, "StrictKeep", "text-align") == "left");
	TFPASS(block_value_for_text(doc, "StrictKeep", "keep-with-next") == "yes");
	TFPASS(block_value_for_text(doc, "StrictKeep", "keep-together") == "yes");
	TFPASS(text_property(doc, "StrictKeep", "text-transform") == "uppercase");
	TFPASS(text_property(doc, "StrictKeep", "font-variant") == "small-caps");
	TFPASS(block_value_for_text(doc, "StrictEnd", "text-align") == "right");
	TFPASS(first_strux_value(doc, PTX_Section, "page-margin-top").find("2") == 0);
	doc->unref();
}

TFTEST_MAIN("DOCX import applies numbering startOverride and title page headers")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const char * types =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"<Override PartName=\"/word/numbering.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml\"/>"
		"<Override PartName=\"/word/settings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml\"/>"
		"<Override PartName=\"/word/header1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>"
		"<Override PartName=\"/word/footnotes.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml\"/>"
		"</Types>";
	const char * rels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const char * docrels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rIdNum\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering\" Target=\"numbering.xml\"/>"
		"<Relationship Id=\"rIdSet\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings\" Target=\"settings.xml\"/>"
		"<Relationship Id=\"rIdHdr\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"header1.xml\"/>"
		"<Relationship Id=\"rIdFn\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes\" Target=\"footnotes.xml\"/>"
		"</Relationships>";
	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
		"<w:body>"
		"<w:p><w:pPr><w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr></w:pPr>"
		"<w:r><w:t>OverrideItem</w:t></w:r></w:p>"
		"<w:p><w:r><w:footnoteReference w:id=\"1\"/></w:r></w:p>"
		"<w:sectPr>"
		"<w:headerReference w:type=\"first\" r:id=\"rIdHdr\"/>"
		"<w:titlePg/>"
		"</w:sectPr>"
		"</w:body></w:document>";
	const char * numbering =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:numbering xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:abstractNum w:abstractNumId=\"0\">"
		"<w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/></w:lvl>"
		"</w:abstractNum>"
		"<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/>"
		"<w:lvlOverride w:ilvl=\"0\"><w:startOverride w:val=\"5\"/>"
		"<w:lvl w:ilvl=\"0\"><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/></w:lvl>"
		"</w:lvlOverride>"
		"</w:num></w:numbering>";
	const char * settings =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:evenAndOddHeaders/>"
		"</w:settings>";
	const char * header =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:hdr xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:p><w:r><w:t>TitrePage</w:t></w:r></w:p>"
		"</w:hdr>";
	const char * footnotes =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:footnotes xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:footnote w:id=\"1\">"
		"<w:tbl><w:tr><w:tc><w:p><w:r><w:t>NoteTable</w:t></w:r></w:p></w:tc></w:tr></w:tbl>"
		"</w:footnote></w:footnotes>";

	const std::string path = UT_createTmpFile("fmtnum", ".docx");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_docx_parts(path, types, rels, document, docrels,
			"numbering.xml", numbering, "settings.xml", settings,
			"header1.xml", header, "footnotes.xml", footnotes)))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	const std::string text = document_text(doc);
	TFPASS(text.find("OverrideItem") != std::string::npos);
	TFPASS(text.find("TitrePage") != std::string::npos);
	TFPASS(text.find("NoteTable") != std::string::npos);
	TFPASS(!first_strux_value(doc, PTX_Section, "header-first").empty());
	const std::string listid = block_value_for_text(doc, "OverrideItem", "listid");
	TFPASS(!listid.empty() && listid != "0");
	if (!listid.empty())
	{
		fl_AutoNumPtr list = doc->getListByID(static_cast<UT_uint32>(atoi(listid.c_str())));
		TFPASS(list && list->getStartValue32() == 5);
	}
	doc->unref();
}

TFTEST_MAIN("DOCX sniffer rejects a spreadsheet package")
{
	ensure_plugin(".docx", "openxml");
	const char * types =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
		"</Types>";
	const char * rels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const char * docrels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"/>";
	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:body><w:p><w:r><w:t>SniffSheet</w:t></w:r></w:p></w:body></w:document>";

	const std::string path = UT_createTmpFile("fmtsniff", ".zip");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_docx_parts(path, types, rels, document, docrels, "", "")))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	const std::string text = UT_IS_IE_SUCCESS(err) ? document_text(doc) : std::string();
	doc->unref();
	TFPASS(text.find("SniffSheet") == std::string::npos);
}

TFTEST_MAIN("ODT import resolves namespace URIs, settings, header lists and grouped images")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	const char * content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<o:document-content xmlns:o=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:t=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
		" xmlns:d=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
		" xmlns:s=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\""
		" xmlns:x=\"http://www.w3.org/1999/xlink\""
		" o:version=\"1.2\">"
		"<o:body><o:text>"
		"<t:p>PrefixBody</t:p>"
		"<d:g>"
		"<d:frame d:name=\"Grouped\" t:anchor-type=\"as-char\" s:width=\"0.2in\" s:height=\"0.2in\">"
		"<d:image x:href=\"Pictures/tiny.png\"/>"
		"</d:frame>"
		"</d:g>"
		"</o:text></o:body></o:document-content>";
	const char * styles =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-styles xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
		" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\">"
		"<office:automatic-styles>"
		"<style:page-layout style:name=\"PM1\">"
		"<style:page-layout-properties fo:page-width=\"21cm\" fo:page-height=\"29.7cm\"/>"
		"</style:page-layout>"
		"<text:list-style style:name=\"HL1\">"
		"<text:list-level-style-bullet text:level=\"1\" text:bullet-char=\"•\"/>"
		"</text:list-style>"
		"</office:automatic-styles>"
		"<office:master-styles>"
		"<style:master-page style:name=\"Standard\" style:page-layout-name=\"PM1\">"
		"<style:header>"
		"<text:list text:style-name=\"HL1\"><text:list-item><text:p>HeaderListItem</text:p></text:list-item></text:list>"
		"</style:header>"
		"</style:master-page>"
		"</office:master-styles>"
		"</office:document-styles>";
	const char * settings =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-settings xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\">"
		"<office:settings><config:config-item-set config:name=\"ooo:view-settings\">"
		"<config:config-item config:name=\"ZoomFactor\" config:type=\"short\">168</config:config-item>"
		"</config:config-item-set></office:settings></office:document-settings>";

	UT_ConstByteBufPtr png = tiny_png();
	const std::string picture(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());
	const std::string path = UT_createTmpFile("fmtodtns", ".odt");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_odt(path, content, styles, settings, picture)))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	const std::string text = document_text(doc);
	TFPASS(text.find("PrefixBody") != std::string::npos);
	TFPASS(text.find("HeaderListItem") != std::string::npos);
	TFPASS(count_images(doc) >= 1);
	doc->unref();
}

TFTEST_MAIN("ODT import reads office:binary-data images")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	UT_ConstByteBufPtr png = tiny_png();
	gchar * encoded = g_base64_encode(png->getPointer(0), png->getLength());
	if (!TFPASS(encoded != nullptr))
		return;
	std::string content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
		" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
		" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\">"
		"<office:body><office:text><text:p>BinaryImage"
		"<draw:frame text:anchor-type=\"as-char\" svg:width=\"0.2in\" svg:height=\"0.2in\">"
		"<draw:image><office:binary-data>";
	content += encoded;
	content +=
		"</office:binary-data></draw:image></draw:frame>"
		"</text:p></office:text></office:body></office:document-content>";
	g_free(encoded);

	const std::string path = UT_createTmpFile("fmtodtbin", ".odt");
	if (!TFPASS(!path.empty()) || !TFPASS(write_odt(path, content)))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("BinaryImage") != std::string::npos);
	TFPASS(count_images(doc) >= 1);
	doc->unref();
}

TFTEST_MAIN("ODT export writes math anchors and notes configuration")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	const char payload[] = "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mi>x</mi></math>";
	UT_ByteBufPtr bytes(new UT_ByteBuf);
	bytes->append(reinterpret_cast<const UT_Byte *>(payload), static_cast<UT_uint32>(sizeof payload - 1));
	const PP_PropertyVector atts = {"dataid", "eq1"};
	const PP_PropertyVector props = {"width", "120", "height", "40"};
	if (!TFPASS(doc->createDataItem("eq1", false, bytes, "application/mathml+xml", nullptr)) ||
		!TFPASS(doc->insertObject(first_block_content(doc), PTO_Math, atts, props)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtodtmath", ".odt");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(path, input, gsf_infile_zip_new);
	const std::string content = zip ? zip_read(zip, "content.xml") : std::string();
	const std::string styles = zip ? zip_read(zip, "styles.xml") : std::string();
	package_close(input, zip);
	std::remove(path.c_str());
	TFPASS(content.find("text:anchor-type=\"as-char\"") != std::string::npos);
	TFPASS(styles.find("text:notes-configuration") != std::string::npos);
	TFPASS(styles.find("text:note-class=\"footnote\"") != std::string::npos);
	TFPASS(styles.find("text:note-class=\"endnote\"") != std::string::npos);
}

static void append_le32(std::string & out, UT_uint32 value)
{
	out.push_back(static_cast<char>(value & 0xff));
	out.push_back(static_cast<char>((value >> 8) & 0xff));
	out.push_back(static_cast<char>((value >> 16) & 0xff));
	out.push_back(static_cast<char>((value >> 24) & 0xff));
}

static std::string make_emf_with_bounds(UT_sint32 left, UT_sint32 top, UT_sint32 right, UT_sint32 bottom)
{
	std::string emf;
	emf.reserve(108);
	append_le32(emf, 1); // EMR_HEADER
	append_le32(emf, 88);
	append_le32(emf, static_cast<UT_uint32>(left));
	append_le32(emf, static_cast<UT_uint32>(top));
	append_le32(emf, static_cast<UT_uint32>(right));
	append_le32(emf, static_cast<UT_uint32>(bottom));
	append_le32(emf, 0);
	append_le32(emf, 0);
	append_le32(emf, 1000);
	append_le32(emf, 1000);
	emf.append(" EMF", 4);
	append_le32(emf, 0x00010000);
	append_le32(emf, 108);
	append_le32(emf, 2);
	emf.append(4, '\0'); // nHandles + reserved
	append_le32(emf, 0);
	append_le32(emf, 0);
	append_le32(emf, 0);
	append_le32(emf, 100);
	append_le32(emf, 100);
	append_le32(emf, 10);
	append_le32(emf, 10);
	append_le32(emf, 14); // EMR_EOF
	append_le32(emf, 20);
	append_le32(emf, 0);
	append_le32(emf, 16);
	append_le32(emf, 20);
	return emf;
}

TFTEST_MAIN("EMF overflow rclBounds does not crash import")
{
	const std::string emf = make_emf_with_bounds(
		static_cast<UT_sint32>(0x80000000),
		static_cast<UT_sint32>(0x80000000),
		static_cast<UT_sint32>(0x7fffffff),
		static_cast<UT_sint32>(0x7fffffff));
	PD_Document * doc = import_bytes(emf, ".emf");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(count_images(doc) >= 1);
		doc->unref();
	}

	const std::string wide = make_emf_with_bounds(-2000000000, 0, 2000000000, 100);
	PD_Document * wideDoc = import_bytes(wide, ".emf");
	if (TFPASS(wideDoc != nullptr))
	{
		TFPASS(count_images(wideDoc) >= 1);
		wideDoc->unref();
	}
}

TFTEST_MAIN("RTF empty pict group keeps surrounding text")
{
	PD_Document * doc = import_bytes(
		"{\\rtf1\\ansi\\pard BeforePict{\\pict}AfterPict\\par}",
		".rtf");
	if (TFPASS(doc != nullptr))
	{
		const std::string text = document_text(doc);
		TFPASS(text.find("BeforePict") != std::string::npos);
		TFPASS(text.find("AfterPict") != std::string::npos);
		doc->unref();
	}
}

TFTEST_MAIN("RTF wbitmap with huge dimensions is rejected")
{
	PD_Document * doc = import_bytes(
		"{\\rtf1\\ansi\\pard BeforeWbm{\\pict\\wbitmap0\\picw65536\\pich65536"
		"\\wbmwidthbytes65536\\wbmbitspixel1 00}AfterWbm\\par}",
		".rtf");
	if (TFPASS(doc != nullptr))
	{
		const std::string text = document_text(doc);
		TFPASS(text.find("BeforeWbm") != std::string::npos);
		TFPASS(text.find("AfterWbm") != std::string::npos);
		TFPASS(count_images(doc) == 0);
		doc->unref();
	}
}

static void poke_le32(std::string & bytes, std::string::size_type at, unsigned value)
{
	if (at + 4 > bytes.size())
		return;
	bytes[at] = static_cast<char>(value & 0xff);
	bytes[at + 1] = static_cast<char>((value >> 8) & 0xff);
	bytes[at + 2] = static_cast<char>((value >> 16) & 0xff);
	bytes[at + 3] = static_cast<char>((value >> 24) & 0xff);
}

static bool ole_write_named(GsfOutfile * ole, const char * name, const std::string & data)
{
	GsfOutput * stream = gsf_outfile_new_child(ole, name, FALSE);
	if (!stream)
		return false;
	bool ok = true;
	if (!data.empty())
		ok = gsf_output_write(stream, data.size(), reinterpret_cast<const guint8 *>(data.data())) != FALSE;
	const bool closed = gsf_output_close(stream) != FALSE;
	g_object_unref(stream);
	return ok && closed;
}

static bool rebuild_doc_bytes(const std::string & word, const std::string & table,
	const std::string & data, std::string & out)
{
	out.clear();
	GsfOutput * memory = gsf_output_memory_new();
	if (!memory)
		return false;
	GsfOutfile * ole = gsf_outfile_msole_new(memory);
	if (!ole)
	{
		g_object_unref(memory);
		return false;
	}
	bool ok = ole_write_named(ole, "WordDocument", word) &&
		ole_write_named(ole, "1Table", table);
	if (ok && !data.empty())
		ok = ole_write_named(ole, "Data", data);
	const bool closed = gsf_output_close(GSF_OUTPUT(ole)) != FALSE;
	g_object_unref(ole);
	if (ok && closed)
	{
		const guint8 * bytes = gsf_output_memory_get_bytes(GSF_OUTPUT_MEMORY(memory));
		const gsf_off_t size = gsf_output_size(memory);
		if (bytes && size > 0)
			out.assign(reinterpret_cast<const char *>(bytes), static_cast<size_t>(size));
		else
			ok = false;
	}
	else
		ok = false;
	g_object_unref(memory);
	return ok && !out.empty();
}

static std::string fs_path(const std::string & path)
{
	if (path.compare(0, 7, "file://") == 0)
	{
		char * local = g_filename_from_uri(path.c_str(), nullptr, nullptr);
		if (local)
		{
			std::string out(local);
			g_free(local);
			return out;
		}
	}
	return path;
}

static bool load_doc_streams(const std::string & path, std::string & word,
	std::string & table, std::string & data)
{
	GsfInput * input = nullptr;
	GsfInfile * ole = package_open(fs_path(path), input, gsf_infile_msole_new);
	if (!ole)
	{
		package_close(input, ole);
		return false;
	}
	word = ole_read(ole, "WordDocument");
	table = ole_read(ole, "1Table");
	data = ole_read(ole, "Data");
	package_close(input, ole);
	return word.size() >= 0x262 && !table.empty();
}

TFTEST_MAIN("DOC Word97Test and textbox sample still open")
{
	std::string path;
	std::string text;

	TFPASS(TF_Test::ensure_test_data("/test/wp/Word97Test.doc", path));
	if (load_text(path, text))
		TFPASS(text.find("Richard Of York") != std::string::npos);

	TFPASS(TF_Test::ensure_test_data("/test/wp/bugs/874.doc", path));
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	TFPASS(UT_IS_IE_SUCCESS(err));
	doc->unref();
}

TFTEST_MAIN("DOC with PlcftxbxTxt too short does not crash")
{
	std::string path;
	TFPASS(TF_Test::ensure_test_data("/test/wp/bugs/874.doc", path));

	std::string word;
	std::string table;
	std::string data;
	if (!TFPASS(load_doc_streams(path, word, table, data)))
		return;

	TFPASS(le32(word, 0x64) > 0);
	TFPASS(le32(word, 0x25E) > 0);

	poke_le32(word, 0x25E, 0);
	std::string forged;
	if (!TFPASS(rebuild_doc_bytes(word, table, data, forged)))
		return;

	PD_Document * doc = import_bytes(forged, ".doc");
	if (TFPASS(doc != nullptr))
		doc->unref();

	if (!TFPASS(load_doc_streams(path, word, table, data)))
		return;
	poke_le32(word, 0x25E, 8);
	forged.clear();
	if (!TFPASS(rebuild_doc_bytes(word, table, data, forged)))
		return;
	PD_Document * shortDoc = import_bytes(forged, ".doc");
	if (TFPASS(shortDoc != nullptr))
		shortDoc->unref();
}

TFTEST_MAIN("DOC bookmark without a name is ignored")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * src = sample_document();
	if (!TFPASS(src != nullptr))
		return;
	const std::string path = UT_createTmpFile("fmtbmk", ".doc");
	if (!TFPASS(!path.empty()))
	{
		src->unref();
		return;
	}
	const UT_Error err = src->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	src->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	std::string word;
	std::string table;
	std::string data;
	const bool loaded = load_doc_streams(path, word, table, data);
	std::remove(path.c_str());
	if (!TFPASS(loaded))
		return;

	const unsigned ccp = le32(word, 0x4C);
	const unsigned fcBkf = static_cast<unsigned>(table.size());
	// One bookmark: 2 CPs and one 4-byte BKF, then 2 CPs in Plcfbkl.
	append_le32(table, 0);
	append_le32(table, ccp > 0 ? ccp : 1);
	append_le32(table, 0);
	const unsigned fcBkl = static_cast<unsigned>(table.size());
	append_le32(table, 1);
	append_le32(table, ccp > 0 ? ccp : 1);

	poke_le32(word, 0x14A, fcBkf);
	poke_le32(word, 0x14E, 12);
	poke_le32(word, 0x152, fcBkl);
	poke_le32(word, 0x156, 8);
	poke_le32(word, 0x142, 0);
	poke_le32(word, 0x146, 0);

	std::string forged;
	if (!TFPASS(rebuild_doc_bytes(word, table, data, forged)))
		return;

	PD_Document * doc = import_bytes(forged, ".doc");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(text_has_markers(document_text(doc)));
		doc->unref();
	}
}

TFTEST_MAIN("DOC annotation PlcfandTxt shorter than PlcfandRef does not crash")
{
	if (!exporter_known(".doc"))
		return;

	PD_Document * src = new PD_Document();
	if (!TFPASS(src->newDocument() == UT_OK))
	{
		src->unref();
		return;
	}
	if (!TFPASS(src->insertSpan(first_block_content(src), std::string("CorpsAnn"))) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_SectionAnnotation)) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_Block)) ||
		!TFPASS(src->insertSpan(document_end(src), std::string("NoteAnn"))) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_EndAnnotation)) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_SectionAnnotation)) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_Block)) ||
		!TFPASS(src->insertSpan(document_end(src), std::string("NoteAnn2"))) ||
		!TFPASS(src->insertStrux(document_end(src), PTX_EndAnnotation)))
	{
		src->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtann", ".doc");
	if (!TFPASS(!path.empty()))
	{
		src->unref();
		return;
	}
	const UT_Error err = src->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	src->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	std::string word;
	std::string table;
	std::string data;
	const bool loaded = load_doc_streams(path, word, table, data);
	std::remove(path.c_str());
	if (!TFPASS(loaded))
		return;

	TFPASS(le32(word, 0x5C) > 0);
	poke_le32(word, 0xC6, 8);
	std::string forged;
	if (!TFPASS(rebuild_doc_bytes(word, table, data, forged)))
		return;

	PD_Document * doc = import_bytes(forged, ".doc");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(document_text(doc).find("CorpsAnn") != std::string::npos);
		doc->unref();
	}
}

TFTEST_MAIN("ABW with orphan </textmeta> opens without crashing")
{
	const char * abw =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<abiword version=\"3.1.0\" fileformat=\"1.1\" xmlns=\"http://www.abisource.com/awml.dtd\">\n"
		"<section>\n"
		"<p>TexteMetaOrphelin</p>\n"
		"</textmeta>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * doc = import_bytes(abw, ".abw");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(document_text(doc).find("TexteMetaOrphelin") != std::string::npos);
		doc->unref();
	}
}

TFTEST_MAIN("HTML file starting with <HTML> is imported as HTML")
{
	PD_Document * doc = import_bytes(
		"<HTML><BODY><P>HtmlMajuscule</P></BODY></HTML>",
		".html");
	if (!TFPASS(doc != nullptr))
		return;
	const std::string text = document_text(doc);
	doc->unref();
	TFPASS(text.find("HtmlMajuscule") != std::string::npos);
	TFPASS(text.find("<HTML>") == std::string::npos);
	TFPASS(text.find("<BODY>") == std::string::npos);
}

TFTEST_MAIN("RTF HTML and ABW preceded by a UTF-8 BOM are recognized")
{
	const std::string bom("\xef\xbb\xbf");

	PD_Document * rtf = import_bytes(bom + "{\\rtf1\\ansi\\pard BomRtfUn\\par}", ".rtf");
	if (TFPASS(rtf != nullptr))
	{
		TFPASS(document_text(rtf).find("BomRtfUn") != std::string::npos);
		TFPASS(document_text(rtf).find("\\rtf") == std::string::npos);
		rtf->unref();
	}

	PD_Document * html = import_bytes(bom + "<html><body><p>BomHtmlUn</p></body></html>", ".html");
	if (TFPASS(html != nullptr))
	{
		TFPASS(document_text(html).find("BomHtmlUn") != std::string::npos);
		TFPASS(document_text(html).find("<html>") == std::string::npos);
		html->unref();
	}

	PD_Document * abw = import_bytes(
		bom + "<abiword version=\"3.1.0\" fileformat=\"1.1\"><section><p>BomAbwUn</p></section></abiword>",
		".abw");
	if (TFPASS(abw != nullptr))
	{
		TFPASS(document_text(abw).find("BomAbwUn") != std::string::npos);
		TFPASS(document_text(abw).find("<abiword") == std::string::npos);
		abw->unref();
	}
}

TFTEST_MAIN("Minimal PNG opened as a document is not read as text")
{
	const UT_ConstByteBufPtr png = tiny_png();
	if (!TFPASS(png && png->getLength() > 8))
		return;
	const std::string bytes(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());
	PD_Document * doc = import_bytes(bytes, ".png");
	if (!TFPASS(doc != nullptr))
		return;
	TFPASS(count_images(doc) >= 1);
	TFPASS(document_text(doc).find("PNG") == std::string::npos);
	doc->unref();

	PD_Document * plain = import_bytes("TexteOrdinairePng", ".txt");
	if (TFPASS(plain != nullptr))
	{
		TFPASS(document_text(plain).find("TexteOrdinairePng") != std::string::npos);
		plain->unref();
	}
}

TFTEST_MAIN("HTML export keeps an image/svg+xml picture")
{
	if (!exporter_known(".html"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}

	static const char svg[] =
		"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">"
		"<rect width=\"8\" height=\"8\" fill=\"red\"/></svg>";
	UT_ByteBufPtr buf(new UT_ByteBuf);
	buf->append(reinterpret_cast<const UT_Byte *>(svg), static_cast<UT_uint32>(sizeof(svg) - 1));
	const PP_PropertyVector imageAtts = {"dataid", "svg1"};
	const PP_PropertyVector imageProps = {"width", "0.2in", "height", "0.2in"};
	if (!TFPASS(doc->createDataItem("svg1", false, buf, "image/svg+xml", nullptr)) ||
		!TFPASS(doc->insertObject(first_block_content(doc), PTO_Image, imageAtts, imageProps)))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmthtmlsvg", ".html");
	if (!TFPASS(!path.empty()))
	{
		doc->unref();
		return;
	}
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	const std::string html = file_contents(path);
	std::remove(path.c_str());
	TFPASS(html.find("<img") != std::string::npos || html.find("<IMG") != std::string::npos);
	TFPASS(html.find(".svg") != std::string::npos || html.find("svg+xml") != std::string::npos ||
		html.find("<svg") != std::string::npos);
}

TFTEST_MAIN("Imported HTML list does not set field-font to the string nullptr")
{
	PD_Document * doc = import_bytes(
		"<html><body><ul><li>ItemListeHtml</li></ul></body></html>",
		".html");
	if (!TFPASS(doc != nullptr))
		return;
	TFPASS(document_text(doc).find("ItemListeHtml") != std::string::npos);
	const std::string font = block_value_for_text(doc, "ItemListeHtml", "field-font");
	doc->unref();
	TFPASS(font != "nullptr");
	TFPASS(font.find("nullptr") == std::string::npos);
}

TFTEST_MAIN("Cocoa PDF export keeps extractable e-acute text")
{
	if (!exporter_known(".pdf"))
		return;

	PD_Document * doc = new PD_Document();
	if (!TFPASS(doc->newDocument() == UT_OK))
	{
		doc->unref();
		return;
	}
	if (!TFPASS(doc->insertSpan(first_block_content(doc), std::string("caf\xc3\xa9Pdf"))))
	{
		doc->unref();
		return;
	}

	const std::string path = UT_createTmpFile("fmtpdfutf", ".pdf");
	const UT_Error err = doc->AD_Document::saveAs(path.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	if (!TFPASS(err == UT_OK))
	{
		std::remove(path.c_str());
		return;
	}

	const std::string bytes = file_contents(path);
	std::remove(path.c_str());
	TFPASS(bytes.compare(0, 5, "%PDF-") == 0);
	const std::string decoded = pdf_inflate_streams(bytes);
	const std::string literals = pdf_literals(bytes) + pdf_literals(decoded);
	const std::string utf16CafePdf("c\0a\0f\0\xe9\0P\0d\0f", 14);
	// Core Graphics stores e-acute as a MacRoman or WinAnsi byte in the
	// page content stream, which pdf_literals joins back into one word.
	const std::string macRomanCafePdf("caf\x8ePdf");
	const std::string winAnsiCafePdf("caf\xe9Pdf");
	const bool cmapHasAcute =
		decoded.find("00E9") != std::string::npos ||
		decoded.find("00e9") != std::string::npos ||
		bytes.find("00E9") != std::string::npos ||
		bytes.find("00e9") != std::string::npos;
	const bool hasAcute =
		pdf_has_text(bytes, "caf\xc3\xa9Pdf") ||
		literals.find(utf16CafePdf) != std::string::npos ||
		literals.find(macRomanCafePdf) != std::string::npos ||
		literals.find(winAnsiCafePdf) != std::string::npos ||
		(cmapHasAcute && pdf_has_text(bytes, "caf") && pdf_has_text(bytes, "Pdf"));
	TFPASS(hasAcute);
}

static bool write_epub_oebps(const std::string & path, const std::string & body_text)
{
	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!sink)
		return false;
	GsfOutfile * zip = gsf_outfile_zip_new(sink, &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!zip)
	{
		g_object_unref(sink);
		return false;
	}

	const char * container =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<container version=\"1.0\" xmlns=\"urn:oasis:names:tc:opendocument:xmlns:container\">"
		"<rootfiles><rootfile full-path=\"OEBPS/content.opf\" media-type=\"application/oebps-package+xml\"/>"
		"</rootfiles></container>";
	const std::string opf =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<package xmlns=\"http://www.idpf.org/2007/opf\" unique-identifier=\"id\" version=\"2.0\">"
		"<metadata xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>Test</dc:title>"
		"<dc:language>en</dc:language><dc:identifier id=\"id\">id</dc:identifier></metadata>"
		"<manifest><item id=\"chap\" href=\"chapter.xhtml\" media-type=\"application/xhtml+xml\"/></manifest>"
		"<spine><itemref idref=\"chap\"/></spine></package>";
	const std::string chapter =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<html xmlns=\"http://www.w3.org/1999/xhtml\"><head><title>c</title></head>"
		"<body><p>" + body_text + "</p></body></html>";

	bool ok = zip_store(zip, "mimetype", "application/epub+zip");
	GsfOutfile * meta = ok ? zip_dir(zip, "META-INF") : nullptr;
	if (meta)
	{
		ok = zip_store(meta, "container.xml", container) && ok;
		ok = gsf_output_close(GSF_OUTPUT(meta)) && ok;
		g_object_unref(meta);
	}
	else
		ok = false;
	GsfOutfile * oebps = ok ? zip_dir(zip, "OEBPS") : nullptr;
	if (oebps)
	{
		ok = zip_store(oebps, "content.opf", opf) && ok;
		ok = zip_store(oebps, "chapter.xhtml", chapter) && ok;
		ok = gsf_output_close(GSF_OUTPUT(oebps)) && ok;
		g_object_unref(oebps);
	}
	else
		ok = false;

	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	ok = gsf_output_close(sink) && ok;
	g_object_unref(sink);
	return ok;
}

static std::string document_data_payloads(PD_Document * doc)
{
	std::string all;
	const char * name = nullptr;
	std::string mime;
	UT_ConstByteBufPtr buf;
	if (!doc)
		return all;
	for (UT_uint32 i = 0; doc->enumDataItems(i, nullptr, &name, buf, &mime); ++i)
	{
		if (!buf || !buf->getLength())
			continue;
		all.append(reinterpret_cast<const char *>(buf->getPointer(0)), buf->getLength());
	}
	return all;
}

TFTEST_MAIN("EPUB import opens an OPF stored under OEBPS")
{
	ensure_plugin(".epub", "epub");
	const std::string path = UT_createTmpFile("fmtepub", ".epub");
	if (!TFPASS(!path.empty()) || !TFPASS(write_epub_oebps(path, "EpubOebpsBody")))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("EpubOebpsBody") != std::string::npos);
	doc->unref();
}

TFTEST_MAIN("ODT import still opens when manifest.rdf is unreadable")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	const char * content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\">"
		"<office:body><office:text><text:p>RdfStillOpens</text:p></office:text></office:body>"
		"</office:document-content>";
	const std::string path = UT_createTmpFile("fmtodtrdf", ".odt");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_odt(path, content, "", "", "", "manifest.rdf", "<<<not-rdf")))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("RdfStillOpens") != std::string::npos);
	doc->unref();
}

TFTEST_MAIN("ODT math keeps MathML attributes and exports without width")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	const char * content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
		" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\""
		" xmlns:math=\"http://www.w3.org/1998/Math/MathML\">"
		"<office:body><office:text><text:p>MathAttr"
		"<draw:frame text:anchor-type=\"as-char\" svg:width=\"1in\" svg:height=\"0.4in\""
		" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\">"
		"<draw:object><math:math display=\"inline\">"
		"<math:mfrac linethickness=\"2\"><math:mi mathvariant=\"bold\">x</math:mi>"
		"<math:mi>y</math:mi></math:mfrac></math:math></draw:object>"
		"</draw:frame></text:p></office:text></office:body></office:document-content>";
	const std::string path = UT_createTmpFile("fmtodtmathattr", ".odt");
	if (!TFPASS(!path.empty()) || !TFPASS(write_odt(path, content)))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	const std::string payloads = document_data_payloads(doc);
	TFPASS(payloads.find("linethickness") != std::string::npos);
	TFPASS(payloads.find("mathvariant") != std::string::npos);
	doc->unref();

	PD_Document * exportDoc = new PD_Document();
	if (!TFPASS(exportDoc->newDocument() == UT_OK))
	{
		exportDoc->unref();
		return;
	}
	const char payload[] = "<math xmlns=\"http://www.w3.org/1998/Math/MathML\"><mi>z</mi></math>";
	UT_ByteBufPtr bytes(new UT_ByteBuf);
	bytes->append(reinterpret_cast<const UT_Byte *>(payload), static_cast<UT_uint32>(sizeof payload - 1));
	const PP_PropertyVector atts = {"dataid", "eqbare", "latexid", "latexb"};
	if (!TFPASS(exportDoc->createDataItem("eqbare", false, bytes, "application/mathml+xml", nullptr)) ||
		!TFPASS(exportDoc->insertObject(first_block_content(exportDoc), PTO_Math, atts, PP_NOPROPS)))
	{
		exportDoc->unref();
		return;
	}
	const std::string exportPath = UT_createTmpFile("fmtodtmathbare", ".odt");
	const UT_Error exportErr = exportDoc->AD_Document::saveAs(exportPath.c_str(), IEFT_Unknown, false, nullptr);
	exportDoc->unref();
	if (!TFPASS(exportErr == UT_OK))
	{
		std::remove(exportPath.c_str());
		return;
	}
	GsfInput * input = nullptr;
	GsfInfile * zip = package_open(exportPath, input, gsf_infile_zip_new);
	const std::string exported = zip ? zip_read(zip, "content.xml") : std::string();
	package_close(input, zip);
	std::remove(exportPath.c_str());
	TFPASS(exported.find("draw:object") != std::string::npos);
	TFPASS(exported.find("<mi>z</mi>") != std::string::npos || exported.find("math:mi") != std::string::npos);
}

TFTEST_MAIN("ODT import keeps more than 1024 repeated rows")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	const char * content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\""
		" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\">"
		"<office:body><office:text><table:table>"
		"<table:table-column table:number-columns-repeated=\"1\"/>"
		"<table:table-row table:number-rows-repeated=\"1025\">"
		"<table:table-cell office:value-type=\"string\"><text:p>RepRow</text:p></table:table-cell>"
		"</table:table-row>"
		"<table:table-row><table:table-cell office:value-type=\"string\">"
		"<text:p>AfterRepeat</text:p></table:table-cell></table:table-row>"
		"</table:table></office:text></office:body></office:document-content>";
	const std::string path = UT_createTmpFile("fmtodtrepeat", ".odt");
	if (!TFPASS(!path.empty()) || !TFPASS(write_odt(path, content)))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(count_strux(doc, PTX_SectionCell) >= 1026);
	TFPASS(document_text(doc).find("AfterRepeat") != std::string::npos);
	doc->unref();
}

TFTEST_MAIN("DOCX import still opens the body when a header part is missing")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const char * types =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const char * rels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const char * docrels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rIdHdr\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"header1.xml\"/>"
		"</Relationships>";
	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""
		" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
		"<w:body><w:p><w:r><w:t>CorpsSansEntete</w:t></w:r></w:p>"
		"<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdHdr\"/>"
		"<w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>"
		"</w:body></w:document>";
	const std::string path = UT_createTmpFile("fmtdocxhdr", ".docx");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_docx_parts(path, types, rels, document, docrels, "", "")))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("CorpsSansEntete") != std::string::npos);
	doc->unref();
}

TFTEST_MAIN("DOCX import caps an enormous gridSpan")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const char * document =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
		"<w:body><w:tbl><w:tr><w:tc>"
		"<w:tcPr><w:gridSpan w:val=\"99999\"/></w:tcPr>"
		"<w:p><w:r><w:t>SpanCell</w:t></w:r></w:p>"
		"</w:tc></w:tr></w:tbl>"
		"<w:p><w:r><w:t>AfterSpan</w:t></w:r></w:p>"
		"</w:body></w:document>";
	const std::string path = UT_createTmpFile("fmtdocxspan", ".docx");
	if (!TFPASS(!path.empty()) || !TFPASS(write_docx(path, document)))
	{
		std::remove(path.c_str());
		return;
	}
	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("SpanCell") != std::string::npos);
	const std::string right = first_strux_value(doc, PTX_SectionCell, "right-attach");
	TFPASS(!right.empty() && atoi(right.c_str()) <= 64);
	doc->unref();
}

TFTEST_MAIN("DOCX export remains valid twice in a row")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	PD_Document * doc = sample_document();
	if (!TFPASS(doc != nullptr))
		return;
	const std::string path1 = UT_createTmpFile("fmtdocxexp1", ".docx");
	const std::string path2 = UT_createTmpFile("fmtdocxexp2", ".docx");
	const UT_Error err1 = doc->AD_Document::saveAs(path1.c_str(), IEFT_Unknown, false, nullptr);
	const UT_Error err2 = doc->AD_Document::saveAs(path2.c_str(), IEFT_Unknown, false, nullptr);
	doc->unref();
	TFPASS(err1 == UT_OK);
	TFPASS(err2 == UT_OK);
	std::string text1;
	std::string text2;
	TFPASS(load_text(path1, text1));
	TFPASS(load_text(path2, text2));
	std::remove(path1.c_str());
	std::remove(path2.c_str());
	TFPASS(text_has_markers(text1));
	TFPASS(text_has_markers(text2));
}

TFTEST_MAIN("DOC sample with an embedded image still opens")
{
	std::string path;
	TFPASS(TF_Test::ensure_test_data("/test/wp/bugs/929.doc", path));

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	TFPASS(UT_IS_IE_SUCCESS(err));
	doc->unref();
}

TFTEST_MAIN("ABW without textmeta still imports body text")
{
	const char * abw =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<abiword version=\"3.1.0\" fileformat=\"1.1\" xmlns=\"http://www.abisource.com/awml.dtd\">\n"
		"<section>\n"
		"<p>TexteSansMeta</p>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * doc = import_bytes(abw, ".abw");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(document_text(doc).find("TexteSansMeta") != std::string::npos);
		doc->unref();
	}
}

TFTEST_MAIN("ABW with paired textmeta still imports body text")
{
	const char * abw =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<abiword version=\"3.1.0\" fileformat=\"1.1\" xmlns=\"http://www.abisource.com/awml.dtd\">\n"
		"<section>\n"
		"<p>TexteMetaPaire<textmeta xml:id=\"m1\">NoteConservee</textmeta></p>\n"
		"</section>\n"
		"</abiword>\n";
	PD_Document * doc = import_bytes(abw, ".abw");
	if (TFPASS(doc != nullptr))
	{
		TFPASS(document_text(doc).find("TexteMetaPaire") != std::string::npos);
		doc->unref();
	}
}

TFTEST_MAIN("Text import reads past an 8 KiB buffer")
{
	std::string longAscii(8192, 'b');
	longAscii += "FinBlocTexte";
	PD_Document * doc = import_bytes(longAscii, ".txt");
	if (!TFPASS(doc != nullptr))
		return;
	const std::string text = document_text(doc);
	doc->unref();
	TFPASS(text.find("FinBlocTexte") != std::string::npos);
}

TFTEST_MAIN("ODT import still opens a document that contains settings.xml")
{
	ensure_plugin(".odt", "opendocument");
	if (!TFPASS(exporter_known(".odt")))
		return;

	const char * content =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
		" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\">"
		"<office:body><office:text><text:p>CorpsAvecSettings</text:p></office:text></office:body>"
		"</office:document-content>";
	const char * settings =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
		"<office:document-settings xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\">"
		"<office:settings/></office:document-settings>";
	const std::string path = UT_createTmpFile("fmtodtset", ".odt");
	if (!TFPASS(!path.empty()) ||
		!TFPASS(write_odt(path, content, std::string(), settings)))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("CorpsAvecSettings") != std::string::npos);
	doc->unref();
}

TFTEST_MAIN("DOCX import reuses a repeated image")
{
	ensure_plugin(".docx", "openxml");
	if (!TFPASS(exporter_known(".docx")))
		return;

	const UT_ConstByteBufPtr png = tiny_png();
	if (!TFPASS(png && png->getLength() > 0))
		return;
	const std::string pngBytes(reinterpret_cast<const char *>(png->getPointer(0)), png->getLength());

	const std::string path = UT_createTmpFile("fmtdocximg", ".docx");
	if (!TFPASS(!path.empty()))
		return;

	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfOutfile * zip = sink ? gsf_outfile_zip_new(sink, &error) : nullptr;
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	if (!TFPASS(zip != nullptr))
	{
		if (sink)
			g_object_unref(sink);
		std::remove(path.c_str());
		return;
	}

	const std::string contentTypes =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
		"<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
		"<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
		"<Default Extension=\"png\" ContentType=\"image/png\"/>"
		"<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
		"</Types>";
	const std::string rootRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
		"</Relationships>";
	const std::string docRels =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
		"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/same.png\"/>"
		"</Relationships>";
	const std::string documentXml =
		"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
		"<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
		"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
		"xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
		"xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
		"xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<w:body>"
		"<w:p><w:r><w:drawing>"
		"<wp:inline><wp:extent cx=\"914400\" cy=\"457200\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill></pic:pic>"
		"</a:graphicData></a:graphic></wp:inline>"
		"</w:drawing></w:r></w:p>"
		"<w:p><w:r><w:drawing>"
		"<wp:inline><wp:extent cx=\"914400\" cy=\"457200\"/>"
		"<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
		"<pic:pic><pic:blipFill><a:blip r:embed=\"rId1\"/></pic:blipFill></pic:pic>"
		"</a:graphicData></a:graphic></wp:inline>"
		"</w:drawing></w:r></w:p>"
		"<w:p><w:r><w:t>DeuxImages</w:t></w:r></w:p>"
		"</w:body></w:document>";

	bool ok = zip_store(zip, "[Content_Types].xml", contentTypes);
	GsfOutfile * reldir = ok ? zip_dir(zip, "_rels") : nullptr;
	if (reldir)
	{
		ok = zip_store(reldir, ".rels", rootRels) && ok;
		ok = gsf_output_close(GSF_OUTPUT(reldir)) && ok;
		g_object_unref(reldir);
	}
	else
		ok = false;
	GsfOutfile * word = ok ? zip_dir(zip, "word") : nullptr;
	if (word)
	{
		ok = zip_store(word, "document.xml", documentXml) && ok;
		GsfOutfile * wordrels = ok ? zip_dir(word, "_rels") : nullptr;
		if (wordrels)
		{
			ok = zip_store(wordrels, "document.xml.rels", docRels) && ok;
			ok = gsf_output_close(GSF_OUTPUT(wordrels)) && ok;
			g_object_unref(wordrels);
		}
		else
			ok = false;
		GsfOutfile * media = ok ? zip_dir(word, "media") : nullptr;
		if (media)
		{
			ok = zip_store(media, "same.png", pngBytes) && ok;
			ok = gsf_output_close(GSF_OUTPUT(media)) && ok;
			g_object_unref(media);
		}
		else
			ok = false;
		ok = gsf_output_close(GSF_OUTPUT(word)) && ok;
		g_object_unref(word);
	}
	else
		ok = false;
	ok = gsf_output_close(GSF_OUTPUT(zip)) && ok;
	g_object_unref(zip);
	ok = gsf_output_close(sink) && ok;
	g_object_unref(sink);
	if (!TFPASS(ok))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	if (!TFPASS(UT_IS_IE_SUCCESS(err)))
	{
		doc->unref();
		return;
	}
	TFPASS(document_text(doc).find("DeuxImages") != std::string::npos);
	TFPASS(count_images(doc) >= 2);
	doc->unref();
}

TFTEST_MAIN("Encrypted DOCX OLE is reported as protected")
{
	ensure_plugin(".docx", "openxml");
	const std::string path = UT_createTmpFile("fmtencdocx", ".docx");
	if (!TFPASS(!path.empty()))
		return;

	GError * error = nullptr;
	GsfOutput * sink = gsf_output_stdio_new(path.c_str(), &error);
	if (error)
	{
		g_error_free(error);
		error = nullptr;
	}
	GsfOutfile * ole = sink ? gsf_outfile_msole_new(sink) : nullptr;
	bool wrote = ole && ole_write_named(ole, "EncryptedPackage", "encrypted-docx-fixture");
	if (ole)
	{
		wrote = gsf_output_close(GSF_OUTPUT(ole)) && wrote;
		g_object_unref(ole);
	}
	if (sink)
	{
		// Closing the OLE outfile already closes the stdio sink.
		if (!gsf_output_is_closed(sink))
			wrote = gsf_output_close(sink) && wrote;
		g_object_unref(sink);
	}
	if (!TFPASS(wrote))
	{
		std::remove(path.c_str());
		return;
	}

	PD_Document * doc = new PD_Document();
	const UT_Error err = doc->readFromFile(path.c_str(), IEFT_Unknown, nullptr);
	std::remove(path.c_str());
	TFPASS(err == UT_IE_PROTECTED);
	doc->unref();
}
