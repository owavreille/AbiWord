#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#ifdef TOOLKIT_COCOA
#include <dispatch/dispatch.h>
#endif

#include <atomic>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include <curl/curl.h>

#include "xap_Module.h"
#include "xap_App.h"
#include "xap_Frame.h"
#include "xap_Prefs.h"
#include "xap_Strings.h"
#include "xap_Dlg_MessageBox.h"
#include "fv_View.h"
#include "pd_Document.h"
#include "pt_PieceTable.h"
#include "pf_Frag.h"
#include "pf_Frag_Text.h"
#include "pf_Frag_Strux.h"
#include "ev_EditMethod.h"
#include "ev_Menu_Actions.h"
#include "ev_Menu_Layouts.h"
#include "ev_Menu_Labels.h"
#include "xap_Menu_Layouts.h"
#include "ap_Toolbar_Id.h"
#include "xap_Toolbar_Layouts.h"
#include "ut_string_class.h"
#include "ut_timer.h"
#include "ut_types.h"

#include "ABI_LLM_Client.h"

#ifdef TOOLKIT_COCOA
bool abi_llm_cocoa_ask_settings(XAP_Frame * frame, ABI_LLM_Settings & settings);
bool abi_llm_cocoa_ask_request(XAP_Frame * frame, std::string & question);
bool abi_llm_cocoa_review_proposal(XAP_Frame * frame, const std::string & proposal);
void abi_llm_cocoa_install_menus();
void abi_llm_cocoa_remove_menus();
bool abi_llm_cocoa_lookup_key(const std::string & account, std::string & out);
bool abi_llm_cocoa_store_key(const std::string & account, const std::string & plain);
#endif

#ifdef TOOLKIT_GTK_ALL
#include <gtk/gtk.h>
#include "xap_Gtk4Compat.h"
#include "xap_UnixFrameImpl.h"
#endif

#if !defined(TOOLKIT_WIN) && defined(HAVE_LIBSECRET)
#include <libsecret/secret.h>
#endif

#ifdef TOOLKIT_WIN
#include <windows.h>
#include <wincrypt.h>
#ifndef CRYPTPROTECT_UI_FORBIDDEN
#define CRYPTPROTECT_UI_FORBIDDEN 0x1
#endif
#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
#endif
#include "xap_Win32FrameImpl.h"
#endif

#ifdef ABI_PLUGIN_BUILTIN
#define abi_plugin_register abipgn_llm_register
#define abi_plugin_unregister abipgn_llm_unregister
#define abi_plugin_supports_version abipgn_llm_supports_version
#define ABI_BUILTIN_FAR_CALL extern "C"
#else
#define ABI_BUILTIN_FAR_CALL ABI_FAR_CALL
ABI_PLUGIN_DECLARE("LLM")
#endif

namespace {

const char * MENU_SUBMENU_FR = "&LLM";
const char * MENU_SUBMENU_EN = "&LLM";
const char * MENU_SUBMENU_TOOLTIP_FR = "Assistant de r\xc3\xa9""daction LLM";
const char * MENU_SUBMENU_TOOLTIP_EN = "LLM writing assistant";
const char * MENU_END_SUBMENU_LABEL = "EndLLMPopup";
const char * MENU_LABEL_FR = "&Configurer...";
const char * MENU_LABEL_EN = "&Configure...";
const char * MENU_TOOLTIP_FR = "Configurer le fournisseur, le mod\xc3\xa8le et la cl\xc3\xa9";
const char * MENU_TOOLTIP_EN = "Configure the provider, model, and API key";
const char * MENU_ASK_LABEL_FR = "&Demander \xc3\xa0 l'assistant...\tCtrl+Alt+L";
const char * MENU_ASK_LABEL_EN = "&Ask the assistant...\tCtrl+Alt+L";
const char * MENU_ASK_TOOLTIP_FR = "Envoyer une demande \xc3\xa0 l'assistant LLM";
const char * MENU_ASK_TOOLTIP_EN = "Send a request to the LLM assistant";
const char * g_registered_submenu_label = nullptr;
const char * g_registered_menu_label = nullptr;
const char * g_registered_ask_menu_label = nullptr;
const char * g_registered_proofread_label = nullptr;
const char * g_registered_summarize_label = nullptr;
const char * g_registered_translate_label = nullptr;
const char * g_registered_rephrase_label = nullptr;
const char * g_registered_detect_label = nullptr;
const char * g_registered_reset_history_label = nullptr;
const char * CONFIG_METHOD = "llmConfigureAction";
const char * ASK_METHOD = "llmAskAction";
const char * PROOFREAD_METHOD = "llmQuickProofread";
const char * SUMMARIZE_METHOD = "llmQuickSummarize";
const char * TRANSLATE_METHOD = "llmQuickTranslate";
const char * REPHRASE_METHOD = "llmQuickRephrase";
const char * DETECT_LOCAL_METHOD = "llmDetectLocalModels";
const char * RESET_HISTORY_METHOD = "llmResetHistory";
const char * STANDARD_TOOLBAR = "FileEditOps";
const char * SCHEME_NAME = "AbiLLM";
const char * KEY_PROVIDER = "provider";
const char * KEY_ENDPOINT = "endpoint";
const char * KEY_MODEL = "model";
const char * KEY_API = "api-key";
const char * KEY_PROMPT = "prompt";

void secure_wipe(std::string & s)
{
	if (s.empty())
		return;
	volatile unsigned char * p = reinterpret_cast<volatile unsigned char *>(&s[0]);
	for (std::size_t i = 0; i < s.size(); ++i)
		p[i] = 0;
	s.clear();
}

#ifdef TOOLKIT_WIN
void secure_wipe_w(std::wstring & s)
{
	if (s.empty())
		return;
	volatile wchar_t * p = &s[0];
	for (std::size_t i = 0; i < s.size(); ++i)
		p[i] = 0;
	s.clear();
}
#endif

struct PendingInsert
{
	FV_View * view;
	PD_Document * doc;
	std::string userTurn;
	std::string text;
	std::string error;
	bool cancelled;
};

std::atomic<bool> g_busy(false);
std::atomic<bool> g_plugin_active(true);
std::atomic<bool> g_ui_notify_scheduled(false);
std::atomic<int> g_modal_depth(0);
std::atomic<PendingInsert *> g_ready(nullptr);
std::thread g_worker;
UT_Timer * g_timer = nullptr;
std::mutex g_history_mutex;
std::map<std::string, std::vector<ABI_LLM_Turn>> g_doc_history;
const std::size_t kMaxHistoryTurns = 12; // 6 échanges utilisateur/assistant par document
const std::size_t kMaxTrackedDocuments = 64;

std::string document_history_key(const PD_Document * doc)
{
	if (!doc)
		return std::string();
	const std::string uuid = doc->getMyUUIDString();
	if (!uuid.empty())
		return uuid;
	char buf[32];
	std::snprintf(buf, sizeof(buf), "ptr:%p", static_cast<const void *>(doc));
	return std::string(buf);
}

std::vector<ABI_LLM_Turn> snapshot_history(const PD_Document * doc)
{
	const std::string key = document_history_key(doc);
	if (key.empty())
		return std::vector<ABI_LLM_Turn>();
	std::lock_guard<std::mutex> lock(g_history_mutex);
	auto it = g_doc_history.find(key);
	if (it == g_doc_history.end())
		return std::vector<ABI_LLM_Turn>();
	return it->second;
}

void record_history_turn(const PD_Document * doc, const std::string & userTurn, const std::string & assistantReply)
{
	const std::string key = document_history_key(doc);
	if (key.empty() || userTurn.empty() || assistantReply.empty())
		return;
	std::lock_guard<std::mutex> lock(g_history_mutex);
	if (g_doc_history.find(key) == g_doc_history.end() && g_doc_history.size() >= kMaxTrackedDocuments)
		g_doc_history.erase(g_doc_history.begin());
	std::vector<ABI_LLM_Turn> & turns = g_doc_history[key];
	turns.push_back(ABI_LLM_Turn{"user", userTurn});
	turns.push_back(ABI_LLM_Turn{"assistant", assistantReply});
	if (turns.size() > kMaxHistoryTurns)
		turns.erase(turns.begin(), turns.begin() + static_cast<std::ptrdiff_t>(turns.size() - kMaxHistoryTurns));
}

std::size_t clear_document_history(const PD_Document * doc)
{
	const std::string key = document_history_key(doc);
	if (key.empty())
		return 0;
	std::lock_guard<std::mutex> lock(g_history_mutex);
	auto it = g_doc_history.find(key);
	if (it == g_doc_history.end())
		return 0;
	const std::size_t count = it->second.size();
	g_doc_history.erase(it);
	return count;
}

struct ModalGuard
{
	ModalGuard() { g_modal_depth.fetch_add(1); }
	~ModalGuard() { g_modal_depth.fetch_sub(1); }
};

bool is_french_ui()
{
	XAP_App * app = XAP_App::getApp();
	const XAP_StringSet * pSS = app ? app->getStringSet() : nullptr;
	const char * lang = pSS ? pSS->getLanguageName() : nullptr;
	return (lang && std::strncmp(lang, "fr", 2) == 0);
}

const char * tr_utf8(const char * en, const char * fr)
{
	return is_french_ui() ? fr : en;
}

#ifdef TOOLKIT_WIN
const wchar_t * tr_w(const wchar_t * en, const wchar_t * fr)
{
	return is_french_ui() ? fr : en;
}
#endif

XAP_PrefsScheme * scheme()
{
	XAP_Prefs * prefs = XAP_App::getApp()->getPrefs();
	if (!prefs)
		return nullptr;
	XAP_PrefsScheme * found = prefs->getPluginScheme(SCHEME_NAME);
	if (!found)
	{
		prefs->addPluginScheme(new XAP_PrefsScheme(prefs, SCHEME_NAME));
		found = prefs->getPluginScheme(SCHEME_NAME);
	}
	return found;
}

std::string pref_or_empty(XAP_PrefsScheme * prefs, const char * key)
{
	std::string value;
	if (prefs && prefs->getValue(key, value))
		return value;
	return std::string();
}

#ifdef TOOLKIT_WIN
const char * DPAPI_PREFIX = "dpapi:";

std::string hex_encode(const BYTE * data, DWORD len)
{
	static const char kHex[] = "0123456789abcdef";
	std::string out;
	out.reserve(static_cast<size_t>(len) * 2);
	for (DWORD i = 0; i < len; ++i)
	{
		out.push_back(kHex[(data[i] >> 4) & 0x0F]);
		out.push_back(kHex[data[i] & 0x0F]);
	}
	return out;
}

bool hex_decode(const std::string & hex, std::vector<BYTE> & out)
{
	if ((hex.size() & 1) != 0)
		return false;
	out.clear();
	out.reserve(hex.size() / 2);
	auto nibble = [](char c) -> int {
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	};
	for (size_t i = 0; i < hex.size(); i += 2)
	{
		const int hi = nibble(hex[i]);
		const int lo = nibble(hex[i + 1]);
		if (hi < 0 || lo < 0)
			return false;
		out.push_back(static_cast<BYTE>((hi << 4) | lo));
	}
	return true;
}

std::string protect_api_key(const std::string & plain, bool & protectedOk)
{
	protectedOk = false;
	if (plain.empty())
	{
		protectedOk = true;
		return std::string();
	}

	typedef BOOL (WINAPI * CryptProtectDataFn)(
		DATA_BLOB *, LPCWSTR, DATA_BLOB *, PVOID,
		CRYPTPROTECT_PROMPTSTRUCT *, DWORD, DATA_BLOB *);

	HMODULE crypt32 = LoadLibraryExW(L"crypt32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!crypt32)
		return std::string();
	CryptProtectDataFn fn = reinterpret_cast<CryptProtectDataFn>(
		reinterpret_cast<void *>(GetProcAddress(crypt32, "CryptProtectData")));
	if (!fn)
	{
		FreeLibrary(crypt32);
		return std::string();
	}

	DATA_BLOB inBlob;
	inBlob.cbData = static_cast<DWORD>(plain.size());
	inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plain.data()));
	DATA_BLOB outBlob;
	outBlob.cbData = 0;
	outBlob.pbData = nullptr;

	std::string encoded;
	if (fn(&inBlob, L"AbiWord-LLM-API-Key", nullptr, nullptr, nullptr,
		   CRYPTPROTECT_UI_FORBIDDEN, &outBlob) && outBlob.pbData)
	{
		encoded = std::string(DPAPI_PREFIX) + hex_encode(outBlob.pbData, outBlob.cbData);
		LocalFree(outBlob.pbData);
		protectedOk = true;
	}
	FreeLibrary(crypt32);
	return encoded;
}

std::string unprotect_api_key(const std::string & stored, bool & wasPlaintext)
{
	wasPlaintext = false;
	if (stored.empty())
		return std::string();
	const size_t prefixLen = std::char_traits<char>::length(DPAPI_PREFIX);
	if (stored.compare(0, prefixLen, DPAPI_PREFIX) != 0)
	{
		wasPlaintext = true;
		return stored;
	}

	std::vector<BYTE> cipher;
	if (!hex_decode(stored.substr(prefixLen), cipher) || cipher.empty())
		return std::string();

	typedef BOOL (WINAPI * CryptUnprotectDataFn)(
		DATA_BLOB *, LPWSTR *, DATA_BLOB *, PVOID,
		CRYPTPROTECT_PROMPTSTRUCT *, DWORD, DATA_BLOB *);

	HMODULE crypt32 = LoadLibraryExW(L"crypt32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!crypt32)
		return std::string();
	CryptUnprotectDataFn fn = reinterpret_cast<CryptUnprotectDataFn>(
		reinterpret_cast<void *>(GetProcAddress(crypt32, "CryptUnprotectData")));
	if (!fn)
	{
		FreeLibrary(crypt32);
		return std::string();
	}

	DATA_BLOB inBlob;
	inBlob.cbData = static_cast<DWORD>(cipher.size());
	inBlob.pbData = cipher.data();
	DATA_BLOB outBlob;
	outBlob.cbData = 0;
	outBlob.pbData = nullptr;

	std::string plain;
	if (fn(&inBlob, nullptr, nullptr, nullptr, nullptr,
		   CRYPTPROTECT_UI_FORBIDDEN, &outBlob) && outBlob.pbData)
	{
		plain.assign(reinterpret_cast<const char *>(outBlob.pbData), outBlob.cbData);
		SecureZeroMemory(outBlob.pbData, outBlob.cbData);
		LocalFree(outBlob.pbData);
	}
	FreeLibrary(crypt32);
	return plain;
}
#elif defined(HAVE_LIBSECRET)
const char * LIBSECRET_MARKER = "libsecret:";

const SecretSchema * llm_secret_schema()
{
	static SecretSchema schema;
	static bool initialized = false;
	if (!initialized)
	{
		std::memset(&schema, 0, sizeof(schema));
		schema.name = "com.abisource.AbiWord.LLM";
		schema.flags = SECRET_SCHEMA_NONE;
		schema.attributes[0].name = "key";
		schema.attributes[0].type = SECRET_SCHEMA_ATTRIBUTE_STRING;
		initialized = true;
	}
	return &schema;
}

bool store_secret_api_key(const std::string & keyName, const std::string & plain)
{
	GError * err = nullptr;
	if (plain.empty())
	{
		secret_password_clear_sync(
			llm_secret_schema(), nullptr, &err,
			"key", keyName.c_str(),
			nullptr);
		if (err)
			g_error_free(err);
		return true;
	}
	const gboolean ok = secret_password_store_sync(
		llm_secret_schema(),
		SECRET_COLLECTION_DEFAULT,
		"AbiWord LLM API Key",
		plain.c_str(),
		nullptr,
		&err,
		"key", keyName.c_str(),
		nullptr);
	if (err)
	{
		g_error_free(err);
		return false;
	}
	return ok != FALSE;
}

bool lookup_secret_api_key(const std::string & keyName, std::string & out)
{
	GError * err = nullptr;
	gchar * pw = secret_password_lookup_sync(
		llm_secret_schema(), nullptr, &err,
		"key", keyName.c_str(),
		nullptr);
	if (err)
	{
		g_error_free(err);
		return false;
	}
	if (pw)
	{
		out.assign(pw);
		secret_password_free(pw);
	}
	else
	{
		out.clear();
	}
	return true;
}
#endif

std::string normalize_profile_id(const std::string & provider)
{
	std::string id;
	for (unsigned char c : provider)
	{
		if (c >= 'A' && c <= 'Z')
			id.push_back(static_cast<char>(c - 'A' + 'a'));
		else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
			id.push_back(static_cast<char>(c));
	}
	return id.empty() ? std::string("ollama") : id;
}

std::string profile_pref_key(const char * baseKey, const std::string & profileId)
{
	return std::string(baseKey) + "_" + profileId;
}

ABI_LLM_Settings load_settings(const std::string & overrideProvider = std::string())
{
	XAP_PrefsScheme * prefs = scheme();
	ABI_LLM_Settings settings;
	settings.provider = !overrideProvider.empty() ? overrideProvider : pref_or_empty(prefs, KEY_PROVIDER);
	if (settings.provider.empty())
		settings.provider = "ollama";
	const std::string profileId = normalize_profile_id(settings.provider);
	const std::string epKey = profile_pref_key(KEY_ENDPOINT, profileId);
	const std::string modelKey = profile_pref_key(KEY_MODEL, profileId);
	const std::string apiKeyPref = profile_pref_key(KEY_API, profileId);
	const std::string promptKey = profile_pref_key(KEY_PROMPT, profileId);

	settings.endpoint = pref_or_empty(prefs, epKey.c_str());
	if (settings.endpoint.empty() && overrideProvider.empty())
		settings.endpoint = pref_or_empty(prefs, KEY_ENDPOINT);
	settings.model = pref_or_empty(prefs, modelKey.c_str());
	if (settings.model.empty() && overrideProvider.empty())
		settings.model = pref_or_empty(prefs, KEY_MODEL);

	std::string storedKey = pref_or_empty(prefs, apiKeyPref.c_str());
	const bool fromLegacyKey = storedKey.empty() && overrideProvider.empty();
	if (fromLegacyKey)
		storedKey = pref_or_empty(prefs, KEY_API);
#ifdef TOOLKIT_WIN
	bool migratePlaintext = false;
	settings.apiKey = unprotect_api_key(storedKey, migratePlaintext);
	if ((migratePlaintext || fromLegacyKey) && prefs && !settings.apiKey.empty())
	{
		bool protectedOk = false;
		const std::string protectedKey = protect_api_key(settings.apiKey, protectedOk);
		if (protectedOk && (protectedKey != storedKey || fromLegacyKey))
		{
			prefs->setValue(apiKeyPref.c_str(), protectedKey);
			if (XAP_Prefs * root = XAP_App::getApp()->getPrefs())
				root->savePrefsFile();
		}
	}
#elif defined(TOOLKIT_COCOA)
	static const char * const KEYCHAIN_MARKER = "keychain:";
	if (storedKey == KEYCHAIN_MARKER || storedKey.empty())
	{
		if (!abi_llm_cocoa_lookup_key(apiKeyPref, settings.apiKey) && fromLegacyKey)
			abi_llm_cocoa_lookup_key(KEY_API, settings.apiKey);
	}
	else
	{
		// Transparently migrate legacy plaintext API key into the macOS Keychain.
		settings.apiKey = storedKey;
		if (prefs && abi_llm_cocoa_store_key(apiKeyPref, settings.apiKey))
		{
			prefs->setValue(apiKeyPref.c_str(), KEYCHAIN_MARKER);
			if (XAP_Prefs * root = XAP_App::getApp()->getPrefs())
				root->savePrefsFile();
		}
	}
#elif defined(HAVE_LIBSECRET)
	if (storedKey == LIBSECRET_MARKER || storedKey.empty())
	{
		lookup_secret_api_key(apiKeyPref, settings.apiKey);
		if (settings.apiKey.empty() && fromLegacyKey)
			lookup_secret_api_key(KEY_API, settings.apiKey);
	}
	else
	{
		// Transparently migrate legacy plaintext API key into the system keyring.
		settings.apiKey = storedKey;
		if (prefs && store_secret_api_key(apiKeyPref, settings.apiKey))
		{
			prefs->setValue(apiKeyPref.c_str(), LIBSECRET_MARKER);
			if (XAP_Prefs * root = XAP_App::getApp()->getPrefs())
				root->savePrefsFile();
		}
	}
#else
	settings.apiKey = storedKey;
#endif
	settings.prompt = pref_or_empty(prefs, promptKey.c_str());
	if (settings.prompt.empty() && overrideProvider.empty())
		settings.prompt = pref_or_empty(prefs, KEY_PROMPT);
	abi_llm_apply_defaults(settings);
	return settings;
}

bool save_settings(const ABI_LLM_Settings & settings)
{
	XAP_PrefsScheme * prefs = scheme();
	XAP_Prefs * root = XAP_App::getApp()->getPrefs();
	if (!prefs || !root)
		return true;
	const std::string profileId = normalize_profile_id(settings.provider);
	const std::string epKey = profile_pref_key(KEY_ENDPOINT, profileId);
	const std::string modelKey = profile_pref_key(KEY_MODEL, profileId);
	const std::string apiKeyPref = profile_pref_key(KEY_API, profileId);
	const std::string promptKey = profile_pref_key(KEY_PROMPT, profileId);

	prefs->setValue(KEY_PROVIDER, settings.provider);
	prefs->setValue(KEY_ENDPOINT, settings.endpoint);
	prefs->setValue(KEY_MODEL, settings.model);
	prefs->setValue(epKey.c_str(), settings.endpoint);
	prefs->setValue(modelKey.c_str(), settings.model);
	bool storedSecurely = true;
#ifdef TOOLKIT_WIN
	const std::string protectedKey = protect_api_key(settings.apiKey, storedSecurely);
	// Never persist a plaintext API key into AbiWord.profile if DPAPI fails.
	prefs->setValue(KEY_API, storedSecurely ? protectedKey : std::string());
	prefs->setValue(apiKeyPref.c_str(), storedSecurely ? protectedKey : std::string());
#elif defined(TOOLKIT_COCOA)
	static const char * const KEYCHAIN_MARKER = "keychain:";
	if (settings.apiKey.empty())
	{
		abi_llm_cocoa_store_key(apiKeyPref, std::string());
		prefs->setValue(apiKeyPref.c_str(), std::string());
		prefs->setValue(KEY_API, std::string());
	}
	else if (abi_llm_cocoa_store_key(apiKeyPref, settings.apiKey))
	{
		prefs->setValue(apiKeyPref.c_str(), KEYCHAIN_MARKER);
		prefs->setValue(KEY_API, KEYCHAIN_MARKER);
	}
	else
	{
		storedSecurely = false;
		// Never persist a plaintext API key into AbiWord.profile if Keychain fails.
		prefs->setValue(apiKeyPref.c_str(), std::string());
		prefs->setValue(KEY_API, std::string());
	}
#elif defined(HAVE_LIBSECRET)
	if (settings.apiKey.empty())
	{
		store_secret_api_key(apiKeyPref, std::string());
		prefs->setValue(apiKeyPref.c_str(), std::string());
		prefs->setValue(KEY_API, std::string());
	}
	else if (store_secret_api_key(apiKeyPref, settings.apiKey))
	{
		prefs->setValue(apiKeyPref.c_str(), LIBSECRET_MARKER);
		prefs->setValue(KEY_API, LIBSECRET_MARKER);
	}
	else
	{
		storedSecurely = false;
		// Never persist a plaintext API key into AbiWord.profile if libsecret fails.
		prefs->setValue(apiKeyPref.c_str(), std::string());
		prefs->setValue(KEY_API, std::string());
	}
#else
	if (!settings.apiKey.empty())
		storedSecurely = false;
	prefs->setValue(apiKeyPref.c_str(), std::string());
	prefs->setValue(KEY_API, std::string());
#endif
	prefs->setValue(KEY_PROMPT, settings.prompt);
	prefs->setValue(promptKey.c_str(), settings.prompt);
	root->savePrefsFile();
	return storedSecurely;
}

void append_capped_utf8(std::string & out, const std::string & chunk, std::size_t maxBytes, bool & truncated)
{
	if (truncated || chunk.empty())
		return;
	if (out.size() + chunk.size() <= maxBytes)
	{
		out += chunk;
		return;
	}
	std::size_t avail = maxBytes - out.size();
	// Back off to a valid UTF-8 character boundary.
	while (avail > 0 && (static_cast<unsigned char>(chunk[avail]) & 0xC0) == 0x80)
		--avail;
	out.append(chunk, 0, avail);
	truncated = true;
}

std::string extract_context_text(FV_View * view, bool & fromSelection, bool & truncated)
{
	fromSelection = false;
	truncated = false;
	PD_Document * doc = view ? view->getDocument() : nullptr;
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();

	const std::size_t kMaxContextBytes = 64 * 1024;
	const bool useSelection = view && !view->isSelectionEmpty();
	PT_DocPosition selMin = 0;
	PT_DocPosition selMax = 0;
	if (useSelection)
	{
		const PT_DocPosition a = view->getSelectionAnchor();
		const PT_DocPosition b = view->getPoint();
		selMin = (a < b) ? a : b;
		selMax = (a < b) ? b : a;
		fromSelection = (selMax > selMin);
	}

	std::string text;
	bool started = false;
	bool inHdrFtr = false;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag && !truncated; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
			if (kind == PTX_SectionHdrFtr)
			{
				inHdrFtr = true;
				continue;
			}
			if (kind == PTX_Section)
			{
				inHdrFtr = false;
			}
			if (!fromSelection && inHdrFtr)
				continue;
			const PT_DocPosition fpos = frag->getPos();
			if (fromSelection && (fpos < selMin || fpos >= selMax))
				continue;
			const bool boundary = kind == PTX_Block || kind == PTX_Section
				|| kind == PTX_SectionFootnote
				|| kind == PTX_SectionEndnote || kind == PTX_SectionAnnotation;
			if (started && boundary)
				append_capped_utf8(text, "\n", kMaxContextBytes, truncated);
		}
		else if (frag->getType() == pf_Frag::PFT_Text)
		{
			if (!fromSelection && inHdrFtr)
				continue;
			const PT_DocPosition fpos = frag->getPos();
			const PT_DocPosition flen = frag->getLength();
			if (flen == 0)
				continue;
			if (fromSelection)
			{
				if (fpos + flen <= selMin || fpos >= selMax)
					continue;
				const PT_DocPosition clipStart = (selMin > fpos) ? (selMin - fpos) : 0;
				const PT_DocPosition clipEnd = (selMax < fpos + flen) ? (selMax - fpos) : flen;
				if (clipEnd <= clipStart)
					continue;
				const UT_UCS4Char * raw = table->getPointer(static_cast<const pf_Frag_Text *>(frag)->getBufIndex());
				if (raw)
				{
					UT_UTF8String utf8(raw + clipStart, static_cast<size_t>(clipEnd - clipStart));
					append_capped_utf8(text, std::string(utf8.utf8_str(), utf8.byteLength()), kMaxContextBytes, truncated);
					started = true;
				}
			}
			else
			{
				append_capped_utf8(text, static_cast<const pf_Frag_Text *>(frag)->toString(), kMaxContextBytes, truncated);
				started = true;
			}
		}
	}
	return text;
}

bool has_document_text(FV_View * view)
{
	PD_Document * doc = view ? view->getDocument() : nullptr;
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return false;
	bool inHdrFtr = false;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
			if (kind == PTX_SectionHdrFtr)
				inHdrFtr = true;
			else if (kind == PTX_Section)
				inHdrFtr = false;
		}
		else if (!inHdrFtr && frag->getType() == pf_Frag::PFT_Text && frag->getLength() > 0)
			return true;
	}
	return false;
}

void tell(XAP_Frame * frame, const std::string & message)
{
	if (!frame)
		return;
	ModalGuard modalGuard;
	frame->showMessageBox(message.c_str(), XAP_Dialog_MessageBox::b_O, XAP_Dialog_MessageBox::a_OK);
}

bool review_proposal(XAP_Frame * frame, const std::string & proposal);

void insert_proposal_page(FV_View * view, const std::string & proposal)
{
	if (!view)
		return;
	PD_Document * document = view->getDocument();
	if (!document)
		return;
	const bool hasExistingText = has_document_text(view);
	document->beginUserAtomicGlob();
	if (view->isHdrFtrEdit())
		view->clearHdrFtrEdit();
	view->cmdUnselectSelection();
	PT_DocPosition docEnd = 0;
	if (!view->getEditableBounds(true, docEnd))
		document->getBounds(true, docEnd);
	view->moveInsPtTo(docEnd);
	if (hasExistingText)
	{
		const UT_UCS4Char page = UCS_FF;
		view->cmdCharInsert(&page, 1);
	}
	std::string normalized;
	normalized.reserve(proposal.size());
	for (std::size_t i = 0; i < proposal.size(); ++i)
	{
		if (proposal[i] == '\r')
		{
			if (i + 1 < proposal.size() && proposal[i + 1] == '\n')
				++i;
			normalized.push_back('\n');
		}
		else
		{
			normalized.push_back(proposal[i]);
		}
	}
	std::size_t start = 0;
	while (start <= normalized.size())
	{
		const std::size_t nl = normalized.find('\n', start);
		const std::string line = (nl == std::string::npos)
			? normalized.substr(start)
			: normalized.substr(start, nl - start);
		if (!line.empty())
		{
			UT_UCS4String utext(line);
			if (utext.size() > 0)
				view->cmdCharInsert(utext.ucs4_str(), static_cast<UT_uint32>(utext.size()));
		}
		if (nl == std::string::npos)
			break;
		view->insertParagraphBreak();
		start = nl + 1;
	}
	document->endUserAtomicGlob();
}

FV_View * live_view(FV_View * candidate, PD_Document * expectedDoc)
{
	XAP_App * app = XAP_App::getApp();
	if (!app || !expectedDoc)
		return nullptr;
	const int count = app->getFrameCount();
	FV_View * fallback = nullptr;
	for (int i = 0; i < count; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
		if (!frame)
			continue;
		FV_View * view = static_cast<FV_View *>(frame->getCurrentView());
		if (!view || view->getDocument() != expectedDoc)
			continue;
		if (!candidate || view == candidate)
			return view;
		if (!fallback)
			fallback = view;
	}
	return fallback;
}

void apply_pending(PendingInsert * pending)
{
	FV_View * view = live_view(pending->view, pending->doc);
	XAP_Frame * frame = view
		? static_cast<XAP_Frame *>(view->getParentData())
		: (XAP_App::getApp() ? XAP_App::getApp()->getLastFocussedFrame() : nullptr);
	if (pending->cancelled)
	{
		if (frame)
			frame->setStatusMessage(tr_utf8("LLM Assistant: cancelled.", "Assistant LLM : annul\xc3\xa9."));
		delete pending;
		g_busy.store(false);
		return;
	}
	if (frame)
		frame->setStatusMessage("");
	if (!view)
		clear_document_history(pending->doc);
	if (view && pending->error.empty())
	{
		record_history_turn(pending->doc, pending->userTurn, pending->text);
		bool accepted = false;
		{
			ModalGuard modalGuard;
			accepted = review_proposal(frame, pending->text);
		}
		view = live_view(pending->view, pending->doc);
		frame = view ? static_cast<XAP_Frame *>(view->getParentData()) : nullptr;
		if (accepted && view)
		{
			insert_proposal_page(view, pending->text);
			if (frame)
				frame->setStatusMessage(tr_utf8(
					"Proposal inserted on a new page.",
					"Proposition ajout\xc3\xa9""e sur une nouvelle page."));
		}
		else if (frame)
			frame->setStatusMessage(tr_utf8("Proposal declined.", "Proposition refus\xc3\xa9""e."));
	}
	else if (frame)
	{
		frame->setStatusMessage("");
		tell(frame, pending->error.empty()
			? tr_utf8("The document changed during the request.",
					  "Le document a chang\xc3\xa9 pendant la requ\xc3\xaate.")
			: pending->error);
	}
	delete pending;
	g_busy.store(false);
}

std::mutex g_stream_mutex;
std::string g_stream_preview;
std::size_t g_stream_bytes = 0;
std::atomic<bool> g_stream_dirty(false);

void notify_main_thread_ui();

void on_stream_delta(const std::string & delta, void *)
{
	if (delta.empty())
		return;
	{
		std::lock_guard<std::mutex> lock(g_stream_mutex);
		g_stream_bytes += delta.size();
		for (unsigned char c : delta)
		{
			if (c == '\r' || c == '\n' || c == '\t')
				g_stream_preview.push_back(' ');
			else if (c >= 0x20 && c != 0x7F)
				g_stream_preview.push_back(static_cast<char>(c));
		}
		if (g_stream_preview.size() > 72)
		{
			std::size_t cut = g_stream_preview.size() - 72;
			while (cut < g_stream_preview.size() && (static_cast<unsigned char>(g_stream_preview[cut]) & 0xC0) == 0x80)
				++cut;
			g_stream_preview.erase(0, cut);
		}
		g_stream_dirty.store(true);
	}
	notify_main_thread_ui();
}

void process_pending_ui();

#if defined(TOOLKIT_COCOA)
void cocoa_ui_wakeup(void *)
{
	g_ui_notify_scheduled.store(false, std::memory_order_release);
	if (!g_plugin_active.load(std::memory_order_acquire))
		return;
	process_pending_ui();
}
#elif defined(TOOLKIT_GTK_ALL)
gboolean gtk_ui_wakeup(gpointer)
{
	g_ui_notify_scheduled.store(false, std::memory_order_release);
	if (!g_plugin_active.load(std::memory_order_acquire))
		return G_SOURCE_REMOVE;
	process_pending_ui();
	return G_SOURCE_REMOVE;
}
#endif

void notify_main_thread_ui()
{
#if defined(TOOLKIT_COCOA)
	if (!g_plugin_active.load(std::memory_order_acquire))
		return;
	if (!g_ui_notify_scheduled.exchange(true, std::memory_order_acq_rel))
		dispatch_async_f(dispatch_get_main_queue(), nullptr, &cocoa_ui_wakeup);
#elif defined(TOOLKIT_GTK_ALL)
	if (!g_plugin_active.load(std::memory_order_acquire))
		return;
	if (!g_ui_notify_scheduled.exchange(true, std::memory_order_acq_rel))
		g_idle_add(&gtk_ui_wakeup, nullptr);
#endif
}

void process_pending_ui()
{
	if (g_modal_depth.load() > 0)
		return;
	if (g_stream_dirty.exchange(false))
	{
		std::string preview;
		std::size_t bytes = 0;
		{
			std::lock_guard<std::mutex> lock(g_stream_mutex);
			preview = g_stream_preview;
			bytes = g_stream_bytes;
		}
		XAP_Frame * frame = XAP_App::getApp() ? XAP_App::getApp()->getLastFocussedFrame() : nullptr;
		if (frame && bytes > 0)
		{
			char msg[256];
			std::snprintf(msg, sizeof(msg),
				tr_utf8("LLM Assistant: streaming (%zu B)... %s",
						"Assistant LLM : r\xc3\xa9""ception (%zu o)... %s"),
				bytes, preview.c_str());
			frame->setStatusMessage(msg);
		}
	}
	PendingInsert * pending = g_ready.exchange(nullptr);
	if (!pending)
		return;
	if (g_timer)
		g_timer->stop();
	apply_pending(pending);
}

void on_timer(UT_Worker *)
{
	process_pending_ui();
}

void request_thread(ABI_LLM_Settings settings,
		    std::vector<ABI_LLM_Turn> history,
		    std::string documentText,
		    PendingInsert * pending)
{
	{
		std::lock_guard<std::mutex> lock(g_stream_mutex);
		g_stream_preview.clear();
		g_stream_bytes = 0;
	}
	g_stream_dirty.store(false);
	ABI_LLM_Result result = abi_llm_complete_stream_with_history(
		settings, history, documentText, on_stream_delta, nullptr);
	secure_wipe(settings.apiKey);
	if (abi_llm_stop_requested.load())
	{
		pending->cancelled = true;
		g_ready.store(pending);
		notify_main_thread_ui();
		return;
	}
	if (result.ok)
		pending->text = result.text;
	else
		pending->error = result.error;
	g_ready.store(pending);
	notify_main_thread_ui();
}

#ifdef TOOLKIT_GTK_ALL

GtkWindow * gtk_parent_window(XAP_Frame * frame)
{
	if (!frame || !frame->getFrameImpl())
		return nullptr;
	GtkWidget * top = static_cast<XAP_UnixFrameImpl *>(frame->getFrameImpl())->getTopLevelWindow();
	return (top && GTK_IS_WINDOW(top)) ? GTK_WINDOW(top) : nullptr;
}

std::string gtk_entry_text(GtkWidget * entry)
{
	const char * text = abi_gtk_entry_get_text(entry);
	return text ? std::string(text) : std::string();
}

bool ask_settings(XAP_Frame * frame, ABI_LLM_Settings & settings)
{
	GtkWidget * dialog = abi_gtk_window_dialog_new(
		tr_utf8("LLM Assistant", "Assistant LLM"),
		gtk_parent_window(frame),
		true);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Cancel", "Annuler"), GTK_RESPONSE_CANCEL);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Save", "Enregistrer"), GTK_RESPONSE_ACCEPT);
	GtkWidget * content = abi_gtk_window_dialog_get_content_area(dialog);
	GtkWidget * grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	gtk_widget_set_margin_start(grid, 8);
	gtk_widget_set_margin_end(grid, 8);
	gtk_widget_set_margin_top(grid, 8);
	gtk_widget_set_margin_bottom(grid, 8);
	abi_gtk_box_append(GTK_BOX(content), grid, TRUE, TRUE);

	const char * labels[] = {
		tr_utf8("Provider", "Fournisseur"),
		tr_utf8("Endpoint", "Adresse"),
		tr_utf8("Model", "Mod\xc3\xa8le"),
		tr_utf8("API Key", "Cl\xc3\xa9 API"),
		tr_utf8("Prompt", "Consigne")
	};
	GtkWidget * entries[4];
	const std::string values[] = {settings.provider, settings.endpoint, settings.model, settings.apiKey};
	for (int i = 0; i < 4; ++i)
	{
		gtk_grid_attach(GTK_GRID(grid), gtk_label_new(labels[i]), 0, i, 1, 1);
		entries[i] = gtk_entry_new();
		abi_gtk_entry_set_text(entries[i], values[i].c_str());
		if (i == 3)
			gtk_entry_set_visibility(GTK_ENTRY(entries[i]), FALSE);
		gtk_widget_set_hexpand(entries[i], TRUE);
		gtk_grid_attach(GTK_GRID(grid), entries[i], 1, i, 1, 1);
	}
	gtk_grid_attach(GTK_GRID(grid), gtk_label_new(labels[4]), 0, 4, 2, 1);
	GtkWidget * promptScroll = abi_gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(promptScroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_has_frame(GTK_SCROLLED_WINDOW(promptScroll), TRUE);
	gtk_widget_set_size_request(promptScroll, 420, 90);
	GtkWidget * promptView = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(promptView), GTK_WRAP_WORD_CHAR);
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(promptView));
	gtk_text_buffer_set_text(buffer, settings.prompt.c_str(), -1);
	abi_gtk_scrolled_window_set_child(promptScroll, promptView);
	gtk_grid_attach(GTK_GRID(grid), promptScroll, 0, 5, 2, 1);
	abi_gtk_widget_show_all(dialog);

	const gint response = abi_gtk_window_dialog_run(dialog);
	const bool accepted = response == GTK_RESPONSE_ACCEPT;
	if (accepted)
	{
		settings.provider = gtk_entry_text(entries[0]);
		settings.endpoint = gtk_entry_text(entries[1]);
		settings.model = gtk_entry_text(entries[2]);
		settings.apiKey = gtk_entry_text(entries[3]);
		GtkTextIter begin;
		GtkTextIter end;
		gtk_text_buffer_get_bounds(buffer, &begin, &end);
		gchar * prompt = gtk_text_buffer_get_text(buffer, &begin, &end, FALSE);
		settings.prompt = prompt ? prompt : "";
		g_free(prompt);
	}
	abi_gtk_widget_destroy(dialog);
	return accepted;
}

bool ask_request(XAP_Frame * frame, std::string & question)
{
	GtkWidget * dialog = abi_gtk_window_dialog_new(
		tr_utf8("Ask the assistant", "Demande \xc3\xa0 l'assistant"),
		gtk_parent_window(frame),
		true);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Cancel", "Annuler"), GTK_RESPONSE_CANCEL);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Send", "Envoyer"), GTK_RESPONSE_ACCEPT);
	GtkWidget * content = abi_gtk_window_dialog_get_content_area(dialog);
	GtkWidget * box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_margin_start(box, 8);
	gtk_widget_set_margin_end(box, 8);
	gtk_widget_set_margin_top(box, 8);
	gtk_widget_set_margin_bottom(box, 8);
	abi_gtk_box_append(GTK_BOX(content), box, TRUE, TRUE);
	abi_gtk_box_append(GTK_BOX(box), gtk_label_new(tr_utf8("Request", "Demande")), FALSE, FALSE);
	GtkWidget * promptScroll = abi_gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(promptScroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_has_frame(GTK_SCROLLED_WINDOW(promptScroll), TRUE);
	gtk_widget_set_size_request(promptScroll, 420, 120);
	GtkWidget * promptView = gtk_text_view_new();
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(promptView), GTK_WRAP_WORD_CHAR);
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(promptView));
	gtk_text_buffer_set_text(buffer, question.c_str(), -1);
	abi_gtk_scrolled_window_set_child(promptScroll, promptView);
	abi_gtk_box_append(GTK_BOX(box), promptScroll, TRUE, TRUE);
	abi_gtk_widget_show_all(dialog);

	const gint response = abi_gtk_window_dialog_run(dialog);
	const bool accepted = response == GTK_RESPONSE_ACCEPT;
	if (accepted)
	{
		GtkTextIter begin;
		GtkTextIter end;
		gtk_text_buffer_get_bounds(buffer, &begin, &end);
		gchar * prompt = gtk_text_buffer_get_text(buffer, &begin, &end, FALSE);
		question = prompt ? prompt : "";
		g_free(prompt);
	}
	abi_gtk_widget_destroy(dialog);
	return accepted;
}

bool review_proposal(XAP_Frame * frame, const std::string & proposal)
{
	GtkWidget * dialog = abi_gtk_window_dialog_new(
		tr_utf8("Assistant proposal", "Proposition de l'assistant"),
		gtk_parent_window(frame),
		true);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Decline", "Refuser"), GTK_RESPONSE_CANCEL);
	abi_gtk_window_dialog_add_button(dialog, tr_utf8("Accept", "Accepter"), GTK_RESPONSE_ACCEPT);
	gtk_window_set_default_size(GTK_WINDOW(dialog), 680, 860);
	GtkWidget * content = abi_gtk_window_dialog_get_content_area(dialog);
	GtkWidget * scroll = abi_gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_margin_start(scroll, 12);
	gtk_widget_set_margin_end(scroll, 12);
	gtk_widget_set_margin_top(scroll, 12);
	gtk_widget_set_margin_bottom(scroll, 12);
	gtk_widget_set_vexpand(scroll, TRUE);
	abi_gtk_box_append(GTK_BOX(content), scroll, TRUE, TRUE);
	GtkWidget * page = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(page), FALSE);
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(page), FALSE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(page), GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(page), 28);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(page), 28);
	gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(page), 4);
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(page));
	gtk_text_buffer_set_text(buffer, proposal.c_str(), -1);
	abi_gtk_scrolled_window_set_child(scroll, page);
	abi_gtk_widget_show_all(dialog);

	const gint response = abi_gtk_window_dialog_run(dialog);
	const bool accepted = response == GTK_RESPONSE_ACCEPT;
	abi_gtk_widget_destroy(dialog);
	return accepted;
}

#elif defined(TOOLKIT_WIN)

std::wstring widen(const std::string & text)
{
	if (text.empty())
		return std::wstring();
	const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
	std::wstring wide(size > 0 ? static_cast<size_t>(size) : 1, L'\0');
	if (size > 0)
		MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], size);
	if (!wide.empty() && wide.back() == L'\0')
		wide.pop_back();
	return wide;
}

std::string narrow(const std::wstring & text)
{
	if (text.empty())
		return std::string();
	const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
	std::string bytes(size > 0 ? static_cast<size_t>(size) : 1, '\0');
	if (size > 0)
		WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, &bytes[0], size, nullptr, nullptr);
	if (!bytes.empty() && bytes.back() == '\0')
		bytes.pop_back();
	return bytes;
}

std::string control_text(HWND dialog, int id)
{
	HWND control = GetDlgItem(dialog, id);
	if (!control)
		return std::string();
	const int len = GetWindowTextLengthW(control);
	if (len <= 0)
		return std::string();
	std::wstring buffer(static_cast<size_t>(len) + 1, L'\0');
	const int copied = GetWindowTextW(control, &buffer[0], len + 1);
	if (copied <= 0)
	{
		secure_wipe_w(buffer);
		return std::string();
	}
	buffer.resize(static_cast<size_t>(copied));
	std::string out = narrow(buffer);
	secure_wipe_w(buffer);
	return out;
}

std::string to_crlf(const std::string & text)
{
	std::string out;
	out.reserve(text.size() + 16);
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r'))
			out.push_back('\r');
		out.push_back(text[i]);
	}
	return out;
}

std::string from_crlf(const std::string & text)
{
	std::string out;
	out.reserve(text.size());
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\r')
		{
			if (i + 1 < text.size() && text[i + 1] == '\n')
				++i;
			out.push_back('\n');
		}
		else
		{
			out.push_back(text[i]);
		}
	}
	return out;
}

HWND parent_hwnd(XAP_Frame * frame)
{
	if (!frame || !frame->getFrameImpl())
		return nullptr;
	return static_cast<XAP_Win32FrameImpl *>(frame->getFrameImpl())->getTopLevelWindow();
}

class DialogTemplate
{
public:
	void align()
	{
		while (bytes.size() % 4)
			bytes.push_back(0);
	}
	void word(WORD value)
	{
		bytes.push_back(static_cast<unsigned char>(value & 0xFF));
		bytes.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
	}
	void dword(DWORD value)
	{
		word(static_cast<WORD>(value & 0xFFFF));
		word(static_cast<WORD>((value >> 16) & 0xFFFF));
	}
	void wide(const wchar_t * text)
	{
		for (const wchar_t * cursor = text; *cursor; ++cursor)
			word(static_cast<WORD>(*cursor));
		word(0);
	}
	void item(DWORD style, short x, short y, short width, short height, WORD id, WORD klass, const wchar_t * title)
	{
		align();
		dword(style);
		dword(0);
		word(static_cast<WORD>(x));
		word(static_cast<WORD>(y));
		word(static_cast<WORD>(width));
		word(static_cast<WORD>(height));
		word(id);
		word(0xFFFF);
		word(klass);
		wide(title);
		word(0);
	}
	std::vector<unsigned char> bytes;
};

bool handle_drag_nchittest(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (message != WM_NCHITTEST)
		return false;
	const LRESULT hit = DefWindowProcW(dialog, message, wparam, lparam);
	if (hit == HTCLIENT)
	{
		SetWindowLongPtrW(dialog, DWLP_MSGRESULT, HTCAPTION);
		return true;
	}
	return false;
}

INT_PTR CALLBACK settings_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (handle_drag_nchittest(dialog, message, wparam, lparam))
		return TRUE;
	ABI_LLM_Settings * settings = reinterpret_cast<ABI_LLM_Settings *>(GetWindowLongPtrW(dialog, DWLP_USER));
	switch (message)
	{
	case WM_INITDIALOG:
		SetWindowLongPtrW(dialog, DWLP_USER, lparam);
		settings = reinterpret_cast<ABI_LLM_Settings *>(lparam);
		SetDlgItemTextW(dialog, 101, widen(settings->provider).c_str());
		SetDlgItemTextW(dialog, 102, widen(settings->endpoint).c_str());
		SetDlgItemTextW(dialog, 103, widen(settings->model).c_str());
		{
			std::wstring wideKey = widen(settings->apiKey);
			SetDlgItemTextW(dialog, 104, wideKey.c_str());
			secure_wipe_w(wideKey);
		}
		SetDlgItemTextW(dialog, 105, widen(to_crlf(settings->prompt)).c_str());
		return TRUE;
	case WM_COMMAND:
		if (LOWORD(wparam) == IDOK && settings)
		{
			settings->provider = control_text(dialog, 101);
			settings->endpoint = control_text(dialog, 102);
			settings->model = control_text(dialog, 103);
			settings->apiKey = control_text(dialog, 104);
			settings->prompt = from_crlf(control_text(dialog, 105));
			EndDialog(dialog, IDOK);
			return TRUE;
		}
		if (LOWORD(wparam) == IDCANCEL)
		{
			EndDialog(dialog, IDCANCEL);
			return TRUE;
		}
		break;
	default:
		break;
	}
	return FALSE;
}

bool ask_settings(XAP_Frame * frame, ABI_LLM_Settings & settings)
{
	DialogTemplate dialog;
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT);
	dialog.dword(0);
	dialog.word(12);
	dialog.word(10);
	dialog.word(10);
	dialog.word(280);
	dialog.word(168);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"LLM Assistant", L"Assistant LLM"));
	dialog.word(9);
	dialog.wide(L"Segoe UI");

	const DWORD labelStyle = WS_CHILD | WS_VISIBLE;
	const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL;
	const DWORD multiEditStyle = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP
		| ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN;
	dialog.item(labelStyle, 8, 8, 60, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"Provider", L"Fournisseur"));
	dialog.item(editStyle, 72, 6, 196, 14, 101, 0x0081, L"");
	dialog.item(labelStyle, 8, 26, 60, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"Endpoint", L"Adresse"));
	dialog.item(editStyle, 72, 24, 196, 14, 102, 0x0081, L"");
	dialog.item(labelStyle, 8, 44, 60, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"Model", L"Mod\u00e8le"));
	dialog.item(editStyle, 72, 42, 196, 14, 103, 0x0081, L"");
	dialog.item(labelStyle, 8, 62, 60, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"API Key", L"Cl\u00e9 API"));
	dialog.item(editStyle | ES_PASSWORD, 72, 60, 196, 14, 104, 0x0081, L"");
	dialog.item(labelStyle, 8, 80, 60, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"Prompt", L"Consigne"));
	dialog.item(multiEditStyle, 72, 78, 196, 52, 105, 0x0081, L"");
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 112, 142, 70, 16, IDOK, 0x0080, tr_w(L"Save", L"Enregistrer"));
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP, 190, 142, 70, 16, IDCANCEL, 0x0080, tr_w(L"Cancel", L"Annuler"));

	dialog.align();
	const INT_PTR answer = DialogBoxIndirectParamW(
		GetModuleHandleW(nullptr),
		reinterpret_cast<LPCDLGTEMPLATEW>(dialog.bytes.data()),
		parent_hwnd(frame),
		settings_dialog,
		reinterpret_cast<LPARAM>(&settings));
	if (answer == -1)
		tell(frame, tr_utf8("The Windows dialog could not open.", "Le dialogue Windows n'a pas pu s'ouvrir."));
	return answer == IDOK;
}

INT_PTR CALLBACK request_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (handle_drag_nchittest(dialog, message, wparam, lparam))
		return TRUE;
	std::string * question = reinterpret_cast<std::string *>(GetWindowLongPtrW(dialog, DWLP_USER));
	switch (message)
	{
	case WM_INITDIALOG:
		SetWindowLongPtrW(dialog, DWLP_USER, lparam);
		question = reinterpret_cast<std::string *>(lparam);
		if (question)
			SetDlgItemTextW(dialog, 201, widen(to_crlf(*question)).c_str());
		return TRUE;
	case WM_COMMAND:
		if (LOWORD(wparam) == IDOK && question)
		{
			*question = from_crlf(control_text(dialog, 201));
			EndDialog(dialog, IDOK);
			return TRUE;
		}
		if (LOWORD(wparam) == IDCANCEL)
		{
			EndDialog(dialog, IDCANCEL);
			return TRUE;
		}
		break;
	default:
		break;
	}
	return FALSE;
}

bool ask_request(XAP_Frame * frame, std::string & question)
{
	DialogTemplate dialog;
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT);
	dialog.dword(0);
	dialog.word(4);
	dialog.word(10);
	dialog.word(10);
	dialog.word(280);
	dialog.word(128);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"Ask the assistant", L"Demande \u00e0 l'assistant"));
	dialog.word(9);
	dialog.wide(L"Segoe UI");

	const DWORD labelStyle = WS_CHILD | WS_VISIBLE;
	const DWORD editStyle = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP
		| ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN;
	dialog.item(labelStyle, 8, 8, 80, 12, static_cast<WORD>(-1), 0x0082, tr_w(L"Request", L"Demande"));
	dialog.item(editStyle, 8, 22, 260, 68, 201, 0x0081, L"");
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 112, 100, 70, 16, IDOK, 0x0080, tr_w(L"Send", L"Envoyer"));
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP, 190, 100, 70, 16, IDCANCEL, 0x0080, tr_w(L"Cancel", L"Annuler"));

	dialog.align();
	const INT_PTR answer = DialogBoxIndirectParamW(
		GetModuleHandleW(nullptr),
		reinterpret_cast<LPCDLGTEMPLATEW>(dialog.bytes.data()),
		parent_hwnd(frame),
		request_dialog,
		reinterpret_cast<LPARAM>(&question));
	if (answer == -1)
		tell(frame, tr_utf8("The Windows dialog could not open.", "Le dialogue Windows n'a pas pu s'ouvrir."));
	return answer == IDOK;
}

INT_PTR CALLBACK proposal_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (handle_drag_nchittest(dialog, message, wparam, lparam))
		return TRUE;
	const std::string * proposal = reinterpret_cast<const std::string *>(GetWindowLongPtrW(dialog, DWLP_USER));
	switch (message)
	{
	case WM_INITDIALOG:
		SetWindowLongPtrW(dialog, DWLP_USER, lparam);
		proposal = reinterpret_cast<const std::string *>(lparam);
		SendDlgItemMessageW(dialog, 301, EM_SETLIMITTEXT, 0, 0);
		if (proposal)
		{
			SetDlgItemTextW(dialog, 301, widen(to_crlf(*proposal)).c_str());
		}
		return TRUE;
	case WM_SIZE:
	{
		const int width = static_cast<int>(LOWORD(lparam));
		const int height = static_cast<int>(HIWORD(lparam));
		const int margin = 12;
		const int gap = 10;
		HWND edit = GetDlgItem(dialog, 301);
		HWND okBtn = GetDlgItem(dialog, IDOK);
		HWND cancelBtn = GetDlgItem(dialog, IDCANCEL);
		int btnW = 105;
		int btnH = 26;
		RECT btnRect{};
		if (okBtn && GetWindowRect(okBtn, &btnRect))
		{
			btnW = btnRect.right - btnRect.left;
			btnH = btnRect.bottom - btnRect.top;
		}
		const int editW = (width > margin * 2) ? (width - margin * 2) : 1;
		const int editH = (height > margin * 3 + btnH) ? (height - margin * 3 - btnH) : 1;
		const int btnY = margin * 2 + editH;
		const int cancelX = (width > margin + btnW) ? (width - margin - btnW) : margin;
		const int okX = (cancelX > gap + btnW) ? (cancelX - gap - btnW) : margin;
		if (edit)
			MoveWindow(edit, margin, margin, editW, editH, TRUE);
		if (okBtn)
			MoveWindow(okBtn, okX, btnY, btnW, btnH, TRUE);
		if (cancelBtn)
			MoveWindow(cancelBtn, cancelX, btnY, btnW, btnH, TRUE);
		return TRUE;
	}
	case WM_COMMAND:
		if (LOWORD(wparam) == IDOK)
		{
			EndDialog(dialog, IDOK);
			return TRUE;
		}
		if (LOWORD(wparam) == IDCANCEL)
		{
			EndDialog(dialog, IDCANCEL);
			return TRUE;
		}
		break;
	default:
		break;
	}
	return FALSE;
}

bool review_proposal(XAP_Frame * frame, const std::string & proposal)
{
	DialogTemplate dialog;
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | DS_MODALFRAME | DS_CENTER | DS_SETFONT);
	dialog.dword(0);
	dialog.word(3);
	dialog.word(20);
	dialog.word(16);
	dialog.word(320);
	dialog.word(420);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"Assistant proposal", L"Proposition de l'assistant"));
	dialog.word(9);
	dialog.wide(L"Segoe UI");

	const DWORD pageStyle = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | WS_TABSTOP
		| ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_WANTRETURN;
	dialog.item(pageStyle, 8, 8, 304, 380, 301, 0x0081, L"");
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 168, 396, 70, 16, IDOK, 0x0080, tr_w(L"Accept", L"Accepter"));
	dialog.item(WS_CHILD | WS_VISIBLE | WS_TABSTOP, 244, 396, 70, 16, IDCANCEL, 0x0080, tr_w(L"Decline", L"Refuser"));

	dialog.align();
	const INT_PTR answer = DialogBoxIndirectParamW(
		GetModuleHandleW(nullptr),
		reinterpret_cast<LPCDLGTEMPLATEW>(dialog.bytes.data()),
		parent_hwnd(frame),
		proposal_dialog,
		reinterpret_cast<LPARAM>(&proposal));
	if (answer == -1)
		tell(frame, tr_utf8("The Windows dialog could not open.", "Le dialogue Windows n'a pas pu s'ouvrir."));
	return answer == IDOK;
}

#elif defined(TOOLKIT_COCOA)

bool ask_settings(XAP_Frame * frame, ABI_LLM_Settings & settings)
{
	return abi_llm_cocoa_ask_settings(frame, settings);
}

bool ask_request(XAP_Frame * frame, std::string & question)
{
	return abi_llm_cocoa_ask_request(frame, question);
}

bool review_proposal(XAP_Frame * frame, const std::string & proposal)
{
	return abi_llm_cocoa_review_proposal(frame, proposal);
}

#else

bool ask_settings(XAP_Frame * frame, ABI_LLM_Settings &)
{
	tell(frame, tr_utf8("The assistant dialog is only available on GTK and Windows.",
						"Le dialogue de l'assistant existe pour GTK et Windows."));
	return false;
}

bool ask_request(XAP_Frame * frame, std::string &)
{
	tell(frame, tr_utf8("The assistant dialog is only available on GTK and Windows.",
						"Le dialogue de l'assistant existe pour GTK et Windows."));
	return false;
}

bool review_proposal(XAP_Frame * frame, const std::string &)
{
	tell(frame, tr_utf8("The assistant dialog is only available on GTK and Windows.",
						"Le dialogue de l'assistant existe pour GTK et Windows."));
	return false;
}

#endif

bool llm_configure(AV_View *, EV_EditMethodCallData *)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	if (!frame)
		return false;
	ABI_LLM_Settings settings = load_settings();
	ABI_LLM_Settings previous = settings;
	bool accepted = false;
	{
		ModalGuard modalGuard;
		accepted = ask_settings(frame, settings);
	}
	if (!accepted)
	{
		secure_wipe(settings.apiKey);
		secure_wipe(previous.apiKey);
		return true;
	}
	if (settings.provider != previous.provider)
	{
		ABI_LLM_Settings savedProfile = load_settings(settings.provider);
		if (settings.endpoint == previous.endpoint)
			settings.endpoint = savedProfile.endpoint;
		if (settings.model == previous.model)
			settings.model = savedProfile.model;
		if (settings.apiKey == previous.apiKey && !savedProfile.apiKey.empty())
			settings.apiKey = savedProfile.apiKey;
		if (settings.prompt == previous.prompt && !savedProfile.prompt.empty())
			settings.prompt = savedProfile.prompt;
		secure_wipe(savedProfile.apiKey);
	}
	abi_llm_apply_defaults(settings);
	const bool storedSecurely = save_settings(settings);
	secure_wipe(settings.apiKey);
	secure_wipe(previous.apiKey);
	if (!storedSecurely)
	{
		tell(frame, tr_utf8(
			"Warning: the system keyring was unavailable; the API key was saved in the user profile.",
			"Avertissement : le trousseau syst\xc3\xa8me est indisponible ; la cl\xc3\xa9 API a \xc3\xa9t\xc3\xa9 enregistr\xc3\xa9""e dans le profil utilisateur."));
	}
	return true;
}

bool start_request(FV_View * document, XAP_Frame * frame, const ABI_LLM_Settings & settings, const std::string & payload)
{
	if (g_busy.load())
	{
		tell(frame, tr_utf8("A request is already in progress.", "Une requ\xc3\xaate est d\xc3\xa9j\xc3\xa0 en cours."));
		return true;
	}
	if (g_worker.joinable())
		g_worker.join();

	std::unique_ptr<PendingInsert> pending(new PendingInsert());
	pending->view = document;
	pending->doc = document->getDocument();
	pending->userTurn = payload;
	pending->cancelled = false;
	const std::vector<ABI_LLM_Turn> history = snapshot_history(pending->doc);
	if (!g_timer)
		g_timer = UT_Timer::static_constructor(on_timer, nullptr);
	if (!g_timer || g_timer->set(200) != 0)
	{
		tell(frame, tr_utf8("The UI timer could not start.", "Le minuteur de l'interface n'a pas pu d\xc3\xa9marrer."));
		return true;
	}
	abi_llm_stop_requested.store(false);
	g_busy.store(true);
	if (history.empty())
	{
		frame->setStatusMessage(tr_utf8("LLM Assistant: sending...", "Assistant LLM : envoi..."));
	}
	else
	{
		char statusBuf[128];
		std::snprintf(statusBuf, sizeof(statusBuf),
			tr_utf8("LLM Assistant (history: %zu exchanges): sending...",
					"Assistant LLM (historique : %zu \xc3\xa9""changes) : envoi..."),
			history.size() / 2);
		frame->setStatusMessage(statusBuf);
	}
	try
	{
		PendingInsert * rawPending = pending.release();
		g_worker = std::thread(request_thread, settings, history, payload, rawPending);
	}
	catch (const std::system_error &)
	{
		g_busy.store(false);
		if (g_timer)
			g_timer->stop();
		frame->setStatusMessage("");
		tell(frame, tr_utf8("The request thread could not start.", "Le thread de la requ\xc3\xaate n'a pas pu d\xc3\xa9marrer."));
	}
	return true;
}

bool llm_ask(AV_View * view, EV_EditMethodCallData *)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	FV_View * document = static_cast<FV_View *>(view ? view : (frame ? frame->getCurrentView() : nullptr));
	if (!document || !frame)
		return false;
	if (g_busy.load())
	{
		XAP_Dialog_MessageBox::tAnswer ans = XAP_Dialog_MessageBox::a_NO;
		{
			ModalGuard modalGuard;
			ans = frame->showMessageBox(
				tr_utf8("A request is already in progress. Cancel it?",
						"Une requ\xc3\xaate est d\xc3\xa9j\xc3\xa0 en cours. Voulez-vous l'annuler ?"),
				XAP_Dialog_MessageBox::b_YN,
				XAP_Dialog_MessageBox::a_NO);
		}
		if (ans == XAP_Dialog_MessageBox::a_YES)
		{
			abi_llm_stop_requested.store(true);
			frame->setStatusMessage(tr_utf8("LLM Assistant: cancelling...", "Assistant LLM : annulation..."));
		}
		return true;
	}
	PD_Document * expectedDoc = document->getDocument();
	std::string question;
	bool accepted = false;
	{
		ModalGuard modalGuard;
		accepted = ask_request(frame, question);
	}
	if (!accepted)
		return true;
	document = live_view(document, expectedDoc);
	if (!document)
		return false;
	frame = static_cast<XAP_Frame *>(document->getParentData());
	if (!frame)
		return false;
	if (question.empty())
	{
		tell(frame, tr_utf8("Enter a request to send.", "\xc3\x89""crivez la demande \xc3\xa0 envoyer."));
		return true;
	}
	ABI_LLM_Settings settings = load_settings();
	bool fromSelection = false;
	bool truncated = false;
	const std::string contextText = extract_context_text(document, fromSelection, truncated);
	std::string payload = tr_utf8("Request:\n", "Demande:\n");
	payload += question;
	if (!contextText.empty())
	{
		payload += fromSelection
			? tr_utf8("\n\nSelected text:\n", "\n\nTexte s\xc3\xa9lectionn\xc3\xa9:\n")
			: tr_utf8("\n\nDocument:\n", "\n\nDocument:\n");
		payload += contextText;
		if (truncated)
			payload += tr_utf8("\n[... truncated to 64 KB ...]", "\n[... tronqu\xc3\xa9 \xc3\xa0 64 Ko ...]");
	}
	const bool ok = start_request(document, frame, settings, payload);
	secure_wipe(settings.apiKey);
	return ok;
}

bool llm_quick_action(AV_View * view, const char * enPrompt, const char * frPrompt)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	FV_View * document = static_cast<FV_View *>(view ? view : (frame ? frame->getCurrentView() : nullptr));
	if (!document || !frame)
		return false;
	if (g_busy.load())
	{
		tell(frame, tr_utf8("A request is already in progress.", "Une requ\xc3\xaate est d\xc3\xa9j\xc3\xa0 en cours."));
		return true;
	}
	bool fromSelection = false;
	bool truncated = false;
	const std::string contextText = extract_context_text(document, fromSelection, truncated);
	if (contextText.empty())
	{
		tell(frame, tr_utf8("Select text or write content in the document first.",
							"S\xc3\xa9lectionnez du texte ou saisissez du contenu dans le document."));
		return true;
	}
	ABI_LLM_Settings settings = load_settings();
	std::string payload = tr_utf8("Request:\n", "Demande:\n");
	payload += tr_utf8(enPrompt, frPrompt);
	payload += fromSelection
		? tr_utf8("\n\nSelected text:\n", "\n\nTexte s\xc3\xa9lectionn\xc3\xa9:\n")
		: tr_utf8("\n\nDocument:\n", "\n\nDocument:\n");
	payload += contextText;
	if (truncated)
		payload += tr_utf8("\n[... truncated to 64 KB ...]", "\n[... tronqu\xc3\xa9 \xc3\xa0 64 Ko ...]");
	const bool ok = start_request(document, frame, settings, payload);
	secure_wipe(settings.apiKey);
	return ok;
}

bool llm_quick_proofread(AV_View * view, EV_EditMethodCallData *)
{
	return llm_quick_action(
		view,
		"Proofread and fix spelling, grammar, and style while keeping the original meaning.",
		"Corrige l'orthographe, la grammaire et am\xc3\xa9liore le style tout en conservant le sens d'origine.");
}

bool llm_quick_summarize(AV_View * view, EV_EditMethodCallData *)
{
	return llm_quick_action(
		view,
		"Write a concise, clear summary of the following text.",
		"R\xc3\xa9""dige un r\xc3\xa9sum\xc3\xa9 clair et concis du texte suivant.");
}

bool llm_quick_translate(AV_View * view, EV_EditMethodCallData *)
{
	return llm_quick_action(
		view,
		"Translate the following text into French if it is in English, or into English if it is in French.",
		"Traduis le texte suivant en anglais s'il est en fran\xc3\xa7""ais, ou en fran\xc3\xa7""ais s'il est en anglais.");
}

bool llm_quick_rephrase(AV_View * view, EV_EditMethodCallData *)
{
	return llm_quick_action(
		view,
		"Rephrase the following text to make it clearer, more natural, and better structured.",
		"Reformule le texte suivant pour le rendre plus clair, plus fluide et mieux structur\xc3\xa9.");
}

bool llm_detect_local_models(AV_View *, EV_EditMethodCallData *)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	if (!frame)
		return false;
	frame->setStatusMessage(tr_utf8(
		"LLM Assistant: scanning local Ollama / llama.cpp servers...",
		"Assistant LLM : recherche des mod\xc3\xa8les locaux Ollama / llama.cpp..."));
	const std::vector<ABI_LLM_LocalModel> models = abi_llm_detect_local_models(600);
	frame->setStatusMessage("");
	if (models.empty())
	{
		tell(frame, tr_utf8(
			"No local model detected on Ollama (127.0.0.1:11434) or llama.cpp (127.0.0.1:8080).",
			"Aucun mod\xc3\xa8le local d\xc3\xa9tect\xc3\xa9 sur Ollama (127.0.0.1:11434) ni llama.cpp (127.0.0.1:8080)."));
		return true;
	}
	std::string summary = tr_utf8("Detected local models:\n", "Mod\xc3\xa8les locaux d\xc3\xa9tect\xc3\xa9s :\n");
	for (std::size_t i = 0; i < models.size() && i < 8; ++i)
	{
		summary += " - [" + models[i].provider + "] " + models[i].model + "\n";
	}
	summary += tr_utf8("\nUse ", "\nUtiliser ");
	summary += models[0].provider + " / " + models[0].model;
	summary += tr_utf8(" as active model?", " comme mod\xc3\xa8le actif ?");

	XAP_Dialog_MessageBox::tAnswer ans = XAP_Dialog_MessageBox::a_NO;
	{
		ModalGuard modalGuard;
		ans = frame->showMessageBox(summary.c_str(), XAP_Dialog_MessageBox::b_YN, XAP_Dialog_MessageBox::a_YES);
	}
	if (ans == XAP_Dialog_MessageBox::a_YES)
	{
		ABI_LLM_Settings settings = load_settings(models[0].provider);
		settings.provider = models[0].provider;
		settings.endpoint = models[0].endpoint;
		settings.model = models[0].model;
		settings.apiKey.clear();
		abi_llm_apply_defaults(settings);
		save_settings(settings);
		frame->setStatusMessage(
			(std::string(tr_utf8("LLM Assistant: active local model = ", "Assistant LLM : mod\xc3\xa8le local actif = "))
			 + settings.provider + " / " + settings.model).c_str());
	}
	return true;
}

bool llm_reset_history(AV_View * view, EV_EditMethodCallData *)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	FV_View * document = static_cast<FV_View *>(view ? view : (frame ? frame->getCurrentView() : nullptr));
	if (!document || !frame)
		return false;
	const std::size_t cleared = clear_document_history(document->getDocument());
	char msg[160];
	if (cleared == 0)
	{
		std::snprintf(msg, sizeof(msg), "%s",
			tr_utf8("LLM Assistant: document conversation history is already empty.",
					"Assistant LLM : l'historique conversationnel du document est d\xc3\xa9j\xc3\xa0 vide."));
	}
	else
	{
		std::snprintf(msg, sizeof(msg),
			tr_utf8("LLM Assistant: document conversation history cleared (%zu exchanges).",
					"Assistant LLM : historique du document r\xc3\xa9initialis\xc3\xa9 (%zu \xc3\xa9""changes)."),
			cleared / 2);
	}
	frame->setStatusMessage(msg);
	return true;
}

void remove_method(const char * name)
{
	EV_EditMethodContainer * methods = XAP_App::getApp()->getEditMethodContainer();
	// The same action can be registered twice (builtin copy and loaded .so).
	// Drop every match while both copies are still mapped.
	while (EV_EditMethod * method = ev_EditMethod_lookup(name))
	{
		methods->removeEditMethod(method);
		DELETEP(method);
	}
}

void add_to_menus()
{
	XAP_App * app = XAP_App::getApp();
	EV_EditMethodContainer * methods = app->getEditMethodContainer();
	methods->addEditMethod(new EV_EditMethod(CONFIG_METHOD, llm_configure, 0, ""));
	methods->addEditMethod(new EV_EditMethod(ASK_METHOD, llm_ask, 0, ""));
	methods->addEditMethod(new EV_EditMethod(PROOFREAD_METHOD, llm_quick_proofread, 0, ""));
	methods->addEditMethod(new EV_EditMethod(SUMMARIZE_METHOD, llm_quick_summarize, 0, ""));
	methods->addEditMethod(new EV_EditMethod(TRANSLATE_METHOD, llm_quick_translate, 0, ""));
	methods->addEditMethod(new EV_EditMethod(REPHRASE_METHOD, llm_quick_rephrase, 0, ""));
	methods->addEditMethod(new EV_EditMethod(DETECT_LOCAL_METHOD, llm_detect_local_models, 0, ""));
	methods->addEditMethod(new EV_EditMethod(RESET_HISTORY_METHOD, llm_reset_history, 0, ""));

	XAP_Menu_Factory * factory = app->getMenuFactory();
	g_registered_submenu_label = tr_utf8(MENU_SUBMENU_EN, MENU_SUBMENU_FR);
	g_registered_menu_label = tr_utf8(MENU_LABEL_EN, MENU_LABEL_FR);
	g_registered_ask_menu_label = tr_utf8(MENU_ASK_LABEL_EN, MENU_ASK_LABEL_FR);
	g_registered_proofread_label = tr_utf8("&Proofread Selection\tCtrl+Alt+P", "&Corriger l'orthographe et le style\tCtrl+Alt+P");
	g_registered_summarize_label = tr_utf8("&Summarize Selection\tCtrl+Alt+S", "&R\xc3\xa9sumer\tCtrl+Alt+S");
	g_registered_translate_label = tr_utf8("&Translate (FR <-> EN)\tCtrl+Alt+T", "&Traduire (FR <-> EN)\tCtrl+Alt+T");
	g_registered_rephrase_label = tr_utf8("&Rephrase Selection\tCtrl+Alt+R", "Re&formuler\tCtrl+Alt+R");
	g_registered_detect_label = tr_utf8("Detect Local &Models (Ollama / llama.cpp)", "D\xc3\xa9tecter les &mod\xc3\xa8les locaux (Ollama / llama.cpp)");
	g_registered_reset_history_label = tr_utf8("Reset Document &History\tCtrl+Alt+K", "R\xc3\xa9initialiser l'&historique du document\tCtrl+Alt+K");

	XAP_Menu_Id submenuId = factory->addNewMenuAfter("Main", nullptr, "&Word Count", EV_MLF_BeginSubMenu);
	factory->addNewLabel(nullptr, submenuId, g_registered_submenu_label, tr_utf8(MENU_SUBMENU_TOOLTIP_EN, MENU_SUBMENU_TOOLTIP_FR));
	EV_Menu_Action * submenuAction = new EV_Menu_Action(
		submenuId, 1, 0, 0, 0, nullptr, nullptr, nullptr);
	submenuAction->setIconName("Menu_AbiWord_Help");
	app->getMenuActionSet()->addAction(submenuAction);

	auto addSubItem = [&](XAP_Menu_Id afterId, const char * label, const char * tip, const char * method) -> XAP_Menu_Id {
		XAP_Menu_Id qid = factory->addNewMenuAfter("Main", nullptr, afterId, EV_MLF_Normal);
		factory->addNewLabel(nullptr, qid, label, tip);
		EV_Menu_Action * act = new EV_Menu_Action(qid, 0, 1, 0, 0, method, nullptr, nullptr);
		act->setIconName("Menu_AbiWord_Help");
		app->getMenuActionSet()->addAction(act);
		return qid;
	};

	XAP_Menu_Id lastId = submenuId;
	lastId = addSubItem(lastId, g_registered_menu_label, tr_utf8(MENU_TOOLTIP_EN, MENU_TOOLTIP_FR), CONFIG_METHOD);
	lastId = addSubItem(lastId, g_registered_ask_menu_label, tr_utf8(MENU_ASK_TOOLTIP_EN, MENU_ASK_TOOLTIP_FR), ASK_METHOD);
	lastId = addSubItem(lastId, g_registered_proofread_label,
						tr_utf8("Proofread spelling and style", "Corriger l'orthographe et le style"), PROOFREAD_METHOD);
	lastId = addSubItem(lastId, g_registered_summarize_label,
						tr_utf8("Summarize selection or document", "R\xc3\xa9sumer la s\xc3\xa9lection ou le document"), SUMMARIZE_METHOD);
	lastId = addSubItem(lastId, g_registered_translate_label,
						tr_utf8("Translate between French and English", "Traduire entre fran\xc3\xa7""ais et anglais"), TRANSLATE_METHOD);
	lastId = addSubItem(lastId, g_registered_rephrase_label,
						tr_utf8("Rephrase clearly", "Reformuler plus clairement"), REPHRASE_METHOD);
	lastId = addSubItem(lastId, g_registered_detect_label,
						tr_utf8("Detect local Ollama and llama.cpp models", "D\xc3\xa9tecter les mod\xc3\xa8les locaux Ollama et llama.cpp"), DETECT_LOCAL_METHOD);
	lastId = addSubItem(lastId, g_registered_reset_history_label,
						tr_utf8("Clear multi-turn conversation history for this document", "Effacer l'historique conversationnel de ce document"), RESET_HISTORY_METHOD);

	XAP_Menu_Id endSubmenuId = factory->addNewMenuAfter("Main", nullptr, lastId, EV_MLF_EndSubMenu);
	factory->addNewLabel(nullptr, endSubmenuId, MENU_END_SUBMENU_LABEL, nullptr);
	app->getMenuActionSet()->addAction(new EV_Menu_Action(endSubmenuId, 0, 0, 0, 0, nullptr, nullptr, nullptr));

	app->getToolbarFactory()->addIconAfter(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM, AP_TOOLBAR_ID_ZOOM);
	app->getToolbarFactory()->addSpacerAfter(STANDARD_TOOLBAR, AP_TOOLBAR_ID_ZOOM);

	const int frames = app->getFrameCount();
	for (int i = 0; i < frames; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
#ifndef TOOLKIT_COCOA
		frame->rebuildMenus();
#endif
		frame->rebuildAllToolbars();
	}
#ifdef TOOLKIT_COCOA
	app->rebuildMenus();
#endif
}

void remove_from_menus()
{
	remove_method(CONFIG_METHOD);
	remove_method(ASK_METHOD);
	remove_method(PROOFREAD_METHOD);
	remove_method(SUMMARIZE_METHOD);
	remove_method(TRANSLATE_METHOD);
	remove_method(REPHRASE_METHOD);
	remove_method(DETECT_LOCAL_METHOD);
	remove_method(RESET_HISTORY_METHOD);
	XAP_App * app = XAP_App::getApp();
#ifdef TOOLKIT_COCOA
	abi_llm_cocoa_remove_menus();
#endif
	XAP_Menu_Factory * factory = app->getMenuFactory();
	if (g_registered_submenu_label)
		factory->removeMenuItem("Main", nullptr, g_registered_submenu_label);
	g_registered_submenu_label = nullptr;
	if (g_registered_reset_history_label)
		factory->removeMenuItem("Main", nullptr, g_registered_reset_history_label);
	g_registered_reset_history_label = nullptr;
	if (g_registered_detect_label)
		factory->removeMenuItem("Main", nullptr, g_registered_detect_label);
	g_registered_detect_label = nullptr;
	if (g_registered_rephrase_label)
		factory->removeMenuItem("Main", nullptr, g_registered_rephrase_label);
	g_registered_rephrase_label = nullptr;
	if (g_registered_translate_label)
		factory->removeMenuItem("Main", nullptr, g_registered_translate_label);
	g_registered_translate_label = nullptr;
	if (g_registered_summarize_label)
		factory->removeMenuItem("Main", nullptr, g_registered_summarize_label);
	g_registered_summarize_label = nullptr;
	if (g_registered_proofread_label)
		factory->removeMenuItem("Main", nullptr, g_registered_proofread_label);
	g_registered_proofread_label = nullptr;
	if (g_registered_ask_menu_label)
		factory->removeMenuItem("Main", nullptr, g_registered_ask_menu_label);
	g_registered_ask_menu_label = nullptr;
	factory->removeMenuItem("Main", nullptr, g_registered_menu_label ? g_registered_menu_label : MENU_LABEL_FR);
	g_registered_menu_label = nullptr;
	factory->removeMenuItem("Main", nullptr, MENU_END_SUBMENU_LABEL);
	app->getToolbarFactory()->removeSpacerBefore(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM);
	app->getToolbarFactory()->removeIcon(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM);
	const int frames = app->getFrameCount();
	for (int i = 0; i < frames; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
#ifndef TOOLKIT_COCOA
		frame->rebuildMenus();
#endif
		frame->rebuildAllToolbars();
	}
#ifdef TOOLKIT_COCOA
	app->rebuildMenus();
#endif
}

} // namespace

ABI_BUILTIN_FAR_CALL
int abi_plugin_register(XAP_ModuleInfo * info)
{
	g_plugin_active.store(true, std::memory_order_release);
	info->name = "LLM plugin";
	info->desc = "Assistant de redaction branche sur Ollama, OpenAI, Anthropic ou Gemini.";
	info->version = ABI_VERSION_STRING;
	info->author = "AbiWord";
	info->usage = "Outils > Assistant LLM pour la configuration, bouton de la barre standard pour envoyer une demande.";
	add_to_menus();
	return 1;
}

ABI_BUILTIN_FAR_CALL
int abi_plugin_unregister(XAP_ModuleInfo * info)
{
	if (g_modal_depth.load() > 0)
		return 0;
	g_plugin_active.store(false, std::memory_order_release);
	info->name = nullptr;
	info->desc = nullptr;
	info->version = nullptr;
	info->author = nullptr;
	info->usage = nullptr;
	abi_llm_stop_requested.store(true);
	if (g_timer)
	{
		g_timer->stop();
		DELETEP(g_timer);
	}
	if (g_worker.joinable())
		g_worker.join();
	PendingInsert * leftover = g_ready.exchange(nullptr);
	delete leftover;
	{
		std::lock_guard<std::mutex> lock(g_history_mutex);
		g_doc_history.clear();
	}
	g_busy.store(false);
	remove_from_menus();
	return 1;
}

ABI_BUILTIN_FAR_CALL
int abi_plugin_supports_version(UT_uint32, UT_uint32, UT_uint32)
{
	return 1;
}
