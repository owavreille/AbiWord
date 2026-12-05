/* AbiWord
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2001,2009 Hubert Figuiere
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

#include <stdlib.h>
#include <string.h>

#include <string>

#import <Cocoa/Cocoa.h>

#include "ut_string.h"
#include "ut_debugmsg.h"
#include "ut_locale.h"
#include "ut_units.h"
#include "xap_App.h"
#include "ap_CocoaPrefs.h"
#include "ap_Prefs_SchemeIds.h"

static std::string s_normalizeAbiLocale(const char * raw)
{
	if (!raw || !raw[0])
		return std::string();

	std::string lang(raw);
	for (std::string::size_type i = 0; i < lang.size(); ++i) {
		if (lang[i] == '_')
			lang[i] = '-';
	}
	std::string::size_type dot = lang.find('.');
	if (dot != std::string::npos)
		lang.erase(dot);
	if (lang == "C" || lang == "POSIX" || lang.size() < 2)
		return std::string();
	return lang;
}

/*****************************************************************/

AP_CocoaPrefs::AP_CocoaPrefs()
	: AP_Prefs()
{
}

const char * AP_CocoaPrefs::_getPrefsPathname(void) const
{
	/* return a pointer to a static buffer */
	static std::string buf;

	if(!buf.empty())
	  return buf.c_str();

	const char * szDirectory = XAP_App::getApp()->getUserPrivateDirectory();
	const char * szFile = "AbiWord.Profile";

	buf = szDirectory;
	if (!buf.size() || szDirectory[buf.size()-1] != '/')
	  buf += "/";
	buf += szFile;

	return buf.c_str();
}

void AP_CocoaPrefs::overlayEnvironmentPrefs(void)
{
	// modify the "_builtin_" preferences with
	// using information in the user's environment.
	// we do not overlay a custom set of preferences.

	if (!m_bUseEnvLocale)
		return;							// nothing to do...

	/* LANG is often C.UTF-8 for an app launched by Launch Services, which
	 * the old setlocale path stored as the string set "C". The language
	 * the user actually chose is the one AppKit reports.
	 */
	std::string lang = AP_PREF_DEFAULT_StringSet;
	NSArray * preferred = [NSLocale preferredLanguages];
	for (NSString * tag in preferred) {
		if (![tag isKindOfClass:[NSString class]])
			continue;
		std::string candidate = s_normalizeAbiLocale([tag UTF8String]);
		if (candidate.empty())
			continue;
		lang = candidate;
		if (candidate.find('-') == std::string::npos) {
			const char * fallback = UT_getFallBackStringSetLocale(candidate.c_str());
			if (fallback)
				lang = fallback;
		}
		break;
	}

	UT_DEBUGMSG(("Prefs: Using macOS language [%s]\n", lang.c_str()));
	m_builtinScheme->setValue(AP_PREF_KEY_StringSet, lang);

	/* The factory ruler is in inches. A metric system uses centimeters,
	 * the same way the Windows port reads the locale measurement.
	 */
	NSString * system = [[NSLocale currentLocale] objectForKey:NSLocaleMeasurementSystem];
	UT_Dimension dim = [system isEqualToString:@"Metric"] ? DIM_CM : DIM_IN;
	m_builtinScheme->setValue(AP_PREF_KEY_RulerUnits, UT_dimensionName(dim));
}
