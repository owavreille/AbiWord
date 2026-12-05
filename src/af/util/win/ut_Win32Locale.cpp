/* AbiSource Program Utilities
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



#include <windows.h>
#include <ctype.h>

#include "ut_assert.h"
#include "ut_string.h"
#include "ut_locale.h"
#include "ut_Win32Locale.h"

// Codes from ISO 3166

// Very compressed form. Two char code followed by three char code.

static char s_ISO3166_2_and_3[] =
"AFAFGALALBDZDZAASASMADANDAOAGOAIAIAAQATAAGATGARARGAMARMAWABWAUAUSATAUT"
"AZAZEBSBHSBHBHRBDBGDBBBRBBYBLRBEBELBZBLZBJBENBMBMUBTBTNBOBOLBABIHBWBWA"
"BVBVTBRBRAIOIOTBNBRNBGBGRBFBFABIBDIKHKHMCMCMRCACANCVCPVKYCYMCFCAFTDTCD"
"CLCHLCNCHNCXCXRCCCCKCOCOLKMCOMCGCOGCKCOKCRCRICICIVHRHRVCUCUBCYCYPCZCZE"
"DKDNKDJDJIDMDMADODOMTPTMPECECUEGEGYSVSLVGQGNQERERIEEESTETETHFKFLKFOFRO"
"FJFJIFIFINFRFRAFXFXXGFGUFPFPYFTFATFGAGABGMGMBGEGEODEDEUGHGHAGIGIBGRGRC"
"GLGRLGDGRDGPGLPGUGUMGTGTMGNGINGWGNBGYGUYHTHTIHMHMDHNHNDHKHKGHUHUNISISL"
"ININDIDIDNIRIRNIQIRQIEIRLILISRITITAJMJAMJPJPNJOJORKZKAZKEKENKIKIRKPPRK"
"KRKORKWKWTKGKGZLALAOLVLVALBLBNLSLSOLRLBRLYLBYLILIELTLTULULUXMOMACMKMKD"
"MGMDGMWMWIMYMYSMVMDVMLMLIMTMLTMHMHLMQMTQMRMRTMUMUSYTMYTMXMEXFMFSMMDMDA"
"MCMCOMNMNGMSMSRMAMARMZMOZMMMMRNANAMNRNRUNPNPLNLNLDANANTNCNCLNZNZLNINIC"
"NENERNGNGANUNIUNFNFKMPMNPNONOROMOMNPKPAKPWPLWPAPANPGPNGPYPRYPEPERPHPHL"
"PNPCNPLPOLPTPRTPRPRIQAQATREREUROROMRURUSRWRWAKNKNALCLCAVCVCTWSWSMSMSMR"
"STSTPSASAUSNSENSCSYCSLSLESGSGPSKSVKSISVNSBSLBSOSOMZAZAFESESPLKLKASHSHN"
"PMSPMSDSDNSRSURSJSJMSZSWZSESWECHCHESYSYRTWTWNTJTJKTZTZATHTHATGTGOTKTKL"
"TOTONTTTTOTNTUNTRTURTMTKMTCTCATVTUVUGUGAUAUKRAEAREGBGBRUSUSAUMUMIUYURY"
"UZUZBVUVUTVAVATVEVENVNVNMVGVGBVIVIRWFWLFEHESHYEYEMYUYUGZRZARZMZMBZWZWE";

bool UT_getISO639Language(char * szLanguage)
{
	bool bSuccess = false;
	char szWinLang[4] = "", szISOLang[3] = "";

	UT_ASSERT(szLanguage);

	WCHAR wWinLang[16] = {}, wISOLang[16] = {};
	if (GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SABBREVLANGNAME, wWinLang, G_N_ELEMENTS(wWinLang)))
	{
		WideCharToMultiByte(CP_UTF8, 0, wWinLang, -1, szWinLang, sizeof(szWinLang), nullptr, nullptr);
		szWinLang[sizeof(szWinLang) - 1] = '\0';
	}
	if (GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO639LANGNAME, wISOLang, G_N_ELEMENTS(wISOLang)))
	{
		WideCharToMultiByte(CP_UTF8, 0, wISOLang, -1, szISOLang, sizeof(szISOLang), nullptr, nullptr);
		szISOLang[sizeof(szISOLang) - 1] = '\0';
	}

	// TODO Even Windows 2000 returns ISO 639-1 instead of ISO 639-2
	// TODO Make sure we return correct ISO 639-2 for at least the locales Abi supports.
	if (*szISOLang)
	{
		// Fix Norwegian
		if (!strcmp(szISOLang,"no"))
		{
			if (*szWinLang && !g_ascii_strcasecmp(szWinLang,"NON"))
				g_strlcpy(szISOLang, "nn", sizeof(szISOLang));
			else if (*szWinLang && !g_ascii_strcasecmp(szWinLang,"NOR"))
				g_strlcpy(szISOLang, "nb", sizeof(szISOLang));
		}
		// Fix Hebrew
		else if (!g_ascii_strcasecmp(szISOLang, "iw"))
		{
			g_strlcpy(szISOLang, "he", sizeof(szISOLang));
		}

		g_strlcpy(szLanguage, szISOLang, 3);
		bSuccess = true;
	}
	else if (*szWinLang)
	{
		// Convert to ISO 639
		// TODO Handle any other special cases
		// Fix Norwegian
		if (!g_ascii_strcasecmp(szWinLang,"NON"))
			g_strlcpy(szLanguage, "nn", 3);
		else if (!g_ascii_strcasecmp(szWinLang,"NOR"))
			g_strlcpy(szLanguage, "nb", 3);
		// Fix Chinese codes
		else if (!g_ascii_strncasecmp(szWinLang,"CH",2))
			g_strlcpy(szLanguage, "zh", 3);
		// Fix Japanese code
		else if (!g_ascii_strcasecmp(szWinLang,"JPN"))
			g_strlcpy(szLanguage, "ja", 3);
		else
		{
			szLanguage[0] = tolower(szWinLang[0]);
			szLanguage[1] = tolower(szWinLang[1]);
			szLanguage[2] = '\0';
		}
		bSuccess = true;
	}

	return bSuccess;
}

bool UT_getISO3166Country(char *szCountry)
{
	bool bSuccess = false;
	char szTmp[4];

	UT_ASSERT(szCountry);

	WCHAR wTmp[16] = {};
	if (GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, wTmp, G_N_ELEMENTS(wTmp)))
	{
		WideCharToMultiByte(CP_UTF8, 0, wTmp, -1, szCountry, 3, nullptr, nullptr);
		szCountry[2] = '\0';
		// Fix Serbia
		if (!g_ascii_strcasecmp(szCountry, "SP"))
		{
			g_strlcpy(szCountry, "SR", 3);
		}

		bSuccess = true;
	}
	else if (GetLocaleInfoW(LOCALE_USER_DEFAULT, LOCALE_SABBREVCTRYNAME, wTmp, G_N_ELEMENTS(wTmp)))
	{
		WideCharToMultiByte(CP_UTF8, 0, wTmp, -1, szTmp, sizeof(szTmp), nullptr, nullptr);
		szTmp[sizeof(szTmp) - 1] = '\0';
		// Convert to ISO 3166
		char *psz;

		for ( psz = s_ISO3166_2_and_3; *psz != '\0'; psz += 5)
			if (!strncmp(&psz[2],szTmp,3))
				break;

		if (psz)
		{
			strncpy(szCountry,psz,2);
			szCountry[2] = '\0';
			bSuccess = true;
		}
		else
		{
			UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
		}
	}

	return bSuccess;
}
