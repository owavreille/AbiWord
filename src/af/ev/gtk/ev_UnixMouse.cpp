/* AbiSource Program Utilities
 * Copyright (C) 1998 AbiSource, Inc.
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

// TODO see if we need to do the GTK absolute-to-relative coordinate
// TODO trick like we did in the top ruler.

#include <algorithm>
#include <cmath>
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_types.h"
#include "ut_units.h"
#include "ev_Mouse.h"
#include "ev_UnixMouse.h"
#include "ev_EditMethod.h"
#include "ev_EditBinding.h"
#include "ev_EditEventMapper.h"
#include "xap_App.h"
#include "xav_View.h"
#include "gr_Graphics.h"

EV_UnixMouse::EV_UnixMouse(EV_EditEventMapper * pEEM)
	: EV_Mouse(pEEM)
{
}


static EV_EditModifierState s_gtk4_modifiers(GdkModifierType ev_state)
{
	EV_EditModifierState ems = 0;
	if (ev_state & GDK_SHIFT_MASK)
		ems |= EV_EMS_SHIFT;
	if (ev_state & GDK_CONTROL_MASK)
		ems |= EV_EMS_CONTROL;
	if (ev_state & GDK_ALT_MASK)
		ems |= EV_EMS_ALT;
	return ems;
}

static EV_EditMouseButton s_gtk4_button(guint ev_button)
{
	switch (ev_button) {
	case 1: return EV_EMB_BUTTON1;
	case 2: return EV_EMB_BUTTON2;
	case 3: return EV_EMB_BUTTON3;
	case 4: return EV_EMB_BUTTON4;
	case 5: return EV_EMB_BUTTON5;
	default: return 0;
	}
}

void EV_UnixMouse::mouseUp(AV_View* pView, guint button, gdouble x, gdouble y, GdkModifierType ev_state)
{
	EV_EditMethod * pEM;
	EV_EditModifierState ems = s_gtk4_modifiers(ev_state);
	EV_EditMouseButton emb = s_gtk4_button(button);
	if (!emb)
		return;

	EV_EditMouseOp mop = (m_clickState == EV_EMO_DOUBLECLICK) ? EV_EMO_DOUBLERELEASE : EV_EMO_RELEASE;
	m_clickState = 0;
	EV_EditMouseContext emc = m_contextState;

	EV_EditEventMapperResult result = m_pEEM->Mouse(emc | mop | emb | ems, &pEM);
	if (result == EV_EEMR_COMPLETE) {
		UT_ASSERT(pEM);
		UT_sint32 lx = static_cast<UT_sint32>(pView->getGraphics()->tluD(x));
		UT_sint32 ly = static_cast<UT_sint32>(pView->getGraphics()->tluD(y));
		invokeMouseMethod(pView, pEM, lx, ly);
		signal(emc | mop | emb | ems, lx, ly);
	}
}

void EV_UnixMouse::mouseClick(AV_View* pView, guint button, gint n_press, gdouble x, gdouble y, GdkModifierType ev_state, bool isTouch)
{
	EV_EditMethod * pEM;
	EV_EditModifierState state = s_gtk4_modifiers(ev_state);
	EV_EditMouseButton emb = s_gtk4_button(button);
	if (!emb)
		return;

	EV_EditMouseOp mop = 0;
	if (n_press == 1)
		mop = EV_EMO_SINGLECLICK;
	else if (n_press == 2)
		mop = EV_EMO_DOUBLECLICK;
	else if (n_press < 1)
		return;

	UT_sint32 lx = static_cast<UT_sint32>(pView->getGraphics()->tluD(x));
	UT_sint32 ly = static_cast<UT_sint32>(pView->getGraphics()->tluD(y));
	EV_EditMouseContext emc = pView->getMouseContext(lx, ly);

	if (n_press >= 3 && emb == EV_EMB_BUTTON1 && emc == EV_EMC_TEXT) {
		const char * name = (n_press >= 4) ? "selectBlock" : "selectLine";
		EV_EditMethodContainer * container = XAP_App::getApp() ? XAP_App::getApp()->getEditMethodContainer() : nullptr;
		EV_EditMethod * method = container ? container->findEditMethodByName(name) : nullptr;
		if (method) {
			m_clickState = EV_EMO_DOUBLECLICK;
			m_contextState = emc;
			invokeMouseMethod(pView, method, lx, ly);
			return;
		}
		return;
	}
	if (n_press >= 3)
		return;

	m_clickState = mop;
	m_contextState = emc;

	EV_EditEventMapperResult result = m_pEEM->Mouse(emc | mop | emb | state, &pEM);
	if (result == EV_EEMR_COMPLETE) {
		UT_ASSERT(pEM);
		invokeMouseMethod(pView, pEM, lx, ly);
		signal(emc | mop | emb | state, lx, ly);
		pView->setVisualSelectionEnabled(isTouch || getenv("ABI_TEST_TOUCH") != nullptr);
	}
}

void EV_UnixMouse::mouseMotion(AV_View* pView, gdouble x, gdouble y, GdkModifierType ev_state)
{
	EV_EditMethod * pEM;
	EV_EditModifierState ems = s_gtk4_modifiers(ev_state);
	EV_EditMouseButton emb = EV_EMB_BUTTON0;
	if (ev_state & GDK_BUTTON1_MASK)
		emb = EV_EMB_BUTTON1;
	else if (ev_state & GDK_BUTTON2_MASK)
		emb = EV_EMB_BUTTON2;
	else if (ev_state & GDK_BUTTON3_MASK)
		emb = EV_EMB_BUTTON3;

	UT_sint32 lx = static_cast<UT_sint32>(pView->getGraphics()->tluD(x));
	UT_sint32 ly = static_cast<UT_sint32>(pView->getGraphics()->tluD(y));

	EV_EditMouseOp mop = EV_EMO_DRAG;
	EV_EditMouseContext emc = m_contextState;
	if (m_clickState == 0) {
		emc = pView->getMouseContext(lx, ly);
	} else if (m_clickState == EV_EMO_DOUBLECLICK) {
		mop = EV_EMO_DOUBLEDRAG;
	}

	EV_EditEventMapperResult result = m_pEEM->Mouse(emc | mop | emb | ems, &pEM);
	if (result == EV_EEMR_COMPLETE) {
		UT_ASSERT(pEM);
		invokeMouseMethod(pView, pEM, lx, ly);
		signal(emc | mop | emb | ems, lx, ly);
	}
}

void EV_UnixMouse::mouseScroll(AV_View* pView, gdouble dx, gdouble dy, gdouble x, gdouble y, GdkModifierType ev_state)
{
	if (!pView || !pView->getGraphics())
		return;

	if (std::abs(dx) > std::abs(dy) && dx != 0.0) {
		const UT_sint32 step = pView->getGraphics()->tlu(40);
		pView->cmdScroll(dx > 0.0 ? AV_SCROLLCMD_LINERIGHT : AV_SCROLLCMD_LINELEFT,
		                 static_cast<UT_uint32>(std::max<UT_sint32>(1, static_cast<UT_sint32>(std::abs(dx) * step))));
		return;
	}

	if (dy == 0.0)
		return;

	EV_EditMethod * pEM;
	EV_EditModifierState state = s_gtk4_modifiers(ev_state);
	EV_EditMouseButton emb = (dy > 0.0) ? EV_EMB_BUTTON5 : EV_EMB_BUTTON4;
	EV_EditMouseOp mop = EV_EMO_SINGLECLICK;

	UT_sint32 lx = static_cast<UT_sint32>(pView->getGraphics()->tluD(x));
	UT_sint32 ly = static_cast<UT_sint32>(pView->getGraphics()->tluD(y));
	EV_EditMouseContext emc = pView->getMouseContext(lx, ly);

	m_clickState = 0;
	m_contextState = emc;

	EV_EditEventMapperResult result = m_pEEM->Mouse(emc | mop | emb | state, &pEM);
	if (result == EV_EEMR_COMPLETE) {
		UT_ASSERT(pEM);
		invokeMouseMethod(pView, pEM, lx, ly);
		signal(emc | mop | emb | state, lx, ly);
	}
}

