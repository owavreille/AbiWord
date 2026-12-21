/* AbiSource
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#pragma once

#include <gsf/gsf-infile.h>
#include <gsf/gsf-infile-msole.h>
#include <gsf/gsf-input.h>

static inline bool openxml_encrypted_ole(GsfInput * input)
{
	if (!input)
		return false;
	gsf_input_seek(input, 0, G_SEEK_SET);
	GsfInfile * ole = gsf_infile_msole_new(input, nullptr);
	bool encrypted = false;
	if (ole)
	{
		GsfInput * package = gsf_infile_child_by_name(ole, "EncryptedPackage");
		encrypted = package != nullptr;
		if (package)
			g_object_unref(package);
		g_object_unref(ole);
	}
	gsf_input_seek(input, 0, G_SEEK_SET);
	return encrypted;
}
