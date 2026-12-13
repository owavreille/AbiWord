/* AbiWord
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * Harnais libFuzzer en mémoire pour les parseurs de documents AbiWord
 * (ABW, RTF, DOC/wv, HTML, TXT et greffons DOCX, ODT, SDW, EPUB).
 */

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include <glib.h>
#include <gsf/gsf-input-memory.h>
#include <gtk/gtk.h>

#include "ap_UnixApp.h"
#include "ie_imp.h"
#include "pd_Document.h"
#include "xap_ModuleManager.h"

namespace {

static AP_UnixApp * g_fuzzApp = nullptr;

static void fuzz_cleanup()
{
	delete g_fuzzApp;
	g_fuzzApp = nullptr;
}

static void load_fuzz_plugins()
{
	const char * pluginDir = std::getenv("ABI_TEST_PLUGIN_DIR");
	if (!pluginDir || !*pluginDir)
		return;

	static const char * const kPlugins[] = {
		"opendocument",
		"openxml",
		"sdw",
		"epub",
	};

	for (const char * name : kPlugins)
	{
		const std::string path = std::string(pluginDir) + "/" + name + ".so";
		if (g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR))
		{
			XAP_ModuleManager::instance().loadModule(path.c_str());
		}
	}
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int * /*argc*/, char *** /*argv*/)
{
#if GTK_CHECK_VERSION(4, 0, 0)
	const bool hasDisplay = (gtk_init_check() == TRUE);
#else
	int gtkArgc = 0;
	char ** gtkArgv = nullptr;
	const bool hasDisplay = (gtk_init_check(&gtkArgc, &gtkArgv) == TRUE);
#endif

	g_fuzzApp = new AP_UnixApp(PACKAGE);
	g_fuzzApp->initialize(hasDisplay);
	load_fuzz_plugins();
	std::atexit(fuzz_cleanup);
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
	// Limite la taille des entrées à 1 Mio pour garder un débit élevé.
	if (!data || size == 0 || size > (1u << 20))
		return 0;

	GsfInput * input = gsf_input_memory_new(data, static_cast<gsf_off_t>(size), FALSE);
	if (!input)
		return 0;

	PD_Document * doc = new PD_Document();
	doc->importFile(input, IEFT_Unknown, /*markClean=*/true, /*bImportStylesFirst=*/false, nullptr);
	doc->unref();
	g_object_unref(input);
	return 0;
}
