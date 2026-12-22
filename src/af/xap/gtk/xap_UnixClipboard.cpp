/* AbiSource Application Framework
 * Copyright (c) 2002 Dom Lachowicz
 * Copyright (C) 2025 Hubert Figuière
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

#include <algorithm>
#include <string.h>
#include "xap_UnixClipboard.h"
#include "xap_Frame.h"
#include "xav_View.h"


struct ClipboardLoopState {
	GMainLoop * loop;
	GCancellable * cancellable;
	guint timeout_id;
	gboolean finished;
};

static gboolean s_quitClipboardLoop(gpointer data)
{
	auto * st = static_cast<ClipboardLoopState *>(data);
	st->timeout_id = 0;
	if (st->cancellable)
		g_cancellable_cancel(st->cancellable);
	if (st->loop && g_main_loop_is_running(st->loop))
		g_main_loop_quit(st->loop);
	return G_SOURCE_REMOVE;
}

static void s_runClipboardLoop(ClipboardLoopState * st)
{
	if (st->finished)
		return;
	st->timeout_id = g_timeout_add(5000, s_quitClipboardLoop, st);
	g_main_loop_run(st->loop);
	if (st->timeout_id) {
		g_source_remove(st->timeout_id);
		st->timeout_id = 0;
	}
}

GdkClipboard * XAP_UnixClipboard::gdkClipboardForTarget(XAP_UnixClipboard::T_AllowGet get) const
{
	if (XAP_UnixClipboard::TAG_ClipboardOnly == get)
		return m_clip;
	else if (XAP_UnixClipboard::TAG_PrimaryOnly == get)
		return m_primary;
	return nullptr;
}

XAP_UnixClipboard::XAP_UnixClipboard(XAP_UnixApp * pUnixApp)
	: m_pUnixApp(pUnixApp), m_clip(nullptr), m_primary(nullptr)
{
	if (GdkDisplay * display = gdk_display_get_default()) {
		m_clip = gdk_display_get_clipboard(display);
		m_primary = gdk_display_get_primary_clipboard(display);
	}
}

XAP_UnixClipboard::~XAP_UnixClipboard()
{
	clearData(true, true);
}

void XAP_UnixClipboard::AddFmt(const char * szFormat)
{
	UT_return_if_fail(szFormat && strlen(szFormat));
	m_vecFormat_AP_Name.push_back(szFormat);
}

void XAP_UnixClipboard::deleteFmt(const char * szFormat)
{
	UT_return_if_fail(szFormat && strlen(szFormat));
	auto item = std::find(m_vecFormat_AP_Name.begin(), m_vecFormat_AP_Name.end(), szFormat);
	if (item != m_vecFormat_AP_Name.end()) {
		m_vecFormat_AP_Name.erase(item);
	}
}

void XAP_UnixClipboard::initialize()
{
}

void XAP_UnixClipboard::_publishToClipboard(GdkClipboard * clip, XAP_FakeClipboard & fakeClip)
{
	if (!clip)
		return;

	std::vector<GdkContentProvider *> providers;
	for (const char * fmt : m_vecFormat_AP_Name) {
		if (!fmt || !fakeClip.hasFormat(fmt))
			continue;
		void * data = nullptr;
		UT_uint32 data_len = 0;
		if (fakeClip.getClipboardData(fmt, &data, &data_len) && data && data_len > 0) {
			GBytes * bytes = g_bytes_new(data, data_len);
			if (GdkContentProvider * p = gdk_content_provider_new_for_bytes(fmt, bytes)) {
				providers.push_back(p);
			}
			g_bytes_unref(bytes);
		}
	}

	if (providers.empty()) {
		gdk_clipboard_set_content(clip, nullptr);
		return;
	}

	GdkContentProvider * combined = (providers.size() == 1)
		? providers[0]
		: gdk_content_provider_new_union(providers.data(), providers.size());
	gdk_clipboard_set_content(clip, combined);
	g_object_unref(combined);
}

bool XAP_UnixClipboard::assertSelection()
{
	GdkClipboard * clip = gdkClipboardForTarget(TAG_PrimaryOnly);
	if (!clip)
		return false;
	_publishToClipboard(clip, m_fakePrimaryClipboard);
	return true;
}

bool XAP_UnixClipboard::addData(T_AllowGet tFrom, const char* format, const void* pData, UT_sint32 iNumBytes)
{
	if (tFrom == TAG_PrimaryOnly)
		return m_fakePrimaryClipboard.addData(format, pData, iNumBytes);
	return m_fakeClipboard.addData(format, pData, iNumBytes);
}

void XAP_UnixClipboard::finishedAddingData(void)
{
	_publishToClipboard(gdkClipboardForTarget(TAG_ClipboardOnly), m_fakeClipboard);
}

void XAP_UnixClipboard::clearData(bool bClipboard, bool bPrimary)
{
	if (bClipboard) {
		if (GdkClipboard * clip = gdkClipboardForTarget(TAG_ClipboardOnly))
			gdk_clipboard_set_content(clip, nullptr);
		m_fakeClipboard.clearClipboard();
	}
	if (bPrimary) {
		if (GdkClipboard * clip = gdkClipboardForTarget(TAG_PrimaryOnly))
			gdk_clipboard_set_content(clip, nullptr);
		m_fakePrimaryClipboard.clearClipboard();
	}
}

bool XAP_UnixClipboard::getData(T_AllowGet tFrom, const char** formatList,
								void ** ppData, UT_uint32 * pLen,
								const char **pszFormatFound)
{
	*pszFormatFound = nullptr;
	*ppData = nullptr;
	*pLen = 0;
	if (TAG_ClipboardOnly == tFrom || TAG_PrimaryOnly == tFrom)
		return _getDataFromServer(tFrom, formatList, ppData, pLen, pszFormatFound);
	return false;
}

bool XAP_UnixClipboard::getTextData(T_AllowGet tFrom, void ** ppData, UT_uint32 * pLen)
{
	*ppData = nullptr;
	*pLen = 0;

	GdkClipboard * clip = gdkClipboardForTarget(tFrom);
	if (!clip)
		return false;

	struct ReadTextCtx {
		ClipboardLoopState loopState;
		char * text;
		gboolean abandoned;
	};
	ReadTextCtx * ctx = g_new0(ReadTextCtx, 1);
	ctx->loopState.loop = g_main_loop_new(nullptr, FALSE);
	ctx->loopState.cancellable = g_cancellable_new();

	auto cb = +[](GObject * source, GAsyncResult * res, gpointer user_data) {
		auto * c = static_cast<ReadTextCtx *>(user_data);
		c->text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(source), res, nullptr);
		c->loopState.finished = TRUE;
		if (c->abandoned) {
			g_free(c->text);
			g_clear_object(&c->loopState.cancellable);
			g_main_loop_unref(c->loopState.loop);
			g_free(c);
			return;
		}
		if (g_main_loop_is_running(c->loopState.loop))
			g_main_loop_quit(c->loopState.loop);
	};

	gdk_clipboard_read_text_async(clip, ctx->loopState.cancellable, cb, ctx);
	s_runClipboardLoop(&ctx->loopState);

	if (!ctx->loopState.finished) {
		ctx->abandoned = TRUE;
		return false;
	}

	g_clear_object(&ctx->loopState.cancellable);
	g_main_loop_unref(ctx->loopState.loop);
	char * text = ctx->text;
	g_free(ctx);

	if (!text)
		return false;

	size_t len = strlen(text);
	if (!len) {
		g_free(text);
		return false;
	}

	XAP_FakeClipboard & which_clip = (tFrom == TAG_ClipboardOnly ? m_fakeClipboard : m_fakePrimaryClipboard);
	which_clip.addData("text/plain", text, len);
	g_free(text);

	const char * pszFormatFound = nullptr;
	static const char * txtFormatList[] = { "text/plain", nullptr };
	return _getDataFromFakeClipboard(tFrom, txtFormatList, ppData, pLen, &pszFormatFound);
}

bool XAP_UnixClipboard::_getDataFromFakeClipboard(T_AllowGet tFrom, const char** formatList,
												  void ** ppData, UT_uint32 * pLen,
												  const char **pszFormatFound)
{
	XAP_FakeClipboard & which_clip = (tFrom == TAG_ClipboardOnly ? m_fakeClipboard : m_fakePrimaryClipboard);
	for (int k = 0; formatList[k]; k++) {
		if (which_clip.getClipboardData(formatList[k], ppData, pLen)) {
			*pszFormatFound = formatList[k];
			return true;
		}
	}
	return false;
}

bool XAP_UnixClipboard::_getDataFromServer(T_AllowGet tFrom, const char** formatList,
										   void ** ppData, UT_uint32 * pLen,
										   const char **pszFormatFound)
{
	if (!formatList)
		return false;

	GdkClipboard * clip = gdkClipboardForTarget(tFrom);
	if (!clip)
		return false;

	if (gdk_clipboard_is_local(clip)) {
		if (_getDataFromFakeClipboard(tFrom, formatList, ppData, pLen, pszFormatFound))
			return true;
	}

	struct ReadStreamCtx {
		ClipboardLoopState loopState;
		GInputStream * stream;
		const char * mime;
		gboolean abandoned;
	};
	ReadStreamCtx * ctx = g_new0(ReadStreamCtx, 1);
	ctx->loopState.loop = g_main_loop_new(nullptr, FALSE);
	ctx->loopState.cancellable = g_cancellable_new();

	auto cb = +[](GObject * source, GAsyncResult * res, gpointer user_data) {
		auto * c = static_cast<ReadStreamCtx *>(user_data);
		c->stream = gdk_clipboard_read_finish(GDK_CLIPBOARD(source), res, &c->mime, nullptr);
		c->loopState.finished = TRUE;
		if (c->abandoned) {
			if (c->stream)
				g_object_unref(c->stream);
			g_clear_object(&c->loopState.cancellable);
			g_main_loop_unref(c->loopState.loop);
			g_free(c);
			return;
		}
		if (g_main_loop_is_running(c->loopState.loop))
			g_main_loop_quit(c->loopState.loop);
	};

	gdk_clipboard_read_async(clip, formatList, G_PRIORITY_DEFAULT, ctx->loopState.cancellable, cb, ctx);
	s_runClipboardLoop(&ctx->loopState);

	if (!ctx->loopState.finished) {
		ctx->abandoned = TRUE;
		return false;
	}

	g_clear_object(&ctx->loopState.cancellable);
	g_main_loop_unref(ctx->loopState.loop);
	GInputStream * stream = ctx->stream;
	const char * mime = ctx->mime;
	g_free(ctx);

	if (!stream)
		return false;

	// Drain the stream asynchronously so Wayland / X11 INCR / in-process producers
	// can continue pumping the GTK main loop without deadlocking.
	static constexpr UT_uint32 kMaxClipboardBytes = 64u * 1024u * 1024u;
	struct DrainStreamCtx {
		ClipboardLoopState loopState;
		GInputStream * stream;
		UT_ByteBuf * outBuf;
		UT_Byte chunk[8192];
		gboolean abandoned;
	};
	DrainStreamCtx * dctx = g_new0(DrainStreamCtx, 1);
	dctx->loopState.loop = g_main_loop_new(nullptr, FALSE);
	dctx->loopState.cancellable = g_cancellable_new();
	dctx->stream = stream; // takes ownership
	dctx->outBuf = &m_databuf;
	m_databuf.truncate(0);

	struct AsyncReader {
		static void onRead(GObject * source, GAsyncResult * res, gpointer user_data)
		{
			auto * d = static_cast<DrainStreamCtx *>(user_data);
			gssize nread = g_input_stream_read_finish(G_INPUT_STREAM(source), res, nullptr);
			if (d->abandoned) {
				g_clear_object(&d->stream);
				g_clear_object(&d->loopState.cancellable);
				g_main_loop_unref(d->loopState.loop);
				g_free(d);
				return;
			}
			if (nread > 0 && d->outBuf->getLength() + static_cast<UT_uint32>(nread) <= kMaxClipboardBytes) {
				d->outBuf->append(d->chunk, static_cast<UT_uint32>(nread));
				g_input_stream_read_async(d->stream, d->chunk, sizeof(d->chunk),
				                          G_PRIORITY_DEFAULT, d->loopState.cancellable,
				                          &AsyncReader::onRead, d);
				return;
			}
			d->loopState.finished = TRUE;
			if (g_main_loop_is_running(d->loopState.loop))
				g_main_loop_quit(d->loopState.loop);
		}
	};

	g_input_stream_read_async(dctx->stream, dctx->chunk, sizeof(dctx->chunk),
	                          G_PRIORITY_DEFAULT, dctx->loopState.cancellable,
	                          &AsyncReader::onRead, dctx);
	s_runClipboardLoop(&dctx->loopState);

	if (!dctx->loopState.finished) {
		dctx->abandoned = TRUE;
		m_databuf.truncate(0);
		return false;
	}

	g_clear_object(&dctx->stream);
	g_clear_object(&dctx->loopState.cancellable);
	g_main_loop_unref(dctx->loopState.loop);
	g_free(dctx);

	if (m_databuf.getLength() == 0)
		return false;

	*pLen = m_databuf.getLength();
	*ppData = const_cast<void *>(static_cast<const void *>(m_databuf.getPointer(0)));
	*pszFormatFound = mime;
	for (int i = 0; formatList[i]; ++i) {
		if (mime && strcmp(formatList[i], mime) == 0) {
			*pszFormatFound = formatList[i];
			break;
		}
	}
	return true;
}

bool XAP_UnixClipboard::canPaste(T_AllowGet tFrom) const
{
	GdkClipboard * clip = gdkClipboardForTarget(tFrom);
	if (!clip)
		return false;

	XAP_UnixClipboard * self = const_cast<XAP_UnixClipboard *>(this);
	XAP_FakeClipboard & fakeClip = (tFrom == TAG_PrimaryOnly ? self->m_fakePrimaryClipboard : self->m_fakeClipboard);
	if (gdk_clipboard_is_local(clip))
	{
		if (fakeClip.hasFormat("text/plain") || fakeClip.hasFormat("text/html")
			|| fakeClip.hasFormat("text/rtf") || fakeClip.hasFormat("image/png"))
			return true;
		for (const char * fmt : m_vecFormat_AP_Name)
		{
			if (fmt && fakeClip.hasFormat(fmt))
				return true;
		}
	}

	GdkContentFormats * formats = gdk_clipboard_get_formats(clip);
	if (!formats)
		return false;
	if (gdk_content_formats_contain_gtype(formats, G_TYPE_STRING)
		|| gdk_content_formats_contain_mime_type(formats, "text/plain")
		|| gdk_content_formats_contain_mime_type(formats, "text/html")
		|| gdk_content_formats_contain_mime_type(formats, "text/rtf")
		|| gdk_content_formats_contain_mime_type(formats, "image/png"))
		return true;
	for (const char * fmt : m_vecFormat_AP_Name)
	{
		if (fmt && gdk_content_formats_contain_mime_type(formats, fmt))
			return true;
	}
	return false;
}

