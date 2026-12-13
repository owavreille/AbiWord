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

#pragma once

#include <gtk/gtk.h>

#include "ut_types.h"
#include "ev_Mouse.h"
#include "ev_EditBits.h"

/*****************************************************************/

class EV_UnixMouse : public EV_Mouse
{
public:
	EV_UnixMouse(EV_EditEventMapper * pEEM);

#if GTK_CHECK_VERSION(4, 0, 0)
	void mouseClick(AV_View* pView, guint button, gint n_press, gdouble x, gdouble y, GdkModifierType ev_state, bool isTouch = false);
	void mouseUp(AV_View* pView, guint button, gdouble x, gdouble y, GdkModifierType ev_state);
	void mouseMotion(AV_View* pView, gdouble x, gdouble y, GdkModifierType ev_state);
	void mouseScroll(AV_View* pView, gdouble dx, gdouble dy, gdouble x, gdouble y, GdkModifierType ev_state);
#else
	void mouseClick(AV_View* pView, GdkEventButton* e);
	void mouseUp(AV_View* pView, GdkEventButton* e);
	void mouseMotion(AV_View* pView, GdkEventMotion *event);
	void mouseScroll(AV_View* pView, GdkEventScroll *e);
#endif

protected:
};
