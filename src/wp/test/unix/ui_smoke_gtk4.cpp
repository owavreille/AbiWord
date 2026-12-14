/* AbiWord GTK 4 UI smoke test
 * Opens the main document window and key GTK 4 dialogs under Xvfb/Broadway.
 * Designed to run with G_DEBUG=fatal-criticals in CI to catch any
 * Gtk-CRITICAL or GLib-GObject-CRITICAL regressions.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <string>

#include <gtk/gtk.h>

#include "ap_UnixApp.h"
#include "ev_EditMethod.h"
#include "ie_types.h"
#include "xap_Frame.h"
#include "xap_Gtk4Compat.h"
#include "xap_ModuleManager.h"
#include "xap_UnixFrameImpl.h"

namespace {

void pump_events(guint duration_ms)
{
	GMainLoop * loop = g_main_loop_new(nullptr, FALSE);
	g_timeout_add(duration_ms, +[](gpointer data) -> gboolean {
		auto * l = static_cast<GMainLoop *>(data);
		if (l && g_main_loop_is_running(l))
			g_main_loop_quit(l);
		return G_SOURCE_REMOVE;
	}, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

int close_secondary_windows(GtkWidget * mainWin, gint responseId)
{
	int closed = 0;
	GListModel * toplevels = gtk_window_get_toplevels();
	const guint n = g_list_model_get_n_items(toplevels);
	for (guint i = 0; i < n; ++i)
	{
		GObject * obj = G_OBJECT(g_list_model_get_item(toplevels, i));
		if (obj && GTK_IS_WINDOW(obj))
		{
			GtkWidget * w = GTK_WIDGET(obj);
			if (w != mainWin && gtk_widget_get_visible(w))
			{
				if (abi_gtk_is_window_dialog(w))
					abi_gtk_window_dialog_response(w, responseId);
				else
					gtk_window_close(GTK_WINDOW(w));
				++closed;
			}
		}
		if (obj)
			g_object_unref(obj);
	}
	return closed;
}

struct ModalCloser {
	GtkWidget * mainWin;
	guint timerId;
	int closed;
};

gboolean s_close_modal_cb(gpointer data)
{
	auto * ctx = static_cast<ModalCloser *>(data);
	ctx->closed += close_secondary_windows(ctx->mainWin, GTK_RESPONSE_DELETE_EVENT);
	return G_SOURCE_CONTINUE;
}

bool smoke_dialog(AP_UnixApp * app, AV_View * view, GtkWidget * mainWin,
                  const char * methodName, bool isModal)
{
	EV_EditMethodContainer * emc = app->getEditMethodContainer();
	if (!emc)
	{
		std::fprintf(stderr, "FAIL: missing EditMethodContainer\n");
		return false;
	}
	EV_EditMethod * em = emc->findEditMethodByName(methodName);
	if (!em)
	{
		std::fprintf(stderr, "FAIL: edit method '%s' not found\n", methodName);
		return false;
	}

	std::printf("OPEN: %s\n", methodName);
	std::fflush(stdout);

	EV_EditMethodCallData callData;
	if (isModal)
	{
		ModalCloser closer = { mainWin, 0, 0 };
		closer.timerId = g_timeout_add(150, s_close_modal_cb, &closer);
		em->Fn(view, &callData);
		if (closer.timerId != 0)
		{
			g_source_remove(closer.timerId);
			closer.timerId = 0;
		}
		pump_events(40);
		if (closer.closed == 0)
		{
			std::fprintf(stderr, "WARN: modal dialog '%s' did not remain open for timer\n", methodName);
		}
	}
	else
	{
		em->Fn(view, &callData);
		pump_events(150);
		const int closed = close_secondary_windows(mainWin, GTK_RESPONSE_CLOSE);
		pump_events(50);
		if (closed == 0)
		{
			std::fprintf(stderr, "FAIL: modeless dialog '%s' did not open a visible window\n", methodName);
			return false;
		}
	}

	std::printf("OK: %s\n", methodName);
	std::fflush(stdout);
	return true;
}

struct SmokeContext {
	AP_UnixApp * app;
	const char * pluginDir;
	bool ok;
};

void s_smoke_activate(GApplication * gapp, gpointer data)
{
	auto * ctx = static_cast<SmokeContext *>(data);
	g_application_hold(gapp);

	XAP_Frame * frame = ctx->app->newFrame();
	if (!frame || frame->loadDocument(static_cast<const char *>(nullptr), IEFT_Unknown) != UT_OK)
	{
		std::fprintf(stderr, "FAIL: could not create main frame / empty document\n");
		ctx->ok = false;
		g_application_release(gapp);
		g_application_quit(gapp);
		return;
	}

	AV_View * view = frame->getCurrentView();
	GtkWidget * mainWin = static_cast<XAP_UnixFrameImpl *>(frame->getFrameImpl())->getTopLevelWindow();
	pump_events(150);

	bool ok = true;
	ok &= smoke_dialog(ctx->app, view, mainWin, "dlgOptions", true);
	ok &= smoke_dialog(ctx->app, view, mainWin, "pageSetup", true);
	ok &= smoke_dialog(ctx->app, view, mainWin, "dlgParagraph", true);
	ok &= smoke_dialog(ctx->app, view, mainWin, "dlgBorders", false);
	ok &= smoke_dialog(ctx->app, view, mainWin, "replace", false);
	if (ctx->pluginDir && *ctx->pluginDir)
		ok &= smoke_dialog(ctx->app, view, mainWin, "llmConfigureAction", true);

	ctx->ok = ok;
	ctx->app->forgetFrame(frame);
	delete frame;
	g_application_release(gapp);
	g_application_quit(gapp);
}

} // namespace

int main(int /*argc*/, char ** /*argv*/)
{
	if (!gtk_init_check())
	{
		std::fprintf(stderr, "FAIL: gtk_init_check() failed (no display)\n");
		return 1;
	}

	AP_UnixApp * app = new AP_UnixApp(PACKAGE);
	if (!app->initialize(true))
	{
		std::fprintf(stderr, "FAIL: AP_UnixApp::initialize() failed\n");
		delete app;
		return 1;
	}

	const char * pluginDir = std::getenv("ABI_TEST_PLUGIN_DIR");
	if (pluginDir && *pluginDir)
	{
		const std::string llmPath = std::string(pluginDir) + "/llm.so";
		if (!XAP_ModuleManager::instance().loadModule(llmPath.c_str()))
		{
			std::fprintf(stderr, "FAIL: could not load %s\n", llmPath.c_str());
			app->shutdown();
			delete app;
			return 1;
		}
	}

	SmokeContext ctx = { app, pluginDir, false };
	g_signal_connect(app->getGtkApp(), "activate", G_CALLBACK(s_smoke_activate), &ctx);
	g_application_run(G_APPLICATION(app->getGtkApp()), 0, nullptr);

	XAP_ModuleManager::instance().unloadAllPlugins();
	app->shutdown();
	delete app;
	return ctx.ok ? 0 : 1;
}
