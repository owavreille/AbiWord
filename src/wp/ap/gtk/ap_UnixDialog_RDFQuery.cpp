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

#include "xap_Dialog_Id.h"
#include "xap_UnixApp.h"
#include "xap_Frame.h"

#include "ap_Strings.h"
#include "ap_Dialog_Id.h"
#include "ap_Dialog_RDFQuery.h"
#include "ap_UnixDialog_RDFQuery.h"

#if GTK_CHECK_VERSION(4, 0, 0)

typedef struct _AbiRdfQueryRow AbiRdfQueryRow;
typedef struct _AbiRdfQueryRowClass AbiRdfQueryRowClass;

struct _AbiRdfQueryRow {
	GObject parent_instance;
	GPtrArray *cells;
};

struct _AbiRdfQueryRowClass {
	GObjectClass parent_class;
};

static void abi_rdf_query_row_init(AbiRdfQueryRow *self);
static void abi_rdf_query_row_class_init(AbiRdfQueryRowClass *klass);

G_DEFINE_TYPE(AbiRdfQueryRow, abi_rdf_query_row, G_TYPE_OBJECT)

#define ABI_RDF_QUERY_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_rdf_query_row_get_type(), AbiRdfQueryRow))

static void abi_rdf_query_row_finalize(GObject *object)
{
	AbiRdfQueryRow *self = ABI_RDF_QUERY_ROW(object);
	if (self->cells)
		g_ptr_array_unref(self->cells);
	self->cells = nullptr;
	G_OBJECT_CLASS(abi_rdf_query_row_parent_class)->finalize(object);
}

static void abi_rdf_query_row_class_init(AbiRdfQueryRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_rdf_query_row_finalize;
}

static void abi_rdf_query_row_init(AbiRdfQueryRow *self)
{
	self->cells = g_ptr_array_new_with_free_func(g_free);
}

static const char *abi_rdf_query_cell(const AbiRdfQueryRow *row, int col)
{
	if (!row || !row->cells || col < 0 || static_cast<guint>(col) >= row->cells->len)
		return "";
	const char *text = static_cast<const char *>(g_ptr_array_index(row->cells, col));
	return text ? text : "";
}

static int abi_rdf_query_cmp(gconstpointer a, gconstpointer b, gpointer data)
{
	const int col = GPOINTER_TO_INT(data);
	return g_utf8_collate(
		abi_rdf_query_cell(ABI_RDF_QUERY_ROW((gpointer)a), col),
		abi_rdf_query_cell(ABI_RDF_QUERY_ROW((gpointer)b), col));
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

static void abi_rdf_query_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_start(label, 6);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_list_item_set_child(item, label);
}

static void abi_rdf_query_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer data)
{
	const int col = GPOINTER_TO_INT(data);
	AbiRdfQueryRow *row = ABI_RDF_QUERY_ROW(gtk_list_item_get_item(item));
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), abi_rdf_query_cell(row, col));
}

static void abi_rdf_query_install_store(GtkWidget *view, GListStore *store)
{
	GtkSorter *sorter = gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view));
	GtkSortListModel *sorted = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(store)), g_object_ref(sorter));
	GtkMultiSelection *selection = gtk_multi_selection_new(G_LIST_MODEL(sorted));
	gtk_column_view_set_model(GTK_COLUMN_VIEW(view), GTK_SELECTION_MODEL(selection));
	g_object_unref(selection);
}

static void abi_rdf_query_clear_columns(GtkColumnView *view)
{
	GListModel *columns = gtk_column_view_get_columns(view);
	while (g_list_model_get_n_items(columns) > 0) {
		GtkColumnViewColumn *column = GTK_COLUMN_VIEW_COLUMN(g_list_model_get_item(columns, 0));
		gtk_column_view_remove_column(view, column);
		g_object_unref(column);
	}
}

static void abi_rdf_query_add_column(GtkColumnView *view, const char *title, int col)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(abi_rdf_query_setup), nullptr);
	g_signal_connect(factory, "bind", G_CALLBACK(abi_rdf_query_bind), GINT_TO_POINTER(col));
	GtkColumnViewColumn *column = gtk_column_view_column_new(title, factory);
	gtk_column_view_column_set_resizable(column, TRUE);
	gtk_column_view_column_set_expand(column, TRUE);
	GtkSorter *sorter = GTK_SORTER(gtk_custom_sorter_new(abi_rdf_query_cmp, GINT_TO_POINTER(col), nullptr));
	gtk_column_view_column_set_sorter(column, sorter);
	g_object_unref(sorter);
	gtk_column_view_append_column(view, column);
	g_object_unref(column);
}

#endif

void
AP_UnixDialog_RDFQuery__onExecuteClicked ( GtkButton * /*button*/,
                                           gpointer   data )
{
	AP_UnixDialog_RDFQuery *dlg = static_cast <AP_UnixDialog_RDFQuery *>(data);
	dlg->onExecuteClicked ();
}
void
AP_UnixDialog_RDFQuery__onShowAllClicked ( GtkButton * /*button*/,
                                           gpointer   data )
{
	AP_UnixDialog_RDFQuery *dlg = static_cast <AP_UnixDialog_RDFQuery *>(data);
	dlg->onShowAllClicked ();
}



/*!
* Event dispatcher for button "close".
*/
void
AP_UnixDialog_RDFQuery__onDialogResponse (GtkDialog * /*dialog*/,
									  gint 		response,
									  gpointer  data)
{
	AP_UnixDialog_RDFQuery *dlg = static_cast <AP_UnixDialog_RDFQuery *>(data);
	if (response == GTK_RESPONSE_CLOSE) {
		dlg->destroy ();		
	}
}

/*!
* Event dispatcher for window.
*/
#if GTK_CHECK_VERSION(4, 0, 0)
static gboolean
AP_UnixDialog_RDFQuery__onCloseRequest (GtkWindow * /*window*/, gpointer data)
{
	AP_UnixDialog_RDFQuery *dlg = static_cast <AP_UnixDialog_RDFQuery *>(data);
	if (dlg->getWindow ()) {
		dlg->destroy ();
	}
	return TRUE;
}
#else
gboolean
AP_UnixDialog_RDFQuery__onDeleteWindow (GtkWidget * /*widget*/,
									GdkEvent  * /*event*/,
									gpointer  data)
{
	AP_UnixDialog_RDFQuery *dlg = static_cast <AP_UnixDialog_RDFQuery *>(data);
	if (dlg->getWindow ()) {
		dlg->destroy ();
	}
	return TRUE;
}
#endif



/*!
* Static ctor.
*/
XAP_Dialog * 
AP_UnixDialog_RDFQuery::static_constructor(XAP_DialogFactory *pFactory,
									   XAP_Dialog_Id 	 id)
{
	AP_UnixDialog_RDFQuery *dlg = new AP_UnixDialog_RDFQuery (pFactory, id);
	return dlg;
}

/*!
* Ctor.
*/
AP_UnixDialog_RDFQuery::AP_UnixDialog_RDFQuery(XAP_DialogFactory *pDlgFactory,
									   XAP_Dialog_Id 	 id)
	: AP_Dialog_RDFQuery   (pDlgFactory, id)
    , m_wDialog(nullptr)
    , m_btClose(nullptr)
    , m_btExecute(nullptr)
    , m_btShowAll(nullptr)
    , m_query(nullptr)
    , m_resultsView(nullptr)
    , m_resultsModel(nullptr)
    , m_status(nullptr)
{
}

/*!
* Dtor.
*/
AP_UnixDialog_RDFQuery::~AP_UnixDialog_RDFQuery ()
{
	UT_DEBUGMSG (("~AP_UnixDialog_RDFQuery ()\n"));
}



void
AP_UnixDialog_RDFQuery::clear()
{
    AP_Dialog_RDFQuery::clear();
#if GTK_CHECK_VERSION(4, 0, 0)
    if (m_resultsModel)
        g_list_store_remove_all(m_resultsModel);
#else
    gtk_tree_store_clear( m_resultsModel );
#endif
}

void
AP_UnixDialog_RDFQuery::addStatement( const PD_RDFStatement& st )
{
    AP_Dialog_RDFQuery::addStatement(st);
}

void
AP_UnixDialog_RDFQuery::setupBindingsView( std::map< std::string, std::string >& b )
{
    if( b.size() >= C_COLUMN_ARRAY_SIZE )
    {
        return;
    }
#if GTK_CHECK_VERSION(4, 0, 0)
    if (!m_resultsView)
        return;
    g_clear_object(&m_resultsModel);
    m_resultsModel = g_list_store_new(abi_rdf_query_row_get_type());
    abi_rdf_query_install_store(m_resultsView, m_resultsModel);
    abi_rdf_query_clear_columns(GTK_COLUMN_VIEW(m_resultsView));

    struct ColSpec {
        std::string name;
        int index;
    };
    std::list<ColSpec> cols;
    int colid = 0;
    for (std::map<std::string, std::string>::iterator iter = b.begin(); iter != b.end(); ++iter, ++colid)
        cols.push_back(ColSpec{iter->first, colid});

    const char *hotColumns[] = { "o", "p", "s", "object", "predicate", "subject" };
    for (const char *hot : hotColumns) {
        for (std::list<ColSpec>::iterator ci = cols.begin(); ci != cols.end(); ++ci) {
            if (ci->name == hot) {
                cols.push_front(*ci);
                cols.erase(ci);
                break;
            }
        }
    }
    for (std::list<ColSpec>::iterator ci = cols.begin(); ci != cols.end(); ++ci)
        abi_rdf_query_add_column(GTK_COLUMN_VIEW(m_resultsView), ci->name.c_str(), ci->index);
    return;
#else

    GType types[ C_COLUMN_ARRAY_SIZE ];
    for( int i = b.size() + 1; i >= 0; i-- )
        types[i] = G_TYPE_STRING;
    gint n_columns = b.size();
    
    
    GtkTreeStore* m = gtk_tree_store_newv( n_columns, types );
    gtk_tree_view_set_model( m_resultsView, GTK_TREE_MODEL( m ) );
    m_resultsModel = m;

    while( GtkTreeViewColumn* tvc = gtk_tree_view_get_column( GTK_TREE_VIEW( m_resultsView ), 0 ))
    {
        gtk_tree_view_remove_column( GTK_TREE_VIEW( m_resultsView ), tvc );
    }
    

    typedef std::list< std::pair< std::string, GtkTreeViewColumn* > > cols_t;
    cols_t cols;
    
    GtkCellRenderer* ren = nullptr;
    int colid = 0;
    for( std::map< std::string, std::string >::iterator iter = b.begin();
         iter != b.end(); ++iter, ++colid )
    {
        std::string cname = iter->first;
        
        ren = gtk_cell_renderer_text_new ();
        w_cols[ colid ] = gtk_tree_view_column_new_with_attributes( cname.c_str(), ren, "text", colid, nullptr);
        gtk_tree_view_column_set_sort_column_id( w_cols[ colid ], colid );
        gtk_tree_view_column_set_resizable ( w_cols[ colid ], true );
//        gtk_tree_view_append_column( GTK_TREE_VIEW( m_resultsView ), w_cols[ colid ] );
        cols.push_back( make_pair( cname, w_cols[ colid ] ));
    }

    //
    // Make sure some columns appear in the desired order
    // which is not simply lexigraphical
    //
    typedef std::list< std::string > stringlist_t;
    stringlist_t hotColumns;
    hotColumns.push_back("o");
    hotColumns.push_back("p");
    hotColumns.push_back("s");
    hotColumns.push_back("object");
    hotColumns.push_back("predicate");
    hotColumns.push_back("subject");
    for( stringlist_t::iterator si = hotColumns.begin();
         si != hotColumns.end(); ++si )
    {
        std::string cname = *si;

        for( cols_t::iterator ci = cols.begin(); ci!=cols.end(); ++ci )
        {
            if( ci->first == cname )
            {
                cols.push_front( make_pair( ci->first, ci->second ));
                cols.erase( ci );
                break;
            }
        }
    }
    
    for( cols_t::iterator ci = cols.begin(); ci!=cols.end(); ++ci )
    {
        gtk_tree_view_append_column( GTK_TREE_VIEW( m_resultsView ), ci->second );
    }
#endif
}


void
AP_UnixDialog_RDFQuery::addBinding( std::map< std::string, std::string >& b )
{
    xxx_UT_DEBUGMSG(("addBinding() b.size(): %u\n", b.size()));
    if( b.size() >= C_COLUMN_ARRAY_SIZE )
    {
        return;
    }
    AP_Dialog_RDFQuery::addBinding(b);
#if GTK_CHECK_VERSION(4, 0, 0)
    if (!m_resultsModel)
        return;
    AbiRdfQueryRow *row = ABI_RDF_QUERY_ROW(g_object_new(abi_rdf_query_row_get_type(), nullptr));
    for (std::map<std::string, std::string>::iterator iter = b.begin(); iter != b.end(); ++iter)
        g_ptr_array_add(row->cells, g_strdup(uriToPrefixed(iter->second).c_str()));
    g_list_store_append(m_resultsModel, row);
    g_object_unref(row);
#else
    GtkTreeStore* m = m_resultsModel;
    GtkTreeIter giter;
    gtk_tree_store_append(m, &giter, nullptr);

    std::map< std::string, std::string >::iterator iter = b.begin();
    std::map< std::string, std::string >::iterator  end = b.end();
    for( int i=0; iter != end; ++iter, ++i )
    {
        xxx_UT_DEBUGMSG(("addBinding() iter->second: %d\n", iter->second.c_str()));
        gtk_tree_store_set( m, &giter, i, uriToPrefixed(iter->second).c_str(), -1 );
    }
#endif
}



void
AP_UnixDialog_RDFQuery::onExecuteClicked()
{
    UT_DEBUGMSG(("onExecuteClicked() model1:%p\n", m_resultsModel ));
#if GTK_CHECK_VERSION(4, 0, 0)
    UT_DEBUGMSG(("onExecuteClicked() model2:%p\n", m_resultsView ? gtk_column_view_get_model(GTK_COLUMN_VIEW(m_resultsView)) : nullptr));
#else
    UT_DEBUGMSG(("onExecuteClicked() model2:%p\n", gtk_tree_view_get_model( m_resultsView ) ));
#endif

    std::string q = tostr(GTK_TEXT_VIEW (m_query));
    executeQuery( q );
}

void
AP_UnixDialog_RDFQuery::onShowAllClicked()
{
    UT_DEBUGMSG(("onShowAllClicked()\n" ));
    showAllRDF();
}


void
AP_UnixDialog_RDFQuery::setStatus( const std::string& msg )
{
    gtk_label_set_text( GTK_LABEL(m_status), msg.c_str() );
}

void
AP_UnixDialog_RDFQuery::setQueryString( const std::string& sparql )
{
    GtkTextBuffer* b = gtk_text_view_get_buffer( GTK_TEXT_VIEW (m_query) );
    gtk_text_buffer_set_text( b, sparql.c_str(), -1 );
}



/*!
* Build dialog.
*/
void 
AP_UnixDialog_RDFQuery::_constructWindow (XAP_Frame * /*pFrame*/) 
{
	UT_DEBUGMSG (("ROB: _constructWindow ()\n"));		

	const XAP_StringSet *pSS = m_pApp->getStringSet();
	std::string text;

	// load the dialog from the UI file
	GtkBuilder* builder = newDialogBuilderFromResource("ap_UnixDialog_RDFQuery.ui");

	m_wDialog = GTK_WIDGET(gtk_builder_get_object(builder, "ap_UnixDialog_RDFQuery"));
	m_btClose = GTK_WIDGET(gtk_builder_get_object(builder, "btClose"));
	m_btExecute = GTK_WIDGET(gtk_builder_get_object(builder, "btExecute"));
    m_btShowAll = GTK_WIDGET(gtk_builder_get_object(builder, "btShowAll"));
    m_query     = GTK_WIDGET(gtk_builder_get_object(builder, "query"));
#if GTK_CHECK_VERSION(4, 0, 0)
	m_resultsView  = GTK_WIDGET(gtk_builder_get_object(builder, "resultsView"));
#else
	m_resultsView  = GTK_TREE_VIEW(gtk_builder_get_object(builder, "resultsView"));
#endif
    m_status    = GTK_WIDGET(gtk_builder_get_object(builder, "status"));

    // localization
    localizeButton(m_btShowAll, pSS, AP_STRING_ID_DLG_RDF_Query_ShowAll); 
    localizeButton(m_btExecute, pSS, AP_STRING_ID_DLG_RDF_Query_Execute); 
    GtkTextIter iter;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(m_query));
    gtk_text_buffer_get_iter_at_line(buffer, &iter, 0);
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Comment, text);
    gtk_text_buffer_insert(buffer, &iter, text.c_str(), -1);     

#if GTK_CHECK_VERSION(4, 0, 0)
    {
        GtkWidget *loaded = m_resultsView;
        m_resultsView = abi_column_view_take(loaded, nullptr);
        m_resultsModel = g_list_store_new(abi_rdf_query_row_get_type());
        abi_rdf_query_install_store(m_resultsView, m_resultsModel);
        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Subject, text);
        abi_rdf_query_add_column(GTK_COLUMN_VIEW(m_resultsView), text.c_str(), C_SUBJ_COLUMN);
        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Predicate, text);
        abi_rdf_query_add_column(GTK_COLUMN_VIEW(m_resultsView), text.c_str(), C_PRED_COLUMN);
        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Object, text);
        abi_rdf_query_add_column(GTK_COLUMN_VIEW(m_resultsView), text.c_str(), C_OBJ_COLUMN);
    }
#else
    GObject *selection;
    selection = G_OBJECT (gtk_tree_view_get_selection (GTK_TREE_VIEW (m_resultsView)));
    gtk_tree_selection_set_mode (GTK_TREE_SELECTION (selection), GTK_SELECTION_MULTIPLE);
    gtk_tree_view_set_headers_clickable(GTK_TREE_VIEW (m_resultsView), true );
    
    GtkTreeStore* m = gtk_tree_store_new( C_COLUMN_COUNT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING );
    gtk_tree_view_set_model( m_resultsView, GTK_TREE_MODEL( m ) );
    m_resultsModel = m;

    int colid = 0;
    GtkCellRenderer* ren = nullptr;

    colid = C_SUBJ_COLUMN;
    ren = gtk_cell_renderer_text_new ();
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Subject, text);
    w_cols[ colid ] = gtk_tree_view_column_new_with_attributes( text.c_str(), ren, "text", colid, nullptr);
    gtk_tree_view_append_column( GTK_TREE_VIEW( m_resultsView ), w_cols[ colid ] );
    gtk_tree_view_column_set_sort_column_id( w_cols[ colid ], colid );
    gtk_tree_view_column_set_resizable ( w_cols[ colid ], true );
    
    colid = C_PRED_COLUMN;
    ren = gtk_cell_renderer_text_new ();
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Predicate, text);
    w_cols[ colid ] = gtk_tree_view_column_new_with_attributes( text.c_str(), ren, "text", colid, nullptr);
    gtk_tree_view_append_column( GTK_TREE_VIEW( m_resultsView ), w_cols[ colid ] );
    gtk_tree_view_column_set_sort_column_id( w_cols[ colid ], colid );
    gtk_tree_view_column_set_resizable ( w_cols[ colid ], true );

    colid = C_OBJ_COLUMN;
    ren = gtk_cell_renderer_text_new ();
    pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_Query_Column_Object, text);
    w_cols[ colid ] = gtk_tree_view_column_new_with_attributes( text.c_str(), ren, "text", colid, nullptr);
    gtk_tree_view_append_column( GTK_TREE_VIEW( m_resultsView ), w_cols[ colid ] );
    gtk_tree_view_column_set_sort_column_id( w_cols[ colid ], colid );
    gtk_tree_view_column_set_resizable ( w_cols[ colid ], true );
#endif

    /////////////
	/// Signals
    ///
	g_signal_connect (GTK_BUTTON (m_btExecute), "clicked", 
					  G_CALLBACK (AP_UnixDialog_RDFQuery__onExecuteClicked), static_cast <gpointer>(this));
	g_signal_connect (GTK_BUTTON (m_btShowAll), "clicked", 
					  G_CALLBACK (AP_UnixDialog_RDFQuery__onShowAllClicked), static_cast <gpointer>(this));
	abi_gtk_dialog_connect_response(m_wDialog,
					  G_CALLBACK (AP_UnixDialog_RDFQuery__onDialogResponse), static_cast <gpointer>(this));
#if GTK_CHECK_VERSION(4, 0, 0)
	g_signal_connect (m_wDialog, "close-request",
					  G_CALLBACK (AP_UnixDialog_RDFQuery__onCloseRequest), static_cast <gpointer>(this));
#else
	g_signal_connect (m_wDialog, "delete-event",
					  G_CALLBACK (AP_UnixDialog_RDFQuery__onDeleteWindow), static_cast <gpointer>(this));
#endif

#ifndef WITH_REDLAND
	gtk_widget_set_sensitive(m_btExecute, FALSE);  
	gtk_widget_set_sensitive(m_btShowAll, FALSE);  
#endif

	g_object_unref(G_OBJECT(builder));
}

/*!
* Update dialog's data.
*/
void 
AP_UnixDialog_RDFQuery::_updateWindow ()
{
    UT_DEBUGMSG(("RDFQuery::_updateWindow()\n"));
	ConstructWindowName ();
	gtk_window_set_title (GTK_WINDOW (m_wDialog), m_WindowName.c_str() );
}

void 
AP_UnixDialog_RDFQuery::runModeless (XAP_Frame * pFrame)
{
	UT_DEBUGMSG (("MIQ: runModeless ()\n"));
	_constructWindow (pFrame);
	UT_ASSERT (m_wDialog);
	_updateWindow ();
	abiSetupModelessDialog(m_wDialog, pFrame, this, GTK_RESPONSE_CLOSE);
	abi_gtk_widget_show_all (m_wDialog);
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_RDFQuery::notifyActiveFrame (XAP_Frame * /*pFrame*/)
{
	UT_DEBUGMSG (("MIQ: notifyActiveFrame ()\n"));
	UT_ASSERT (m_wDialog);
	_updateWindow ();
}

void 
AP_UnixDialog_RDFQuery::activate (void)
{
	UT_ASSERT (m_wDialog);
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_RDFQuery::activate ()\n"));
	_updateWindow ();
	gtk_window_present (GTK_WINDOW (m_wDialog));
}

void 
AP_UnixDialog_RDFQuery::destroy ()
{
	UT_DEBUGMSG (("MIQ: AP_UnixDialog_RDFQuery::destroy ()\n"));
	modeless_cleanup ();
	if (m_wDialog) {
		abi_gtk_widget_destroy(m_wDialog); // TOPLEVEL
		m_wDialog = nullptr;
	}
#if GTK_CHECK_VERSION(4, 0, 0)
	g_clear_object(&m_resultsModel);
	m_resultsView = nullptr;
#endif
}

