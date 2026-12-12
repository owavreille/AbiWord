/* AbiWord GTK/Unix App, DialogFactory & RDF Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <map>
#include <string>

#include "tf_test.h"
#include "ap_Dialog_Id.h"
#include "pd_DocumentRDF.h"
#include "xap_App.h"
#include "xap_DialogFactory.h"
#include "xap_Dialog_Id.h"
#include "xap_EncodingManager.h"
#include "xap_Strings.h"

#define TFSUITE "core.af.xap.gtk"

TFTEST_MAIN("XAP_UnixApp instance, encoding, DialogFactory and RDF semantic items")
{
	XAP_App * baseApp = XAP_App::getApp();
	TFPASS(baseApp != nullptr);
	if (!baseApp)
		return;

	const char * privDir = baseApp->getUserPrivateDirectory();
	TFPASS(privDir != nullptr && privDir[0] != '\0');

	const XAP_StringSet * pSS = baseApp->getStringSet();
	TFPASS(pSS != nullptr);

	const XAP_EncodingManager * enc = XAP_EncodingManager::get_instance();
	TFPASS(enc != nullptr);
	if (enc)
	{
		const char * nativeEnc = enc->getNativeEncodingName();
		TFPASS(nativeEnc != nullptr && nativeEnc[0] != '\0');
	}

	XAP_DialogFactory * factory = baseApp->getDialogFactory();
	TFPASS(factory != nullptr);
	if (factory)
	{
		const XAP_Dialog_Id ids[] = {
			static_cast<XAP_Dialog_Id>(XAP_DIALOG_ID_PRINTPREVIEW),
			static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_INSERTXMLID),
			static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_BORDER_SHADING),
			static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_RDF_QUERY),
			static_cast<XAP_Dialog_Id>(AP_DIALOG_ID_RDF_EDITOR)
		};
		for (XAP_Dialog_Id id : ids)
		{
			XAP_Dialog * dlg = factory->requestDialog(id);
			TFPASS(dlg != nullptr);
			if (dlg)
				factory->releaseDialog(dlg);
		}
	}

	PD_SemanticItemFactory::PD_ResultBindings_t bindings;
	bindings.push_back(std::map<std::string, std::string>());
	PD_SemanticItemFactory::PD_ResultBindings_t::iterator it = bindings.begin();
	PD_DocumentRDFHandle rdf;
	PD_SemanticItemFactory * semFactory = PD_DocumentRDF::getSemanticItemFactory();
	TFPASS(semFactory != nullptr);
	if (semFactory)
	{
		PD_RDFContact * contact = semFactory->createContact(rdf, it);
		PD_RDFEvent * event = semFactory->createEvent(rdf, it);
		PD_RDFLocation * location = semFactory->createLocation(rdf, it, false);
		TFPASS(contact != nullptr);
		TFPASS(event != nullptr);
		TFPASS(location != nullptr);
		delete contact;
		delete event;
		delete location;
	}
}
