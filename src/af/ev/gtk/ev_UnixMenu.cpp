/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:t -*- */
/* AbiSource Program Utilities
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2019-2025 Hubert Figuière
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

#include <gtk/gtk.h>

#include <gdk/gdkkeysyms.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <stack>
#include "ut_types.h"
#include "ut_string.h"
#include "ut_string_class.h"
#include "ut_std_vector.h"
#include "ut_debugmsg.h"
#include "xap_Types.h"
#include "ev_UnixMenu.h"
#include "ev_UnixMenuBar.h"
#include "ev_UnixMenuPopup.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"
#include "ev_UnixKeyboard.h"
#include "ev_Menu_Layouts.h"
#include "ev_Menu_Actions.h"
#include "ev_Menu_Labels.h"
#include "ev_EditEventMapper.h"
#include "xap_UnixDialogHelper.h"
#include "ap_Menu_Id.h"
// hack, icons are in wp
#include "ap_UnixStockIcons.h"


#include <string>

static std::string s_extractTabAccel(const char * src)
{
	if (!src)
		return std::string();
	const char * tab = strchr(src, '\t');
	return tab ? std::string(tab + 1) : std::string();
}

static std::string s_abiAccelToGtk4(const std::string & abiAccel)
{
	if (abiAccel.empty())
		return std::string();
	std::string out;
	std::size_t pos = 0;
	while (pos < abiAccel.size()) {
		std::size_t plus = abiAccel.find('+', pos);
		std::string tok = (plus == std::string::npos)
			? abiAccel.substr(pos)
			: abiAccel.substr(pos, plus - pos);
		if (plus != std::string::npos) {
			if (tok == "Ctrl" || tok == "Control")
				out += "<Primary>";
			else if (tok == "Shift")
				out += "<Shift>";
			else if (tok == "Alt")
				out += "<Alt>";
			else
				out += "<" + tok + ">";
			pos = plus + 1;
		} else {
			if (tok.size() == 1 && tok[0] >= 'A' && tok[0] <= 'Z')
				tok[0] = static_cast<char>(tok[0] - 'A' + 'a');
			else if (tok == "Del")
				tok = "Delete";
			else if (tok == "Ins")
				tok = "Insert";
			else if (tok == "Esc")
				tok = "Escape";
			else if (tok == "PgUp")
				tok = "Page_Up";
			else if (tok == "PgDn")
				tok = "Page_Down";
			out += tok;
			break;
		}
	}
	return out;
}

static std::string s_menuLabelToGtk4(const char * src, bool raisesDialog)
{
	if (!src)
		return std::string();
	std::string out(src);
	// Convert AbiWord '&' mnemonic markers to GTK '_' mnemonics (and strip tabs/accel text).
	std::size_t tabPos = out.find('\t');
	if (tabPos != std::string::npos)
		out.erase(tabPos);
	if (raisesDialog) {
		if (out.size() < 3 || out.compare(out.size() - 3, 3, "...") != 0)
			out += "...";
	}
	convertMnemonics(out);
	return out;
}

static std::string s_lookupGtk4Accel(XAP_UnixApp * pUnixApp,
                                     const EV_Menu_Action * pAction,
                                     const char * rawLabel)
{
	std::string tabAccel = s_extractTabAccel(rawLabel);
	if (!tabAccel.empty())
		return s_abiAccelToGtk4(tabAccel);
	if (!pUnixApp || !pAction)
		return std::string();
	const char * szMethodName = pAction->getMethodName();
	if (!szMethodName)
		return std::string();
	const EV_EditMethodContainer * pEMC = pUnixApp->getEditMethodContainer();
	const EV_EditEventMapper * pEEM = pUnixApp->getEditEventMapper();
	if (!pEMC || !pEEM)
		return std::string();
	EV_EditMethod * pEM = pEMC->findEditMethodByName(szMethodName);
	if (!pEM)
		return std::string();
	const char * shortcut = pEEM->getShortcutFor(pEM);
	if (!shortcut || !*shortcut)
		return std::string();
	return s_abiAccelToGtk4(shortcut);
}

static void s_gtk4_menu_action_activated(GSimpleAction * action, GVariant * /*param*/, gpointer user_data)
{
	auto * pMenu = static_cast<EV_UnixMenu *>(user_data);
	const char * name = g_action_get_name(G_ACTION(action));
	if (!pMenu || !name || name[0] != 'm')
		return;
	XAP_Menu_Id id = static_cast<XAP_Menu_Id>(strtoul(name + 1, nullptr, 10));
	pMenu->menuEvent(id);
}

EV_UnixMenu::EV_UnixMenu(XAP_UnixApp * pUnixApp,
                         XAP_Frame * pFrame,
                         const char * szMenuLayoutName,
                         const char * szMenuLabelSetName)
	: EV_Menu(pUnixApp, pUnixApp->getEditMethodContainer(), szMenuLayoutName, szMenuLabelSetName),
	  m_pUnixApp(pUnixApp),
	  m_pFrame(pFrame),
	  m_gMenu(nullptr),
	  m_actionGroup(g_simple_action_group_new())
{
}

EV_UnixMenu::~EV_UnixMenu()
{
	if (m_actionGroup) {
		gchar ** names = g_action_group_list_actions(G_ACTION_GROUP(m_actionGroup));
		if (names) {
			for (gsize i = 0; names[i]; ++i) {
				GAction * act = g_action_map_lookup_action(G_ACTION_MAP(m_actionGroup), names[i]);
				if (act)
					g_signal_handlers_disconnect_by_data(act, this);
			}
			g_strfreev(names);
		}
	}
	g_clear_object(&m_gMenu);
	g_clear_object(&m_actionGroup);
}

XAP_Frame * EV_UnixMenu::getFrame() const
{
	return m_pFrame;
}

bool EV_UnixMenu::menuEvent(XAP_Menu_Id id) const
{
	const EV_Menu_ActionSet * pMenuActionSet = m_pUnixApp->getMenuActionSet();
	UT_return_val_if_fail(pMenuActionSet, false);

	const EV_Menu_Action * pAction = pMenuActionSet->getAction(id);
	UT_return_val_if_fail(pAction, false);

	const char * szMethodName = pAction->getMethodName();
	if (!szMethodName)
		return false;

	const EV_EditMethodContainer * pEMC = m_pUnixApp->getEditMethodContainer();
	UT_return_val_if_fail(pEMC, false);

	EV_EditMethod * pEM = pEMC->findEditMethodByName(szMethodName);
	UT_return_val_if_fail(pEM, false);

	UT_String script_name(pAction->getScriptName());
	return invokeMenuMethod(m_pFrame->getCurrentView(), pEM, script_name);
}

GMenu * EV_UnixMenu::_buildGMenu(bool /*isPopup*/)
{
	GMenu * root = g_menu_new();
	std::stack<GMenu *> menuStack;
	std::stack<GMenu *> sectionStack;
	menuStack.push(root);
	sectionStack.push(nullptr);

	const EV_Menu_ActionSet * pMenuActionSet = m_pUnixApp->getMenuActionSet();
	UT_uint32 nrLabelItemsInLayout = m_pMenuLayout->getLayoutItemCount();
	AV_View * pView = m_pFrame ? m_pFrame->getCurrentView() : nullptr;

	for (UT_uint32 k = 0; k < nrLabelItemsInLayout; ++k) {
		EV_Menu_LayoutItem * pLayoutItem = m_pMenuLayout->getLayoutItem(k);
		XAP_Menu_Id id = pLayoutItem->getMenuId();
		const EV_Menu_Action * pAction = pMenuActionSet->getAction(id);
		const EV_Menu_Label * pLabel = m_pMenuLabelSet->getLabel(id);

		switch (pLayoutItem->getMenuLayoutFlags()) {
		case EV_MLF_Normal: {
			if (!pLabel || !pAction)
				break;
			const char * szLabel = pAction->hasDynamicLabel()
				? pAction->getDynamicLabel(pLabel)
				: pLabel->getMenuLabel();
			if (!szLabel || !*szLabel)
				break;
			std::string label = s_menuLabelToGtk4(szLabel, pAction->raisesDialog());
			if (label.empty())
				break;
			std::string actionName = "m" + std::to_string(static_cast<unsigned long>(id));
			EV_Menu_ItemState state = EV_MIS_ZERO;
			if (pView && pAction->hasGetStateFunction())
				state = pAction->getMenuItemState(pView);
			const bool isToggle = pAction->isCheckable() || pAction->isRadio();
			const bool isChecked = (state & EV_MIS_Toggled) != 0;
			const bool isEnabled = (state & EV_MIS_Gray) == 0;

			GAction * existing = g_action_map_lookup_action(G_ACTION_MAP(m_actionGroup), actionName.c_str());
			if (!existing) {
				GSimpleAction * act = isToggle
					? g_simple_action_new_stateful(actionName.c_str(), nullptr, g_variant_new_boolean(isChecked))
					: g_simple_action_new(actionName.c_str(), nullptr);
				g_simple_action_set_enabled(act, isEnabled);
				g_signal_connect(act, "activate", G_CALLBACK(s_gtk4_menu_action_activated), this);
				g_action_map_add_action(G_ACTION_MAP(m_actionGroup), G_ACTION(act));
				g_object_unref(act);
			} else {
				g_simple_action_set_enabled(G_SIMPLE_ACTION(existing), isEnabled);
				if (isToggle && g_action_get_state_type(existing))
					g_simple_action_set_state(G_SIMPLE_ACTION(existing), g_variant_new_boolean(isChecked));
			}

			std::string fullAction = "abi." + actionName;
			GMenuItem * item = g_menu_item_new(label.c_str(), fullAction.c_str());
			std::string gtkAccel = s_lookupGtk4Accel(m_pUnixApp, pAction, szLabel);
			if (!gtkAccel.empty())
				g_menu_item_set_attribute(item, "accel", "s", gtkAccel.c_str());
			GMenu * target = sectionStack.top() ? sectionStack.top() : menuStack.top();
			g_menu_append_item(target, item);
			g_object_unref(item);
			break;
		}
		case EV_MLF_BeginSubMenu: {
			const char * szSubLabel = nullptr;
			if (pLabel) {
				szSubLabel = (pAction && pAction->hasDynamicLabel())
					? pAction->getDynamicLabel(pLabel)
					: pLabel->getMenuLabel();
			}
			std::string label = s_menuLabelToGtk4(szSubLabel, false);
			GMenu * sub = g_menu_new();
			GMenu * target = sectionStack.top() ? sectionStack.top() : menuStack.top();
			g_menu_append_submenu(target, label.c_str(), G_MENU_MODEL(sub));
			menuStack.push(sub);
			GMenu * sec = g_menu_new();
			g_menu_append_section(sub, nullptr, G_MENU_MODEL(sec));
			sectionStack.push(sec);
			g_object_unref(sub);
			g_object_unref(sec);
			break;
		}
		case EV_MLF_EndSubMenu:
			if (menuStack.size() > 1) {
				menuStack.pop();
				sectionStack.pop();
			}
			break;
		case EV_MLF_Separator:
			if (menuStack.size() > 1 && sectionStack.top() &&
			    g_menu_model_get_n_items(G_MENU_MODEL(sectionStack.top())) > 0) {
				GMenu * sec = g_menu_new();
				g_menu_append_section(menuStack.top(), nullptr, G_MENU_MODEL(sec));
				sectionStack.top() = sec;
				g_object_unref(sec);
			}
			break;
		default:
			break;
		}
	}

	return root;
}

bool EV_UnixMenu::synthesizeMenu(GtkWidget * /*wMenuRoot*/, bool isPopup)
{
	g_clear_object(&m_gMenu);
	m_gMenu = _buildGMenu(isPopup);
	if (!isPopup && m_pFrame) {
		auto * pFrameImpl = static_cast<XAP_UnixFrameImpl *>(m_pFrame->getFrameImpl());
		if (pFrameImpl && pFrameImpl->getTopLevelWindow()) {
			gtk_widget_insert_action_group(pFrameImpl->getTopLevelWindow(), "abi", G_ACTION_GROUP(m_actionGroup));
		}
	}
	return m_gMenu != nullptr;
}

bool EV_UnixMenu::_refreshMenu(AV_View * pView, GtkWidget * wMenuRoot)
{
	if (!m_actionGroup || !m_pUnixApp || !m_pMenuLayout)
		return true;

	const EV_Menu_ActionSet * pMenuActionSet = m_pUnixApp->getMenuActionSet();
	if (!pMenuActionSet)
		return true;

	const UT_uint32 count = m_pMenuLayout->getLayoutItemCount();
	for (UT_uint32 k = 0; k < count; ++k) {
		EV_Menu_LayoutItem * pLayoutItem = m_pMenuLayout->getLayoutItem(k);
		if (pLayoutItem->getMenuLayoutFlags() != EV_MLF_Normal)
			continue;
		XAP_Menu_Id id = pLayoutItem->getMenuId();
		const EV_Menu_Action * pAction = pMenuActionSet->getAction(id);
		if (!pAction || !pAction->hasGetStateFunction())
			continue;
		std::string actionName = "m" + std::to_string(static_cast<unsigned long>(id));
		GAction * act = g_action_map_lookup_action(G_ACTION_MAP(m_actionGroup), actionName.c_str());
		if (!act)
			continue;
		EV_Menu_ItemState state = pView ? pAction->getMenuItemState(pView) : EV_MIS_ZERO;
		g_simple_action_set_enabled(G_SIMPLE_ACTION(act), (state & EV_MIS_Gray) == 0);
		if ((pAction->isCheckable() || pAction->isRadio()) && g_action_get_state_type(act))
			g_simple_action_set_state(G_SIMPLE_ACTION(act), g_variant_new_boolean((state & EV_MIS_Toggled) != 0));
	}

	// Never replace the GMenuModel of an active GtkPopoverMenuBar during refresh:
	// doing so destroys/recreates all child popovers and causes menu flicker when
	// moving rapidly across top-level menus. Updating GSimpleAction enabled/state
	// above is reflected live by GTK 4 without rebuilding the menu bar.
	if (wMenuRoot && GTK_IS_POPOVER_MENU(wMenuRoot) && !gtk_widget_get_visible(wMenuRoot)) {
		g_clear_object(&m_gMenu);
		m_gMenu = _buildGMenu(true);
		gtk_popover_menu_set_menu_model(GTK_POPOVER_MENU(wMenuRoot), G_MENU_MODEL(m_gMenu));
	}
	return true;
}

bool EV_UnixMenu::_isItemPresent(XAP_Menu_Id id) const
{
	std::string actionName = "m" + std::to_string(static_cast<unsigned long>(id));
	return m_actionGroup && g_action_map_lookup_action(G_ACTION_MAP(m_actionGroup), actionName.c_str()) != nullptr;
}

bool EV_UnixMenu::_doAddMenuItem(UT_uint32 /*layout_pos*/)
{
	return true;
}

EV_UnixMenuBar::EV_UnixMenuBar(XAP_UnixApp * pUnixApp,
                               XAP_Frame * pFrame,
                               const char * szMenuLayoutName,
                               const char * szMenuLabelSetName)
	: EV_UnixMenu(pUnixApp, pFrame, szMenuLayoutName, szMenuLabelSetName),
	  m_wMenuBar(nullptr)
{
}

EV_UnixMenuBar::~EV_UnixMenuBar()
{
}

void EV_UnixMenuBar::destroy(void)
{
	if (m_wMenuBar) {
		abi_gtk_widget_destroy(m_wMenuBar);
		m_wMenuBar = nullptr;
	}
}

static void s_ensure_menu_css()
{
	static bool installed = false;
	if (installed)
		return;
	GdkDisplay * display = gdk_display_get_default();
	if (!display)
		return;
	installed = true;
	GtkCssProvider * provider = gtk_css_provider_new();
	const char * css =
		"menubar > item { padding: 2px 8px; }\n"
		"popover.menu contents { padding: 2px 4px; }\n"
		"popover.menu modelbutton { padding: 2px 8px; min-height: 0; }\n"
		"popover.menu modelbutton accelerator { margin-left: 12px; }\n"
		"dropdown > popover.menu.background > contents { padding: 8px; }\n"
		"dropdown popover listview > row { padding: 4px 10px; }\n"
		"popover.background:not(.menu):not(.abi-handle) > contents { padding: 12px; }\n";
	gtk_css_provider_load_from_string(provider, css);
	gtk_style_context_add_provider_for_display(
		display,
		GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
}

bool EV_UnixMenuBar::synthesizeMenuBar()
{
	s_ensure_menu_css();
	if (!synthesizeMenu(nullptr, false))
		return false;
	m_wMenuBar = gtk_popover_menu_bar_new_from_model(G_MENU_MODEL(m_gMenu));
	GtkWidget * wVBox = static_cast<XAP_UnixFrameImpl *>(m_pFrame->getFrameImpl())->getVBoxWidget();
	if (wVBox) {
		abi_gtk_box_prepend(GTK_BOX(wVBox), m_wMenuBar);
	}
	return true;
}

bool EV_UnixMenuBar::rebuildMenuBar()
{
	destroy();
	return synthesizeMenuBar();
}

bool EV_UnixMenuBar::refreshMenu(AV_View * pView)
{
	return _refreshMenu(pView, m_wMenuBar);
}

EV_UnixMenuPopup::EV_UnixMenuPopup(XAP_UnixApp * pUnixApp,
                                   XAP_Frame * pFrame,
                                   const char * szMenuLayoutName,
                                   const char * szMenuLabelSetName)
	: EV_UnixMenu(pUnixApp, pFrame, szMenuLayoutName, szMenuLabelSetName),
	  m_wMenuPopup(nullptr)
{
}

EV_UnixMenuPopup::~EV_UnixMenuPopup(void)
{
	if (m_wMenuPopup) {
		gtk_widget_insert_action_group(m_wMenuPopup, "abi", nullptr);
		if (gtk_widget_get_parent(m_wMenuPopup))
			gtk_widget_unparent(m_wMenuPopup);
		g_object_unref(m_wMenuPopup);
		m_wMenuPopup = nullptr;
	}
}

bool EV_UnixMenuPopup::synthesizeMenuPopup(void)
{
	if (!synthesizeMenu(nullptr, true))
		return false;
	m_wMenuPopup = gtk_popover_menu_new_from_model(G_MENU_MODEL(m_gMenu));
	if (!m_wMenuPopup)
		return false;
	g_object_ref_sink(m_wMenuPopup);
	gtk_widget_insert_action_group(m_wMenuPopup, "abi", G_ACTION_GROUP(m_actionGroup));
	return true;
}

bool EV_UnixMenuPopup::refreshMenu(AV_View * pView)
{
	return _refreshMenu(pView, m_wMenuPopup);
}

GtkWidget * EV_UnixMenuPopup::getMenuHandle(void) const
{
	return m_wMenuPopup;
}

