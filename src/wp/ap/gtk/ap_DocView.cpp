/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* The AbiWord Document view Widget 
 *
 * Copyright (C) 2007 Michael Gorse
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

#include <string.h>
#include <glib/gi18n.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap_DocView.h"
//#include "at_DocView.h"
#include "ut_debugmsg.h"

#if !GTK_CHECK_VERSION(4, 0, 0)
#include <atk/atk.h>
#endif
#include <gsf/gsf.h>

// our parent class
// static GtkDrawingAreaClass * parent_class = 0;

/**************************************************************************/
/**************************************************************************/

#define GET_CLASS(instance) G_TYPE_INSTANCE_GET_CLASS (instance, AP_DOCVIEW_TYPE, ApDocViewClass)

static void
ap_DocView_class_init(GtkWidgetClass *widget_class, gpointer)
{

#ifdef LOGFILE
	fprintf(getlogfile(),"ap_DocView class init \n");
#endif

	// set our parent class
//	parent_class = (GtkLayoutClass *) g_type_class_peek_parent (widget_class);
	
#if !GTK_CHECK_VERSION(4, 0, 0)
	// Disable focus handlers because they emit superfluous expose
	// events, causing flicker.
	widget_class->focus_in_event = nullptr;
	widget_class->focus_out_event = nullptr;
#else
	(void)widget_class;
#endif
#if 0
	GType factory_type = AT_DocView_factory_get_type();
	if (factory_type)	// will return nullptr if unable to find gail
	{
		atk_registry_set_factory_type(atk_get_default_registry(), ABI_TYPE_DOCVIEW, factory_type);
	}
#endif
}
GSF_CLASS(ApDocView, ap_DocView,
          ap_DocView_class_init, nullptr,
          GTK_TYPE_DRAWING_AREA)

/**
 * ap_DocView_new
 *
 * Creates a new ApDocView widget
 */
extern "C" GtkWidget *
ap_DocView_new (void)
{
	ApDocView * abi;
	UT_DEBUGMSG(("Constructing ApDocView \n"));
	abi = static_cast<ApDocView *>(g_object_new (ap_DocView_get_type (), nullptr));

	GtkWidget * widget = GTK_WIDGET (abi);
#if GTK_CHECK_VERSION(4, 0, 0)
	gtk_widget_set_focusable(widget, TRUE);
	gtk_accessible_update_property(GTK_ACCESSIBLE(widget),
		GTK_ACCESSIBLE_PROPERTY_LABEL, "Document",
		-1);
#else
	AtkObject * accessible = gtk_widget_get_accessible(widget);
	if (accessible)
	{
		atk_object_set_role(accessible, ATK_ROLE_TEXT);
		atk_object_set_name(accessible, "Document");
		atk_object_set_description(accessible, "Document");
	}
#endif
	return widget;
}

