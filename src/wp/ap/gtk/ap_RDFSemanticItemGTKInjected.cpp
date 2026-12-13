/* AbiWord
 * Copyright (C) Ben Martin 2012.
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

#include "GTKCommon.h"
#include "ap_RDFSemanticItemGTKInjected.h"
#include "pd_Document.h"
#include "fv_View.h"
#include "xap_UnixDialogHelper.h"
#include "ap_Strings.h"
#include "xap_Frame.h"
#include "xap_UnixFrameImpl.h"
#include "xap_GtkComboBoxHelpers.h"

static gchar *s_id;

struct ssList_t
{
    const XAP_String_Id translation_id;  
    const char *stylesheet;  
};

struct combo_box_t
{
    const char *itemClass;
    const char *defaultStylesheet;
    const ssList_t *ssList;
    GtkWidget *combo_box; 
    int index; 
};

static const ssList_t ssListContact[] =
{
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NICK, RDF_SEMANTIC_STYLESHEET_CONTACT_NICK},    
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME_PHONE},   
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NICK_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NICK_PHONE},   
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME_HOMEPAGE_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME_HOMEPAGE_PHONE},   
    {0, nullptr}
};

static const ssList_t ssListEvent[] =
{
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_NAME, RDF_SEMANTIC_STYLESHEET_EVENT_NAME},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_LOCATION, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_LOCATION},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_LOCATION_TIMES, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_LOCATION_TIMES},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_TIMES, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_TIMES},
    {0, nullptr}
};

static const ssList_t ssListLocation[] =
{
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_LOCATION_NAME, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME},
    {AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_LOCATION_NAME_LATLONG, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME_LATLONG},
    {0, nullptr}
};

static combo_box_t combo_box_data[] =
{
    {"Contact", RDF_SEMANTIC_STYLESHEET_CONTACT_NAME, ssListContact, nullptr, 0},
    {"Event", RDF_SEMANTIC_STYLESHEET_EVENT_NAME, ssListEvent, nullptr, 0},
    {"Location", RDF_SEMANTIC_STYLESHEET_LOCATION_NAME, ssListLocation, nullptr, 0},
    {nullptr, nullptr, nullptr, nullptr, 0}
};

static const char *getStylesheetName( const ssList_t *ssList, const gchar *translation )
{
    const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet();
    std::string text;
    int i;

    if (!translation) return nullptr;

    for (i = 0; ssList[i].stylesheet; i++)
    {
        pSS->getValueUTF8(ssList[i].translation_id, text);

        if (strcmp(translation, text.c_str()) == 0) break;
    }

    UT_DEBUGMSG(("getStylesheetName: in=\"%s\", out=\"%s\"\n", translation, ssList[i].stylesheet));

    return ssList[i].stylesheet;
}

void GDestroyNotify_GObjectSemItem(gpointer data)
{
    ap_GObjectSemItem* obj = (ap_GObjectSemItem*)data;
    delete obj;
}

PD_RDFSemanticItemHandle getHandle(GtkWidget* d)
{
    ap_GObjectSemItem* data = (ap_GObjectSemItem*)
        g_object_get_data( G_OBJECT(d), G_OBJECT_SEMITEM );
    return data->h;
}

void OnSemItemEdited ( GtkWidget* d, gint /*response_id*/, 
					   gpointer /*user_data*/)
{
    UT_DEBUGMSG(("OnSemItemEdited()\n"));
    PD_RDFSemanticItemHandle h = getHandle( d );
    h->updateFromEditorData();
    abi_gtk_widget_destroy(d); // TOPLEVEL
}



void GDestroyNotify_GObjectSemItem_List(gpointer data)
{
    ap_GObjectSemItem_List* obj = (ap_GObjectSemItem_List*)data;
    delete obj;
}
PD_RDFSemanticItems getSemItemListHandle(GtkWidget* d)
{
    ap_GObjectSemItem_List* data = (ap_GObjectSemItem_List*)
        g_object_get_data( G_OBJECT(d), G_OBJECT_SEMITEM_LIST );
    return data->cl;
}
void OnSemItemListEdited ( GtkWidget* d, gint response_id, 
						   gpointer /*user_data*/)
{
    UT_DEBUGMSG(("OnSemItemListEdited() response_id:%d\n", response_id ));
    if( response_id != GTK_RESPONSE_DELETE_EVENT )
    {
        PD_RDFSemanticItems cl = getSemItemListHandle( d );
        for( PD_RDFSemanticItems::iterator ci = cl.begin(); ci != cl.end(); ++ci )
        {
            PD_RDFSemanticItemHandle c = *ci;
            c->updateFromEditorData();
        }
    }
    abi_gtk_widget_destroy(d); // TOPLEVEL
}


/********************************************************************************/
/********************************************************************************/
/********************************************************************************/


static void
OnSemanticStylesheetsDialogResponse( GtkWidget* dialog,
                                     GtkTreeView* /*tree*/,
                                     FV_View* /*pView*/)
{
    abi_gtk_widget_destroy(dialog); // TOPLEVEL
}


static void
ApplySemanticStylesheets( const std::string& semItemClassRestriction,
                          const std::string& ssName, bool reflow )
{
    // set the RDF linking to the stylesheets
    std::list< AD_Document* > dl = XAP_App::getApp()->getDocuments();
    for( std::list< AD_Document* >::iterator diter = dl.begin(); diter != dl.end(); ++diter )
    {
        PD_Document* pDoc = dynamic_cast<PD_Document*>(*diter);
        pDoc->beginUserAtomicGlob();
        
        PD_DocumentRDFHandle rdf = pDoc->getDocumentRDF();
        PD_RDFSemanticItems   sl = rdf->getAllSemanticObjects( semItemClassRestriction );

        for( PD_RDFSemanticItems::iterator siter = sl.begin(); siter != sl.end(); ++siter )
        {
            PD_RDFSemanticItemHandle si = *siter;
            PD_RDFSemanticStylesheetHandle ss = si->findStylesheetByName(
                PD_RDFSemanticStylesheet::stylesheetTypeSystem(), ssName );

            std::set< std::string > xmlids = si->getXMLIDs();
            for( std::set< std::string >::iterator xiter = xmlids.begin(); xiter != xmlids.end(); ++xiter )
            {
                std::string xmlid = *xiter;
                PD_RDFSemanticItemViewSite vs( si, xmlid );
                vs.setStylesheetWithoutReflow( ss );
            }
        }
        pDoc->endUserAtomicGlob();
    }

    if (reflow)
    {
        UT_DEBUGMSG(("ApplySemanticStylesheets(reflowing)\n" ));

        // reflow all the viewsites
        for( std::list< AD_Document* >::iterator diter = dl.begin(); diter != dl.end(); ++diter )
        {
            PD_Document* pDoc = dynamic_cast<PD_Document*>(*diter);
            pDoc->beginUserAtomicGlob();
            pDoc->notifyPieceTableChangeStart();
            pDoc->setDontImmediatelyLayout(true);
            
            PD_DocumentRDFHandle rdf = pDoc->getDocumentRDF();
            PD_RDFSemanticItems   sl = rdf->getAllSemanticObjects( semItemClassRestriction );

            std::list<AV_View*> vl = pDoc->getAllViews();
            for( std::list<AV_View*>::iterator viter = vl.begin(); viter != vl.end(); ++viter )
            {
                FV_View* pView = dynamic_cast<FV_View*>(*viter);

                for( PD_RDFSemanticItems::iterator siter = sl.begin(); siter != sl.end(); ++siter )
                {
                    PD_RDFSemanticItemHandle si = *siter;
                    std::set< std::string > xmlids = si->getXMLIDs();
                    for( std::set< std::string >::iterator xiter = xmlids.begin(); xiter != xmlids.end(); ++xiter )
                    {
                        std::string xmlid = *xiter;
                        PD_RDFSemanticItemViewSite vs( si, xmlid );
                        vs.reflowUsingCurrentStylesheet( pView );
                    }
                }
                break;
            }
            
            pDoc->setDontImmediatelyLayout(false);
            pDoc->notifyPieceTableChangeEnd();
            pDoc->endUserAtomicGlob();
        }
    }

    UT_DEBUGMSG(("ApplySemanticStylesheets(done)\n" ));
}


static gboolean
OnSemanticStylesheetsSet_cb (GtkWidget *, GdkEvent *, combo_box_t *box)
{
    const char *t = getStylesheetName(box->ssList, abi_gtk_dropdown_get_active_id(box->combo_box));
    std::string ssName = t ? t : box->defaultStylesheet;

    UT_DEBUGMSG(("OnSemanticStylesheetsSet_cb() combo:%p\n", box->combo_box));
    UT_DEBUGMSG(("OnSemanticStylesheetsSet_cb() t:%s\n", t));
    UT_DEBUGMSG(("OnSemanticStylesheetsSet_cb() ssName:%s\n", ssName.c_str()));

    ApplySemanticStylesheets(box->itemClass, ssName, true);

    return false;
}

static gboolean
OnSemanticStylesheetsOk_cb (GtkWidget *widget, GdkEvent *event, combo_box_t *box)
{
    UT_UNUSED(widget);
    UT_UNUSED(event);

    for (int i = 0; box[i].itemClass; i++)
    {
        const char *t;
        std::string ssName;

        box[i].index = abi_gtk_dropdown_get_active(box[i].combo_box);
        
        t = getStylesheetName(box[i].ssList, abi_gtk_dropdown_get_active_id(box[i].combo_box));
        ssName = t ? t : box[i].defaultStylesheet;

        UT_DEBUGMSG(("OnSemanticStylesheetsOk_cb() combo:%p\n", box[i].combo_box));
        UT_DEBUGMSG(("OnSemanticStylesheetsOk_cb() t:%s\n", t));
        UT_DEBUGMSG(("OnSemanticStylesheetsOk_cb() ssName:%s\n", ssName.c_str()));

        ApplySemanticStylesheets(box[i].itemClass, ssName, false);
    }
    
    return false;
}

/******************************/
/******************************/
/******************************/

enum: uint8_t {
    COLUMN_REFDLG_NAME = 0,
    NUM_REFDLG_COLUMNS
};

#if GTK_CHECK_VERSION(4, 0, 0)

typedef struct _AbiRefRow AbiRefRow;
typedef struct _AbiRefRowClass AbiRefRowClass;

struct _AbiRefRow {
	GObject parent_instance;
	char *name;
	GListStore *children;
};

struct _AbiRefRowClass {
	GObjectClass parent_class;
};

static void abi_ref_row_init(AbiRefRow *self);
static void abi_ref_row_class_init(AbiRefRowClass *klass);

G_DEFINE_TYPE(AbiRefRow, abi_ref_row, G_TYPE_OBJECT)

#define ABI_REF_ROW(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), abi_ref_row_get_type(), AbiRefRow))

static void abi_ref_row_finalize(GObject *object)
{
	AbiRefRow *self = ABI_REF_ROW(object);
	g_free(self->name);
	g_clear_object(&self->children);
	G_OBJECT_CLASS(abi_ref_row_parent_class)->finalize(object);
}

static void abi_ref_row_class_init(AbiRefRowClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = abi_ref_row_finalize;
}

static void abi_ref_row_init(AbiRefRow *self)
{
	self->name = nullptr;
	self->children = nullptr;
}

static AbiRefRow *abi_ref_row_new(const char *name)
{
	AbiRefRow *self = ABI_REF_ROW(g_object_new(abi_ref_row_get_type(), nullptr));
	self->name = g_strdup(name ? name : "");
	return self;
}

static GListModel *abi_ref_children(gpointer item, gpointer)
{
	AbiRefRow *row = ABI_REF_ROW(item);
	if (!row->children || g_list_model_get_n_items(G_LIST_MODEL(row->children)) == 0)
		return nullptr;
	return G_LIST_MODEL(g_object_ref(row->children));
}

static void abi_ref_setup(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *expander = gtk_tree_expander_new();
	gtk_tree_expander_set_indent_for_depth(GTK_TREE_EXPANDER(expander), FALSE);
	GtkWidget *label = gtk_label_new(nullptr);
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_set_margin_end(label, 6);
	gtk_widget_set_margin_top(label, 2);
	gtk_widget_set_margin_bottom(label, 2);
	gtk_tree_expander_set_child(GTK_TREE_EXPANDER(expander), label);
	gtk_list_item_set_child(item, expander);
}

static void abi_ref_bind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(gtk_list_item_get_item(item));
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (!list_row || !expander)
		return;
	gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), list_row);
	const guint depth = gtk_tree_list_row_get_depth(list_row);
	gtk_widget_set_margin_start(expander, static_cast<int>(depth) * 16);
	AbiRefRow *ref = ABI_REF_ROW(gtk_tree_list_row_get_item(list_row));
	GtkWidget *label = gtk_tree_expander_get_child(GTK_TREE_EXPANDER(expander));
	if (label && ref)
		gtk_label_set_text(GTK_LABEL(label), ref->name ? ref->name : "");
	if (ref)
		g_object_unref(ref);
}

static void abi_ref_unbind(GtkSignalListItemFactory *, GtkListItem *item, gpointer)
{
	GtkWidget *expander = gtk_list_item_get_child(item);
	if (expander)
		gtk_tree_expander_set_list_row(GTK_TREE_EXPANDER(expander), nullptr);
}

static std::string abi_ref_selected_name(GtkWidget *view)
{
	if (!view)
		return "";
	GtkSelectionModel *selection = gtk_list_view_get_model(GTK_LIST_VIEW(view));
	if (!selection)
		return "";
	const guint pos = gtk_single_selection_get_selected(GTK_SINGLE_SELECTION(selection));
	if (pos == GTK_INVALID_LIST_POSITION)
		return "";
	GtkTreeListRow *list_row = GTK_TREE_LIST_ROW(g_list_model_get_item(G_LIST_MODEL(selection), pos));
	if (!list_row)
		return "";
	AbiRefRow *ref = ABI_REF_ROW(gtk_tree_list_row_get_item(list_row));
	std::string name = ref && ref->name ? ref->name : "";
	if (ref)
		g_object_unref(ref);
	g_object_unref(list_row);
	return name;
}

static GtkWidget *abi_ref_list_take(GtkWidget *tree_view, GtkSelectionModel *selection, GtkListItemFactory *factory)
{
	GtkWidget *list = gtk_list_view_new(selection, factory);
	gtk_widget_set_hexpand(list, TRUE);
	gtk_widget_set_vexpand(list, TRUE);
	gtk_widget_set_visible(list, TRUE);
	GtkWidget *parent = gtk_widget_get_parent(tree_view);
	if (parent && GTK_IS_SCROLLED_WINDOW(parent))
		gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(parent), list);
	else if (parent && GTK_IS_BOX(parent)) {
		GtkWidget *previous = gtk_widget_get_prev_sibling(tree_view);
		gtk_box_remove(GTK_BOX(parent), tree_view);
		if (previous)
			gtk_box_insert_child_after(GTK_BOX(parent), list, previous);
		else
			gtk_box_prepend(GTK_BOX(parent), list);
	}
	return list;
}

static void abi_ref_activated(GtkListView *view, guint position, gpointer user_data);

#endif

static void
OnInsertReferenceBase( GtkWidget* dialog,
#if GTK_CHECK_VERSION(4, 0, 0)
                   GtkWidget* tree,
#else
                   GtkTreeView* tree,
#endif
                   FV_View* pView )
{
    PD_Document* pDoc = pView->getDocument();
    PD_DocumentRDFHandle rdf = pDoc->getDocumentRDF();

#if GTK_CHECK_VERSION(4, 0, 0)
    std::string n = abi_ref_selected_name(tree);
#else
    std::string n = getSelectedText( GTK_TREE_VIEW (tree), COLUMN_REFDLG_NAME );
#endif
    UT_DEBUGMSG(("clicked on: %s\n", n.c_str() ));

    bool found = false;
    PD_RDFContacts clist = rdf->getContacts();
    for( PD_RDFContacts::iterator ci = clist.begin(); ci != clist.end(); ++ci )
    {
        PD_RDFContactHandle obj = *ci;
        if( obj->name() == n )
        {
            obj->insert( pView );
            found = true;
            break;
        }
    }
    if( found )
        abi_gtk_widget_destroy(dialog); // TOPLEVEL

}

static void OnInsertReference( GtkDialog* d, gint /*response_id*/, gpointer user_data)
{
    UT_DEBUGMSG(("OnInsertReference()\n"));
    FV_View* pView = (FV_View*)user_data;

#if GTK_CHECK_VERSION(4, 0, 0)
    GtkWidget* tv = GTK_WIDGET( g_object_get_data( G_OBJECT(d), G_OBJECT_TREEVIEW ));
#else
    GtkTreeView* tv = GTK_TREE_VIEW( g_object_get_data( G_OBJECT(d), G_OBJECT_TREEVIEW ));
#endif
    OnInsertReferenceBase( GTK_WIDGET(d), tv, pView );
}

#if GTK_CHECK_VERSION(4, 0, 0)
static void abi_ref_activated(GtkListView *view, guint position, gpointer user_data)
{
    GtkSelectionModel *selection = gtk_list_view_get_model(view);
    if (selection)
        gtk_single_selection_set_selected(GTK_SINGLE_SELECTION(selection), position);
    FV_View *pView = static_cast<FV_View *>(user_data);
    GtkWidget *d = GTK_WIDGET(g_object_get_data(G_OBJECT(view), G_OBJECT_WINDOW));
    OnInsertReferenceBase(d, GTK_WIDGET(view), pView);
}
#else
static void
OnInsertReferenceDblClicked( GtkTreeView       * tree,
                             GtkTreePath       * /*path*/,
                             GtkTreeViewColumn * /*col*/,
                             gpointer		    user_data )
{
    FV_View* pView = (FV_View*)user_data;

    GtkWidget* d = GTK_WIDGET(g_object_get_data( G_OBJECT(tree), G_OBJECT_WINDOW ));
    OnInsertReferenceBase( d, tree, pView );
}
#endif


/******************************/
/******************************/
/******************************/

class PD_RDFDialogsGTK : public PD_RDFDialogs
{
private:
    void _setIcon (GtkWidget *window)
    {
        XAP_Frame *lff = XAP_App::getApp()->getLastFocussedFrame();
        XAP_UnixFrameImpl *pUnixFrameImpl = static_cast<XAP_UnixFrameImpl *>(lff->getFrameImpl());
#if !GTK_CHECK_VERSION(4, 0, 0)
        GtkWidget *top = gtk_widget_get_toplevel(pUnixFrameImpl->getTopLevelWindow());

        if (gtk_widget_is_toplevel(top))
        {
            GdkPixbuf *icon = gtk_window_get_icon(GTK_WINDOW(top));

            if (icon) gtk_window_set_icon(GTK_WINDOW(window), icon);
        }
#else
        (void)window;
        (void)pUnixFrameImpl;
#endif
    }
public:
    PD_RDFDialogsGTK()
    {
        PD_DocumentRDF::setRDFDialogs( this );
    }
    ~PD_RDFDialogsGTK()
    {
        g_free(s_id);
    }
    virtual void runSemanticStylesheetsDialog(FV_View* pView) override
    {
        const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet();
        std::string text;

        GtkBuilder* builder   = newDialogBuilderFromResource("ap_UnixDialog_SemanticStylesheets.ui");
        GtkWidget*  window    = GTK_WIDGET(gtk_builder_get_object(builder, "window"));
        GtkWidget*  lbExplanation = GTK_WIDGET(gtk_builder_get_object(builder, "lbExplanation"));         
        combo_box_data[0].combo_box = GTK_WIDGET(gtk_builder_get_object(builder, "contacts"));
        combo_box_data[1].combo_box = GTK_WIDGET(gtk_builder_get_object(builder, "events"));
        combo_box_data[2].combo_box = GTK_WIDGET(gtk_builder_get_object(builder, "locations"));
        GtkWidget*  setContacts  = GTK_WIDGET(gtk_builder_get_object(builder, "setContacts"));
        GtkWidget*  setEvents    = GTK_WIDGET(gtk_builder_get_object(builder, "setEvents"));
        GtkWidget*  setLocations = GTK_WIDGET(gtk_builder_get_object(builder, "setLocations"));
        GtkWidget*  setAll       = GTK_WIDGET(gtk_builder_get_object(builder, "setAll"));

        // localization

        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_SemanticStylesheets_Explanation, text);
        text += "\xe2\x80\xa9";     // paragraph separator 
        gtk_label_set_text(GTK_LABEL(lbExplanation), text.c_str());
        localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbContacts")), pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Contacts);
        localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbEvents")), pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Events);
        localizeLabel(GTK_WIDGET(gtk_builder_get_object(builder, "lbLocations")), pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Locations);
        localizeButton(setContacts, pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Set);        
        localizeButton(setEvents, pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Set);        
        localizeButton(setLocations, pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Set);        
        localizeButton(setAll, pSS, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Set);        
        // combo boxes
        for (int i = 0; ssListContact[i].stylesheet; i++)
        {
            pSS->getValueUTF8(ssListContact[i].translation_id, text);
            abi_gtk_dropdown_append_id(combo_box_data[0].combo_box, text.c_str(), text.c_str());
        }
        for (int i = 0; ssListEvent[i].stylesheet; i++)
        {
            pSS->getValueUTF8(ssListEvent[i].translation_id, text);
            abi_gtk_dropdown_append_id(combo_box_data[1].combo_box, text.c_str(), text.c_str());
        }
        for (int i = 0; ssListLocation[i].stylesheet; i++)
        {
            pSS->getValueUTF8(ssListLocation[i].translation_id, text);
            abi_gtk_dropdown_append_id(combo_box_data[2].combo_box, text.c_str(), text.c_str());
        }
        abi_gtk_dropdown_set_active(combo_box_data[0].combo_box, combo_box_data[0].index); 
        abi_gtk_dropdown_set_active(combo_box_data[1].combo_box, combo_box_data[1].index); 
        abi_gtk_dropdown_set_active(combo_box_data[2].combo_box, combo_box_data[2].index); 

        // set max. text width for explanation
        GtkRequisition requisition;
        gtk_widget_get_preferred_size(gtk_widget_get_parent(lbExplanation), &requisition, nullptr);
        gtk_widget_set_size_request(lbExplanation, requisition.width, -1);

        // window title and icon
        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_SemanticStylesheets_Title, text);
        gtk_window_set_title(GTK_WINDOW(window), text.c_str());
        _setIcon(window);

        g_signal_connect (setContacts,  "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb),  &combo_box_data[0] );
        g_signal_connect (setEvents,    "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb),    &combo_box_data[1] );
        g_signal_connect (setLocations, "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb), &combo_box_data[2] );

        g_signal_connect (setAll, "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb),  &combo_box_data[0] );
        g_signal_connect (setAll, "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb),    &combo_box_data[1] );
        g_signal_connect (setAll, "button-release-event", G_CALLBACK (OnSemanticStylesheetsSet_cb), &combo_box_data[2] );
    
        g_signal_connect(GTK_WIDGET(gtk_builder_get_object(builder, "OK")), "button-release-event", G_CALLBACK(OnSemanticStylesheetsOk_cb), combo_box_data);                
    
        abi_gtk_dialog_connect_response(window,  G_CALLBACK(OnSemanticStylesheetsDialogResponse), pView );
        abi_gtk_widget_show_all (window);
        
    }
    std::pair<PT_DocPosition, PT_DocPosition> runInsertReferenceDialog(FV_View* pView) override
    {
        const XAP_StringSet *pSS = XAP_App::getApp()->getStringSet();
        std::string text;

        GtkBuilder* builder = newDialogBuilderFromResource("pd_RDFInsertReference.ui");
        GtkWidget*  window  = GTK_WIDGET(gtk_builder_get_object(builder, "window"));
        GtkWidget*  tv      = GTK_WIDGET(gtk_builder_get_object(builder, "tv"));

        // localization
        GtkWidget *ok = GTK_WIDGET(gtk_builder_get_object(builder, "ok"));
        localizeButton(ok, pSS, AP_STRING_ID_DLG_RDF_SemanticItemInsert_Ok);

        // window title and icon
        pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_SemanticItemInsert_Title, text);
        gtk_window_set_title(GTK_WINDOW(window), text.c_str());
        _setIcon(window);

        PD_Document* pDoc = pView->getDocument();
        PD_DocumentRDFHandle rdf = pDoc->getDocumentRDF();

        PD_RDFContacts l = rdf->getContacts();
#if GTK_CHECK_VERSION(4, 0, 0)
        GListStore *root = g_list_store_new(abi_ref_row_get_type());
        if (l.begin() != l.end())
        {
            pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_SemanticItemInsert_Column_Refdlg, text);
            AbiRefRow *parent = abi_ref_row_new(text.c_str());
            parent->children = g_list_store_new(abi_ref_row_get_type());
            for (PD_RDFContacts::iterator iter = l.begin(); iter != l.end(); ++iter) {
                AbiRefRow *child = abi_ref_row_new((*iter)->name().c_str());
                g_list_store_append(parent->children, child);
                g_object_unref(child);
            }
            g_list_store_append(root, parent);
            g_object_unref(parent);
        }
        GtkTreeListModel *tree = gtk_tree_list_model_new(G_LIST_MODEL(root),
            FALSE, FALSE, abi_ref_children, nullptr, nullptr);
        GtkSingleSelection *selection = gtk_single_selection_new(nullptr);
        gtk_single_selection_set_autoselect(selection, FALSE);
        gtk_single_selection_set_can_unselect(selection, TRUE);
        gtk_single_selection_set_model(selection, G_LIST_MODEL(tree));
        g_object_unref(tree);
        GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
        g_signal_connect(factory, "setup", G_CALLBACK(abi_ref_setup), nullptr);
        g_signal_connect(factory, "bind", G_CALLBACK(abi_ref_bind), nullptr);
        g_signal_connect(factory, "unbind", G_CALLBACK(abi_ref_unbind), nullptr);
        tv = abi_ref_list_take(tv, GTK_SELECTION_MODEL(selection), factory);
        GtkTreeListModel *installed = GTK_TREE_LIST_MODEL(gtk_single_selection_get_model(
            GTK_SINGLE_SELECTION(gtk_list_view_get_model(GTK_LIST_VIEW(tv)))));
        if (g_list_model_get_n_items(G_LIST_MODEL(installed)) > 0) {
            GtkTreeListRow *row = gtk_tree_list_model_get_row(installed, 0);
            gtk_tree_list_row_set_expanded(row, TRUE);
            g_object_unref(row);
        }
        g_object_set_data( G_OBJECT(tv),     G_OBJECT_WINDOW,   window );
        g_object_set_data( G_OBJECT(window), G_OBJECT_TREEVIEW, tv );
        g_signal_connect(tv, "activate", G_CALLBACK(abi_ref_activated), static_cast<gpointer>(pView));
#else
        {
            GtkTreeStore *store = gtk_tree_store_new ( NUM_REFDLG_COLUMNS, G_TYPE_STRING );
            gtk_tree_view_set_model (GTK_TREE_VIEW (tv), GTK_TREE_MODEL (store));
            g_object_unref (G_OBJECT (store));
        }

        GtkTreeModel *model = gtk_tree_view_get_model (GTK_TREE_VIEW (tv));

        GtkTreeViewColumn *column = nullptr;
        GtkCellRenderer *renderer = nullptr;
        renderer = gtk_cell_renderer_text_new ();
        gtk_tree_view_insert_column_with_attributes (GTK_TREE_VIEW (tv),
                                                     -1, "Name", renderer,
                                                     "text", COLUMN_REFDLG_NAME,
                                                     nullptr);
        column = gtk_tree_view_get_column (GTK_TREE_VIEW (tv), COLUMN_REFDLG_NAME );
        gtk_tree_view_column_set_sort_column_id (column, COLUMN_REFDLG_NAME );

        GtkTreeIter giter;
        GtkTreeIter parentiter;

        if (l.begin() != l.end())
        {
            pSS->getValueUTF8(AP_STRING_ID_DLG_RDF_SemanticItemInsert_Column_Refdlg, text);
            gtk_tree_store_append(GTK_TREE_STORE(model), &parentiter, nullptr);
            gtk_tree_store_set (GTK_TREE_STORE (model), &parentiter, 
                                COLUMN_REFDLG_NAME, text.c_str(),
                                -1);
        }
    
        for( PD_RDFContacts::iterator iter = l.begin(); iter != l.end(); ++iter )
        {
            PD_RDFContactHandle c = *iter;
            gtk_tree_store_append (GTK_TREE_STORE (model), &giter, &parentiter );
            gtk_tree_store_set (GTK_TREE_STORE (model), &giter, 
                                COLUMN_REFDLG_NAME, c->name().c_str(),
                                -1);

        }
        gtk_tree_view_expand_all(GTK_TREE_VIEW(tv));
        g_object_set_data( G_OBJECT(tv),     G_OBJECT_WINDOW,   window );
        g_object_set_data( G_OBJECT(window), G_OBJECT_TREEVIEW, tv );
    
        g_signal_connect (GTK_TREE_VIEW (tv), "row-activated", 
                          G_CALLBACK (OnInsertReferenceDblClicked), static_cast <gpointer>(pView));
#endif
        abi_gtk_dialog_connect_response(window,  G_CALLBACK(OnInsertReference), pView );
        abi_gtk_widget_show_all (window);

        std::pair< PT_DocPosition, PT_DocPosition > ret;
        return ret;
    }
    
};

namespace 
{
    PD_RDFDialogsGTK __obj;
};
