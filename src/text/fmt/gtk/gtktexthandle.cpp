/* GTK - The GIMP Toolkit
 * Copyright © 2012 Carlos Garnacho <carlosg@gnome.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

#include "gtktexthandleprivate.h"
#include <gtk/gtk.h>


#include <cmath>

enum: uint8_t {
  HANDLE_DRAGGED_4,
  DRAG_FINISHED_4,
  LAST_SIGNAL_4
};

struct HandlePopover
{
  GtkWidget *popover;
  GdkRectangle pointing_to;
  gdouble drag_start_x;
  gdouble drag_start_y;
  guint dragged : 1;
  guint mode_visible : 1;
  guint user_visible : 1;
  guint has_point : 1;
};

struct FvTextHandlePrivate
{
  HandlePopover handles[2];
  GtkWidget *parent;
  guint mode : 2;
};

G_DEFINE_TYPE_WITH_PRIVATE(FvTextHandle, _fv_text_handle, G_TYPE_OBJECT)

static guint signals_4[LAST_SIGNAL_4] = { 0 };

static void
_fv_text_handle4_draw (GtkDrawingArea * /*area*/,
                       cairo_t        *cr,
                       int             width,
                       int             height,
                       gpointer        /*user_data*/)
{
  const double cx = width / 2.0;
  const double cy = height / 2.0;
  const double r = (width < height ? width : height) * 0.35;
  cairo_set_source_rgba (cr, 0.21, 0.52, 0.89, 0.9);
  cairo_arc (cr, cx, cy, r, 0.0, 2.0 * M_PI);
  cairo_fill (cr);
}

static void
_fv_text_handle4_drag_begin (GtkGestureDrag * /*gesture*/,
                             gdouble         /*start_x*/,
                             gdouble         /*start_y*/,
                             gpointer        user_data)
{
  FvTextHandle *handle = FV_TEXT_HANDLE (g_object_get_data (G_OBJECT (user_data), "fv-handle"));
  const int pos = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (user_data), "fv-pos"));
  if (!handle || pos < 0 || pos > 1)
    return;
  HandlePopover *hp = &handle->priv->handles[pos];
  hp->dragged = TRUE;
  hp->drag_start_x = hp->pointing_to.x;
  hp->drag_start_y = hp->pointing_to.y + hp->pointing_to.height / 2.0;
}

static void
_fv_text_handle4_drag_update (GtkGestureDrag * /*gesture*/,
                              gdouble         offset_x,
                              gdouble         offset_y,
                              gpointer        user_data)
{
  FvTextHandle *handle = FV_TEXT_HANDLE (g_object_get_data (G_OBJECT (user_data), "fv-handle"));
  const int pos = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (user_data), "fv-pos"));
  if (!handle || pos < 0 || pos > 1)
    return;
  HandlePopover *hp = &handle->priv->handles[pos];
  const gint nx = static_cast<gint>(hp->drag_start_x + offset_x);
  const gint ny = static_cast<gint>(hp->drag_start_y + offset_y);
  g_signal_emit (handle, signals_4[HANDLE_DRAGGED_4], 0, pos, nx, ny);
}

static void
_fv_text_handle4_drag_end (GtkGestureDrag * /*gesture*/,
                           gdouble         /*offset_x*/,
                           gdouble         /*offset_y*/,
                           gpointer        user_data)
{
  FvTextHandle *handle = FV_TEXT_HANDLE (g_object_get_data (G_OBJECT (user_data), "fv-handle"));
  const int pos = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (user_data), "fv-pos"));
  if (!handle || pos < 0 || pos > 1)
    return;
  handle->priv->handles[pos].dragged = FALSE;
  g_signal_emit (handle, signals_4[DRAG_FINISHED_4], 0, pos);
}

static void
_fv_text_handle4_ensure_popover (FvTextHandle         *handle,
                                 FvTextHandlePosition  pos)
{
  FvTextHandlePrivate *priv = handle->priv;
  HandlePopover *hp = &priv->handles[pos];
  if (hp->popover || !priv->parent)
    return;

  GtkWidget *popover = gtk_popover_new ();
  gtk_widget_add_css_class (popover, "abi-handle");
  gtk_popover_set_autohide (GTK_POPOVER (popover), FALSE);
  gtk_popover_set_has_arrow (GTK_POPOVER (popover), TRUE);
  gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_BOTTOM);

  GtkWidget *area = gtk_drawing_area_new ();
  gtk_drawing_area_set_content_width (GTK_DRAWING_AREA (area), 20);
  gtk_drawing_area_set_content_height (GTK_DRAWING_AREA (area), 20);
  gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (area), _fv_text_handle4_draw, nullptr, nullptr);

  g_object_set_data (G_OBJECT (area), "fv-handle", handle);
  g_object_set_data (G_OBJECT (area), "fv-pos", GINT_TO_POINTER (pos));

  GtkGesture *drag = gtk_gesture_drag_new ();
  g_signal_connect (drag, "drag-begin", G_CALLBACK (_fv_text_handle4_drag_begin), area);
  g_signal_connect (drag, "drag-update", G_CALLBACK (_fv_text_handle4_drag_update), area);
  g_signal_connect (drag, "drag-end", G_CALLBACK (_fv_text_handle4_drag_end), area);
  gtk_widget_add_controller (area, GTK_EVENT_CONTROLLER (drag));

  gtk_popover_set_child (GTK_POPOVER (popover), area);
  gtk_widget_set_parent (popover, priv->parent);
  hp->popover = popover;
}

static void
_fv_text_handle4_update_visibility (FvTextHandle         *handle,
                                    FvTextHandlePosition  pos)
{
  FvTextHandlePrivate *priv = handle->priv;
  HandlePopover *hp = &priv->handles[pos];
  const gboolean should_show = hp->mode_visible && hp->user_visible && hp->has_point
                               && priv->parent && gtk_widget_get_mapped (priv->parent);
  if (should_show)
  {
    _fv_text_handle4_ensure_popover (handle, pos);
    if (hp->popover)
    {
      gtk_popover_set_pointing_to (GTK_POPOVER (hp->popover), &hp->pointing_to);
      gtk_popover_popup (GTK_POPOVER (hp->popover));
    }
  }
  else if (hp->popover)
  {
    gtk_popover_popdown (GTK_POPOVER (hp->popover));
  }
}

static void
_fv_text_handle4_dispose (GObject *object)
{
  FvTextHandle *handle = FV_TEXT_HANDLE (object);
  FvTextHandlePrivate *priv = handle->priv;
  for (int i = 0; i < 2; ++i)
  {
    if (priv->handles[i].popover)
    {
      gtk_widget_unparent (priv->handles[i].popover);
      priv->handles[i].popover = nullptr;
    }
  }
  if (priv->parent)
  {
    g_object_remove_weak_pointer (G_OBJECT (priv->parent),
                                  reinterpret_cast<gpointer *>(&priv->parent));
    priv->parent = nullptr;
  }
  G_OBJECT_CLASS (_fv_text_handle_parent_class)->dispose (object);
}

static void
_fv_text_handle_class_init (FvTextHandleClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  object_class->dispose = _fv_text_handle4_dispose;

  signals_4[HANDLE_DRAGGED_4] =
    g_signal_new ("handle-dragged",
                  G_OBJECT_CLASS_TYPE (object_class),
                  G_SIGNAL_RUN_LAST,
                  G_STRUCT_OFFSET (FvTextHandleClass, handle_dragged),
                  nullptr, nullptr,
                  g_cclosure_marshal_generic,
                  G_TYPE_NONE, 3,
                  G_TYPE_INT, G_TYPE_INT, G_TYPE_INT);
  signals_4[DRAG_FINISHED_4] =
    g_signal_new ("drag-finished",
                  G_OBJECT_CLASS_TYPE (object_class),
                  G_SIGNAL_RUN_LAST, 0,
                  nullptr, nullptr,
                  g_cclosure_marshal_VOID__INT,
                  G_TYPE_NONE, 1, G_TYPE_INT);
}

static void
_fv_text_handle_init (FvTextHandle *handle)
{
  handle->priv = static_cast<FvTextHandlePrivate*>(_fv_text_handle_get_instance_private (handle));
  handle->priv->mode = FV_TEXT_HANDLE_MODE_NONE;
  handle->priv->parent = nullptr;
}

FvTextHandle *
_fv_text_handle_new (GtkWidget *parent)
{
  FvTextHandle *handle = FV_TEXT_HANDLE (g_object_new (FV_TYPE_TEXT_HANDLE, nullptr));
  if (parent)
  {
    handle->priv->parent = parent;
    g_object_add_weak_pointer (G_OBJECT (parent),
                               reinterpret_cast<gpointer *>(&handle->priv->parent));
  }
  return handle;
}

void
_fv_text_handle_set_mode (FvTextHandle     *handle,
                          FvTextHandleMode  mode)
{
  g_return_if_fail (FV_IS_TEXT_HANDLE (handle));
  FvTextHandlePrivate *priv = handle->priv;
  if (priv->mode == mode)
    return;
  priv->mode = mode;

  switch (mode)
  {
    case FV_TEXT_HANDLE_MODE_CURSOR:
      priv->handles[FV_TEXT_HANDLE_POSITION_CURSOR].mode_visible = TRUE;
      priv->handles[FV_TEXT_HANDLE_POSITION_SELECTION_START].mode_visible = FALSE;
      break;
    case FV_TEXT_HANDLE_MODE_SELECTION:
      priv->handles[FV_TEXT_HANDLE_POSITION_SELECTION_START].mode_visible = TRUE;
      priv->handles[FV_TEXT_HANDLE_POSITION_SELECTION_END].mode_visible = TRUE;
      break;
    case FV_TEXT_HANDLE_MODE_NONE:
    default:
      priv->handles[FV_TEXT_HANDLE_POSITION_SELECTION_START].mode_visible = FALSE;
      priv->handles[FV_TEXT_HANDLE_POSITION_SELECTION_END].mode_visible = FALSE;
      break;
  }

  _fv_text_handle4_update_visibility (handle, FV_TEXT_HANDLE_POSITION_SELECTION_START);
  _fv_text_handle4_update_visibility (handle, FV_TEXT_HANDLE_POSITION_SELECTION_END);
}

FvTextHandleMode
_fv_text_handle_get_mode (FvTextHandle *handle)
{
  g_return_val_if_fail (FV_IS_TEXT_HANDLE (handle), FV_TEXT_HANDLE_MODE_NONE);
  return static_cast<FvTextHandleMode>(handle->priv->mode);
}

void
_fv_text_handle_set_position (FvTextHandle         *handle,
                              FvTextHandlePosition  pos,
                              GdkRectangle         *rect)
{
  g_return_if_fail (FV_IS_TEXT_HANDLE (handle));
  g_return_if_fail (rect != nullptr);
  pos = CLAMP (pos, FV_TEXT_HANDLE_POSITION_CURSOR, FV_TEXT_HANDLE_POSITION_SELECTION_START);
  FvTextHandlePrivate *priv = handle->priv;
  if (priv->mode == FV_TEXT_HANDLE_MODE_NONE ||
      (priv->mode == FV_TEXT_HANDLE_MODE_CURSOR && pos != FV_TEXT_HANDLE_POSITION_CURSOR))
    return;

  priv->handles[pos].pointing_to = *rect;
  priv->handles[pos].has_point = TRUE;
  _fv_text_handle4_update_visibility (handle, pos);
}

void
_fv_text_handle_set_visible (FvTextHandle         *handle,
                             FvTextHandlePosition  pos,
                             gboolean              visible)
{
  g_return_if_fail (FV_IS_TEXT_HANDLE (handle));
  pos = CLAMP (pos, FV_TEXT_HANDLE_POSITION_CURSOR, FV_TEXT_HANDLE_POSITION_SELECTION_START);
  FvTextHandlePrivate *priv = handle->priv;
  if (priv->handles[pos].dragged)
    return;
  priv->handles[pos].user_visible = visible ? TRUE : FALSE;
  _fv_text_handle4_update_visibility (handle, pos);
}

gboolean
_fv_text_handle_get_is_dragged (FvTextHandle         *handle,
                                FvTextHandlePosition  pos)
{
  g_return_val_if_fail (FV_IS_TEXT_HANDLE (handle), FALSE);
  pos = CLAMP (pos, FV_TEXT_HANDLE_POSITION_CURSOR, FV_TEXT_HANDLE_POSITION_SELECTION_START);
  return handle->priv->handles[pos].dragged;
}

