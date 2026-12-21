/* AbiWord
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "ap_Recovery.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>
#include <sys/stat.h>

#include "ap_Strings.h"
#include "ie_types.h"
#include "ut_go_file.h"
#include "xad_Document.h"
#include "xap_App.h"
#include "xap_Dlg_MessageBox.h"
#include "xap_Frame.h"
#include "xap_Strings.h"

static bool recovery_stat(const char * path, GStatBuf * st)
{
	return path && *path && g_stat(path, st) == 0;
}

static std::string recovery_fs_path(const char * stored)
{
	if (!stored || !*stored)
		return std::string();
	if (UT_go_path_is_uri(stored))
	{
		char * fs = UT_go_filename_from_uri(stored);
		if (!fs)
			return std::string();
		std::string path(fs);
		g_free(fs);
		return path;
	}
	return std::string(stored);
}

std::string AP_recoveryUntitledBase(int untitledNumber)
{
	const char * dir = nullptr;
	if (XAP_App::getApp())
		dir = XAP_App::getApp()->getUserPrivateDirectory();
	if (!dir || !*dir)
		dir = g_get_tmp_dir();
	if (!dir || !*dir)
		return std::string();

	std::string name = "Untitled";
	if (XAP_App::getApp() && XAP_App::getApp()->getStringSet())
	{
		std::string formatted;
		XAP_App::getApp()->getStringSet()->getValueUTF8(XAP_STRING_ID_UntitledDocument, formatted);
		if (!formatted.empty())
		{
			char buf[128];
			g_snprintf(buf, sizeof buf, formatted.c_str(), untitledNumber);
			name = buf;
		}
		else
		{
			name += std::to_string(untitledNumber);
		}
	}
	else
	{
		name += std::to_string(untitledNumber);
	}

	std::string base(dir);
	if (!base.empty())
	{
		const char last = base[base.size() - 1];
#ifdef G_OS_WIN32
		if (last != '/' && last != '\\')
#else
		if (last != '/')
#endif
			base += G_DIR_SEPARATOR;
	}
	return base + name;
}

std::string AP_findNewerRecoveryPath(const std::string & originalPath)
{
	if (originalPath.empty())
		return std::string();

	static const char * const suffixes[] = { ".bak", ".bak~", ".saved", ".abw.saved" };
	GStatBuf originalStat;
	const bool haveOriginal = recovery_stat(originalPath.c_str(), &originalStat);

	std::string best;
	time_t bestTime = 0;
	for (const char * suffix : suffixes)
	{
		const std::string candidate = originalPath + suffix;
		GStatBuf st;
		if (!recovery_stat(candidate.c_str(), &st) || st.st_size <= 0)
			continue;
		if (haveOriginal && st.st_mtime <= originalStat.st_mtime)
			continue;
		if (best.empty() || st.st_mtime > bestTime)
		{
			best = candidate;
			bestTime = st.st_mtime;
		}
	}
	return best;
}

void AP_offerRecovery(XAP_Frame * frame)
{
	if (!frame || !XAP_App::getApp())
		return;
	if (XAP_App::getApp()->getNoGUI())
		return;
	if (g_getenv("ABI_TEST_SRC_DIR"))
		return;

	const char * rawStored = frame->getFilename();
	const std::string stored = rawStored ? rawStored : std::string();
	std::string original = recovery_fs_path(stored.c_str());
	if (original.empty())
		original = AP_recoveryUntitledBase(frame->getUntitledNumber());
	if (original.empty())
		return;

	const std::string recovery = AP_findNewerRecoveryPath(original);
	if (recovery.empty())
		return;

	const XAP_Dialog_MessageBox::tAnswer answer = frame->showMessageBox(
		AP_STRING_ID_MSG_RestoreRecovery,
		XAP_Dialog_MessageBox::b_YN,
		XAP_Dialog_MessageBox::a_YES,
		recovery.c_str());
	if (answer != XAP_Dialog_MessageBox::a_YES)
		return;

	char * uri = UT_go_filename_to_uri(recovery.c_str());
	const UT_Error error = frame->loadDocument(uri ? uri : recovery.c_str(), IEFT_Unknown);
	g_free(uri);
	if (!UT_IS_IE_SUCCESS(error))
		return;

	AD_Document * doc = frame->getCurrentDoc();
	if (doc)
	{
		if (!stored.empty())
			doc->setFilename(stored.c_str());
		else
			doc->clearFilename();
		doc->forceDirty();
	}
	frame->updateTitle();
}
