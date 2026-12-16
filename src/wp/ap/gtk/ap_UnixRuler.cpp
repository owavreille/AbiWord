/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: nil -*- */
/* AbiWord
 * Copyright (C) 1998 AbiSource, Inc.
 * Copyright (C) 2019 Hubert Figuière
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

#include "ap_UnixRuler.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"
#include "ev_EditBits.h"
#include "gr_UnixCairoGraphics.h"
#include "fv_View.h"
#include "ap_Ruler.h"

#if !GTK_CHECK_VERSION(4, 0, 0)
static void
ruler_style_context_changed (GtkWidget* /*w*/,
                             AP_UnixRuler* ruler)
{
    ruler->_ruler_style_context_changed();
}
#endif

AP_UnixRuler::AP_UnixRuler(XAP_Frame* pFrame)
    : m_wRuler(nullptr)
    , m_iBackgroundRedrawID(0)
{
#if !GTK_CHECK_VERSION(4, 0, 0)
    // change ruler color on theme change
    GtkWidget* toplevel = static_cast<XAP_UnixFrameImpl*>(pFrame->getFrameImpl())->getTopLevelWindow();
    m_iBackgroundRedrawID = g_signal_connect_after(
        G_OBJECT(toplevel), "style-updated", G_CALLBACK(ruler_style_context_changed),
        static_cast<gpointer>(this));
#else
    (void)pFrame;
#endif
}

void AP_UnixRuler::_aboutToDestroy(XAP_Frame* pFrame)
{
#if !GTK_CHECK_VERSION(4, 0, 0)
    GtkWidget* toplevel = static_cast<XAP_UnixFrameImpl*>(pFrame->getFrameImpl())->getTopLevelWindow();
    if (toplevel && g_signal_handler_is_connected(G_OBJECT(toplevel), m_iBackgroundRedrawID)) {
        g_signal_handler_disconnect(G_OBJECT(toplevel), m_iBackgroundRedrawID);
    }
#else
    (void)pFrame;
#endif
}

void AP_UnixRuler::_ruler_style_context_changed()
{
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(this);
    UT_ASSERT(ruler);
    if (ruler) {
        ruler->_refreshView();
    }
}

GtkWidget* AP_UnixRuler::_createWidget(gint w, gint h)
{
    UT_ASSERT(!m_wRuler);

    m_wRuler = gtk_drawing_area_new();

    g_object_set_data(G_OBJECT(m_wRuler), "user_data", this);
    gtk_widget_set_visible(m_wRuler, TRUE);
    gtk_widget_set_size_request(m_wRuler, w, h);

    g_signal_connect_swapped(G_OBJECT(m_wRuler), "realize",
                             G_CALLBACK(_fe::realize), this);

    g_signal_connect_swapped(G_OBJECT(m_wRuler), "unrealize",
                             G_CALLBACK(_fe::unrealize), this);

#if GTK_CHECK_VERSION(4, 0, 0)
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(m_wRuler),
                                   _fe::draw_func,
                                   static_cast<XAP_UnixCustomWidget *>(this),
                                   nullptr);
    g_signal_connect(G_OBJECT(m_wRuler), "resize",
                     G_CALLBACK(_fe::resize_cb), this);

    GtkGesture * clickGesture = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(clickGesture), 0);
    g_signal_connect(clickGesture, "pressed", G_CALLBACK(_fe::gesture_pressed), this);
    g_signal_connect(clickGesture, "released", G_CALLBACK(_fe::gesture_released), this);
    gtk_widget_add_controller(m_wRuler, GTK_EVENT_CONTROLLER(clickGesture));

    GtkEventController * motionCtrl = gtk_event_controller_motion_new();
    g_signal_connect(motionCtrl, "motion", G_CALLBACK(_fe::motion_cb), this);
    gtk_widget_add_controller(m_wRuler, motionCtrl);
#else
    gtk_widget_set_events(GTK_WIDGET(m_wRuler), (GDK_EXPOSURE_MASK |
                                                 GDK_BUTTON_PRESS_MASK |
                                                 GDK_POINTER_MOTION_MASK |
                                                 GDK_BUTTON_RELEASE_MASK |
                                                 GDK_KEY_PRESS_MASK |
                                                 GDK_KEY_RELEASE_MASK));

    g_signal_connect_swapped(G_OBJECT(m_wRuler), "draw",
                             G_CALLBACK(XAP_UnixCustomWidget::_fe::draw),
                             static_cast<XAP_UnixCustomWidget *>(this));

    g_signal_connect(G_OBJECT(m_wRuler), "button_press_event",
                     G_CALLBACK(_fe::button_press_event), nullptr);

    g_signal_connect(G_OBJECT(m_wRuler), "button_release_event",
                     G_CALLBACK(_fe::button_release_event), nullptr);

    g_signal_connect(G_OBJECT(m_wRuler), "motion_notify_event",
                     G_CALLBACK(_fe::motion_notify_event), nullptr);

    g_signal_connect(G_OBJECT(m_wRuler), "configure_event",
                     G_CALLBACK(_fe::configure_event), nullptr);
#endif

    return m_wRuler;
}

void AP_UnixRuler::_setView(AV_View* pView, GR_UnixCairoGraphics* pG)
{
    UT_ASSERT(gtk_widget_get_realized(m_wRuler));

    pG->setZoomPercentage(pView->getGraphics()->getZoomPercentage());

    GtkWidget* w = gtk_entry_new();
    g_object_ref_sink(w);
    pG->init3dColors(w);
    g_object_unref(w);
}

void AP_UnixRuler::getWidgetPosition(gint& x, gint& y) const
{
#if GTK_CHECK_VERSION(4, 0, 0)
    GtkWidget * parent = m_wRuler ? gtk_widget_get_parent(m_wRuler) : nullptr;
    graphene_point_t pt = GRAPHENE_POINT_INIT_ZERO;
    graphene_point_t origin = GRAPHENE_POINT_INIT(0.0f, 0.0f);
    if (parent && gtk_widget_compute_point(m_wRuler, parent, &origin, &pt)) {
        x = static_cast<gint>(pt.x);
        y = static_cast<gint>(pt.y);
    } else {
        x = 0;
        y = 0;
    }
#else
    gdk_window_get_position(gtk_widget_get_window(m_wRuler), &x, &y);
#endif
}

void AP_UnixRuler::_fe::realize(AP_UnixRuler* self)
{
    UT_ASSERT(!self->_getGraphics());

    GR_UnixCairoAllocInfo ai(self->m_wRuler);
    self->_setGraphics(XAP_App::getApp()->newGraphics(ai));
    UT_ASSERT(self->_getGraphics());
}

void AP_UnixRuler::_fe::unrealize(AP_UnixRuler* self)
{
    UT_ASSERT(self->_getGraphics());
    self->_deleteGraphics();
}

#if GTK_CHECK_VERSION(4, 0, 0)
static EV_EditModifierState s_ruler_gtk4_mods(GdkModifierType ev_state)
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

static EV_EditMouseButton s_ruler_gtk4_button(guint ev_button)
{
    if (ev_button == 1) return EV_EMB_BUTTON1;
    if (ev_button == 2) return EV_EMB_BUTTON2;
    if (ev_button == 3) return EV_EMB_BUTTON3;
    return 0;
}

void AP_UnixRuler::_fe::draw_func(GtkDrawingArea * area, cairo_t * cr, int width, int height, gpointer user_data)
{
    AP_UnixRuler * pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(area), "user_data"));
    auto * self = static_cast<XAP_UnixCustomWidget *>(user_data);
    if (!self)
        return;
    GR_UnixCairoGraphics * pGr = (pRuler && pRuler->_getGraphics())
        ? static_cast<GR_UnixCairoGraphics *>(pRuler->_getGraphics())
        : nullptr;
    if (!pGr) {
        UT_Rect r(0, 0, width, height);
        self->drawImmediate(&r);
        return;
    }
    if (pGr->getPaintCount() > 0) {
        pGr->markDirtyAll();
        gtk_widget_queue_draw(GTK_WIDGET(area));
        return;
    }
    const int scale = gtk_widget_get_scale_factor(GTK_WIDGET(area));
    cairo_surface_t * backing = pGr->ensureBackingStore(width, height, scale);
    if (backing) {
        UT_Rect dirtyPx;
        if (pGr->consumeDirtyRect(width, height, dirtyPx)) {
            cairo_t * bcr = cairo_create(backing);
            cairo_rectangle(bcr, dirtyPx.left, dirtyPx.top, dirtyPx.width, dirtyPx.height);
            cairo_clip(bcr);
            pGr->setCairo(bcr);
            pGr->setClipRect(nullptr);
            self->drawImmediate(&dirtyPx);
            pGr->setClipRect(nullptr);
            pGr->setCairo(nullptr);
            cairo_destroy(bcr);
        }
        cairo_set_source_surface(cr, backing, 0, 0);
        cairo_paint(cr);
    }
}

void AP_UnixRuler::_fe::resize_cb(GtkDrawingArea * area, int width, int height, gpointer /*user_data*/)
{
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler*>(g_object_get_data(G_OBJECT(area), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    if (!ruler)
        return;
    ruler->setHeight(height);
    ruler->setWidth(width);
}

void AP_UnixRuler::_fe::gesture_pressed(GtkGestureClick * gesture, gint /*n_press*/, gdouble ev_x, gdouble ev_y, gpointer /*user_data*/)
{
    GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    FV_View* pView = static_cast<FV_View *>(ruler->getFrame()->getCurrentView());
    if (!pView || pView->getPoint() == 0 || !ruler->getGraphics())
        return;

    GdkModifierType ev_state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
    guint ev_button = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture));
    auto pG = ruler->getGraphics();
    ruler->mousePress(s_ruler_gtk4_mods(ev_state), s_ruler_gtk4_button(ev_button),
                      pG->tlu(static_cast<UT_uint32>(ev_x)),
                      pG->tlu(static_cast<UT_uint32>(ev_y)));
}

void AP_UnixRuler::_fe::gesture_released(GtkGestureClick * gesture, gint /*n_press*/, gdouble ev_x, gdouble ev_y, gpointer /*user_data*/)
{
    GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    FV_View* pView = static_cast<FV_View *>(ruler->getFrame()->getCurrentView());
    if (!pView || pView->getPoint() == 0 || !ruler->getGraphics())
        return;

    GdkModifierType ev_state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(gesture));
    guint ev_button = gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(gesture));
    auto pG = ruler->getGraphics();
    ruler->mouseRelease(s_ruler_gtk4_mods(ev_state), s_ruler_gtk4_button(ev_button),
                        pG->tlu(static_cast<UT_uint32>(ev_x)),
                        pG->tlu(static_cast<UT_uint32>(ev_y)));
}

void AP_UnixRuler::_fe::motion_cb(GtkEventControllerMotion * ctrl, gdouble ev_x, gdouble ev_y, gpointer /*user_data*/)
{
    GtkWidget * w = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(ctrl));
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    XAP_Frame* pFrame = XAP_App::getApp()->getLastFocussedFrame();
    if (!pFrame)
        return;
    AV_View * pView = pFrame->getCurrentView();
    if (!pView || pView->getPoint() == 0 || !ruler->getGraphics())
        return;

    GdkModifierType ev_state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(ctrl));
    UT_uint32 x = ruler->getGraphics()->tlu(static_cast<UT_uint32>(ev_x));
    UT_uint32 y = ruler->getGraphics()->tlu(static_cast<UT_uint32>(ev_y));
    ruler->mouseMotion(s_ruler_gtk4_mods(ev_state), x, y);
    pRuler->_finishMotionEvent(x, y);
}
#else
gint AP_UnixRuler::_fe::button_press_event(GtkWidget* w, GdkEventButton* e)
{
    // a static function
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    FV_View* pView = static_cast<FV_View *>(ruler->getFrame()->getCurrentView());
    if (!pView || pView->getPoint() == 0 || !ruler->getGraphics()) {
        return 1;
    }

    // grab the mouse for the duration of the drag.
    gtk_grab_add(w);

    EV_EditModifierState ems = 0;
    EV_EditMouseButton emb = 0;

    GdkModifierType ev_state = (GdkModifierType)0;
    gdk_event_get_state((GdkEvent*)e, &ev_state);

    if (ev_state & GDK_SHIFT_MASK) {
        ems |= EV_EMS_SHIFT;
    }
    if (ev_state & GDK_CONTROL_MASK) {
        ems |= EV_EMS_CONTROL;
    }
    if (ev_state & GDK_MOD1_MASK) {
        ems |= EV_EMS_ALT;
    }

    guint ev_button = 0;
    gdk_event_get_button((GdkEvent*)e, &ev_button);

    if (1 == ev_button) {
        emb = EV_EMB_BUTTON1;
    } else if (2 == ev_button) {
        emb = EV_EMB_BUTTON2;
    } else if (3 == ev_button) {
        emb = EV_EMB_BUTTON3;
    }

    UT_DEBUGMSG(("SEVIOR: ev_button = %x \n",ev_button));
    gdouble ev_x, ev_y;
    ev_x = ev_y = 0.0f;
    gdk_event_get_coords((GdkEvent*)e, &ev_x, &ev_y);

    auto pG = ruler->getGraphics();
    ruler->mousePress(ems, emb,
                       pG->tlu(static_cast<UT_uint32>(ev_x)),
                       pG->tlu(static_cast<UT_uint32>(ev_y)));
    return 1;
}

gint AP_UnixRuler::_fe::button_release_event(GtkWidget* w, GdkEventButton* e)
{
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler*>(g_object_get_data(G_OBJECT(w), "user_data"));
    UT_ASSERT(pRuler);
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    EV_EditModifierState ems = 0;
    EV_EditMouseButton emb = 0;

    FV_View* pView = static_cast<FV_View*>(ruler->getFrame()->getCurrentView());
    if (!pView || pView->getPoint() == 0 || !ruler->getGraphics()) {
        return 1;
    }

    GdkModifierType ev_state = (GdkModifierType)0;
    gdk_event_get_state((GdkEvent*)e, &ev_state);

    if (ev_state & GDK_SHIFT_MASK) {
        ems |= EV_EMS_SHIFT;
    }
    if (ev_state & GDK_CONTROL_MASK) {
        ems |= EV_EMS_CONTROL;
    }
    if (ev_state & GDK_MOD1_MASK) {
        ems |= EV_EMS_ALT;
    }

    guint ev_button = 0;
    gdk_event_get_button((GdkEvent*)e, &ev_button);

    if (1 == ev_button) {
        emb = EV_EMB_BUTTON1;
    } else if (2 == ev_button) {
        emb = EV_EMB_BUTTON2;
    } else if (3 == ev_button) {
        emb = EV_EMB_BUTTON3;
    }

    gdouble ev_x, ev_y;
    ev_x = ev_y = 0.0f;
    gdk_event_get_coords((GdkEvent*)e, &ev_x, &ev_y);
    auto pG = ruler->getGraphics();
    ruler->mouseRelease(ems, emb,
                         pG->tlu(static_cast<UT_uint32>(ev_x)),
                         pG->tlu(static_cast<UT_uint32>(ev_y)));

    // release the mouse after we are done.
    gtk_grab_remove(w);

    return 1;
}

gint AP_UnixRuler::_fe::configure_event(GtkWidget* w, GdkEventConfigure * e)
{
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler*>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_nonnull_or_return(ruler, 0);

    // nb: we'd convert here, but we can't: have no graphics class!
    ruler->setHeight(e->height);
    ruler->setWidth(e->width);

    return 1;
}

gint AP_UnixRuler::_fe::motion_notify_event(GtkWidget* w, GdkEventMotion* e)
{
    AP_UnixRuler* pRuler = static_cast<AP_UnixRuler *>(g_object_get_data(G_OBJECT(w), "user_data"));
    AP_Ruler* ruler = dynamic_cast<AP_Ruler*>(pRuler);
    UT_ASSERT(ruler);

    XAP_App* pApp = XAP_App::getApp();
    XAP_Frame* pFrame = pApp->getLastFocussedFrame();
    if (pFrame == nullptr) {
        return 1;
    }

    AV_View * pView = pFrame->getCurrentView();
    if(pView == nullptr || pView->getPoint() == 0 || !ruler->getGraphics()) {
        return 1;
    }

    EV_EditModifierState ems = 0;

    GdkModifierType ev_state = (GdkModifierType)0;
    gdk_event_get_state((GdkEvent*)e, &ev_state);

    if (ev_state & GDK_SHIFT_MASK) {
        ems |= EV_EMS_SHIFT;
    }
    if (ev_state & GDK_CONTROL_MASK) {
        ems |= EV_EMS_CONTROL;
    }
    if (ev_state & GDK_MOD1_MASK) {
        ems |= EV_EMS_ALT;
    }

    // Map the mouse into coordinates relative to our window.
    gdouble ev_x, ev_y;
    ev_x = ev_y = 0.0f;
    gdk_event_get_coords((GdkEvent*)e, &ev_x, &ev_y);

    UT_uint32 x = ruler->getGraphics()->tlu(static_cast<UT_uint32>(ev_x));
    UT_uint32 y = ruler->getGraphics()->tlu(static_cast<UT_uint32>(ev_y));
    ruler->mouseMotion(ems, x, y);
    pRuler->_finishMotionEvent(x, y);

    return 1;
}

gint AP_UnixRuler::_fe::key_press_event(GtkWidget* /*w*/, GdkEventKey* /* e */)
{
    return 1;
}

gint AP_UnixRuler::_fe::delete_event(GtkWidget * /* w */, GdkEvent * /*event*/, gpointer /*data*/)
{
    return 1;
}
#endif /* GTK_CHECK_VERSION(4, 0, 0) */

void AP_UnixRuler::_fe::destroy(GtkWidget * /*widget*/, gpointer /*data*/)
{
}
