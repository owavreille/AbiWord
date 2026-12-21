/* AbiWord
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cstdio>
#include <string>
#include <unistd.h>
#include <utime.h>

#include "tf_test.h"
#include "ap_Recovery.h"
#include "ut_path.h"

#define TFSUITE "core.wp.ap.recovery"

static bool write_text(const std::string & path, const char * text)
{
	FILE * fp = std::fopen(path.c_str(), "wb");
	if (!fp)
		return false;
	const bool ok = std::fputs(text, fp) >= 0;
	std::fclose(fp);
	return ok;
}

TFTEST_MAIN("Recovery path prefers a newer backup")
{
	const std::string original = UT_createTmpFile("recov", ".abw");
	TFPASS(!original.empty());
	TFPASS(write_text(original, "original"));

	const std::string bak = original + ".bak";
	TFPASS(write_text(bak, "backup"));

	struct utimbuf times;
	times.actime = 1000;
	times.modtime = 1000;
	TFPASS(utime(original.c_str(), &times) == 0);
	times.actime = 2000;
	times.modtime = 2000;
	TFPASS(utime(bak.c_str(), &times) == 0);

	TFPASS(AP_findNewerRecoveryPath(original) == bak);

	times.actime = 3000;
	times.modtime = 3000;
	TFPASS(utime(original.c_str(), &times) == 0);
	TFPASS(AP_findNewerRecoveryPath(original).empty());

	std::remove(bak.c_str());
	std::remove(original.c_str());
}

TFTEST_MAIN("Recovery path accepts a saved file when the original is missing")
{
	const std::string original = UT_createTmpFile("recovmiss", ".abw");
	TFPASS(!original.empty());
	std::remove(original.c_str());

	const std::string saved = original + ".saved";
	TFPASS(write_text(saved, "saved"));
	TFPASS(AP_findNewerRecoveryPath(original) == saved);
	std::remove(saved.c_str());
}
