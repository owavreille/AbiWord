/* AbiSource Application Framework
 * Copyright (C) 2005 Hubert Figuiere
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


#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

/* The symbols stay in libobjc. This SDK no longer declares them. */
extern "C" {
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *pool);
}

#include "../xp/main.cpp"

#include "pd_DocumentRDF.h"
#include "ap_CocoaApp.h"
#include "ap_Dialog_Id.h"
#include "xap_DialogFactory.h"
#include "xap_Frame.h"
#include "xap_CocoaFrameImpl.h"
#include "xap_CocoaAppController.h"
#include "spell_manager.h"
#include "tf_test.h"

static AP_CocoaApp * app = nullptr;
static void * s_pool = nullptr;
static NSWindow * s_testWindow = nil;

static bool s_instantiateNib(NSString * relativePath)
{
	NSString * src = [[[NSProcessInfo processInfo] environment] objectForKey:@"ABI_TEST_SRC_DIR"];
	if (!src)
		return false;
	NSString * path = [[src stringByAppendingPathComponent:relativePath] stringByAppendingPathComponent:@"keyedobjects.nib"];
	NSData * data = [NSData dataWithContentsOfFile:path];
	NSNib * nib = data ? [[NSNib alloc] initWithNibData:data bundle:[NSBundle mainBundle]] : nil;
	if (!nib)
		return false;
	NSArray * top = nil;
	@try {
		return [nib instantiateWithOwner:nil topLevelObjects:&top];
	} @catch (NSException * exception) {
		UT_UNUSED(exception);
		return false;
	}
}

static bool s_nibHasClass(NSString * relativePath, NSString * className)
{
	NSString * src = [[[NSProcessInfo processInfo] environment] objectForKey:@"ABI_TEST_SRC_DIR"];
	if (!src)
		return false;
	NSString * path = [[src stringByAppendingPathComponent:relativePath] stringByAppendingPathComponent:@"keyedobjects.nib"];
	NSData * data = [NSData dataWithContentsOfFile:path];
	NSData * needle = [className dataUsingEncoding:NSUTF8StringEncoding];
	if (!data || !needle)
		return false;
	return [data rangeOfData:needle options:0 range:NSMakeRange(0, [data length])].location != NSNotFound;
}

void init_platform(void)
{
	[XAP_CocoaApplication sharedApplication];
	[NSApp setDelegate:(id<NSApplicationDelegate>)[XAP_CocoaAppController sharedAppController]];
	s_pool = objc_autoreleasePoolPush();
	app = new AP_CocoaApp(PACKAGE);
	if (app)
		app->initialize();
}

void terminate_platform(void)
{
	if (s_testWindow) {
		[s_testWindow orderOut:nil];
		s_testWindow = nil;
	}
	if (app) {
		app->shutdown();
		delete app;
		app = nullptr;
	}
	if (s_pool) {
		objc_autoreleasePoolPop(s_pool);
		s_pool = nullptr;
	}
}

#define TFSUITE "cocoa"

TFTEST_MAIN("The Cocoa harness opens a document window")
{
	TFPASS(app != nullptr);
	XAP_Frame * frame = app ? app->newFrame() : nullptr;
	TFPASS(frame != nullptr);
	if (frame)
		frame->show();
	if (frame && frame->getFrameImpl())
		s_testWindow = static_cast<XAP_CocoaFrameImpl *>(frame->getFrameImpl())->getTopLevelWindow();
	TFPASS(s_testWindow != nil);
	if (s_testWindow) {
		[s_testWindow displayIfNeeded];
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
	}
	TFPASS(s_testWindow != nil && [s_testWindow isVisible]);
	if (s_testWindow) {
		[s_testWindow orderOut:nil];
		s_testWindow = nil;
	}
	/* The frame stays alive until the process exits. Destroying it from
	 * this harness faults inside AppKit after the window has already
	 * been shown, which is the assertion this test exists to make. */
	if (app && frame)
		app->forgetFrame(frame);
}

TFTEST_MAIN("Dialog nibs no longer archive NSMatrix or NSForm")
{
	TFPASS(!s_nibHasClass(@"src/wp/ap/cocoa/ap_CocoaDialog_Break.nib", @"NSMatrix"));
	TFPASS(!s_nibHasClass(@"src/wp/ap/cocoa/ap_CocoaDialog_Paragraph.nib", @"NSForm"));
	TFPASS(!s_nibHasClass(@"src/af/xap/cocoa/xap_CocoaDlg_Image.nib", @"NSMatrix"));
	TFPASS(!s_nibHasClass(@"src/af/xap/cocoa/xap_CocoaDlg_Image.nib", @"NSForm"));
	TFPASS(s_nibHasClass(@"src/wp/ap/cocoa/ap_CocoaDialog_Break.nib", @"XAP_CocoaRadioGroup"));
	TFPASS(s_nibHasClass(@"src/wp/ap/cocoa/ap_CocoaDialog_Paragraph.nib", @"XAP_CocoaFormRow"));
	TFPASS(s_instantiateNib(@"src/wp/ap/cocoa/ap_CocoaDialog_Break.nib"));
	TFPASS(s_instantiateNib(@"src/wp/ap/cocoa/ap_CocoaDialog_Paragraph.nib"));
}

TFTEST_MAIN("The Cocoa factory builds the dialogs shared with the other ports")
{
	XAP_DialogFactory * factory = app ? app->getDialogFactory() : nullptr;
	TFPASS(factory != nullptr);
	if (!factory)
		return;
	const XAP_Dialog_Id ids[] = {
		static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_INSERTXMLID),
		static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_BORDER_SHADING),
		static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_RDF_QUERY),
		static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_RDF_EDITOR)
	};
	for (XAP_Dialog_Id id : ids) {
		XAP_Dialog * dialog = factory->requestDialog(id);
		TFPASS(dialog != nullptr);
		if (dialog)
			factory->releaseDialog(dialog);
	}
}

TFTEST_MAIN("Cocoa spell checking loads French and English dictionaries")
{
#ifdef ENABLE_SPELL
	SpellChecker * french = SpellManager::instance().requestDictionary("fr-FR");
	SpellChecker * english = SpellManager::instance().requestDictionary("en-US");
	TFPASS(french != nullptr);
	TFPASS(english != nullptr);
	TFPASS(SpellManager::instance().numLoadedDicts() >= 1);
#else
	TFPASS(false);
#endif
}

TFTEST_MAIN("The Cocoa RDF factory creates semantic items")
{
	PD_SemanticItemFactory::PD_ResultBindings_t bindings;
	bindings.push_back(std::map< std::string, std::string >());
	PD_SemanticItemFactory::PD_ResultBindings_t::iterator it = bindings.begin();
	PD_DocumentRDFHandle rdf;
	PD_SemanticItemFactory * factory = PD_DocumentRDF::getSemanticItemFactory();
	TFPASS(factory != nullptr);
	if (!factory)
		return;
	PD_RDFContact * contact = factory->createContact(rdf, it);
	PD_RDFEvent * event = factory->createEvent(rdf, it);
	PD_RDFLocation * location = factory->createLocation(rdf, it, false);
	TFPASS(contact != nullptr);
	TFPASS(event != nullptr);
	TFPASS(location != nullptr);
	delete contact;
	delete event;
	delete location;
}
