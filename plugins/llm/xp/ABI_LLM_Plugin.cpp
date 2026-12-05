#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <atomic>
#include <cstring>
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

#ifdef TOOLKIT_GTK_ALL
#include <gtk/gtk.h>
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

const char * MENU_LABEL_FR = "Assistant &LLM";
const char * MENU_LABEL_EN = "&LLM Assistant";
const char * MENU_TOOLTIP_FR = "Configurer le fournisseur, le mod\xc3\xa8le et la cl\xc3\xa9";
const char * MENU_TOOLTIP_EN = "Configure the provider, model, and API key";
const char * g_registered_menu_label = nullptr;
const char * CONFIG_METHOD = "llmConfigureAction";
const char * ASK_METHOD = "llmAskAction";
const char * STANDARD_TOOLBAR = "FileEditOps";
const char * SCHEME_NAME = "AbiLLM";
const char * KEY_PROVIDER = "provider";
const char * KEY_ENDPOINT = "endpoint";
const char * KEY_MODEL = "model";
const char * KEY_API = "api-key";
const char * KEY_PROMPT = "prompt";

struct PendingInsert
{
	FV_View * view;
	PT_DocPosition start;
	PT_DocPosition end;
	bool replace;
	std::string text;
	std::string error;
};

std::atomic<bool> g_busy(false);
std::atomic<int> g_modal_depth(0);
std::atomic<PendingInsert *> g_ready(nullptr);
std::thread g_worker;
UT_Timer * g_timer = nullptr;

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

std::string protect_api_key(const std::string & plain)
{
	if (plain.empty())
		return std::string();

	typedef BOOL (WINAPI * CryptProtectDataFn)(
		DATA_BLOB *, LPCWSTR, DATA_BLOB *, PVOID,
		CRYPTPROTECT_PROMPTSTRUCT *, DWORD, DATA_BLOB *);

	HMODULE crypt32 = LoadLibraryW(L"crypt32.dll");
	if (!crypt32)
		return plain;
	CryptProtectDataFn fn = reinterpret_cast<CryptProtectDataFn>(
		reinterpret_cast<void *>(GetProcAddress(crypt32, "CryptProtectData")));
	if (!fn)
	{
		FreeLibrary(crypt32);
		return plain;
	}

	DATA_BLOB inBlob;
	inBlob.cbData = static_cast<DWORD>(plain.size());
	inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plain.data()));
	DATA_BLOB outBlob;
	outBlob.cbData = 0;
	outBlob.pbData = nullptr;

	std::string encoded = plain;
	if (fn(&inBlob, L"AbiWord-LLM-API-Key", nullptr, nullptr, nullptr,
		   CRYPTPROTECT_UI_FORBIDDEN, &outBlob) && outBlob.pbData)
	{
		encoded = std::string(DPAPI_PREFIX) + hex_encode(outBlob.pbData, outBlob.cbData);
		LocalFree(outBlob.pbData);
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

	HMODULE crypt32 = LoadLibraryW(L"crypt32.dll");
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

bool store_secret_api_key(const std::string & plain)
{
	GError * err = nullptr;
	if (plain.empty())
	{
		secret_password_clear_sync(
			llm_secret_schema(), nullptr, &err,
			"key", KEY_API,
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
		"key", KEY_API,
		nullptr);
	if (err)
	{
		g_error_free(err);
		return false;
	}
	return ok != FALSE;
}

bool lookup_secret_api_key(std::string & out)
{
	GError * err = nullptr;
	gchar * pw = secret_password_lookup_sync(
		llm_secret_schema(), nullptr, &err,
		"key", KEY_API,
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

ABI_LLM_Settings load_settings()
{
	XAP_PrefsScheme * prefs = scheme();
	ABI_LLM_Settings settings;
	settings.provider = pref_or_empty(prefs, KEY_PROVIDER);
	settings.endpoint = pref_or_empty(prefs, KEY_ENDPOINT);
	settings.model = pref_or_empty(prefs, KEY_MODEL);
	const std::string storedKey = pref_or_empty(prefs, KEY_API);
#ifdef TOOLKIT_WIN
	bool migratePlaintext = false;
	settings.apiKey = unprotect_api_key(storedKey, migratePlaintext);
	if (migratePlaintext && prefs && !settings.apiKey.empty())
	{
		const std::string protectedKey = protect_api_key(settings.apiKey);
		if (protectedKey != storedKey)
		{
			prefs->setValue(KEY_API, protectedKey);
			if (XAP_Prefs * root = XAP_App::getApp()->getPrefs())
				root->savePrefsFile();
		}
	}
#elif defined(HAVE_LIBSECRET)
	if (storedKey == LIBSECRET_MARKER || storedKey.empty())
	{
		lookup_secret_api_key(settings.apiKey);
	}
	else
	{
		// Transparently migrate legacy plaintext API key into the system keyring.
		settings.apiKey = storedKey;
		if (prefs && store_secret_api_key(settings.apiKey))
		{
			prefs->setValue(KEY_API, LIBSECRET_MARKER);
			if (XAP_Prefs * root = XAP_App::getApp()->getPrefs())
				root->savePrefsFile();
		}
	}
#else
	settings.apiKey = storedKey;
#endif
	settings.prompt = pref_or_empty(prefs, KEY_PROMPT);
	abi_llm_apply_defaults(settings);
	return settings;
}

void save_settings(const ABI_LLM_Settings & settings)
{
	XAP_PrefsScheme * prefs = scheme();
	XAP_Prefs * root = XAP_App::getApp()->getPrefs();
	if (!prefs || !root)
		return;
	prefs->setValue(KEY_PROVIDER, settings.provider);
	prefs->setValue(KEY_ENDPOINT, settings.endpoint);
	prefs->setValue(KEY_MODEL, settings.model);
#ifdef TOOLKIT_WIN
	prefs->setValue(KEY_API, protect_api_key(settings.apiKey));
#elif defined(HAVE_LIBSECRET)
	if (settings.apiKey.empty())
	{
		store_secret_api_key(std::string());
		prefs->setValue(KEY_API, std::string());
	}
	else if (store_secret_api_key(settings.apiKey))
	{
		prefs->setValue(KEY_API, LIBSECRET_MARKER);
	}
	else
	{
		prefs->setValue(KEY_API, settings.apiKey);
	}
#else
	prefs->setValue(KEY_API, settings.apiKey);
#endif
	prefs->setValue(KEY_PROMPT, settings.prompt);
	root->savePrefsFile();
}

std::string document_text(FV_View * view)
{
	PD_Document * doc = view ? view->getDocument() : nullptr;
	pt_PieceTable * table = doc ? doc->getPieceTable() : nullptr;
	if (!table)
		return std::string();
	std::string text;
	bool started = false;
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Strux)
		{
			const PTStruxType kind = static_cast<const pf_Frag_Strux *>(frag)->getStruxType();
			const bool boundary = kind == PTX_Block || kind == PTX_Section
				|| kind == PTX_SectionHdrFtr || kind == PTX_SectionFootnote
				|| kind == PTX_SectionEndnote || kind == PTX_SectionAnnotation;
			if (started && boundary)
				text.push_back('\n');
		}
		else if (frag->getType() == pf_Frag::PFT_Text)
		{
			text += static_cast<const pf_Frag_Text *>(frag)->toString();
			started = true;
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
	for (pf_Frag * frag = table->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() == pf_Frag::PFT_Text && frag->getLength() > 0)
			return true;
	}
	return false;
}

void tell(XAP_Frame * frame, const std::string & message)
{
	if (!frame)
		return;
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

FV_View * live_view(FV_View * candidate)
{
	XAP_App * app = XAP_App::getApp();
	if (!app || !candidate)
		return nullptr;
	const int count = app->getFrameCount();
	for (int i = 0; i < count; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
		if (frame && frame->getCurrentView() == candidate)
			return candidate;
	}
	return nullptr;
}

void apply_pending(PendingInsert * pending)
{
	FV_View * view = live_view(pending->view);
	XAP_Frame * frame = view
		? static_cast<XAP_Frame *>(view->getParentData())
		: (XAP_App::getApp() ? XAP_App::getApp()->getLastFocussedFrame() : nullptr);
	if (frame)
		frame->setStatusMessage("");
	if (view && pending->error.empty())
	{
		bool accepted = false;
		{
			ModalGuard modalGuard;
			accepted = review_proposal(frame, pending->text);
		}
		view = live_view(pending->view);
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

void on_timer(UT_Worker *)
{
	PendingInsert * pending = g_ready.exchange(nullptr);
	if (!pending)
		return;
	if (g_timer)
		g_timer->stop();
	apply_pending(pending);
}

void request_thread(ABI_LLM_Settings settings, std::string documentText, PendingInsert * pending)
{
	ABI_LLM_Result result = abi_llm_complete(settings, documentText);
	if (abi_llm_stop_requested.load())
	{
		delete pending;
		g_busy.store(false);
		return;
	}
	if (result.ok)
		pending->text = result.text;
	else
		pending->error = result.error;
	g_ready.store(pending);
}

#ifdef TOOLKIT_GTK_ALL

std::string gtk_entry_text(GtkWidget * entry)
{
	const char * text = gtk_entry_get_text(GTK_ENTRY(entry));
	return text ? std::string(text) : std::string();
}

bool ask_settings(XAP_Frame * /*frame*/, ABI_LLM_Settings & settings)
{
	GtkWidget * dialog = gtk_dialog_new_with_buttons(
		tr_utf8("LLM Assistant", "Assistant LLM"),
		nullptr,
		static_cast<GtkDialogFlags>(GTK_DIALOG_MODAL),
		tr_utf8("Cancel", "Annuler"), GTK_RESPONSE_CANCEL,
		tr_utf8("Save", "Enregistrer"), GTK_RESPONSE_ACCEPT,
		nullptr);
	GtkWidget * content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	GtkWidget * grid = gtk_grid_new();
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
	gtk_widget_set_margin_start(grid, 8);
	gtk_widget_set_margin_end(grid, 8);
	gtk_widget_set_margin_top(grid, 8);
	gtk_widget_set_margin_bottom(grid, 8);
	gtk_container_add(GTK_CONTAINER(content), grid);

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
		gtk_entry_set_text(GTK_ENTRY(entries[i]), values[i].c_str());
		if (i == 3)
			gtk_entry_set_visibility(GTK_ENTRY(entries[i]), FALSE);
		gtk_widget_set_hexpand(entries[i], TRUE);
		gtk_grid_attach(GTK_GRID(grid), entries[i], 1, i, 1, 1);
	}
	gtk_grid_attach(GTK_GRID(grid), gtk_label_new(labels[4]), 0, 4, 2, 1);
	GtkWidget * promptView = gtk_text_view_new();
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(promptView));
	gtk_text_buffer_set_text(buffer, settings.prompt.c_str(), -1);
	gtk_widget_set_size_request(promptView, 420, 80);
	gtk_grid_attach(GTK_GRID(grid), promptView, 0, 5, 2, 1);
	gtk_widget_show_all(dialog);

	const gint response = gtk_dialog_run(GTK_DIALOG(dialog));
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
	gtk_widget_destroy(dialog);
	return accepted;
}

bool ask_request(XAP_Frame * /*frame*/, std::string & question)
{
	GtkWidget * dialog = gtk_dialog_new_with_buttons(
		tr_utf8("Ask the assistant", "Demande \xc3\xa0 l'assistant"),
		nullptr,
		static_cast<GtkDialogFlags>(GTK_DIALOG_MODAL),
		tr_utf8("Cancel", "Annuler"), GTK_RESPONSE_CANCEL,
		tr_utf8("Send", "Envoyer"), GTK_RESPONSE_ACCEPT,
		nullptr);
	GtkWidget * content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	GtkWidget * box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_margin_start(box, 8);
	gtk_widget_set_margin_end(box, 8);
	gtk_widget_set_margin_top(box, 8);
	gtk_widget_set_margin_bottom(box, 8);
	gtk_container_add(GTK_CONTAINER(content), box);
	gtk_box_pack_start(GTK_BOX(box), gtk_label_new(tr_utf8("Request", "Demande")), FALSE, FALSE, 0);
	GtkWidget * promptView = gtk_text_view_new();
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(promptView));
	gtk_text_buffer_set_text(buffer, question.c_str(), -1);
	gtk_widget_set_size_request(promptView, 420, 120);
	gtk_box_pack_start(GTK_BOX(box), promptView, TRUE, TRUE, 0);
	gtk_widget_show_all(dialog);

	const gint response = gtk_dialog_run(GTK_DIALOG(dialog));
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
	gtk_widget_destroy(dialog);
	return accepted;
}

bool review_proposal(XAP_Frame * /*frame*/, const std::string & proposal)
{
	GtkWidget * dialog = gtk_dialog_new_with_buttons(
		tr_utf8("Assistant proposal", "Proposition de l'assistant"),
		nullptr,
		static_cast<GtkDialogFlags>(GTK_DIALOG_MODAL),
		tr_utf8("Decline", "Refuser"), GTK_RESPONSE_CANCEL,
		tr_utf8("Accept", "Accepter"), GTK_RESPONSE_ACCEPT,
		nullptr);
	gtk_window_set_default_size(GTK_WINDOW(dialog), 680, 860);
	GtkWidget * content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	GtkWidget * scroll = gtk_scrolled_window_new(nullptr, nullptr);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_margin_start(scroll, 12);
	gtk_widget_set_margin_end(scroll, 12);
	gtk_widget_set_margin_top(scroll, 12);
	gtk_widget_set_margin_bottom(scroll, 12);
	gtk_widget_set_vexpand(scroll, TRUE);
	gtk_container_add(GTK_CONTAINER(content), scroll);
	GtkWidget * page = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(page), FALSE);
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(page), FALSE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(page), GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(page), 28);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(page), 28);
	gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(page), 4);
	GtkTextBuffer * buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(page));
	gtk_text_buffer_set_text(buffer, proposal.c_str(), -1);
	gtk_container_add(GTK_CONTAINER(scroll), page);
	gtk_widget_show_all(dialog);

	const gint response = gtk_dialog_run(GTK_DIALOG(dialog));
	const bool accepted = response == GTK_RESPONSE_ACCEPT;
	gtk_widget_destroy(dialog);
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
		return std::string();
	buffer.resize(static_cast<size_t>(copied));
	return narrow(buffer);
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
		SetDlgItemTextW(dialog, 104, widen(settings->apiKey).c_str());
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
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
	dialog.dword(0);
	dialog.word(12);
	dialog.word(10);
	dialog.word(10);
	dialog.word(280);
	dialog.word(168);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"LLM Assistant", L"Assistant LLM"));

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
		tell(frame, "Le dialogue Windows n'a pas pu s'ouvrir.");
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
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER);
	dialog.dword(0);
	dialog.word(4);
	dialog.word(10);
	dialog.word(10);
	dialog.word(280);
	dialog.word(128);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"Ask the assistant", L"Demande \u00e0 l'assistant"));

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
		tell(frame, "Le dialogue Windows n'a pas pu s'ouvrir.");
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
	dialog.dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | DS_MODALFRAME | DS_CENTER);
	dialog.dword(0);
	dialog.word(3);
	dialog.word(20);
	dialog.word(16);
	dialog.word(320);
	dialog.word(420);
	dialog.word(0);
	dialog.word(0);
	dialog.wide(tr_w(L"Assistant proposal", L"Proposition de l'assistant"));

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
		tell(frame, "Le dialogue Windows n'a pas pu s'ouvrir.");
	return answer == IDOK;
}

#else

bool ask_settings(XAP_Frame * frame, ABI_LLM_Settings &)
{
	tell(frame, "Le dialogue de l'assistant existe pour GTK et Windows.");
	return false;
}

bool ask_request(XAP_Frame * frame, std::string &)
{
	tell(frame, "Le dialogue de l'assistant existe pour GTK et Windows.");
	return false;
}

bool review_proposal(XAP_Frame * frame, const std::string &)
{
	tell(frame, "Le dialogue de l'assistant existe pour GTK et Windows.");
	return false;
}

#endif

bool llm_configure(AV_View *, EV_EditMethodCallData *)
{
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	if (!frame)
		return false;
	ABI_LLM_Settings settings = load_settings();
	const ABI_LLM_Settings previous = settings;
	bool accepted = false;
	{
		ModalGuard modalGuard;
		accepted = ask_settings(frame, settings);
	}
	if (!accepted)
		return true;
	if (settings.provider != previous.provider)
	{
		if (settings.endpoint == previous.endpoint)
			settings.endpoint.clear();
		if (settings.model == previous.model)
			settings.model.clear();
	}
	abi_llm_apply_defaults(settings);
	save_settings(settings);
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

	PendingInsert * pending = new PendingInsert();
	pending->view = document;
	pending->start = document->getPoint();
	pending->end = pending->start;
	pending->replace = false;
	if (!g_timer)
		g_timer = UT_Timer::static_constructor(on_timer, nullptr);
	if (!g_timer || g_timer->set(200) != 0)
	{
		delete pending;
		tell(frame, tr_utf8("The UI timer could not start.", "Le minuteur de l'interface n'a pas pu d\xc3\xa9marrer."));
		return true;
	}
	abi_llm_stop_requested.store(false);
	g_busy.store(true);
	frame->setStatusMessage(tr_utf8("LLM Assistant: sending...", "Assistant LLM : envoi..."));
	try
	{
		g_worker = std::thread(request_thread, settings, payload, pending);
	}
	catch (const std::system_error &)
	{
		delete pending;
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
	std::string question;
	bool accepted = false;
	{
		ModalGuard modalGuard;
		accepted = ask_request(frame, question);
	}
	if (!accepted)
		return true;
	document = live_view(document);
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
	std::string payload = "Demande:\n";
	payload += question;
	payload += "\n\nDocument:\n";
	payload += document_text(document);
	return start_request(document, frame, settings, payload);
}

void remove_method(const char * name)
{
	EV_EditMethodContainer * methods = XAP_App::getApp()->getEditMethodContainer();
	EV_EditMethod * method = ev_EditMethod_lookup(name);
	if (!method)
		return;
	methods->removeEditMethod(method);
	DELETEP(method);
}

void add_to_menus()
{
	XAP_App * app = XAP_App::getApp();
	EV_EditMethodContainer * methods = app->getEditMethodContainer();
	methods->addEditMethod(new EV_EditMethod(CONFIG_METHOD, llm_configure, 0, ""));
	methods->addEditMethod(new EV_EditMethod(ASK_METHOD, llm_ask, 0, ""));

	XAP_Menu_Factory * factory = app->getMenuFactory();
	g_registered_menu_label = tr_utf8(MENU_LABEL_EN, MENU_LABEL_FR);
	XAP_Menu_Id identifier = factory->addNewMenuAfter("Main", nullptr, "&Word Count", EV_MLF_Normal);
	factory->addNewLabel(nullptr, identifier, g_registered_menu_label, tr_utf8(MENU_TOOLTIP_EN, MENU_TOOLTIP_FR));
	EV_Menu_Action * configure = new EV_Menu_Action(
		identifier, 0, 1, 0, 0, CONFIG_METHOD, nullptr, nullptr);
	configure->setIconName("Menu_AbiWord_Help");
	app->getMenuActionSet()->addAction(configure);
	app->getToolbarFactory()->addIconAfter(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM, AP_TOOLBAR_ID_ZOOM);
	app->getToolbarFactory()->addSpacerAfter(STANDARD_TOOLBAR, AP_TOOLBAR_ID_ZOOM);

	const int frames = app->getFrameCount();
	for (int i = 0; i < frames; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
		frame->rebuildMenus();
		frame->rebuildAllToolbars();
	}
}

void remove_from_menus()
{
	remove_method(CONFIG_METHOD);
	remove_method(ASK_METHOD);
	XAP_App * app = XAP_App::getApp();
	XAP_Menu_Factory * factory = app->getMenuFactory();
	factory->removeMenuItem("Main", nullptr, g_registered_menu_label ? g_registered_menu_label : MENU_LABEL_FR);
	g_registered_menu_label = nullptr;
	app->getToolbarFactory()->removeSpacerBefore(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM);
	app->getToolbarFactory()->removeIcon(STANDARD_TOOLBAR, AP_TOOLBAR_ID_LLM);
	const int frames = app->getFrameCount();
	for (int i = 0; i < frames; ++i)
	{
		XAP_Frame * frame = app->getFrame(i);
		frame->rebuildMenus();
		frame->rebuildAllToolbars();
	}
}

} // namespace

ABI_BUILTIN_FAR_CALL
int abi_plugin_register(XAP_ModuleInfo * info)
{
	info->name = "LLM plugin";
	info->desc = "Assistant de redaction branche sur Ollama, OpenAI, Anthropic ou Gemini.";
	info->version = ABI_VERSION_STRING;
	info->author = "AbiWord";
	info->usage = "Outils > Assistant LLM pour la configuration, bouton de la barre standard pour envoyer une demande.";
	curl_global_init(CURL_GLOBAL_DEFAULT);
	add_to_menus();
	return 1;
}

ABI_BUILTIN_FAR_CALL
int abi_plugin_unregister(XAP_ModuleInfo * info)
{
	if (g_modal_depth.load() > 0)
		return 0;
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
	g_busy.store(false);
	remove_from_menus();
	curl_global_cleanup();
	return 1;
}

ABI_BUILTIN_FAR_CALL
int abi_plugin_supports_version(UT_uint32, UT_uint32, UT_uint32)
{
	return 1;
}
