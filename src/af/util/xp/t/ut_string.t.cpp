/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */
/* AbiWord
 * Copyright (C) 2016 Hubert Figuiere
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

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "tf_test.h"
#include "ut_path.h"
#include "ut_string.h"
#include "ut_string_class.h"
#include "ut_xml.h"

#define TFSUITE "core.af.util.string"

class DummyXMLListener : public UT_XML::Listener
{
public:
	virtual void startElement(const gchar * /*name*/, const gchar ** /*atts*/) override {}
	virtual void endElement(const gchar * /*name*/) override {}
	virtual void charData(const gchar * /*buffer*/, int /*length*/) override {}
};

TFTEST_MAIN("UT_ensureValidXML")
{
    std::string str;
    bool result = UT_ensureValidXML(str);

    TFPASS(result);

    str = "foo\nbar\tbaz\rfizz buzz";
    TFPASS(UT_isValidXML(str.c_str()));
    result = UT_ensureValidXML(str);
    TFPASS(result);
    TFPASS(str == "foo\nbar\tbaz\rfizz buzz");

    str = "f\004oo\nbar\tbaz\rfizz\226 buzz";
    TFPASS(!UT_isValidXML(str.c_str()));
    result = UT_ensureValidXML(str);
    TFPASS(!result);
    TFPASS(str == "foo\nbar\tbaz\rfizz buzz");

    str = "poo\nbar\tbaz\rbizz\226 fuzz";
    TFPASS(!UT_isValidXML(str.c_str()));
    result = UT_ensureValidXML(str);
    TFPASS(!result);
    TFPASS(str == "poo\nbar\tbaz\rbizz fuzz");
}


TFTEST_MAIN("UT_UTF8String appendUCS2 nullptr")
{
	UT_UTF8String str("abc");
	str.appendUCS2(nullptr);
	TFPASS(strcmp(str.utf8_str(), "abc") == 0);

	UT_UCS2Char empty[] = { 0 };
	str.appendUCS2(empty);
	TFPASS(strcmp(str.utf8_str(), "abc") == 0);

	UT_UCS2Char letters[] = { 'X', 'Y', 0 };
	str.appendUCS2(letters);
	TFPASS(strcmp(str.utf8_str(), "abcXY") == 0);
}

TFTEST_MAIN("UT_XML_Decode nullptr and quotes")
{
	char * decoded_null = UT_XML_Decode(nullptr);
	TFPASS(decoded_null);
	TFPASS(decoded_null && decoded_null[0] == 0);
	FREEP(decoded_null);

	char * decoded_entity = UT_XML_Decode("&#x00B0;");
	TFPASS(decoded_entity);
	TFPASS(decoded_entity && strcmp(decoded_entity, "\xC2\xB0") == 0);
	FREEP(decoded_entity);

	char * decoded_quote = UT_XML_Decode("say \"hello\"");
	TFPASS(decoded_quote);
	TFPASS(decoded_quote && strcmp(decoded_quote, "say \"hello\"") == 0);
	FREEP(decoded_quote);
}

TFTEST_MAIN("UT_XML empty document")
{
	DummyXMLListener listener;
	UT_XML parser;
	parser.setListener(&listener);

	const std::string emptyPath = UT_createTmpFile("abiword-empty-xml", ".xml");
	TFPASS(!emptyPath.empty());
	if (emptyPath.empty())
		return;

	TFPASS(parser.parse(emptyPath.c_str()) != UT_OK);
	std::remove(emptyPath.c_str());

	const char valid[] = "<d k=\"v\"/>";
	TFPASS(parser.parse(valid, static_cast<UT_uint32>(sizeof(valid) - 1)) == UT_OK);
	TFPASS(parser.parse(valid, 0) != UT_OK);
	TFPASS(parser.parse(valid, static_cast<UT_uint32>(INT_MAX) + 1) != UT_OK);
}

/*UT_XML_cloneNoAmpersands*/

/*UT_XML_transNoAmpersands*/

/*UT_decodeUTF8string*/
