/* AbiSource Application Framework
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2021 Hubert Figuière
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

/*
 * Port to Maemo Development Platform
 * Author: INdT - Renato Araujo <renato.filho@indt.org.br>
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <algorithm>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <glib.h>

#include "ut_assert.h"
#include "ut_vector.h"
#include "ut_debugmsg.h"
#include "ut_std_string.h"
#include "xap_UnixDialogHelper.h"
#include "xap_UnixDlg_MessageBox.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"

#include "xap_Strings.h"

/*****************************************************************/
XAP_Dialog * XAP_UnixDialog_MessageBox::static_constructor(XAP_DialogFactory * pFactory,
							   XAP_Dialog_Id id)
{
	XAP_UnixDialog_MessageBox * p = new XAP_UnixDialog_MessageBox(pFactory,id);
	return p;
}

XAP_UnixDialog_MessageBox::XAP_UnixDialog_MessageBox(XAP_DialogFactory * pDlgFactory,
						     XAP_Dialog_Id id)
	: XAP_Dialog_MessageBox(pDlgFactory,id)
{
}

XAP_UnixDialog_MessageBox::~XAP_UnixDialog_MessageBox(void)
{
}

/*****************************************************************/

#if GTK_CHECK_VERSION(4, 10, 0)
struct AbiAlertState
{
	GMainLoop * loop;
	int chosen;
};

static void s_abi_alert_done(GObject * source, GAsyncResult * res, gpointer user_data)
{
	auto * state = static_cast<AbiAlertState *>(user_data);
	state->chosen = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, nullptr);
	if (state->loop && g_main_loop_is_running(state->loop))
		g_main_loop_quit(state->loop);
}
#endif

void XAP_UnixDialog_MessageBox::runModal(XAP_Frame * pFrame)
{
    XAP_UnixFrameImpl * pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(pFrame->getFrameImpl());
    UT_return_if_fail(pUnixFrameImpl);

    XAP_UnixApp * pApp = static_cast<XAP_UnixApp *>(XAP_App::getApp());
    UT_return_if_fail(pApp);

    GtkWindow * toplevel = GTK_WINDOW(pUnixFrameImpl->getTopLevelWindow());

#if GTK_CHECK_VERSION(4, 10, 0)
    const XAP_StringSet * pSS = pApp->getStringSet();
    GtkAlertDialog * alert = gtk_alert_dialog_new("%s", m_message.c_str());
    gtk_alert_dialog_set_modal(alert, TRUE);
    if (!m_secondaryMessage.empty())
        gtk_alert_dialog_set_detail(alert, m_secondaryMessage.c_str());

    auto stripMnemonic = [](std::string & s) {
        s.erase(std::remove(s.begin(), s.end(), '&'), s.end());
    };
    std::string b0, b1, b2;
    const char * labels[4] = { nullptr, nullptr, nullptr, nullptr };
    XAP_Dialog_MessageBox::tAnswer answers[3] = { a_OK, a_OK, a_OK };
    int defaultBtn = 0;
    int cancelBtn = 0;

    switch (m_buttons)
    {
    case b_O:
        pSS->getValueUTF8(XAP_STRING_ID_DLG_OK, b0);
        stripMnemonic(b0);
        labels[0] = b0.empty() ? "OK" : b0.c_str();
        answers[0] = a_OK;
        defaultBtn = 0;
        cancelBtn = 0;
        break;
    case b_YN:
        pSS->getValueUTF8(XAP_STRING_ID_DLG_MB_No, b0);
        pSS->getValueUTF8(XAP_STRING_ID_DLG_MB_Yes, b1);
        stripMnemonic(b0);
        stripMnemonic(b1);
        labels[0] = b0.empty() ? "No" : b0.c_str();
        labels[1] = b1.empty() ? "Yes" : b1.c_str();
        answers[0] = a_NO;
        answers[1] = a_YES;
        defaultBtn = (m_defaultAnswer == a_YES) ? 1 : 0;
        cancelBtn = 0;
        break;
    case b_YNC:
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Exit_CloseWithoutSaving, b0);
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Cancel, b1);
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Save, b2);
        stripMnemonic(b0);
        stripMnemonic(b1);
        stripMnemonic(b2);
        labels[0] = b0.empty() ? "Close without saving" : b0.c_str();
        labels[1] = b1.empty() ? "Cancel" : b1.c_str();
        labels[2] = b2.empty() ? "Save" : b2.c_str();
        answers[0] = a_NO;
        answers[1] = a_CANCEL;
        answers[2] = a_YES;
        defaultBtn = 2;
        cancelBtn = 1;
        break;
    default:
        UT_ASSERT_NOT_REACHED();
        break;
    }

    gtk_alert_dialog_set_buttons(alert, labels);
    gtk_alert_dialog_set_default_button(alert, defaultBtn);
    gtk_alert_dialog_set_cancel_button(alert, cancelBtn);

    AbiAlertState state = { g_main_loop_new(nullptr, FALSE), -1 };
    gtk_alert_dialog_choose(alert, toplevel, nullptr, s_abi_alert_done, &state);
    g_main_loop_run(state.loop);
    g_main_loop_unref(state.loop);
    g_object_unref(alert);

    if (state.chosen >= 0 && state.chosen < 3 && labels[state.chosen] != nullptr)
        m_answer = answers[state.chosen];
    else
        m_answer = (m_buttons == b_O) ? a_OK : (m_buttons == b_YN ? a_NO : a_CANCEL);
    return;
#else
    GtkWidget * message = nullptr;
    GtkDialogFlags dflFlags = GtkDialogFlags(GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT);
    int dflResponse = GTK_RESPONSE_OK;

    switch (m_buttons)
    {
    case b_O:
	// just put up an information box
        message = abiMessageDialogNew(toplevel, dflFlags,
                                      GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                      m_message.c_str());
	break;

    case b_YN:
	// YES - NO - most certainly a question
        message = abiMessageDialogNew(toplevel, dflFlags,
                                      GTK_MESSAGE_QUESTION,
                                      GTK_BUTTONS_YES_NO,
                                      m_message.c_str());
	if (m_defaultAnswer == XAP_Dialog_MessageBox::a_YES) {
	    gtk_dialog_set_default_response(GTK_DIALOG(message), GTK_RESPONSE_YES);
	} else {
            gtk_dialog_set_default_response(GTK_DIALOG(message), GTK_RESPONSE_NO);
	}
	break;

    case b_YNC:
    {
	// YES - NO - CANCEL
	// this is only used for saving files.
        message = abiMessageDialogNew(toplevel, dflFlags,
                                      GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                      m_message.c_str());

        std::string no, cancel, save;
        const XAP_StringSet * pSS = pApp->getStringSet();
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Exit_CloseWithoutSaving, no);
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Cancel, cancel);
        pSS->getValueUTF8(XAP_STRING_ID_DLG_Save, save);
        GtkWidget* close_button = gtk_dialog_add_button(GTK_DIALOG(message),
                                                        convertMnemonics(no).c_str(),
                                                        GTK_RESPONSE_NO);
#if GTK_CHECK_VERSION(4, 0, 0)
        gtk_widget_add_css_class(close_button, "destructive-action");
#else
        gtk_style_context_add_class(gtk_widget_get_style_context(close_button),
                                     "destructive-action");
#endif

        gtk_dialog_add_button(GTK_DIALOG(message), convertMnemonics(cancel).c_str(),
                              GTK_RESPONSE_CANCEL);
        gtk_dialog_add_button(GTK_DIALOG(message), convertMnemonics(save).c_str(),
                              GTK_RESPONSE_YES);

        gtk_dialog_set_default_response (GTK_DIALOG(message),
					 GTK_RESPONSE_YES);

	break;
    }
    default:
	UT_ASSERT_NOT_REACHED();
    }

    if (!m_secondaryMessage.empty()) {
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(message),
                                                 "%s",
                                                 m_secondaryMessage.c_str());
    }
    // set the title to '', as per GNOME HIG, Section 3, Alerts
    gtk_window_set_title (GTK_WINDOW(message), "");

    UT_ASSERT(message);

    switch ( abiRunModalDialog ( GTK_DIALOG(message), pFrame,
				 this, dflResponse, true, ATK_ROLE_ALERT ) )
    {
    case GTK_RESPONSE_OK:
	m_answer = XAP_Dialog_MessageBox::a_OK;
	break;
    case GTK_RESPONSE_YES:
	m_answer = XAP_Dialog_MessageBox::a_YES;
	break;
    case GTK_RESPONSE_NO:
	m_answer = XAP_Dialog_MessageBox::a_NO;
	break;
    case GTK_RESPONSE_CANCEL:
    default:
	m_answer = XAP_Dialog_MessageBox::a_CANCEL; break;
    }
#endif
}
