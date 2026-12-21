/* AbiSuite
 * Copyright (C) 2003 Dom Lachowicz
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "ut_Win32LocaleString.h"
#endif
#if defined(TOOLKIT_COCOA)
#include <glib.h>
#endif

#include "xap_App.h"
#include "xap_Frame.h"
#include "xap_Strings.h"
#include "enchant_checker.h"
#include "ut_string.h"
#include "ut_string_class.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"

/*!
 * Convert a UTF-8 string to a UTF-32 string
 *
 * \param word8 The zero-terminated input string in UTF-8 format
 * \return A zero-terminated UTF-32 string
 */
static UT_UCS4Char *
utf8_to_utf32(const char *word8)
{
	UT_UCS4Char * ucs4 = nullptr;
	UT_UCS4_cloneString (&ucs4, UT_UCS4String (word8).ucs4_str());
	return ucs4;
}

static size_t s_enchant_broker_count = 0;
static EnchantBroker * s_enchant_broker = nullptr;

#ifdef _WIN32
/* Enchant looks up lib/enchant-2 and share/enchant-2 under this prefix.
 * The MinGW build of Enchant has a Unix prefix baked in, so point it at
 * the directory that contains bin/, lib/ and share/ next to the executable.
 */
static void
enchant_set_prefix_from_executable ()
{
	WCHAR exe[MAX_PATH];
	DWORD len = GetModuleFileNameW (nullptr, exe, G_N_ELEMENTS (exe));
	if (len == 0 || len >= G_N_ELEMENTS (exe))
		return;

	WCHAR *slash = wcsrchr (exe, L'\\');
	if (slash == nullptr || slash == exe)
		return;
	*slash = L'\0';

	WCHAR *base = wcsrchr (exe, L'\\');
	if (base != nullptr &&
	    (_wcsicmp (base + 1, L"bin") == 0 || _wcsicmp (base + 1, L"lib") == 0))
		*base = L'\0';

	UT_Win32LocaleString locale;
	locale.fromLocale (exe);
	UT_UTF8String utf8 = locale.utf8_str ();
	if (utf8.byteLength () > 0)
		enchant_set_prefix_dir (utf8.utf8_str ());
}
#endif

static char *
enchant_dup_tag(const char * szLang, char from, char to)
{
	char * lang = g_strdup(szLang);
	for (char * p = lang; p && *p; ++p)
	{
		if (*p == from)
			*p = to;
	}
	return lang;
}

static void
enchant_collect_dict(const char * const lang_tag,
					 const char * const provider_name,
					 const char * const /*provider_desc*/,
					 const char * const /*provider_file*/,
					 void * user_data)
{
	std::vector<DictionaryMapping> * mapping =
		static_cast<std::vector<DictionaryMapping> *>(user_data);
	if (!mapping || !lang_tag || !*lang_tag)
		return;

	char * abiLang = enchant_dup_tag(lang_tag, '_', '-');
	if (!abiLang)
		return;

	for (const DictionaryMapping & existing : *mapping)
	{
		if (existing.lang == abiLang)
		{
			g_free(abiLang);
			return;
		}
	}

	DictionaryMapping item;
	item.lang = abiLang;
	item.dict = provider_name ? provider_name : "";
	item.enc = "UTF-8";
	mapping->push_back(item);
	g_free(abiLang);
}

EnchantChecker::EnchantChecker()
	: m_dict(nullptr),
	  m_bMappingReady(false)
{
	if (s_enchant_broker_count == 0)
	{
#ifdef _WIN32
		enchant_set_prefix_from_executable ();
#endif
#if defined(TOOLKIT_COCOA)
		if (XAP_App::getApp())
		{
			const char * lib = XAP_App::getApp()->getAbiSuiteLibDir();
			if (lib && *lib)
			{
				gchar * prefix = g_build_filename(lib, "enchant-root", nullptr);
				gchar * modules = g_build_filename(prefix, "lib", "enchant-2", nullptr);
				/* An empty enchant-2 directory still exists in a incomplete
				 * bundle. Pointing Enchant at it hides AppleSpell and leaves
				 * the spell checker with no dictionary. */
				bool hasProvider = false;
				if (GDir * dir = g_dir_open(modules, 0, nullptr))
				{
					const gchar * name = nullptr;
					while ((name = g_dir_read_name(dir)) != nullptr)
					{
						if (g_str_has_suffix(name, ".so") || g_str_has_suffix(name, ".dylib"))
						{
							hasProvider = true;
							break;
						}
					}
					g_dir_close(dir);
				}
				if (hasProvider)
					enchant_set_prefix_dir(prefix);
				g_free(modules);
				g_free(prefix);
			}
		}
#endif
		s_enchant_broker = enchant_broker_init ();
#ifdef _MSC_VER
		// hack: the old dictionary installers download to the "dictionary" path...
		gchar* ispell_path1 = g_build_filename (XAP_App::getApp()->getAbiSuiteLibDir(), "dictionary", nullptr);
		// ... while in the new situation we support multiple types of dictionaries
		gchar* ispell_path2 = g_build_filename (XAP_App::getApp()->getAbiSuiteLibDir(), "dictionary", "ispell", nullptr);
		std::string ispell_path = std::string(ispell_path1) + ";" + std::string(ispell_path2);
		enchant_broker_set_param(s_enchant_broker,  "enchant.ispell.dictionary.path", ispell_path.c_str());
		g_free(ispell_path1);
		g_free(ispell_path2);

		gchar* myspell_path = g_build_filename (XAP_App::getApp()->getAbiSuiteLibDir(), "dictionary", "myspell", nullptr);
		enchant_broker_set_param(s_enchant_broker,  "enchant.myspell.dictionary.path", myspell_path);
		g_free(myspell_path);
#endif
	}
	s_enchant_broker_count++;
}

EnchantChecker::~EnchantChecker()
{
	if (s_enchant_broker && m_dict)
		enchant_broker_free_dict (s_enchant_broker, m_dict);

	if (s_enchant_broker_count > 0)
		s_enchant_broker_count--;

	if (s_enchant_broker_count == 0 && s_enchant_broker) {
		enchant_broker_free (s_enchant_broker);
		s_enchant_broker = nullptr;
	}
}

SpellChecker::SpellCheckResult
EnchantChecker::_checkWord (const UT_UCS4Char * ucszWord, size_t len)
{
	UT_return_val_if_fail (m_dict, SpellChecker::LOOKUP_ERROR);
	UT_return_val_if_fail (ucszWord, SpellChecker::LOOKUP_ERROR);
	UT_return_val_if_fail (len, SpellChecker::LOOKUP_ERROR);

	UT_UTF8String utf8 (ucszWord, len);

	switch (enchant_dict_check (m_dict, utf8.utf8_str(), utf8.byteLength())) 
	{
	case -1:
		return SpellChecker::LOOKUP_ERROR;
	case 0:
		return SpellChecker::LOOKUP_SUCCEEDED;
	default:
		return SpellChecker::LOOKUP_FAILED;
	}
}

std::unique_ptr<std::vector<UT_UCS4Char*>>
EnchantChecker::_suggestWord (const UT_UCS4Char *ucszWord, size_t len)
{
	UT_return_val_if_fail(m_dict, nullptr);
	UT_return_val_if_fail(ucszWord && len, nullptr);

	std::unique_ptr<std::vector<UT_UCS4Char*>> pvSugg(new std::vector<UT_UCS4Char*>());

	UT_UTF8String utf8 (ucszWord, len);

	char ** suggestions;
	size_t n_suggestions;

	suggestions = enchant_dict_suggest (m_dict, utf8.utf8_str(), utf8.byteLength(), &n_suggestions);

	if (suggestions) {
		for (size_t i = 0; i < n_suggestions; i++) {
			UT_UCS4Char *ucszSugg = utf8_to_utf32(suggestions[i]);
			if (ucszSugg)
				pvSugg->push_back(ucszSugg);
		}

		enchant_dict_free_string_list(m_dict, suggestions);
	}

	return pvSugg;
}

bool EnchantChecker::addToCustomDict (const UT_UCS4Char *word, size_t len)
{
	UT_return_val_if_fail (m_dict, false);

	if (word && len) {
		UT_UTF8String utf8 (word, len);
		enchant_dict_add(m_dict, utf8.utf8_str(), utf8.byteLength());
		return true;
	}
	return false;
}

bool EnchantChecker::isIgnored (const UT_UCS4Char *toCorrect, size_t toCorrectLen) const
{
	UT_return_val_if_fail (m_dict, false);

	UT_UTF8String ignore (toCorrect, toCorrectLen);
	return enchant_dict_is_added(m_dict, ignore.utf8_str(), ignore.byteLength()) != 0;
}

void EnchantChecker::ignoreWord (const UT_UCS4Char *toCorrect, size_t toCorrectLen)
{
	UT_return_if_fail (m_dict);
	UT_return_if_fail (toCorrect && toCorrectLen);

	UT_UTF8String ignore (toCorrect, toCorrectLen);

	enchant_dict_add_to_session (m_dict, ignore.utf8_str(), ignore.byteLength());
}
   
void EnchantChecker::correctWord (const UT_UCS4Char *toCorrect, size_t toCorrectLen,
								  const UT_UCS4Char *correct, size_t correctLen)
{
	UT_return_if_fail (m_dict);

	UT_return_if_fail (toCorrect && toCorrectLen);
	UT_return_if_fail (correct && correctLen);

	UT_UTF8String bad (toCorrect, toCorrectLen);
	UT_UTF8String good (correct, correctLen);

	enchant_dict_store_replacement (m_dict,
									bad.utf8_str(), bad.byteLength(),
									good.utf8_str(), good.byteLength());
}

const std::vector<DictionaryMapping> &
EnchantChecker::getMapping() const
{
	if (!m_bMappingReady)
	{
		m_vecMapping.clear();
		if (s_enchant_broker)
			enchant_broker_list_dicts(s_enchant_broker, enchant_collect_dict, &m_vecMapping);
		m_bMappingReady = true;
	}
	return m_vecMapping;
}

bool
EnchantChecker::doesDictionaryExist (const char * szLang)
{
	UT_return_val_if_fail (szLang, false);
	UT_return_val_if_fail (s_enchant_broker, false);

	char * lang = enchant_dup_tag(szLang, '-', '_');
	if (!lang)
		return false;

	const bool exists = enchant_broker_dict_exists(s_enchant_broker, lang) != 0;
	g_free(lang);
	return exists;
}

bool
EnchantChecker::_requestDictionary (const char * szLang)
{
	UT_return_val_if_fail (szLang, false);
	UT_return_val_if_fail (s_enchant_broker, false);

	// Convert the language tag from en-US / sr-Latn-RS to en_US / sr_Latn_RS
	char * lang = enchant_dup_tag(szLang, '-', '_');
	if (!lang)
		return false;

	m_dict = enchant_broker_request_dict(s_enchant_broker, lang);
	g_free(lang);

	return (m_dict != nullptr);
}
