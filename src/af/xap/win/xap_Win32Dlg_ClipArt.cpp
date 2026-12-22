/* AbiWord
 * Copyright (C) 2000 AbiSource, Inc.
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
#include <commdlg.h>
#include <string>

#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_go_file.h"
#include "ut_Win32LocaleString.h"

#include "xap_App.h"
#include "xap_Win32App.h"
#include "xap_Win32FrameImpl.h"

#include "xap_Strings.h"
#include "xap_Dialog_Id.h"
#include "xap_Dlg_ClipArt.h"
#include "xap_Win32Dlg_ClipArt.h"

#include "xap_Win32Resources.rc2"

/*****************************************************************/

XAP_Dialog * XAP_Win32Dialog_ClipArt::static_constructor(XAP_DialogFactory * pFactory,
													 XAP_Dialog_Id id)
{
	XAP_Win32Dialog_ClipArt * p = new XAP_Win32Dialog_ClipArt(pFactory,id);
	return p;
}

XAP_Win32Dialog_ClipArt::XAP_Win32Dialog_ClipArt(XAP_DialogFactory * pDlgFactory,
										 XAP_Dialog_Id id)
	: XAP_Dialog_ClipArt(pDlgFactory,id)
{
}

XAP_Win32Dialog_ClipArt::~XAP_Win32Dialog_ClipArt(void)
{
}

void XAP_Win32Dialog_ClipArt::runModal(XAP_Frame * pFrame)
{
	UT_return_if_fail(pFrame);
	setAnswer(XAP_Dialog_ClipArt::a_CANCEL);

	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	UT_Win32LocaleString title;
	if (pSS)
		title.fromUTF8(pSS->getValue(XAP_STRING_ID_DLG_CLIPART_Title));

	std::wstring file(32768, L'\0');
	static const wchar_t filter[] =
		L"Images (*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff;*.bmp)\0"
		L"*.png;*.jpg;*.jpeg;*.gif;*.tif;*.tiff;*.bmp\0";

	UT_Win32LocaleString initial;
	const char * dir = getInitialDir();
	if (dir && *dir)
		initial.fromUTF8(dir);

	XAP_Win32FrameImpl * impl = static_cast<XAP_Win32FrameImpl *>(pFrame->getFrameImpl());

	OPENFILENAMEW ofn;
	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = impl ? impl->getTopLevelWindow() : nullptr;
	ofn.lpstrFile = &file[0];
	ofn.nMaxFile = static_cast<DWORD>(file.size());
	ofn.lpstrFilter = filter;
	ofn.nFilterIndex = 1;
	ofn.Flags = OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_EXPLORER | OFN_FILEMUSTEXIST;
	if (dir && *dir)
		ofn.lpstrInitialDir = initial.c_str();
	if (pSS)
		ofn.lpstrTitle = title.c_str();

	if (!GetOpenFileNameW(&ofn))
		return;

	UT_Win32LocaleString path;
	path.fromLocale(file.c_str());
	char * uri = UT_go_filename_to_uri(path.utf8_str().utf8_str());
	if (!uri)
		return;
	setGraphicName(uri);
	FREEP(uri);
	setAnswer(XAP_Dialog_ClipArt::a_OK);
}

