/* AbiWord
 * Copyright (C) 2011-2026 AbiWord contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <string>
#include <vector>
#include <set>
#include <map>

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include "ut_conversion.h"
#include "ut_std_string.h"
#include "xap_App.h"
#include "xap_Frame.h"
#include "xap_Strings.h"
#include "xap_CocoaDialog_Utilities.h"
#include "ap_Strings.h"
#include "ap_RDFContact.h"
#include "ap_RDFEvent.h"
#include "ap_RDFLocation.h"
#include "fv_View.h"
#include "pd_Document.h"

static NSString * xap_plain(const XAP_StringSet * pSS, XAP_String_Id ident)
{
	return [LocalizedString(pSS, ident) stringByReplacingOccurrencesOfString:@"&" withString:@""];
}

static NSString * xap_utf8(const std::string & text)
{
	return [NSString stringWithUTF8String:text.c_str()] ?: @"";
}

static std::string xap_field(NSTextField * field)
{
	NSString * value = [field stringValue];
	return value ? [value UTF8String] : "";
}

struct AP_RDFFieldGroup
{
	std::string title;
	std::vector< std::string > labels;
	std::vector< std::string > values;
};

@interface AP_RDFNameSource : NSObject <NSTableViewDataSource>
{
	NSArray * m_names;
}
- (void)setNames:(NSArray *)names;
@end

@implementation AP_RDFNameSource
- (void)setNames:(NSArray *)names { m_names = names; }
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView
{
	UT_UNUSED(tableView);
	return [m_names count];
}
- (id)tableView:(NSTableView *)tableView objectValueForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
	UT_UNUSED(tableView);
	UT_UNUSED(column);
	return [m_names objectAtIndex:row];
}
@end

@interface AP_RDFFieldController : NSObject
{
	NSInteger m_answer;
}
- (IBAction)accept:(id)sender;
- (IBAction)cancel:(id)sender;
@end

@implementation AP_RDFFieldController
- (IBAction)accept:(id)sender { m_answer = 1; XAP_CocoaStopModal(); }
- (IBAction)cancel:(id)sender { m_answer = 0; XAP_CocoaStopModal(); }
- (NSInteger)answer { return m_answer; }
@end

static bool cocoa_editGroups(const char * title, std::vector< AP_RDFFieldGroup > & groups)
{
	if (groups.empty())
		return false;
	const CGFloat width = 460;
	const CGFloat row = 28;
	CGFloat height = 64;
	for (size_t g = 0; g < groups.size(); ++g)
		height += 28 + row * groups[g].labels.size() + 8;
	if (height < 180)
		height = 180;
	if (height > 640)
		height = 640;

	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, width, height)
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:xap_utf8(title ? title : "")];
	[window center];
	NSView * content = [window contentView];
	const XAP_StringSet * pSS = XAP_App::getApp()->getStringSet();
	AP_RDFFieldController * controller = [[AP_RDFFieldController alloc] init];

	NSScrollView * scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(12, 52, width - 24, height - 64)];
	[scroll setHasVerticalScroller:YES];
	[scroll setDrawsBackground:NO];
	NSView * document = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, width - 40, height)];
	CGFloat y = 8;
	std::vector< std::vector< NSTextField * > > editors(groups.size());
	for (size_t g = 0; g < groups.size(); ++g)
	{
		if (groups.size() > 1)
		{
			NSTextField * heading = [NSTextField labelWithString:xap_utf8(groups[g].title)];
			[heading setFrame:NSMakeRect(8, y, width - 56, 20)];
			[document addSubview:heading];
			y += 24;
		}
		editors[g].resize(groups[g].labels.size());
		for (size_t i = 0; i < groups[g].labels.size(); ++i)
		{
			NSTextField * name = [NSTextField labelWithString:xap_utf8(groups[g].labels[i])];
			NSTextField * value = [[NSTextField alloc] initWithFrame:NSMakeRect(150, y, width - 210, 22)];
			[name setFrame:NSMakeRect(8, y, 136, 22)];
			[value setStringValue:xap_utf8(groups[g].values[i])];
			[document addSubview:name];
			[document addSubview:value];
			editors[g][i] = value;
			y += row;
		}
		y += 8;
	}
	[document setFrame:NSMakeRect(0, 0, width - 40, y)];
	[scroll setDocumentView:document];
	[content addSubview:scroll];

	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_Cancel)
		target:controller action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(pSS, XAP_STRING_ID_DLG_OK)
		target:controller action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(width - 180, 14, 76, 28)];
	[ok setFrame:NSMakeRect(width - 96, 14, 76, 28)];
	[ok setKeyEquivalent:@"\r"];
	[content addSubview:cancel];
	[content addSubview:ok];

	XAP_CocoaRunModal(window);
	const bool accepted = [controller answer] == 1;
	if (accepted)
	{
		for (size_t g = 0; g < groups.size(); ++g)
			for (size_t i = 0; i < editors[g].size(); ++i)
				groups[g].values[i] = xap_field(editors[g][i]);
	}
	[window orderOut:nil];
	return accepted;
}

static std::string cocoa_chooseFile(bool save, const char * title, const char * extension)
{
	NSSavePanel * panel = save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
	if (title && *title)
		[panel setTitle:xap_utf8(title)];
	if (extension && *extension)
	{
		NSString * ext = [NSString stringWithUTF8String:extension];
		if ([ext hasPrefix:@"."])
			ext = [ext substringFromIndex:1];
		UTType * type = [UTType typeWithFilenameExtension:ext];
		if (type)
			[panel setAllowedContentTypes:@[type]];
	}
	if ([panel runModal] != NSModalResponseOK)
		return "";
	NSString * path = [[panel URL] path];
	return path ? [path UTF8String] : "";
}

static void reflowSemanticName(const PD_RDFSemanticItemHandle & item, const char * sheetName)
{
	if (!item || !sheetName)
		return;
	XAP_Frame * frame = XAP_App::getApp()->getLastFocussedFrame();
	FV_View * view = frame ? static_cast<FV_View *>(frame->getCurrentView()) : nullptr;
	if (!view)
		return;
	PD_RDFSemanticStylesheetHandle sheet = item->findStylesheetByName(
		PD_RDFSemanticStylesheet::stylesheetTypeSystem(), sheetName);
	if (!sheet)
		return;
	const std::set< std::string > ids = item->getXMLIDs();
	if (ids.empty())
		return;
	PD_RDFSemanticItemViewSite site(item, *ids.begin());
	site.applyStylesheet(view, sheet);
}

static void applyStylesheets(const std::string & klass, const std::string & sheetName, bool reflow)
{
	std::list< AD_Document * > documents = XAP_App::getApp()->getDocuments();
	for (std::list< AD_Document * >::iterator it = documents.begin(); it != documents.end(); ++it)
	{
		PD_Document * document = dynamic_cast<PD_Document *>(*it);
		if (!document)
			continue;
		document->beginUserAtomicGlob();
		PD_DocumentRDFHandle rdf = document->getDocumentRDF();
		if (rdf)
		{
			PD_RDFSemanticItems items = rdf->getAllSemanticObjects(klass);
			for (PD_RDFSemanticItems::iterator item = items.begin(); item != items.end(); ++item)
			{
				PD_RDFSemanticStylesheetHandle sheet = (*item)->findStylesheetByName(
					PD_RDFSemanticStylesheet::stylesheetTypeSystem(), sheetName);
				const std::set< std::string > ids = (*item)->getXMLIDs();
				for (std::set< std::string >::const_iterator id = ids.begin(); id != ids.end(); ++id)
				{
					PD_RDFSemanticItemViewSite site(*item, *id);
					site.setStylesheetWithoutReflow(sheet);
				}
			}
		}
		document->endUserAtomicGlob();
	}
	if (!reflow)
		return;
	for (std::list< AD_Document * >::iterator it = documents.begin(); it != documents.end(); ++it)
	{
		PD_Document * document = dynamic_cast<PD_Document *>(*it);
		if (!document)
			continue;
		document->beginUserAtomicGlob();
		document->notifyPieceTableChangeStart();
		document->setDontImmediatelyLayout(true);
		PD_DocumentRDFHandle rdf = document->getDocumentRDF();
		if (rdf)
		{
			PD_RDFSemanticItems items = rdf->getAllSemanticObjects(klass);
			std::list< AV_View * > views = document->getAllViews();
			FV_View * view = views.empty() ? nullptr : dynamic_cast<FV_View *>(views.front());
			if (view)
			{
				for (PD_RDFSemanticItems::iterator item = items.begin(); item != items.end(); ++item)
				{
					const std::set< std::string > ids = (*item)->getXMLIDs();
					for (std::set< std::string >::const_iterator id = ids.begin(); id != ids.end(); ++id)
					{
						PD_RDFSemanticItemViewSite site(*item, *id);
						site.reflowUsingCurrentStylesheet(view);
					}
				}
			}
		}
		document->setDontImmediatelyLayout(false);
		document->notifyPieceTableChangeEnd();
		document->endUserAtomicGlob();
	}
}

class AP_CocoaRDFContact : public AP_RDFContact
{
	std::string m_inName, m_inNick, m_inEmail, m_inHome, m_inImage, m_inPhone, m_inJabber;
public:
	AP_CocoaRDFContact(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator & it)
		: AP_RDFContact(rdf, it) {}
	virtual void * createEditor() override { return nullptr; }
	virtual void updateFromEditorData(PD_DocumentRDFMutationHandle m) override;
	virtual void showEditorWindow(const PD_RDFSemanticItemHandle & c) override;
	virtual void showEditorWindow(const PD_RDFSemanticItems & cl) override;
	virtual std::string getImportFromFileName(const std::string & filename,
		std::list< std::pair< std::string, std::string > >) const override;
	virtual std::string getExportToFileName(const std::string & filename, std::string,
		std::list< std::pair< std::string, std::string > >) const override;
	void fill(AP_RDFFieldGroup & group) const;
	void take(const AP_RDFFieldGroup & group);
};

class AP_CocoaRDFEvent : public AP_RDFEvent
{
	std::string m_inSummary, m_inLocation, m_inDesc, m_inStart, m_inEnd;
public:
	AP_CocoaRDFEvent(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator & it)
		: AP_RDFEvent(rdf, it) {}
	virtual void * createEditor() override { return nullptr; }
	virtual void updateFromEditorData(PD_DocumentRDFMutationHandle m) override;
	virtual void showEditorWindow(const PD_RDFSemanticItemHandle & c) override;
	virtual void showEditorWindow(const PD_RDFSemanticItems & cl) override;
	void fill(AP_RDFFieldGroup & group) const;
	void take(const AP_RDFFieldGroup & group);
};

class AP_CocoaRDFLocation : public AP_RDFLocation
{
	std::string m_inDesc, m_inLat, m_inLong;
public:
	AP_CocoaRDFLocation(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator & it, bool isGeo84)
		: AP_RDFLocation(rdf, it, isGeo84) {}
	virtual void * createEditor() override { return nullptr; }
	virtual void updateFromEditorData(PD_DocumentRDFMutationHandle m) override;
	virtual void showEditorWindow(const PD_RDFSemanticItemHandle & c) override;
	virtual void showEditorWindow(const PD_RDFSemanticItems & cl) override;
	void fill(AP_RDFFieldGroup & group) const;
	void take(const AP_RDFFieldGroup & group);
};

static const char * s_contactLabels[] = { "Name", "Nick", "Email", "Home page", "Image", "Phone", "Jabber" };
static const char * s_eventLabels[] = { "Summary", "Location", "Description", "Start", "End" };
static const char * s_locationLabels[] = { "Description", "Latitude", "Longitude" };

void AP_CocoaRDFContact::fill(AP_RDFFieldGroup & group) const
{
	group.title = name().empty() ? "Contact" : name();
	group.labels.assign(s_contactLabels, s_contactLabels + 7);
	group.values = { m_name, m_nick, m_email, m_homePage, m_imageUrl, m_phone, m_jabberID };
}

void AP_CocoaRDFContact::take(const AP_RDFFieldGroup & group)
{
	if (group.values.size() < 7)
		return;
	m_inName = group.values[0];
	m_inNick = group.values[1];
	m_inEmail = group.values[2];
	m_inHome = group.values[3];
	m_inImage = group.values[4];
	m_inPhone = group.values[5];
	m_inJabber = group.values[6];
}

void AP_CocoaRDFContact::updateFromEditorData(PD_DocumentRDFMutationHandle m)
{
	if (m_linkingSubject.toString().empty())
		m_linkingSubject = PD_URI(XAP_App::getApp()->createUUIDString());
	const std::string base = "http://xmlns.com/foaf/0.1/";
	setRDFType(m, base + "Person");
	updateTriple(m, m_name, m_inName, PD_URI(base + "name"));
	updateTriple(m, m_nick, m_inNick, PD_URI(base + "nick"));
	updateTriple(m, m_email, m_inEmail, PD_URI(base + "mbox"));
	updateTriple(m, m_homePage, m_inHome, PD_URI(base + "homepage"));
	updateTriple(m, m_imageUrl, m_inImage, PD_URI(base + "image"));
	updateTriple(m, m_phone, m_inPhone, PD_URI(base + "phone"));
	updateTriple(m, m_jabberID, m_inJabber, PD_URI(base + "jabberid"));
}

void AP_CocoaRDFEvent::fill(AP_RDFFieldGroup & group) const
{
	group.title = name().empty() ? m_summary : name();
	if (group.title.empty())
		group.title = "Event";
	group.labels.assign(s_eventLabels, s_eventLabels + 5);
	group.values = { m_summary, m_location, m_desc, toTimeString(m_dtstart), toTimeString(m_dtend) };
}

void AP_CocoaRDFEvent::take(const AP_RDFFieldGroup & group)
{
	if (group.values.size() < 5)
		return;
	m_inSummary = group.values[0];
	m_inLocation = group.values[1];
	m_inDesc = group.values[2];
	m_inStart = group.values[3];
	m_inEnd = group.values[4];
}

void AP_CocoaRDFEvent::updateFromEditorData(PD_DocumentRDFMutationHandle m)
{
	if (m_linkingSubject.toString().empty())
		m_linkingSubject = PD_URI(XAP_App::getApp()->createUUIDString());
	const std::string base = "http://www.w3.org/2002/12/cal/icaltzd#";
	setRDFType(m, base + "Vevent");
	updateTriple(m, m_uid, m_uid, PD_URI(base + "uid"));
	updateTriple(m, m_summary, m_inSummary, PD_URI(base + "summary"));
	updateTriple(m, m_location, m_inLocation, PD_URI(base + "location"));
	updateTriple(m, m_desc, m_inDesc, PD_URI(base + "description"));
	updateTriple(m, m_dtstart, parseTimeString(m_inStart), PD_URI(base + "dtstart"));
	updateTriple(m, m_dtend, parseTimeString(m_inEnd), PD_URI(base + "dtend"));
}

void AP_CocoaRDFLocation::fill(AP_RDFFieldGroup & group) const
{
	group.title = name().empty() ? "Location" : name();
	group.labels.assign(s_locationLabels, s_locationLabels + 3);
	group.values = { m_desc, tostr(m_dlat), tostr(m_dlong) };
}

void AP_CocoaRDFLocation::take(const AP_RDFFieldGroup & group)
{
	if (group.values.size() < 3)
		return;
	m_inDesc = group.values[0];
	m_inLat = group.values[1];
	m_inLong = group.values[2];
}

void AP_CocoaRDFLocation::updateFromEditorData(PD_DocumentRDFMutationHandle m)
{
	const std::string dcBase = "http://purl.org/dc/elements/1.1/";
	const std::string rdfBase = "http://www.w3.org/1999/02/22-rdf-syntax-ns#";
	if (m_linkingSubject.toString().empty())
		m_linkingSubject = PD_URI(XAP_App::getApp()->createUUIDString());
	if (!m_isGeo84 && m_joiner.empty())
	{
		m_joiner = PD_Object(XAP_App::getApp()->createUUIDString());
		m->add(linkingSubject(), PD_URI(rdfBase + "rest"), m_joiner);
	}
	updateTriple(m, m_desc, m_inDesc, PD_URI(dcBase + "title"));
	const double latitude = toType<double>(m_inLat.c_str());
	const double longitude = toType<double>(m_inLong.c_str());
	if (m_isGeo84)
	{
		const std::string wgs = "http://www.w3.org/2003/01/geo/wgs84_pos#";
		updateTriple(m, m_dlat, latitude, PD_URI(wgs + "lat"));
		updateTriple(m, m_dlong, longitude, PD_URI(wgs + "long"));
	}
	else
	{
		updateTriple(m, m_dlat, latitude, PD_URI(rdfBase + "first"), linkingSubject());
		updateTriple(m, m_dlong, longitude, PD_URI(rdfBase + "first"), m_joiner);
	}
}

static void fillGroup(PD_RDFSemanticItem * item, AP_RDFFieldGroup & group)
{
	if (AP_CocoaRDFContact * contact = dynamic_cast<AP_CocoaRDFContact *>(item))
		contact->fill(group);
	else if (AP_CocoaRDFEvent * event = dynamic_cast<AP_CocoaRDFEvent *>(item))
		event->fill(group);
	else if (AP_CocoaRDFLocation * location = dynamic_cast<AP_CocoaRDFLocation *>(item))
		location->fill(group);
}

static void takeGroup(PD_RDFSemanticItem * item, const AP_RDFFieldGroup & group)
{
	if (AP_CocoaRDFContact * contact = dynamic_cast<AP_CocoaRDFContact *>(item))
		contact->take(group);
	else if (AP_CocoaRDFEvent * event = dynamic_cast<AP_CocoaRDFEvent *>(item))
		event->take(group);
	else if (AP_CocoaRDFLocation * location = dynamic_cast<AP_CocoaRDFLocation *>(item))
		location->take(group);
}

static bool editSemanticItems(const PD_RDFSemanticItems & items, const char * title)
{
	std::vector< AP_RDFFieldGroup > groups;
	std::vector< PD_RDFSemanticItem * > raw;
	for (PD_RDFSemanticItems::const_iterator it = items.begin(); it != items.end(); ++it)
	{
		AP_RDFFieldGroup group;
		fillGroup(it->get(), group);
		if (group.labels.empty())
			continue;
		groups.push_back(group);
		raw.push_back(it->get());
	}
	if (!cocoa_editGroups(title, groups))
		return false;
	for (size_t i = 0; i < raw.size(); ++i)
	{
		takeGroup(raw[i], groups[i]);
		raw[i]->updateFromEditorData();
	}
	return true;
}

void AP_CocoaRDFContact::showEditorWindow(const PD_RDFSemanticItemHandle & c)
{
	if (!c)
		return;
	PD_RDFSemanticItems items;
	items.push_back(c);
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	if (editSemanticItems(items, strings->getValue(AP_STRING_ID_DLG_RDF_Insert_NewContact)))
		reflowSemanticName(c, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME);
}

void AP_CocoaRDFContact::showEditorWindow(const PD_RDFSemanticItems & cl)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	if (editSemanticItems(cl, strings->getValue(AP_STRING_ID_DLG_RDF_Insert_NewContact)))
	{
		for (PD_RDFSemanticItems::const_iterator it = cl.begin(); it != cl.end(); ++it)
			reflowSemanticName(*it, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME);
	}
}

void AP_CocoaRDFEvent::showEditorWindow(const PD_RDFSemanticItemHandle & c)
{
	if (!c)
		return;
	PD_RDFSemanticItems items;
	items.push_back(c);
	if (editSemanticItems(items, "Event"))
		reflowSemanticName(c, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY);
}

void AP_CocoaRDFEvent::showEditorWindow(const PD_RDFSemanticItems & cl)
{
	if (editSemanticItems(cl, "Event"))
	{
		for (PD_RDFSemanticItems::const_iterator it = cl.begin(); it != cl.end(); ++it)
			reflowSemanticName(*it, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY);
	}
}

void AP_CocoaRDFLocation::showEditorWindow(const PD_RDFSemanticItemHandle & c)
{
	if (!c)
		return;
	PD_RDFSemanticItems items;
	items.push_back(c);
	if (editSemanticItems(items, "Location"))
		reflowSemanticName(c, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME);
}

void AP_CocoaRDFLocation::showEditorWindow(const PD_RDFSemanticItems & cl)
{
	if (editSemanticItems(cl, "Location"))
	{
		for (PD_RDFSemanticItems::const_iterator it = cl.begin(); it != cl.end(); ++it)
			reflowSemanticName(*it, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME);
	}
}

std::string AP_CocoaRDFContact::getImportFromFileName(const std::string & filename,
	std::list< std::pair< std::string, std::string > >) const
{
	if (!filename.empty())
		return filename;
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	return cocoa_chooseFile(false, strings->getValue(AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_NEW_CONTACT_FROM_FILE), "vcf");
}

std::string AP_CocoaRDFContact::getExportToFileName(const std::string & filename, std::string,
	std::list< std::pair< std::string, std::string > >) const
{
	if (!filename.empty())
		return filename;
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	return cocoa_chooseFile(true, strings->getValue(AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_NEW_CONTACT_FROM_FILE), "vcf");
}

class AP_CocoaSemanticItemFactory : public PD_SemanticItemFactory
{
public:
	AP_CocoaSemanticItemFactory()
	{
		PD_DocumentRDF::setSemanticItemFactory(this);
	}
	virtual PD_RDFContact * createContact(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator it) override
	{
		return new AP_CocoaRDFContact(rdf, it);
	}
	virtual PD_RDFEvent * createEvent(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator it) override
	{
		return new AP_CocoaRDFEvent(rdf, it);
	}
	virtual PD_RDFLocation * createLocation(PD_DocumentRDFHandle rdf, PD_ResultBindings_t::iterator it, bool isGeo84 = false) override
	{
		return new AP_CocoaRDFLocation(rdf, it, isGeo84);
	}
};

static AP_CocoaSemanticItemFactory s_cocoaSemanticItems;

struct AP_StylesheetChoice
{
	XAP_String_Id label;
	const char * name;
};

static const AP_StylesheetChoice s_contactSheets[] = {
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NICK, RDF_SEMANTIC_STYLESHEET_CONTACT_NICK },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME_PHONE },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NICK_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NICK_PHONE },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_CONTACT_NAME_HOMEPAGE_PHONE, RDF_SEMANTIC_STYLESHEET_CONTACT_NAME_HOMEPAGE_PHONE }
};

static const AP_StylesheetChoice s_eventSheets[] = {
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_NAME, RDF_SEMANTIC_STYLESHEET_EVENT_NAME },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_LOCATION, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_LOCATION },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_LOCATION_TIMES, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_LOCATION_TIMES },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_EVENT_SUMMARY_TIMES, RDF_SEMANTIC_STYLESHEET_EVENT_SUMMARY_TIMES }
};

static const AP_StylesheetChoice s_locationSheets[] = {
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_LOCATION_NAME, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME },
	{ AP_STRING_ID_MENU_LABEL_RDF_SEMITEM_STYLESHEET_LOCATION_NAME_LATLONG, RDF_SEMANTIC_STYLESHEET_LOCATION_NAME_LATLONG }
};

static void fillPopup(NSPopUpButton * popup, const AP_StylesheetChoice * choices, size_t count, const XAP_StringSet * strings)
{
	[popup removeAllItems];
	for (size_t i = 0; i < count; ++i)
		[popup addItemWithTitle:xap_plain(strings, choices[i].label)];
	[popup selectItemAtIndex:0];
}

@interface AP_RDFStylesheetController : NSObject
{
	NSPopUpButton * m_contacts;
	NSPopUpButton * m_events;
	NSPopUpButton * m_locations;
}
- (void)setContacts:(NSPopUpButton *)contacts events:(NSPopUpButton *)events locations:(NSPopUpButton *)locations;
- (IBAction)applyContacts:(id)sender;
- (IBAction)applyEvents:(id)sender;
- (IBAction)applyLocations:(id)sender;
- (IBAction)applyAll:(id)sender;
- (IBAction)accept:(id)sender;
@end

@implementation AP_RDFStylesheetController

- (void)setContacts:(NSPopUpButton *)contacts events:(NSPopUpButton *)events locations:(NSPopUpButton *)locations
{
	m_contacts = contacts;
	m_events = events;
	m_locations = locations;
}

- (void)apply:(NSPopUpButton *)popup choices:(const AP_StylesheetChoice *)choices count:(size_t)count klass:(const char *)klass reflow:(bool)reflow
{
	const NSInteger index = [popup indexOfSelectedItem];
	if (index < 0 || static_cast<size_t>(index) >= count)
		return;
	applyStylesheets(klass, choices[index].name, reflow);
}

- (IBAction)applyContacts:(id)sender
{
	[self apply:m_contacts choices:s_contactSheets count:5 klass:"Contact" reflow:true];
}
- (IBAction)applyEvents:(id)sender
{
	[self apply:m_events choices:s_eventSheets count:5 klass:"Event" reflow:true];
}
- (IBAction)applyLocations:(id)sender
{
	[self apply:m_locations choices:s_locationSheets count:2 klass:"Location" reflow:true];
}
- (IBAction)applyAll:(id)sender
{
	[self applyContacts:sender];
	[self applyEvents:sender];
	[self applyLocations:sender];
}
- (IBAction)accept:(id)sender
{
	[self apply:m_contacts choices:s_contactSheets count:5 klass:"Contact" reflow:false];
	[self apply:m_events choices:s_eventSheets count:5 klass:"Event" reflow:false];
	[self apply:m_locations choices:s_locationSheets count:2 klass:"Location" reflow:false];
	XAP_CocoaStopModal();
}

@end

class AP_CocoaRDFDialogs : public PD_RDFDialogs
{
public:
	AP_CocoaRDFDialogs()
	{
		PD_DocumentRDF::setRDFDialogs(this);
	}
	virtual void runSemanticStylesheetsDialog(FV_View *) override;
	virtual std::pair< PT_DocPosition, PT_DocPosition > runInsertReferenceDialog(FV_View * view) override;
};

void AP_CocoaRDFDialogs::runSemanticStylesheetsDialog(FV_View *)
{
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 460, 250)
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Title)];
	[window center];
	NSView * content = [window contentView];
	NSTextField * explanation = [NSTextField wrappingLabelWithString:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Explanation)];
	[explanation setFrame:NSMakeRect(16, 160, 428, 70)];
	[content addSubview:explanation];

	AP_RDFStylesheetController * controller = [[AP_RDFStylesheetController alloc] init];
	NSPopUpButton * contacts = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(110, 124, 240, 26) pullsDown:NO];
	NSPopUpButton * events = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(110, 92, 240, 26) pullsDown:NO];
	NSPopUpButton * locations = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(110, 60, 240, 26) pullsDown:NO];
	fillPopup(contacts, s_contactSheets, 5, strings);
	fillPopup(events, s_eventSheets, 5, strings);
	fillPopup(locations, s_locationSheets, 2, strings);
	[controller setContacts:contacts events:events locations:locations];
	NSTextField * contactLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Contacts)];
	NSTextField * eventLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Events)];
	NSTextField * locationLabel = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Locations)];
	[contactLabel setFrame:NSMakeRect(16, 128, 88, 20)];
	[eventLabel setFrame:NSMakeRect(16, 96, 88, 20)];
	[locationLabel setFrame:NSMakeRect(16, 64, 88, 20)];
	NSString * setTitle = xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticStylesheets_Set);
	NSButton * setContacts = [NSButton buttonWithTitle:setTitle target:controller action:@selector(applyContacts:)];
	NSButton * setEvents = [NSButton buttonWithTitle:setTitle target:controller action:@selector(applyEvents:)];
	NSButton * setLocations = [NSButton buttonWithTitle:setTitle target:controller action:@selector(applyLocations:)];
	[setContacts setFrame:NSMakeRect(360, 122, 84, 28)];
	[setEvents setFrame:NSMakeRect(360, 90, 84, 28)];
	[setLocations setFrame:NSMakeRect(360, 58, 84, 28)];
	NSButton * setAll = [NSButton buttonWithTitle:setTitle target:controller action:@selector(applyAll:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_OK) target:controller action:@selector(accept:)];
	[setAll setFrame:NSMakeRect(250, 14, 90, 28)];
	[ok setFrame:NSMakeRect(350, 14, 90, 28)];
	[ok setKeyEquivalent:@"\r"];
	for (NSView * view in @[explanation, contacts, events, locations, contactLabel, eventLabel, locationLabel, setContacts, setEvents, setLocations, setAll, ok])
		[content addSubview:view];
	XAP_CocoaRunModal(window);
	[window orderOut:nil];
}

std::pair< PT_DocPosition, PT_DocPosition > AP_CocoaRDFDialogs::runInsertReferenceDialog(FV_View * view)
{
	std::pair< PT_DocPosition, PT_DocPosition > none;
	if (!view)
		return none;
	PD_Document * document = view->getDocument();
	PD_DocumentRDFHandle rdf = document ? document->getDocumentRDF() : PD_DocumentRDFHandle();
	if (!rdf)
		return none;
	PD_RDFContacts contacts = rdf->getContacts();
	std::vector< PD_RDFContactHandle > items;
	for (PD_RDFContacts::iterator it = contacts.begin(); it != contacts.end(); ++it)
		items.push_back(*it);
	const XAP_StringSet * strings = XAP_App::getApp()->getStringSet();
	NSWindow * window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 360, 320)
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	[window setTitle:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticItemInsert_Title)];
	[window center];
	NSView * content = [window contentView];
	NSTextField * heading = [NSTextField labelWithString:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticItemInsert_Column_Refdlg)];
	[heading setFrame:NSMakeRect(16, 280, 328, 20)];
	NSScrollView * scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(16, 52, 328, 220)];
	NSTableView * table = [[NSTableView alloc] initWithFrame:[scroll bounds]];
	NSTableColumn * column = [[NSTableColumn alloc] initWithIdentifier:@"name"];
	[column setWidth:300];
	[table addTableColumn:column];
	[table setHeaderView:nil];
	[scroll setDocumentView:table];
	[scroll setHasVerticalScroller:YES];
	NSMutableArray * names = [NSMutableArray array];
	for (size_t i = 0; i < items.size(); ++i)
		[names addObject:xap_utf8(items[i]->name())];
	AP_RDFNameSource * source = [[AP_RDFNameSource alloc] init];
	[source setNames:names];
	[table setDataSource:source];

	AP_RDFFieldController * buttons = [[AP_RDFFieldController alloc] init];
	NSButton * cancel = [NSButton buttonWithTitle:xap_plain(strings, XAP_STRING_ID_DLG_Cancel) target:buttons action:@selector(cancel:)];
	NSButton * ok = [NSButton buttonWithTitle:xap_plain(strings, AP_STRING_ID_DLG_RDF_SemanticItemInsert_Ok) target:buttons action:@selector(accept:)];
	[cancel setFrame:NSMakeRect(180, 14, 76, 28)];
	[ok setFrame:NSMakeRect(264, 14, 80, 28)];
	[ok setKeyEquivalent:@"\r"];
	[content addSubview:heading];
	[content addSubview:scroll];
	[content addSubview:cancel];
	[content addSubview:ok];
	XAP_CocoaRunModal(window);
	if ([buttons answer] == 1)
	{
		const NSInteger row = [table selectedRow];
		if (row >= 0 && static_cast<size_t>(row) < items.size())
			items[static_cast<size_t>(row)]->insert(view);
	}
	[window orderOut:nil];
	return none;
}

static AP_CocoaRDFDialogs s_cocoaRDFDialogs;
