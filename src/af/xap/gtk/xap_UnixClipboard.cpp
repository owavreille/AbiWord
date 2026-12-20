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

#if GTK_CHECK_VERSION(4, 0, 0)

static gboolean s_quitClipboardLoop(gpointer data)
{
	GMainLoop * loop = static_cast<GMainLoop *>(data);
	if (loop && g_main_loop_is_running(loop))
		g_main_loop_quit(loop);
	return G_SOURCE_REMOVE;
}

static void s_runClipboardLoop(GMainLoop * loop)
{
	const guint timeout = g_timeout_add(5000, s_quitClipboardLoop, loop);
	g_main_loop_run(loop);
	if (timeout)
		g_source_remove(timeout);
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
		GMainLoop * loop;
		char * text;
		gboolean finished;
		gboolean abandoned;
	};
	ReadTextCtx * ctx = g_new0(ReadTextCtx, 1);
	ctx->loop = g_main_loop_new(nullptr, FALSE);

	auto cb = +[](GObject * source, GAsyncResult * res, gpointer user_data) {
		auto * c = static_cast<ReadTextCtx *>(user_data);
		c->text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(source), res, nullptr);
		c->finished = TRUE;
		if (c->abandoned) {
			g_free(c->text);
			g_main_loop_unref(c->loop);
			g_free(c);
			return;
		}
		if (g_main_loop_is_running(c->loop))
			g_main_loop_quit(c->loop);
	};

	gdk_clipboard_read_text_async(clip, nullptr, cb, ctx);
	s_runClipboardLoop(ctx->loop);

	if (!ctx->finished) {
		ctx->abandoned = TRUE;
		return false;
	}

	g_main_loop_unref(ctx->loop);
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
		GMainLoop * loop;
		GInputStream * stream;
		const char * mime;
		gboolean finished;
		gboolean abandoned;
	};
	ReadStreamCtx * ctx = g_new0(ReadStreamCtx, 1);
	ctx->loop = g_main_loop_new(nullptr, FALSE);

	auto cb = +[](GObject * source, GAsyncResult * res, gpointer user_data) {
		auto * c = static_cast<ReadStreamCtx *>(user_data);
		c->stream = gdk_clipboard_read_finish(GDK_CLIPBOARD(source), res, &c->mime, nullptr);
		c->finished = TRUE;
		if (c->abandoned) {
			if (c->stream)
				g_object_unref(c->stream);
			g_main_loop_unref(c->loop);
			g_free(c);
			return;
		}
		if (g_main_loop_is_running(c->loop))
			g_main_loop_quit(c->loop);
	};

	gdk_clipboard_read_async(clip, formatList, G_PRIORITY_DEFAULT, nullptr, cb, ctx);
	s_runClipboardLoop(ctx->loop);

	if (!ctx->finished) {
		ctx->abandoned = TRUE;
		return false;
	}

	g_main_loop_unref(ctx->loop);
	GInputStream * stream = ctx->stream;
	const char * mime = ctx->mime;
	g_free(ctx);

	if (!stream)
		return false;

	m_databuf.truncate(0);
	UT_Byte buf[4096];
	gssize nread = 0;
	while ((nread = g_input_stream_read(stream, buf, sizeof(buf), nullptr, nullptr)) > 0) {
		m_databuf.append(buf, static_cast<UT_uint32>(nread));
	}
	g_object_unref(stream);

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

#else /* GTK 3 */

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

GtkClipboard * XAP_UnixClipboard::gtkClipboardForTarget(XAP_UnixClipboard::T_AllowGet get) const
{
	if (XAP_UnixClipboard::TAG_ClipboardOnly == get)
		return m_clip;
	else if (XAP_UnixClipboard::TAG_PrimaryOnly == get)
		return m_primary;
	return nullptr;
}

static AV_View * viewFromApp(XAP_App * pApp)
{
	XAP_Frame * pFrame = pApp->getLastFocussedFrame();
	if ( !pFrame ) 
		return nullptr ;
	return pFrame->getCurrentView () ;
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

XAP_UnixClipboard::XAP_UnixClipboard(XAP_UnixApp * pUnixApp)
	: m_pUnixApp(pUnixApp), m_Targets(nullptr), m_nTargets(0)
{
	if (gdk_display_get_default() != nullptr) {
		m_clip = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
		m_primary = gtk_clipboard_get(GDK_SELECTION_PRIMARY);
	} else {
		m_clip = nullptr;
		m_primary = nullptr;
	}
}

XAP_UnixClipboard::~XAP_UnixClipboard()
{
	clearData(true,true);
	g_free(m_Targets);
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

void XAP_UnixClipboard::AddFmt(const char * szFormat)
{
	UT_return_if_fail(szFormat && strlen(szFormat));
	m_vecFormat_AP_Name.push_back(szFormat);
	m_vecFormat_GdkAtom.push_back(gdk_atom_intern(szFormat,FALSE));
}

void XAP_UnixClipboard::deleteFmt(const char * szFormat)
{
	UT_return_if_fail(szFormat && strlen(szFormat));
	auto item = std::find(m_vecFormat_AP_Name.begin(), m_vecFormat_AP_Name.end(), szFormat);
	if (item != m_vecFormat_AP_Name.end()) {
		m_vecFormat_AP_Name.erase(item);
	}
	auto item2 = std::find(m_vecFormat_GdkAtom.begin(), m_vecFormat_GdkAtom.end(),
						   gdk_atom_intern(szFormat, FALSE));
	if (item2 != m_vecFormat_GdkAtom.end()) {
		m_vecFormat_GdkAtom.erase(item2);
	}
}

void XAP_UnixClipboard::initialize()
{
	m_nTargets = m_vecFormat_AP_Name.size();
	m_Targets  = g_new0(GtkTargetEntry, m_nTargets);
	
	for (int k = 0, kLimit = m_nTargets; (k < kLimit); k++)
    {
		GtkTargetEntry * target = &(m_Targets[k]);
		target->target = (gchar*)m_vecFormat_AP_Name[k];
		target->info = k;
    }
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

void XAP_UnixClipboard::common_get_func(GtkClipboard * /*clipboard*/,
										GtkSelectionData *selection_data,
										guint /*info*/, T_AllowGet which)
{
	XAP_FakeClipboard & which_clip = ( which == TAG_ClipboardOnly ? m_fakeClipboard : m_fakePrimaryClipboard );
	
	// if this is for PRIMARY, we need to copy the current selection
	// else this is for CLIPBOARD and the data is already copied; do nothing
	if (which == TAG_PrimaryOnly)
    {
		// will only get the view from the last focussed frame, and not some offscreen
		// (print, format painter) view. this is fine, since we're operating on PRIMARY
		AV_View * pView = viewFromApp(m_pUnixApp);
		if (!pView) 
			return; // race condition - have request for data but no view. fail harmlessly
		pView->cmdCopy(false);
    }
	
	guint ntargets = m_vecFormat_GdkAtom.size();
	
	GdkAtom needle = gtk_selection_data_get_target(selection_data);
	for (guint i = 0 ; i < ntargets ; i++)
	{
		if (needle == m_vecFormat_GdkAtom[i])
		{
			const gchar * format_name = m_vecFormat_AP_Name[i];
			
			if(which_clip.hasFormat(format_name))
            {
				guchar * data = nullptr;
				UT_uint32 data_len = 0;

				guchar **pdata = &data;
                which_clip.getClipboardData(format_name,reinterpret_cast<void**>(pdata),&data_len);	 
                gtk_selection_data_set(selection_data,needle,8, data, data_len);
            }
			break; // success or failure, we've found the needle in the haystack so exit the loop
		}  
	}
}

void  XAP_UnixClipboard::primary_clear_func (GtkClipboard * /*clipboard*/)
{
}

void  XAP_UnixClipboard::clipboard_clear_func (GtkClipboard * /*clipboard*/)
{
}

void XAP_UnixClipboard::primary_get_func(GtkClipboard *clipboard,
										 GtkSelectionData *selection_data,
										 guint info)
{
	common_get_func(clipboard, selection_data, info, TAG_PrimaryOnly);
}

void XAP_UnixClipboard::clipboard_get_func(GtkClipboard *clipboard,
										   GtkSelectionData *selection_data,
										   guint info)
{
	common_get_func(clipboard, selection_data, info, TAG_ClipboardOnly);
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

bool XAP_UnixClipboard::assertSelection()
{
	GtkClipboard * clip = gtkClipboardForTarget(TAG_PrimaryOnly);
	if (!clip)
		return false;
	return (gtk_clipboard_set_with_data (clip,
										 m_Targets,
										 m_nTargets,
										 s_primary_get_func,
										 s_primary_clear_func,
										 this) == TRUE); 
}

bool XAP_UnixClipboard::addData(T_AllowGet tFrom, const char* format, const void* pData, UT_sint32 iNumBytes)
{
	if(tFrom == TAG_PrimaryOnly)
		return m_fakePrimaryClipboard.addData(format,pData,iNumBytes);
	else 
    {
		if(!m_fakeClipboard.addData(format,pData,iNumBytes))
			return false;
		
		return true;
    }
}

void XAP_UnixClipboard::finishedAddingData(void)
{
	GtkClipboard * clip = gtkClipboardForTarget(TAG_ClipboardOnly);
	if (!clip)
		return;
	gtk_clipboard_set_with_data (clip,
			       m_Targets,
			       m_nTargets,
			       s_clipboard_get_func,
			       s_clipboard_clear_func,
			       this);

	gtk_clipboard_set_can_store (clip, m_Targets, m_nTargets);
}

void XAP_UnixClipboard::clearData(bool bClipboard, bool bPrimary)
{
	if (bClipboard)
    {
		if (GtkClipboard * clip = gtkClipboardForTarget(TAG_ClipboardOnly))
			gtk_clipboard_clear(clip);
		m_fakeClipboard.clearClipboard();
    }
	
	if (bPrimary)
    {
		if (GtkClipboard * clip = gtkClipboardForTarget(TAG_PrimaryOnly))
			gtk_clipboard_clear(clip);
		m_fakePrimaryClipboard.clearClipboard();
    }
}

bool XAP_UnixClipboard::getData(T_AllowGet tFrom, const char** formatList,
								void ** ppData, UT_uint32 * pLen,
								const char **pszFormatFound)
{
	// Fetch data from the clipboard (using the allowable source(s)) in one of
	// the prioritized list of formats.  Return pointer to clipboard's buffer. 
	*pszFormatFound = nullptr;
	*ppData = nullptr;
	*pLen = 0;
	if (TAG_ClipboardOnly == tFrom)
		return _getDataFromServer(tFrom,formatList,ppData,pLen,pszFormatFound);
	else if (TAG_PrimaryOnly == tFrom)
        return _getDataFromServer(tFrom,formatList,ppData,pLen,pszFormatFound);
	else
		return false;
}

bool XAP_UnixClipboard::getTextData(T_AllowGet tFrom, void ** ppData, 
									UT_uint32 * pLen)
{
	// start out pessimistic
	*ppData = nullptr;
	*pLen = 0;
	
	GtkClipboard * clippy = gtkClipboardForTarget (tFrom);
	if (!clippy)
		return false;
	
	char * txt = gtk_clipboard_wait_for_text (clippy);
	
	if (!txt)
		return false;
	
	size_t len = strlen (txt);
	if (!len)
		return false;
	
	XAP_FakeClipboard & which_clip = ( tFrom == TAG_ClipboardOnly ? m_fakeClipboard : m_fakePrimaryClipboard );
	
	which_clip.addData("text/plain",txt,len);
	
	g_free (txt);
	
	// ignored
	const char * pszFormatFound = nullptr;
	
	static const char * txtFormatList [] = {
		"text/plain",
		nullptr
	};
	
	return _getDataFromFakeClipboard(tFrom, txtFormatList, ppData, pLen, &pszFormatFound);
}
	
//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

bool XAP_UnixClipboard::_getDataFromFakeClipboard(T_AllowGet tFrom, const char** formatList,
												  void ** ppData, UT_uint32 * pLen,
												  const char **pszFormatFound)
{
	XAP_FakeClipboard & which_clip = ( tFrom == TAG_ClipboardOnly ? m_fakeClipboard : m_fakePrimaryClipboard );
	
	for (int k=0; (formatList[k]); k++)
		if (which_clip.getClipboardData(formatList[k],ppData,pLen))
		{
			*pszFormatFound = formatList[k];
			return true;
		}
	
	// should never happen since this is our internal buffer
	return false;
}


#if DEBUG
static void allTargets(GtkClipboard * /*clipboard*/,
                                                         GdkAtom *atoms,
                                                         gint n_atoms,
                                                         gpointer /*data*/)
{
  gint i= 0;
  UT_DEBUGMSG(("Found %d target atoms \n", n_atoms));
  for(i=0;i<n_atoms;i++)
  {
      GdkAtom Atom = atoms[i];
      auto name = gdk_atom_name(Atom);
      UT_DEBUGMSG((" Found Atom %s on clipboard \n", name));
      g_free(name);
  }
}
#endif

bool XAP_UnixClipboard::_getDataFromServer(T_AllowGet tFrom, const char** formatList,
										   void ** ppData, UT_uint32 * pLen,
										   const char **pszFormatFound)
{
	bool rval = false;
	if(formatList == nullptr)
	  return false;

	GtkClipboard * clipboard = gtkClipboardForTarget (tFrom);
	if (!clipboard)
		return false;
#if DEBUG
	gtk_clipboard_request_targets(clipboard,( GtkClipboardTargetsReceivedFunc) allTargets, this);
#endif
	std::vector<GdkAtom> atoms ;
	for(int atomCounter = 0; formatList[atomCounter]; atomCounter++)
		atoms.push_back(gdk_atom_intern(formatList[atomCounter],FALSE));
	
	int len = atoms.size () ;	
	
	//	for(int i = 0; i < len && !rval; i++)
	for(int i = 0; i < len; i++)
    {
		GdkAtom atom = atoms[i];
		GtkSelectionData * selection = gtk_clipboard_wait_for_contents (clipboard, atom);
		UT_DEBUGMSG(("Looking for %s on clipbaord \n",formatList[i]));
		if(selection)
		{
			if (gtk_selection_data_get_data(selection) && (gtk_selection_data_get_length(selection) > 0))
			{
			  if(!rval)
			    {
				m_databuf.truncate(0);
				*pLen = gtk_selection_data_get_length(selection);
				m_databuf.append(static_cast<const UT_Byte *>(gtk_selection_data_get_data(selection)),
				                 *pLen);
				*ppData = (void *)(m_databuf.getPointer(0));
				*pszFormatFound = formatList[i];
				rval = true;
			    }
			  UT_DEBUGMSG(("Found format %s on clipbaord \n",formatList[i]));
			}
			gtk_selection_data_free(selection);
		}
    }

	return rval;
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

bool XAP_UnixClipboard::canPaste(T_AllowGet tFrom) const
{
#if 0
	bool found = false;
	GtkClipboard * clipboard = gtkClipboardForTarget(tFrom);
	GtkSelectionData * selection = gtk_clipboard_wait_for_contents (clipboard, gdk_atom_intern("TARGETS", FALSE));
	
	if (selection) 
    {
		gint abi_targets = m_vecFormat_GdkAtom.size();
		
		GdkAtom *targets;
		gint clipboard_targets;
		
		if (gtk_selection_data_get_targets (selection, &targets, &clipboard_targets))
		{
			for (gint i = 0; (i < abi_targets) && !found; i++)
			{
				GdkAtom needle = m_vecFormat_GdkAtom[i];
				for (gint j = 0; (j < clipboard_targets) && !found; j++)
					if (targets[j] == needle)
						found = true; 
			}
			
			g_free (targets);
		}
		gtk_selection_data_free(selection);
    }
	
	return found;
#else
	GtkClipboard * clipboard = gtkClipboardForTarget(tFrom);
	if (!clipboard)
		return false;
	return gtk_clipboard_wait_is_text_available(clipboard)
		|| gtk_clipboard_wait_is_image_available(clipboard)
		|| gtk_clipboard_wait_is_target_available(clipboard, gdk_atom_intern("text/html", FALSE))
		|| gtk_clipboard_wait_is_target_available(clipboard, gdk_atom_intern("text/rtf", FALSE));
#endif
}

#endif /* GTK_CHECK_VERSION(4, 0, 0) */
