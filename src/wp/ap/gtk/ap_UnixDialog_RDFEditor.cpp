/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */
/* AbiWord
 * Copyright (C) 2011 AbiSource, Inc.
 * Copyright (C) Ben Martin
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


#include <stdlib.h>
#include <string.h>

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "GTKCommon.h"
#include <gtk/gtk.h>
#include "ut_string.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "xap_UnixDialogHelper.h"
#include "ut_go_file.h"

#include "xap_Dialog_Id.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_Dialog_RDFEditor.h"
#include "ap_UnixDialog_RDFEditor.h"
#include "pd_RDFSupport.h"
#include "xap_GtkComboBoxHelpers.h"

#include <sstream>


typedef struct _AbiRdfEditorRow AbiRdfEditorRow;
typedef struct _AbiRdfEditorRowClass AbiRdfEditorRowClass;

struct _AbiRdfEditorRow {
	GObject parent_instance;
	char *subject;
	char *predicate;
	char *object;
};

struct _AbiRdfEditorRowClass {
	GObjectClass parent_class;
};

static void abi_rdf_editor_row_init(AbiRdfEditorRow *self);
static void abi_rdf_editor_row_class_init(AbiRdfEditorRowClass *klass);

G_DEFINE_TYPE(AbiRdfEditorRow, abi_rdf_editor_row, G_TYPE_OBJECT)

#define ABI_RDF_EDITOR_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_rdf_editor_row_get_type(), AbiRdfEditorRow))

static void abi_rdf_editor_row_finalize(GObject *object)
{
	AbiRdfEditorRow *self = ABI_RDF_EDITOR_ROW(object);
	g_free(self->subject);
	g_free(self->predicate);
	g_free(self->object);
	G_OBJECT_CLASS(abi_rdf_editor_row_parent_class)->finalize(object);
}

static void abi_rdf_editor_row_class_init(AbiRdfEditorRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_rdf_editor_row_finalize;
}

static void abi_rdf_editor_row_init(AbiRdfEditorRow *self)
{
	self->subject = nullptr;
	self->predicate = nullptr;
	self->object = nullptr;
}

static AbiRdfEditorRow *abi_rdf_editor_row_new(const char *subject, const char *predicate, const char *object)
{
	AbiRdfEditorRow *self = ABI_RDF_EDITOR_ROW(g_object_new(abi_rdf_editor_row_get_type(), nullptr));
	self->subject = g_strdup(subject ? subject : "");
	self->predicate = g_strdup(predicate ? predicate : "");
	self->object = g_strdup(object ? object : "");
	return self;
}

static const char *abi_rdf_editor_row_field(const AbiRdfEditorRow *row, int col)
{
	if (!row)
		return "";
	if (col == 1)
		return row->predicate ? row->predicate : "";
	if (col == 2)
		return row->object ? row->object : "";
	return row->subject ? row->subject : "";
}

static void abi_rdf_editor_row_set_field(AbiRdfEditorRow *row, int col, const char *text)
{
	char **slot = &row->subject;
	if (col == 1)
		slot = &row->predicate;
	else if (col == 2)
		slot = &row->object;
	g_free(*slot);
	*slot = g_strdup(text ? text : "");
}

static PD_RDFStatement abi_rdf_editor_statement(AP_UnixDialog_RDFEditor *dlg, const AbiRdfEditorRow *row)
{
	return PD_RDFStatement(dlg->getModel(),
		PD_URI(row->subject ? row->subject : ""),
		PD_URI(row->predicate ? row->predicate : ""),
		PD_Object(row->object ? row->object : ""));
}

static int abi_rdf_editor_cmp(gconstpointer a, gconstpointer b, gpointer data)
{
	const int col = GPOINTER_TO_INT(data);
	const AbiRdfEditorRow *ra = ABI_RDF_EDITOR_ROW((gpointer)a);
	const AbiRdfEditorRow *rb = ABI_RDF_EDITOR_ROW((gpointer)b);
	return g_utf8_collate(abi_rdf_editor_row_field(ra, col), abi_rdf_editor_row_field(rb, col));
}

static GtkWidget *abi_column_view_take(GtkWidget *tree_view, GtkSelectionModel *selection)
{
	GtkWidget *view = gtk_column_view_new(selection);
	gtk_widget_set_hexpand(view, TRUE);
	gtk_widget_set_vexpand(view, TRUE);
	gtk_widget_set_visible(view, TRUE);
	gtk_column_view_set_show_column_separators(GTK_COLUMN_VIEW(view), TRUE);
	gtk_column_view_set_show_row_separators(GTK_COLUMN_VIEW(view), TRUE);
	GtkWidget *parent = gtk_widget_get_parent(tree_view);
	if (parent && GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), view);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget *previous = gtk_widget_get_prev_sibling(tree_view);
		gtk_box_remove(GTK_BOX(parent), tree_view);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), view, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), view);
	}
	return view;
}

static void abi_rdf_editor_editing_notify(GObject *object, GParamSpec *, gpointer data);

static void abi_rdf_editor_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	GtkWidget *label = gtk_editable_label_new("");
	gtk_widget_set_hexpand(label, TRUE);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	g_object_set_data(G_OBJECT(label), "abi-dlg", data);
	g_signal_connect(label, "notify::editing", G_CALLBACK(abi_rdf_editor_editing_notify), data);
	gtk_list_item_set_child(item, label);
}

static void abi_rdf_editor_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	const int col = GPOINTER_TO_INT(data);
	AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (!row || !label)
		return;
	gpointer dlg = g_object_get_data(G_OBJECT(label), "abi-dlg");
	g_object_set_data(G_OBJECT(label), "abi-row", row);
	g_object_set_data(G_OBJECT(label), "abi-col", GINT_TO_POINTER(col));
	g_signal_handlers_block_by_func(label, (gpointer)abi_rdf_editor_editing_notify, dlg);
	gtk_editable_set_text(GTK_EDITABLE(label), abi_rdf_editor_row_field(row, col));
	g_signal_handlers_unblock_by_func(label, (gpointer)abi_rdf_editor_editing_notify, dlg);
}

static void abi_rdf_editor_unbind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		g_object_set_data(G_OBJECT(label), "abi-row", nullptr);
}

static void abi_rdf_editor_add_column(GtkColumnView *view, AP_UnixDialog_RDFEditor *dlg, const char *title, int col)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(abi_rdf_editor_setup), dlg);
	g_signal_connect(factory, "bind", G_CALLBACK(abi_rdf_editor_bind), GINT_TO_POINTER(col));
	g_signal_connect(factory, "unbind", G_CALLBACK(abi_rdf_editor_unbind), nullptr);
	GtkColumnViewColumn *column = gtk_column_view_column_new(title, factory);
	gtk_column_view_column_set_resizable(column, TRUE);
	gtk_column_view_column_set_expand(column, TRUE);
	GtkSorter *sorter = GTK_SORTER(gtk_custom_sorter_new(abi_rdf_editor_cmp, GINT_TO_POINTER(col), nullptr));
	gtk_column_view_column_set_sorter(column, sorter);
	g_object_unref(sorter);
	gtk_column_view_append_column(view, column);
	g_object_unref(column);
}

static int abi_rdf_editor_find(GtkWidget *view, AP_UnixDialog_RDFEditor *dlg, const PD_RDFStatement &st)
{
	GtkSelectionModel *selection = gtk_column_view_get_model(GTK_COLUMN_VIEW(view));
	if (!selection)
		return -1;
	const guint n = g_list_model_get_n_items(G_LIST_MODEL(selection));
	for (guint i = 0; i < n; i++) {
		AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(g_list_model_get_item(G_LIST_MODEL(selection), i));
		const bool match = abi_rdf_editor_statement(dlg, row) == st;
		g_object_unref(row);
		if (match)
			return static_cast<int>(i);
	}
	return -1;
}

static void abi_rdf_editor_selection_changed(GtkSelectionModel *, guint, guint, gpointer data)
{
	auto *dlg = static_cast<AP_UnixDialog_RDFEditor *>(data);
	dlg->onCursorChanged();
}


void
AP_UnixDialog_RDFEditor__onActionNew(GAction*, GVariant*, gpointer data)
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor*>(data);
    dlg->createStatement();
}
void
AP_UnixDialog_RDFEditor__onActionCopy(GAction*, GVariant*, gpointer data)
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor*>(data);
    dlg->copyStatement();
}


static void s_OnXMLIDChanged(GtkWidget * widget, AP_UnixDialog_RDFEditor* dlg)
{
	UT_UNUSED(widget);
	UT_ASSERT(widget && dlg);

    std::string xmlid = XAP_comboBoxGetActiveText( widget );
   	dlg->setRestrictedXMLID( xmlid );
}



void
AP_UnixDialog_RDFEditor__onActionDelete(GAction*, GVariant*, gpointer data)
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor*>(data);
    dlg->onDelClicked();
}

void
AP_UnixDialog_RDFEditor__onActionImportRDFXML(GAction*, GVariant*, gpointer data)
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor*>(data);
    dlg->onImportRDFXML();
}

void
AP_UnixDialog_RDFEditor__onActionExportRDFXML(GAction*, GVariant*, gpointer data)
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor*>(data);
    dlg->onExportRDFXML();
}

void
AP_UnixDialog_RDFEditor__onShowAllClicked ( GtkButton * /*button*/,
                                            gpointer   data )
{
    AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor *>(data);
    dlg->onShowAllClicked ();
}



/*!
* Event dispatcher for button "close".
*/
void
AP_UnixDialog_RDFEditor__onDialogResponse ( GtkDialog * /*dialog*/,
                                            gint 		response,
                                            gpointer  data )
{
	AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor *>(data);
	if (response == GTK_RESPONSE_CLOSE)
    {
		dlg->destroy ();
	}
}

/*!
* Event dispatcher for window.
*/
static gboolean
AP_UnixDialog_RDFEditor__onCloseRequest ( GtkWindow * /*window*/, gpointer data )
{
	AP_UnixDialog_RDFEditor *dlg = static_cast <AP_UnixDialog_RDFEditor *>(data);
	if (dlg->getWindow ())
    {
		dlg->destroy ();
	}
	return TRUE;
}



/*!
* Static ctor.
*/
XAP_Dialog * 
AP_UnixDialog_RDFEditor::static_constructor( XAP_DialogFactory *pFactory,
                                             XAP_Dialog_Id 	 id )
{
	AP_UnixDialog_RDFEditor *dlg = new AP_UnixDialog_RDFEditor (pFactory, id);
	return dlg;
}

/*!
* Ctor.
*/
AP_UnixDialog_RDFEditor::AP_UnixDialog_RDFEditor( XAP_DialogFactory *pDlgFactory,
                                                  XAP_Dialog_Id 	 id )
	: AP_Dialog_RDFEditor   (pDlgFactory, id)
    , m_wDialog(nullptr)
    , m_btClose(nullptr)
    , m_btShowAll(nullptr)
    , m_resultsView(nullptr)
    , m_resultsModel(nullptr)
    , m_status(nullptr)
    , m_anewtriple(nullptr)
    , m_acopytriple(nullptr)
    , m_adeletetriple(nullptr)
    , m_aimportrdfxml(nullptr)
    , m_aexportrdfxml(nullptr)
    , m_selectedxmlid(nullptr)
    , m_restrictxmlidhidew(nullptr)
{
}

/*!
* Dtor.
*/
AP_UnixDialog_RDFEditor::~AP_UnixDialog_RDFEditor ()
{
	UT_DEBUGMSG (("~AP_UnixDialog_RDFEditor ()\n"));
}



void
AP_UnixDialog_RDFEditor::clear()
{
    AP_Dialog_RDFEditor::clear();
    if (m_resultsModel)
        g_list_store_remove_all(m_resultsModel);
}

void
AP_UnixDialog_RDFEditor::addStatement( const PD_RDFStatement& stc )
{
    AP_Dialog_RDFEditor::addStatement(stc);
    PD_RDFStatement st = stc.uriToPrefixed( getModel() );
    AbiRdfEditorRow *row = abi_rdf_editor_row_new(
        st.getSubject().toString().c_str(),
        st.getPredicate().toString().c_str(),
        st.getObject().toString().c_str());
    g_list_store_append(m_resultsModel, row);
    g_object_unref(row);
}



void
AP_UnixDialog_RDFEditor::setSelection( const std::list< PD_RDFStatement >& l )
{
    GtkSelectionModel *selection = m_resultsView
        ? gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)) : nullptr;
    guint first = GTK_INVALID_LIST_POSITION;
    for (std::list<PD_RDFStatement>::const_iterator iter = l.begin(); iter != l.end(); ++iter) {
        const int idx = abi_rdf_editor_find(m_resultsView, this, *iter);
        if (idx < 0 || !selection)
            continue;
        gtk_selection_model_select_item(selection, static_cast<guint>(idx), FALSE);
        if (first == GTK_INVALID_LIST_POSITION)
            first = static_cast<guint>(idx);
    }
    if (first != GTK_INVALID_LIST_POSITION)
        gtk_column_view_scroll_to(GTK_COLUMN_VIEW(m_resultsView), first, nullptr, GTK_LIST_SCROLL_FOCUS, nullptr);
}


void
AP_UnixDialog_RDFEditor::hideRestrictionXMLID( bool v )
{
    AP_Dialog_RDFEditor::hideRestrictionXMLID( v );

	// check that the UI is actually loaded.
	if(!m_wDialog) {
		return;
	}

    if( v )
    {
        UT_DEBUGMSG(("AP_UnixDialog_RDFEditor, no restriction HIDING! w:%p\n", m_restrictxmlidhidew ));
        gtk_widget_set_visible(m_restrictxmlidhidew, FALSE);
        gtk_widget_set_visible(GTK_WIDGET(m_selectedxmlid), FALSE);
    }
    else
    {
        PD_RDFModelHandle model;
        std::set< std::string > xmlids;
        getRDF()->addRelevantIDsForPosition( xmlids, getView()->getPoint() );
        UT_DEBUGMSG(("AP_UnixDialog_RDFEditor, have restricted xmlids size:%lu\n", (long unsigned)xmlids.size() ));
        
		/// FIXME...
		setRestrictedModel( model );
    }
    
}





void
AP_UnixDialog_RDFEditor::onShowAllClicked()
{
    UT_DEBUGMSG(("onShowAllClicked()\n" ));
    showAllRDF();
}

PD_RDFStatement
AP_UnixDialog_RDFEditor::next( const PD_RDFStatement& st )
{
    PD_RDFStatement ret;
    GtkSelectionModel *selection = m_resultsView
        ? gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)) : nullptr;
    const int idx = abi_rdf_editor_find(m_resultsView, this, st);
    if (!selection || idx < 0)
        return ret;
    const guint next_pos = static_cast<guint>(idx) + 1;
    if (next_pos >= g_list_model_get_n_items(G_LIST_MODEL(selection)))
        return ret;
    AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(g_list_model_get_item(G_LIST_MODEL(selection), next_pos));
    ret = abi_rdf_editor_statement(this, row);
    g_object_unref(row);
    return ret;
}

void
AP_UnixDialog_RDFEditor::onDelClicked()
{
    UT_DEBUGMSG(("onDelClicked()\n" ));
    std::list< PD_RDFStatement > l = getSelection();
    if( l.empty() )
        return;

    PD_RDFStatement n;
    if( l.size() == 1 )
    {
        n = next( l.front() );
    }
    
    PD_DocumentRDFMutationHandle m = getModel()->createMutation();
    for( std::list< PD_RDFStatement >::iterator iter = l.begin(); iter != l.end(); ++iter )
    {
        const PD_RDFStatement& st = *iter;
        xxx_UT_DEBUGMSG(("onDelClicked() removing statement: %s\n", st.toString().utf8_str()));
        m->remove( st );
        removeStatement( st );
        m_count--;
    }
    m->commit();
//    showAllRDF();

    if( n.isValid() )
    {
        std::list< PD_RDFStatement > zz;
        zz.push_back( n );
        setSelection( zz );
    }

    statusIsTripleCount();
}


static void
abi_rdf_editor_editing_notify(GObject *object, GParamSpec *, gpointer data)
{
    auto *dlg = static_cast<AP_UnixDialog_RDFEditor *>(data);
    if (!object || !dlg || gtk_editable_label_get_editing(GTK_EDITABLE_LABEL(object)))
        return;
    AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(g_object_get_data(object, "abi-row"));
    if (!row || !dlg->getModel())
        return;
    const int cidx = GPOINTER_TO_INT(g_object_get_data(object, "abi-col"));
    const char *new_text = gtk_editable_get_text(GTK_EDITABLE(object));
    const char *old_text = abi_rdf_editor_row_field(row, cidx);
    if (g_strcmp0(old_text, new_text) == 0)
        return;

    PD_URI n(new_text ? new_text : "");
    n = n.prefixedToURI(dlg->getModel());
    PD_RDFStatement oldst = abi_rdf_editor_statement(dlg, row);
    PD_RDFStatement newst;
    if (cidx == 1)
        newst = PD_RDFStatement(oldst.getSubject(), n, oldst.getObject());
    else if (cidx == 2)
        newst = PD_RDFStatement(oldst.getSubject(), oldst.getPredicate(), PD_Object(n.toString()));
    else
        newst = PD_RDFStatement(n, oldst.getPredicate(), oldst.getObject());

    PD_DocumentRDFMutationHandle m = dlg->getModel()->createMutation();
    if (m->add(newst)) {
        m->remove(oldst);
        m->commit();
        abi_rdf_editor_row_set_field(row, cidx, new_text);
        return;
    }
    g_signal_handlers_block_by_func(object, (gpointer)abi_rdf_editor_editing_notify, dlg);
    gtk_editable_set_text(GTK_EDITABLE(object), old_text);
    g_signal_handlers_unblock_by_func(object, (gpointer)abi_rdf_editor_editing_notify, dlg);
}

static std::string tostr( GsfInput* gsf )
{
    gsf_off_t sz = gsf_input_size( gsf );
    guint8 const * d = gsf_input_read(gsf, sz, nullptr);
    std::string ret = std::string((char*)d);
    return ret;
}


void
AP_UnixDialog_RDFEditor::onImportRDFXML()
{
    xxx_UT_DEBUGMSG(("onImportRDFXML()\n"));

    UT_runDialog_AskForPathname afp( XAP_DIALOG_ID_FILE_IMPORT );
    afp.appendFiletype( "RDF/XML Triple File", "rdf" );

    if( afp.run( getActiveFrame() ) )
    {
        xxx_UT_DEBUGMSG(("onImportRDFXML() path: %s", afp.getPath().utf8_str()));
        GError* err = nullptr;
        GsfInput* gsf = UT_go_file_open( afp.getPath().c_str(), &err );
        std::string rdfxml = tostr( gsf );
        g_object_unref (G_OBJECT (gsf));

        xxx_UT_DEBUGMSG(("rdfxml: %s\n", rdfxml.c_str()));
        PD_DocumentRDFMutationHandle m = getModel()->createMutation();
		// FIXME check the error code
        /* UT_Error e =*/ loadRDFXML( m, rdfxml );
        m->commit();

        xxx_UT_DEBUGMSG(("count of triples: %ld\n", getModel()->size()));
        showAllRDF();
    }
    gtk_window_present( GTK_WINDOW( m_wDialog ));
}

void
AP_UnixDialog_RDFEditor::onExportRDFXML()
{
    xxx_UT_DEBUGMSG(("onExportRDFXML()\n"));

    UT_runDialog_AskForPathname afp( XAP_DIALOG_ID_FILE_EXPORT );
    afp.appendFiletype( "RDF/XML Triple File", "rdf" );
    afp.setDefaultFiletype( "RDF/XML Triple File" );

    if( afp.run( getActiveFrame() ) )
    {
        xxx_UT_DEBUGMSG(("onExportRDFXML() path: %s\n", afp.getPath().utf8_str()));
        std::string rdfxml = toRDFXML( getModel() );
        GError* err = nullptr;
        GsfOutput* gsf = UT_go_file_create( afp.getPath().c_str(), &err );
        gsf_output_write( gsf, rdfxml.size(), (const guint8*)rdfxml.data() );
        gsf_output_close( gsf );
    }
    gtk_window_present( GTK_WINDOW( m_wDialog ));
}



void
AP_UnixDialog_RDFEditor::setStatus( const std::string& msg )
{
    gtk_label_set_text( GTK_LABEL(m_status), msg.c_str() );
}



/*!
* Build dialog.
*/
void 
AP_UnixDialog_RDFEditor::_constructWindow (XAP_Frame * /*pFrame*/) 
{
	UT_DEBUGMSG (("MIQ: _constructWindow ()\n"));		

	const XAP_StringSet *pSS = m_pApp->getStringSet();
	std::string text;

	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_RDFEditor.ui");

	m_wDialog = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_RDFEditor"));
	m_btClose = GTK_WIDGET(gtk_builder_get_object(builder, "btClose"));
    m_btShowAll = GTK_WIDGET(gtk_builder_get_object(builder, "btShowAll"));
	m_resultsView   = GTK_WIDGET(gtk_builder_get_object(builder, "resultsView"));
    m_status        = GTK_WIDGET(gtk_builder_get_object(builder, "status"));
    m_selectedxmlid = GTK_WIDGET(gtk_builder_get_object(builder, "selectedxmlid"));
    m_restrictxmlidhidew = GTK_WIDGET(gtk_builder_get_object(builder, "restrictxmlidhidew"));

    // Create actions
    GSimpleActionGroup* action_group = g_simple_action_group_new();
    gtk_widget_insert_action_group(m_wDialog, "rdf", G_ACTION_GROUP(action_group));
    g_object_unref(action_group);
    m_anewtriple = g_simple_action_new("newtriple", nullptr);
    g_action_map_add_action(G_ACTION_MAP(action_group), G_ACTION(m_anewtriple));
    m_acopytriple = g_simple_action_new("copytriple", nullptr);
    g_action_map_add_action(G_ACTION_MAP(action_group), G_ACTION(m_acopytriple));
    m_adeletetriple = g_simple_action_new("deletetriple", nullptr);
    g_action_map_add_action(G_ACTION_MAP(action_group), G_ACTION(m_adeletetriple));
    m_aimportrdfxml = g_simple_action_new("importrdfxml", nullptr);
    g_action_map_add_action(G_ACTION_MAP(action_group), G_ACTION(m_aimportrdfxml));
    m_aexportrdfxml = g_simple_action_new("exportrdfxml", nullptr);
    g_action_map_add_action(G_ACTION_MAP(action_group), G_ACTION(m_aexportrdfxml));

    // localization
    localizeMenuItem(GTK_WIDGET(gtk_builder_get_object(builder, "filemenuitem")), pSS, AP_STRING_ID_DLG_RDF_Editor_Menu_File);
    localizeMenuItem(GTK_WIDGET(gtk_builder_get_object(builder, "editmenuitem")), pSS, AP_STRING_ID_DLG_RDF_Editor_Menu_Triple);
    localizeButton(m_btShowAll, pSS, AP_STRING_ID_DLG_RDF_Editor_ShowAll);
    localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbRestrict")), pSS, AP_STRING_ID_DLG_RDF_Editor_Restrict);

    m_resultsModel = g_list_store_new(abi_rdf_editor_row_get_type());
    GtkWidget *loaded = m_resultsView;
    m_resultsView = abi_column_view_take(loaded, nullptr);
    GtkSorter *column_sorter = gtk_column_view_get_sorter(GTK_COLUMN_VIEW(m_resultsView));
    GtkSortListModel *sorted = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(m_resultsModel)), g_object_ref(column_sorter));
    GtkMultiSelection *multi = gtk_multi_selection_new(G_LIST_MODEL(sorted));
    gtk_column_view_set_model(GTK_COLUMN_VIEW(m_resultsView), GTK_SELECTION_MODEL(multi));
    g_object_unref(multi);
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Subject, text);
    abi_rdf_editor_add_column(GTK_COLUMN_VIEW(m_resultsView), this, text.c_str(), C_SUBJ_COLUMN);
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Predicate, text);
    abi_rdf_editor_add_column(GTK_COLUMN_VIEW(m_resultsView), this, text.c_str(), C_PRED_COLUMN);
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Object, text);
    abi_rdf_editor_add_column(GTK_COLUMN_VIEW(m_resultsView), this, text.c_str(), C_OBJ_COLUMN);
    g_signal_connect(gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)),
                     "selection-changed",
                     G_CALLBACK(abi_rdf_editor_selection_changed),
                     static_cast<gpointer>(this));

    if( m_hideRestrictionXMLID )
    {
        UT_DEBUGMSG(("AP_UnixDialog_RDFEditor, no restriction HIDING! w:%p\n", m_restrictxmlidhidew ));
        if( GtkWidget* w = GTK_WIDGET(gtk_builder_get_object(builder, "topvbox")))
        {
            gtk_box_remove( GTK_BOX(w), m_restrictxmlidhidew );
        }
//        gtk_widget_set_visible(m_restrictxmlidhidew, FALSE);
//        gtk_widget_set_visible(GTK_WIDGET(m_selectedxmlid), FALSE);
        setRestrictedXMLID( "" );
    }
    else
    {
        XAP_makeGtkComboBoxText( m_selectedxmlid, G_TYPE_INT );

        PT_DocPosition point = getView()->getPoint();
        if( PD_DocumentRDFHandle rdf = getRDF() )
        {
            std::set< std::string > xmlids;
            rdf->addRelevantIDsForPosition( xmlids, point );

            bool combined = false; 
            std::stringstream combinedxmlidss;
            for( std::set< std::string >::const_iterator iter = xmlids.begin();
                 iter != xmlids.end(); ++iter )
            {
                if( iter != xmlids.begin() )
                {
                    combinedxmlidss << ",";
                    combined = true;
                }
                combinedxmlidss << *iter;
            }
            XAP_appendComboBoxTextAndInt( m_selectedxmlid, combinedxmlidss.str().c_str(), 0 );
            setRestrictedXMLID( combinedxmlidss.str() );
            
            if (combined)
            {
                int idx = 1;
                for( std::set< std::string >::const_iterator iter = xmlids.begin();
                     iter != xmlids.end(); ++iter, ++idx )
                {
                    XAP_appendComboBoxTextAndInt( m_selectedxmlid, iter->c_str(), idx );
                }

                abi_gtk_dropdown_set_active( m_selectedxmlid, 0 );
        
                // std::list< std::string > xmlids;
                // getRDF()->addRelevantIDsForPosition( xmlids, getView()->getPoint() );
                // UT_DEBUGMSG(("AP_UnixDialog_RDFEditor, have restricted xmlids size:%d\n", xmlids.size() ));
                // if( !xmlids.empty() )
                // {
                //     setRestrictedXMLID( xmlids.front() );
                // }
                
                abi_gtk_dropdown_connect_changed(m_selectedxmlid,
                                 G_CALLBACK(s_OnXMLIDChanged),
                                 (gpointer) this);
            }
            else gtk_box_remove(GTK_BOX(gtk_builder_get_object(builder, "topvbox")), m_restrictxmlidhidew);
        }
    }
    
    
    /////////////
	/// Signals
    ///
	g_signal_connect (GTK_BUTTON (m_btShowAll), "clicked", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onShowAllClicked), static_cast <gpointer>(this));
	g_signal_connect (m_anewtriple, "activate", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onActionNew), static_cast <gpointer>(this));
	g_signal_connect (m_acopytriple, "activate", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onActionCopy), static_cast <gpointer>(this));
	g_signal_connect (m_adeletetriple, "activate", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onActionDelete), static_cast <gpointer>(this));
	g_signal_connect (m_aimportrdfxml, "activate", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onActionImportRDFXML), static_cast <gpointer>(this));
	g_signal_connect (m_aexportrdfxml, "activate", 
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onActionExportRDFXML), static_cast <gpointer>(this));
    abi_gtk_dialog_connect_response(m_wDialog,
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onDialogResponse), static_cast <gpointer>(this));
	g_signal_connect (m_wDialog, "close-request",
					  G_CALLBACK (AP_UnixDialog_RDFEditor__onCloseRequest), static_cast <gpointer>(this));

#ifndef WITH_REDLAND
	g_simple_action_set_enabled(m_aimportrdfxml, FALSE);
	g_simple_action_set_enabled(m_aexportrdfxml, FALSE);
#endif

	g_object_unref(G_OBJECT(builder));
}

/*!
* Update dialog's data.
*/
void 
AP_UnixDialog_RDFEditor::_updateWindow ()
{
    UT_DEBUGMSG(("RDFEditor::_updateWindow()\n"));
	ConstructWindowName ();
	gtk_window_set_title (GTK_WINDOW (m_wDialog), m_WindowName.c_str() );
}

void 
AP_UnixDialog_RDFEditor::runModeless (XAP_Frame * pFrame)
{
	UT_DEBUGMSG (("MIQ: runModeless ()\n"));
	_constructWindow (pFrame);
	UT_ASSERT (m_wDialog);
	_updateWindow ();

	abiSetupModelessDialog(m_wDialog, pFrame, this, GTK_RESPONSE_CLOSE);
	showAllRDF();
	abi_gtk_widget_show_all (m_wDialog);
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_RDFEditor::notifyActiveFrame (XAP_Frame * /*pFrame*/)
{
	UT_DEBUGMSG (("MIQ: notifyActiveFrame ()\n"));
	UT_ASSERT (m_wDialog);
	_updateWindow ();
}

void 
AP_UnixDialog_RDFEditor::activate (void)
{
	UT_ASSERT (m_wDialog);
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_RDFEditor::activate ()\n"));
	_updateWindow ();
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_RDFEditor::destroy ()
{
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_RDFEditor::destroy ()\n"));
	modeless_cleanup ();
	if (m_wDialog) {
		abi_gtk_widget_destroy(m_wDialog); // TOPLEVEL
		m_wDialog = nullptr;
	}
	g_clear_object(&m_resultsModel);
	m_resultsView = nullptr;
}

void
AP_UnixDialog_RDFEditor::removeStatement( const PD_RDFStatement& st )
{
    const int idx = abi_rdf_editor_find(m_resultsView, this, st);
    GtkSelectionModel *selection = m_resultsView
        ? gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)) : nullptr;
    if (idx < 0 || !selection || !m_resultsModel)
        return;
    AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(g_list_model_get_item(G_LIST_MODEL(selection), static_cast<guint>(idx)));
    guint pos = 0;
    if (g_list_store_find(m_resultsModel, row, &pos))
        g_list_store_remove(m_resultsModel, pos);
    g_object_unref(row);
}

std::list< PD_RDFStatement >
AP_UnixDialog_RDFEditor::getSelection()
{
    std::list< PD_RDFStatement > ret;
    GtkSelectionModel *selection = m_resultsView
        ? gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)) : nullptr;
    if (!selection)
        return ret;
    const guint n = g_list_model_get_n_items(G_LIST_MODEL(selection));
    for (guint i = 0; i < n; i++) {
        if (!gtk_selection_model_is_selected(selection, i))
            continue;
        AbiRdfEditorRow *row = ABI_RDF_EDITOR_ROW(g_list_model_get_item(G_LIST_MODEL(selection), i));
        ret.push_back(abi_rdf_editor_statement(this, row));
        g_object_unref(row);
    }
    return ret;
}

void
AP_UnixDialog_RDFEditor::onCursorChanged()
{
    xxx_UT_DEBUGMSG(("onCursorChanged()\n"));
    PD_URI pkg_idref("http://docs.oasis-open.org/opendocument/meta/package/common#idref");
    PD_DocumentRDFHandle rdf = getRDF();
    PD_RDFModelHandle  model = getModel();
    
    std::list< PD_RDFStatement > sl = getSelection();
    if( !sl.empty() )
    {
        for( std::list< PD_RDFStatement >::iterator siter = sl.begin();
             siter != sl.end(); ++siter )
        {
            xxx_UT_DEBUGMSG((" subj: %s\n", siter->getSubject().toString().utf8_string()));
            PD_ObjectList ul = model->getObjects( siter->getSubject(), pkg_idref );
            for( PD_ObjectList::iterator uiter = ul.begin(); uiter != ul.end(); ++uiter )
            {
                std::string xmlid = uiter->toString();
                
                xxx_UT_DEBUGMSG((" xmlid: %s\n", xmlid.c_str()));
                std::pair< PT_DocPosition, PT_DocPosition > range = rdf->getIDRange( xmlid );
                xxx_UT_DEBUGMSG((" start: %d end: %d\n", range.first, range.second));
                getView()->cmdSelect( range );
                
            }
        }
    }
}

