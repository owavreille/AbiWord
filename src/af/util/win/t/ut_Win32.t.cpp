/* AbiWord Win32 Utility & Security Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cstring>
#include <string>
#include <vector>

#include <windows.h>
#include <wincrypt.h>
#ifndef CRYPTPROTECT_UI_FORBIDDEN
#define CRYPTPROTECT_UI_FORBIDDEN 0x1
#endif

#include "tf_test.h"
#include "ut_Win32LocaleString.h"
#include "ut_Win32OS.h"

#define TFSUITE "core.af.util.win"

TFTEST_MAIN("UT_Win32LocaleString UTF-8/UTF-16/UCS-4 round-trip")
{
	// Empty string
	UT_Win32LocaleString empty;
	TFPASS(empty.empty());
	TFPASS(empty.size() == 0);
	TFPASS(std::string(empty.utf8_str().utf8_str()).empty());

	// ASCII + French accents + euro sign
	const char * frenchUtf8 = "Caf\xc3\xa9 \xc3\xa9l\xc3\xa8ve \xe2\x80\x94 c\xc5\x93ur \xe2\x82\xac";
	UT_Win32LocaleString ws;
	ws.fromUTF8(frenchUtf8);
	TFPASS(!ws.empty());
	TFPASS(std::string(ws.utf8_str().utf8_str()) == frenchUtf8);

	// Astral plane / emoji surrogate pair (U+1F600)
	const char * emojiUtf8 = "A\xf0\x9f\x98\x80" "Z";
	UT_Win32LocaleString wEmoji;
	wEmoji.fromUTF8(emojiUtf8);
	TFPASS(wEmoji.size() == 4); // 'A' + high surrogate + low surrogate + 'Z'
	TFPASS(std::string(wEmoji.utf8_str().utf8_str()) == emojiUtf8);

	// Append and substr
	UT_Win32LocaleString sub;
	sub.fromASCII("Abi");
	sub.appendASCII("Word");
	TFPASS(std::string(sub.utf8_str().utf8_str()) == "AbiWord");
	UT_Win32LocaleString tail = sub.substr(3, 4);
	TFPASS(std::string(tail.utf8_str().utf8_str()) == "Word");
}

TFTEST_MAIN("UT_Win32OS theme colors and dark mode init")
{
	UT_Win32InitDarkMode();
	UT_Win32FlushMenuThemes();
	const UT_Win32ThemeColors tc = UT_Win32GetThemeColors();
	// Foreground text and chrome background must remain distinct for readability.
	TFPASS(tc.text != tc.chromeBg);
}

TFTEST_MAIN("Win32 DPAPI CryptProtectData round-trip")
{
	typedef BOOL (WINAPI * CryptProtectDataFn)(
		DATA_BLOB *, LPCWSTR, DATA_BLOB *, PVOID,
		CRYPTPROTECT_PROMPTSTRUCT *, DWORD, DATA_BLOB *);
	typedef BOOL (WINAPI * CryptUnprotectDataFn)(
		DATA_BLOB *, LPWSTR *, DATA_BLOB *, PVOID,
		CRYPTPROTECT_PROMPTSTRUCT *, DWORD, DATA_BLOB *);

	HMODULE crypt32 = LoadLibraryW(L"crypt32.dll");
	TFPASS(crypt32 != nullptr);
	if (!crypt32)
		return;

	CryptProtectDataFn protectFn = reinterpret_cast<CryptProtectDataFn>(
		reinterpret_cast<void *>(GetProcAddress(crypt32, "CryptProtectData")));
	CryptUnprotectDataFn unprotectFn = reinterpret_cast<CryptUnprotectDataFn>(
		reinterpret_cast<void *>(GetProcAddress(crypt32, "CryptUnprotectData")));
	TFPASS(protectFn != nullptr);
	TFPASS(unprotectFn != nullptr);

	if (protectFn && unprotectFn)
	{
		const std::string secret = "sk-test-abiword-dpapi-secret-1234";
		DATA_BLOB inBlob;
		inBlob.cbData = static_cast<DWORD>(secret.size());
		inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(secret.data()));
		DATA_BLOB cipherBlob = { 0, nullptr };

		const BOOL protectedOk = protectFn(&inBlob, L"AbiWord-Test", nullptr, nullptr, nullptr,
			CRYPTPROTECT_UI_FORBIDDEN, &cipherBlob);
		TFPASS(protectedOk != FALSE);
		TFPASS(cipherBlob.pbData != nullptr && cipherBlob.cbData > 0);

		if (protectedOk && cipherBlob.pbData)
		{
			// Ciphertext must not equal plaintext.
			const bool differs = (cipherBlob.cbData != secret.size()) ||
				(std::memcmp(cipherBlob.pbData, secret.data(), secret.size()) != 0);
			TFPASS(differs);

			DATA_BLOB plainBlob = { 0, nullptr };
			const BOOL unprotectedOk = unprotectFn(&cipherBlob, nullptr, nullptr, nullptr, nullptr,
				CRYPTPROTECT_UI_FORBIDDEN, &plainBlob);
			TFPASS(unprotectedOk != FALSE);
			if (unprotectedOk && plainBlob.pbData)
			{
				const std::string recovered(reinterpret_cast<const char *>(plainBlob.pbData),
					plainBlob.cbData);
				TFPASS(recovered == secret);
				SecureZeroMemory(plainBlob.pbData, plainBlob.cbData);
				LocalFree(plainBlob.pbData);
			}
			LocalFree(cipherBlob.pbData);
		}
	}

	FreeLibrary(crypt32);
}
