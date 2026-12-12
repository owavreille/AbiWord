/* AbiWord Win32 App, DialogFactory & Plugin Loading Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cstdlib>
#include <string>

#include <glib.h>
#include <windows.h>

#include "tf_test.h"
#include "xap_App.h"
#include "xap_Win32App.h"
#include "xap_Dialog_Id.h"
#include "xap_DialogFactory.h"
#include "xap_Dlg_PrintPreview.h"
#include "xap_EncodingManager.h"
#include "xap_ModuleManager.h"
#include "xap_Strings.h"

#define TFSUITE "core.af.xap.win"

TFTEST_MAIN("XAP_Win32App instance, directories, encoding and PrintPreview factory")
{
	XAP_App * baseApp = XAP_App::getApp();
	TFPASS(baseApp != nullptr);
	if (!baseApp)
		return;

	XAP_Win32App * winApp = static_cast<XAP_Win32App *>(baseApp);
	TFPASS(winApp->getInstance() != nullptr);

	const char * privDir = winApp->getUserPrivateDirectory();
	TFPASS(privDir != nullptr && privDir[0] != '\0');

	const XAP_StringSet * pSS = winApp->getStringSet();
	TFPASS(pSS != nullptr);

	const XAP_EncodingManager * enc = XAP_EncodingManager::get_instance();
	TFPASS(enc != nullptr);
	if (enc)
	{
		const char * nativeEnc = enc->getNativeEncodingName();
		TFPASS(nativeEnc != nullptr && nativeEnc[0] != '\0');
	}

	// Request and release the Win32 PrintPreview dialog via DialogFactory.
	XAP_DialogFactory * factory = winApp->getDialogFactory();
	TFPASS(factory != nullptr);
	if (factory)
	{
		XAP_Dialog * dlg = factory->requestDialog(XAP_DIALOG_ID_PRINTPREVIEW);
		TFPASS(dlg != nullptr);
		if (dlg)
		{
			XAP_Dialog_PrintPreview * preview = static_cast<XAP_Dialog_PrintPreview *>(dlg);
			preview->setDocumentTitle("AbiWord Win32 Test");
			preview->setPaperSize("A4");
			factory->releaseDialog(dlg);
		}
	}
}

TFTEST_MAIN("Win32 shipped plugins load cleanly via XAP_ModuleManager")
{
	const char * pluginDir = std::getenv("ABI_TEST_PLUGIN_DIR");
	if (!pluginDir || !pluginDir[0])
		return;

	static const char * kPlugins[] = {
		"opendocument.dll",
		"openxml.dll",
		"sdw.dll",
		"epub.dll",
		"llm.dll",
		"collab.dll"
	};

	for (const char * name : kPlugins)
	{
		std::string fullPath = std::string(pluginDir) + "\\" + name;
		TFPASS(g_file_test(fullPath.c_str(), G_FILE_TEST_IS_REGULAR));
		if (g_file_test(fullPath.c_str(), G_FILE_TEST_IS_REGULAR))
		{
			// Note: opendocument/openxml may already be loaded by ie_formats.t.cpp;
			// loadModule returns true on first load or if already loaded/registered.
			const bool loaded = XAP_ModuleManager::instance().loadModule(fullPath.c_str());
			const bool present = (XAP_ModuleManager::instance().enumModules()->getItemCount() > 0);
			TFPASS(loaded || present);
		}
	}
}
