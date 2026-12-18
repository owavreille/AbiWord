/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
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

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stdlib.h>

#include "ut_assert.h"
#include "ut_vector.h"
#include "ut_string.h"
#include "ap_Win32Toolbar_FontCombo.h"
#include "ap_FontMenu.h"
#include "ap_Toolbar_Id.h"
#include "ev_Win32Toolbar.h"
#include "pd_Document.h"
#include "xap_Frame.h"
#include "ut_debugmsg.h"
#include "ut_Win32LocaleString.h"

/*****************************************************************/

EV_Toolbar_Control * AP_Win32Toolbar_FontCombo::static_constructor(EV_Toolbar * pToolbar,
														  XAP_Toolbar_Id id)
{
	AP_Win32Toolbar_FontCombo * p = new AP_Win32Toolbar_FontCombo(pToolbar,id);
	return p;
}

AP_Win32Toolbar_FontCombo::AP_Win32Toolbar_FontCombo(EV_Toolbar * pToolbar,
													 XAP_Toolbar_Id id)
	: EV_Toolbar_Control(pToolbar/*,id*/)
{
	UT_return_if_fail (id==AP_TOOLBAR_ID_FMT_FONT);

	m_nPixels = 160;		// TODO: do a better calculation
	m_nLimit = LF_FACESIZE;
	m_usedCount = 0;
	// The menu keeps the document faces above the full list, so the
	// control itself must not alphabetize the rows.
	m_bSort = false;
}

AP_Win32Toolbar_FontCombo::~AP_Win32Toolbar_FontCombo(void)
{
}

/*****************************************************************/

#include <unordered_set>

namespace {
struct Win32InstalledFontCache
{
	std::vector<std::string> names;
	std::vector<BYTE> charsets;
	std::unordered_set<std::string> seen;
	bool populated = false;
};

Win32InstalledFontCache & installedFontCache()
{
	static Win32InstalledFontCache cache;
	return cache;
}
} // namespace

bool AP_Win32Toolbar_FontCombo::populate(void)
{
	m_usedCount = 0;
	Win32InstalledFontCache & cache = installedFontCache();
	if (!cache.populated)
	{
		cache.names.clear();
		cache.charsets.clear();
		cache.seen.clear();

		// GetDC(NULL) is the screen DC. A failed call must not be released.
		HDC hdc = GetDC(nullptr);
		if (!hdc)
			return false;
		LOGFONTW lf;
		memset(&lf, 0, sizeof(lf));
		lf.lfCharSet = DEFAULT_CHARSET;
		EnumFontFamiliesExW(hdc, &lf, (FONTENUMPROCW) AP_Win32Toolbar_FontCombo::_EnumFontsProc, (LONG_PTR) this, 0);
		ReleaseDC(nullptr, hdc);
		cache.seen.clear();
		cache.populated = !cache.names.empty();
	}

	if (m_installed.empty() && !cache.names.empty())
	{
		m_installed = cache.names;
		m_vecFontCharSet.clear();
		for (BYTE cs : cache.charsets)
		{
			m_vecFontCharSet.addItem(reinterpret_cast<void *>(static_cast<UINT_PTR>(cs)));
		}
	}

	EV_Win32Toolbar * toolbar = static_cast<EV_Win32Toolbar *>(m_pToolbar);
	PD_Document * doc = AP_documentFromFrame(toolbar ? toolbar->getFrame() : nullptr);
	AP_buildFontMenu(doc, m_installed, m_menuOrder);

	m_vecContents.clear();
	for (const std::string & name : m_menuOrder)
	{
		if (m_usedCount == 0 && AP_fontMenuIsSeparator(name.c_str()))
			m_usedCount = m_vecContents.getItemCount();
		m_vecContents.addItem(name.c_str());
	}

	return true;
}

int CALLBACK AP_Win32Toolbar_FontCombo::_EnumFontsProc(LPLOGFONTW lplf, 
						       LPTEXTMETRICW /*lptm*/,
													  DWORD dwStyle, 
													  LPARAM lParam)
{
	AP_Win32Toolbar_FontCombo * ctl = (AP_Win32Toolbar_FontCombo *) lParam;
	UT_return_val_if_fail (ctl, 0);

	/*
	   WARNING: any changes to this function should be closely coordinated
	   with the equivalent logic in Win32Graphics::FindFont()
	*/

	// filter out fonts we don't use
	if (dwStyle & RASTER_FONTTYPE)
		return 1 ;
#if 0
	// This is too restrictive.  Since EnumFontFamilies chooses at random
	// the character set for the chosen font family, we were missing things
	// here.  Perhaps use EnumFontFamiliesEx instead?
	if (lplf->lfCharSet != ANSI_CHARSET)
		return 1 ;
#endif

	// filter out vertical fonts which aren't supported
	if (lplf->lfFaceName[0]=='@')
		return 1;

	UT_Win32LocaleString str;
	str.fromLocale (lplf->lfFaceName);
	const std::string face = str.utf8_str().utf8_str();
	Win32InstalledFontCache & cache = installedFontCache();
	if (face.empty() || !cache.seen.insert(face).second)
		return 1;

	cache.names.push_back(face);
	cache.charsets.push_back(lplf->lfCharSet);

	return 1;
}

UT_uint32 AP_Win32Toolbar_FontCombo::getDroppedWidth() const
{
	// TODO make better calculation of dropped width
	return getPixelWidth() + 100;
}
