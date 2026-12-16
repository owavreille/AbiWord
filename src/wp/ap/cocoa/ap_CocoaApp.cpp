/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:t; -*- */

/* AbiWord
 * Copyright (C) 1998-2000 AbiSource, Inc.
 * Copyright (C) 2002-2005 Francis James Franklin
 * Copyright (C) 2001-2020 Hubert Figuière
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

/*****************************************************************
** Only one of these is created by the application.
*****************************************************************/

#import <Cocoa/Cocoa.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>

#include <string>

#include "ut_bytebuf.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ut_std_string.h"
#include "ut_math.h"
#include "ut_misc.h"
#include "ut_png.h"
#include "ut_files.h"

#include "ut_Script.h"

#include "ev_CocoaMenuBar.h"

#include "xap_Args.h"
#include "xap_CocoaAppController.h"
#include "xap_CocoaModule.h"
#include "xap_CocoaFrame.h"
#include "xap_DialogFactory.h"
#include "xap_Dialog_Id.h"
#include "xap_Dlg_MessageBox.h"
#include "xap_EditMethods.h"
#include "xap_EncodingManager.h"
#include "xap_Menu_ActionSet.h"
#include "xap_Menu_Layouts.h"
#include "xap_Module.h"
#include "xap_ModuleManager.h"
#include "xap_Prefs.h"
#include "xap_Toolbar_ActionSet.h"
#include "xap_Toolbar_Layouts.h"
#include "abi-builtin-plugins.h"

#include "xav_View.h"

#include "gr_CocoaImage.h"
#include "gr_Graphics.h"
#include "gr_CocoaGraphics.h"
#include "gr_Image.h"

#include "fp_Run.h"

#include "fv_View.h"

#include "ap_Args.h"
#include "ap_CocoaApp.h"
#include "ap_CocoaClipboard.h"
#include "ap_CocoaFrame.h"
#include "ap_CocoaFrameImpl.h"
#include "xap_CocoaTextView.h"
#include "ap_CocoaPrefs.h"
#include "ap_Convert.h"
#include "ap_LoadBindings.h"
#include "ap_Prefs_SchemeIds.h"
#include "ap_Strings.h"
#include "ut_locale.h"

#include <vector>

#include "ie_impexp_Register.h"

#include "ie_exp.h"
#include "ie_exp_RTF.h"
#include "ie_exp_Text.h"
#include "ie_exp_HTML.h"
#include "ie_imp_XHTML.h"

#include <gsf/gsf-output-memory.h>

#include "ie_imp.h"
#include "ie_imp_RTF.h"
#include "ie_imp_Text.h"
#include "ie_impGraphic.h"

#include "spell_manager.h"


// quick hack - this is defined in ap_EditMethods.cpp
extern XAP_Dialog_MessageBox::tAnswer s_CouldNotLoadFileMessage(XAP_Frame * pFrame, const char * pNewFile, UT_Error errorCode);

/*****************************************************************/

/*!
  Construct an AP_CocoaApp.
  /param pArgs Arguments from command line
  /param szAppName A string representing the name of the app.
	Currently always AbiWord (I think).
*/
AP_CocoaApp::AP_CocoaApp(const char * szAppName)
    : AP_App(szAppName),
	  m_pStringSet(nullptr),
	  m_pClipboard(nullptr),
	  m_bHasSelection(false),
	  m_bSelectionInFlux(false),
	  m_pViewSelection(nullptr),
	  m_cacheSelectionView(nullptr),
	  m_pFrameSelection(nullptr)
{
}

/*!
  Destructor for AP_CocoaApp's.  Cleans up spellcheck, clipboard, and
	StringSet.  
*/
AP_CocoaApp::~AP_CocoaApp(void)
{
    DELETEP(m_pStringSet);
    DELETEP(m_pClipboard);

    IE_ImpExp_UnRegisterXP ();
}

static std::string s_normalizeAbiLocale(const char * raw)
{
	if (!raw || !raw[0])
		return std::string();

	std::string lang(raw);
	for (std::string::size_type i = 0; i < lang.size(); ++i) {
		if (lang[i] == '_')
			lang[i] = '-';
	}
	std::string::size_type dot = lang.find('.');
	if (dot != std::string::npos)
		lang.erase(dot);
	if (lang == "C" || lang == "POSIX" || lang.size() < 2)
		return std::string();
	return lang;
}

static bool s_rememberLanguage(std::vector<std::string> & langs, const std::string & lang)
{
	if (lang.empty())
		return false;
	for (const std::string & have : langs) {
		if (have == lang)
			return false;
	}
	langs.push_back(lang);
	return true;
}

static void s_addLanguage(std::vector<std::string> & langs, const std::string & lang)
{
	if (!s_rememberLanguage(langs, lang))
		return;
	const char * fallback = UT_getFallBackStringSetLocale(lang.c_str());
	if (fallback)
		s_rememberLanguage(langs, std::string(fallback));
}

static bool s_stringsFile(NSString * resources, const std::string & lang, std::string & path)
{
	if (lang.empty() || !resources)
		return false;
	NSString * file = [resources stringByAppendingPathComponent:
		[NSString stringWithFormat:@"strings/%s.strings", lang.c_str()]];
	if (!file || ![[NSFileManager defaultManager] fileExistsAtPath:file])
		return false;
	const char * fs = [file fileSystemRepresentation];
	if (!fs || !fs[0])
		return false;
	path = fs;
	return true;
}

/* The catalogs are installed in Contents/Resources/strings. A saved
 * StringSet of "C" (from LANG=C.UTF-8) has no catalog, so the user's
 * preferred macOS languages are tried next.
 */
static bool s_findStringSet(NSString * resources, const std::string & requested,
	std::string & lang, std::string & path)
{
	std::vector<std::string> langs;
	s_addLanguage(langs, requested);

	NSArray * preferred = [NSLocale preferredLanguages];
	for (NSString * tag in preferred) {
		if (![tag isKindOfClass:[NSString class]])
			continue;
		s_addLanguage(langs, s_normalizeAbiLocale([tag UTF8String]));
	}

	for (const std::string & id : langs) {
		if (s_stringsFile(resources, id, path)) {
			lang = id;
			return true;
		}
	}
	return false;
}

/*!
  Initialize the application.  This involves preferences, keybindings,
  toolbars, graphics, spelling and everything else.  
  \return True if successfully initalized, False otherwise. if false
  the app is unusable, and loading should not continue.   
  \bug This function is 136 lines - way too long.  Needs to be
  refactored, to use a buzzword.  
*/
bool AP_CocoaApp::initialize(void)
{
	static const char * suffix = "/Library/Application Support/AbiSuite";

	if (UT_createDirectoryIfNecessary(suffix, true)) // let's create some system-level directories also, if we can
		{
			UT_UTF8String path(suffix);

			path += "/dictionary";
			UT_createDirectoryIfNecessary(path.utf8_str(), true);

			path  = suffix;
			path += "/templates";
			UT_createDirectoryIfNecessary(path.utf8_str(), true);

			path  = suffix;
			path += "/Plug-ins";
			UT_createDirectoryIfNecessary(path.utf8_str(), true);

			path  = suffix;
			path += "/math";
			UT_createDirectoryIfNecessary(path.utf8_str(), true);
		}

    const char * szUserPrivateDirectory = getUserPrivateDirectory();

    bool bVerified = false;

	if (szUserPrivateDirectory)
		{
			int suffix_length = strlen(suffix);
			int usrprv_length = strlen(szUserPrivateDirectory);

			if (usrprv_length > suffix_length)
				if (strcmp(szUserPrivateDirectory + (usrprv_length - suffix_length), suffix) == 0)
					{
						UT_UTF8String path(szUserPrivateDirectory, usrprv_length - suffix_length);

						if (UT_createDirectoryIfNecessary(path.utf8_str()))
							{
								path += "/Library";
								if (UT_createDirectoryIfNecessary(path.utf8_str()))
									{
										path += "/Application Support";
										if (UT_createDirectoryIfNecessary(path.utf8_str()))
											{
												UT_UTF8String path2(path);

												path2 += "/Enchant";
												UT_createDirectoryIfNecessary(path2.utf8_str());

												path += "/AbiSuite";
												if (UT_createDirectoryIfNecessary(path.utf8_str()))
													{
														bVerified = true;

														path2  = path;
														path2 += "/dictionary";
														UT_createDirectoryIfNecessary(path2.utf8_str());

														path2  = path;
														path2 += "/templates";
														UT_createDirectoryIfNecessary(path2.utf8_str());

														path2  = path;
														path2 += "/Plug-ins";
														UT_createDirectoryIfNecessary(path2.utf8_str());

														path2  = path;
														path2 += "/math";
														UT_createDirectoryIfNecessary(path2.utf8_str());
													}
											}
									}
							}
					}
		}
    UT_ASSERT(bVerified);
    UT_UNUSED(bVerified);
	
    // load the preferences.
    
    m_prefs = new AP_CocoaPrefs();
    m_prefs->fullInit();

    // now that preferences are established, let the xap init
		   
    m_pClipboard = new AP_CocoaClipboard();
    UT_ASSERT(m_pClipboard);
 //   m_pClipboard->initialize();
    
    m_pEMC = AP_GetEditMethods();
    UT_ASSERT(m_pEMC);
    
    m_pBindingSet = new AP_BindingSet(m_pEMC);
    UT_ASSERT(m_pBindingSet);
	
    m_pMenuActionSet = AP_CreateMenuActionSet();
    UT_ASSERT(m_pMenuActionSet);
    
    m_pToolbarActionSet = AP_CreateToolbarActionSet();
    UT_ASSERT(m_pToolbarActionSet);
    
    if (! AP_App::initialize())
		return false;

	NSString * resources = [[NSBundle mainBundle] resourcePath];
	if (resources) {
		setenv ("ABIWORD_COCOA_BUNDLED_RESOURCES", [resources UTF8String], 1);
	}

	//////////////////////////////////////////////////////////////////
	// Initialize the importers/exporters
	//////////////////////////////////////////////////////////////////
	IE_ImpExp_RegisterXP ();
    
    //////////////////////////////////////////////////////////////////
    // load the dialog and message box strings
    //////////////////////////////////////////////////////////////////
	
    {
		// assume we will be using the builtin set (either as the main
		// set or as the fallback set).
	    
		AP_BuiltinStringSet * pBuiltinStringSet = new AP_BuiltinStringSet(this,(gchar*)AP_PREF_DEFAULT_StringSet);
		UT_ASSERT(pBuiltinStringSet);
		m_pStringSet = pBuiltinStringSet;

		/* useenvlocale keeps the interface on the macOS language. A
		 * StringSet saved on an earlier launch must not freeze it.
		 */
		bool followSystem = m_prefs && m_prefs->getUseEnvLocale();
		std::string requested;
		if (!followSystem && getPrefsValue(AP_PREF_KEY_StringSet, requested))
			requested = s_normalizeAbiLocale(requested.c_str());
		else
			requested.clear();

		std::string lang;
		std::string path;
		if (resources && s_findStringSet(resources, requested, lang, path))
		{
			AP_DiskStringSet * pDiskStringSet = new AP_DiskStringSet(this);
			UT_ASSERT(pDiskStringSet);

			if (pDiskStringSet->loadStringsFromDisk(path.c_str()))
			{
				pDiskStringSet->setFallbackStringSet(m_pStringSet);
				m_pStringSet = pDiskStringSet;
				UT_DEBUGMSG(("Using StringSet [%s]\n", path.c_str()));
			}
			else
			{
				DELETEP(pDiskStringSet);
				UT_DEBUGMSG(("Unable to load StringSet [%s] -- using builtin strings instead.\n", path.c_str()));
			}
		}
    }
	
    // Now we have the strings loaded we can populate the field names correctly
    int i;
	
    for (i = 0; fp_FieldTypes[i].m_Type != FPFIELDTYPE_END; i++)
    {
		(&fp_FieldTypes[i])->m_Desc = m_pStringSet->getValue(fp_FieldTypes[i].m_DescId);
		UT_DEBUGMSG(("Setting field type desc for type %d, desc=%s\n", fp_FieldTypes[i].m_Type, fp_FieldTypes[i].m_Desc));
    }

    for (i = 0; fp_FieldFmts[i].m_Tag != nullptr; i++)
    {
		(&fp_FieldFmts[i])->m_Desc = m_pStringSet->getValue(fp_FieldFmts[i].m_DescId);
		UT_DEBUGMSG(("Setting field desc for field %s, desc=%s\n", fp_FieldFmts[i].m_Tag, fp_FieldFmts[i].m_Desc));
    }

    ///////////////////////////////////////////////////////////////////////
    /// Build a labelset so the plugins can add themselves to something ///
    ///////////////////////////////////////////////////////////////////////

	std::string menuLabelSetName;
	bool followSystemMenu = m_prefs && m_prefs->getUseEnvLocale();
	if (!followSystemMenu && getPrefsValue(AP_PREF_KEY_StringSet, menuLabelSetName) && !menuLabelSetName.empty()) {
		;
	} else if (m_pStringSet && m_pStringSet->getLanguageName() && m_pStringSet->getLanguageName()[0]) {
		menuLabelSetName = m_pStringSet->getLanguageName();
	} else {
		menuLabelSetName = AP_PREF_DEFAULT_StringSet;
	}
	FREEP(m_szMenuLabelSetName);
	m_szMenuLabelSetName = g_strdup(menuLabelSetName.c_str());
	UT_ASSERT(m_szMenuLabelSetName);
	if (!m_szMenuLabelSetName)
		return false;
	
	getMenuFactory()->buildMenuLabelSet(m_szMenuLabelSetName);
	std::string menuLayoutName;
	if (getPrefsValue(AP_PREF_KEY_MenuLayout, menuLayoutName) && !menuLayoutName.empty()) {
		;
	} else {
		menuLayoutName = AP_PREF_DEFAULT_MenuLayout;
	}
	FREEP(m_szMenuLayoutName);
	m_szMenuLayoutName = g_strdup(menuLayoutName.c_str());
	UT_ASSERT(m_szMenuLayoutName);
	if (!m_szMenuLayoutName)
		return false;

	// synthesize a menu from the info in our base class.

	m_pCocoaMenu = new EV_CocoaMenuBar(m_szMenuLayoutName, m_szMenuLabelSetName);
	UT_ASSERT(m_pCocoaMenu);
	if (!m_pCocoaMenu)
		return false;

	abi_register_builtin_plugins();

	bool bLoadPlugins = true;
	bool bFound = getPrefsValueBool(XAP_PREF_KEY_AutoLoadPlugins, bLoadPlugins);
	// Avant la boucle d'événements : --to s'exécute dans doWindowlessArgs,
	// donc les greffons doivent déjà avoir enregistré leurs exporteurs.
	const bool bVersionOnly = (AP_Args::m_iVersion != 0) && (AP_Args::m_sPluginArgs == nullptr);
	if((bLoadPlugins || !bFound) && !bVersionOnly)
		loadAllPlugins();

    return true;
}

void AP_CocoaApp::rebuildMenus(void)
{
	// getMenuFactory()->buildMenuLabelSet(m_szMenuLabelSetName);

	DELETEP(m_pCocoaMenu);
	m_pCocoaMenu = new EV_CocoaMenuBar(m_szMenuLayoutName, m_szMenuLabelSetName);
	UT_ASSERT(m_pCocoaMenu);

	m_pCocoaMenu->buildAppMenu();

	XAP_CocoaAppController * pController = (XAP_CocoaAppController *) [NSApp delegate];
	[pController reappendPluginMenuItems];
}

/*!
  Create a new frame based on the current one.  
  \return A pointer to the new frame.  
*/
XAP_Frame * AP_CocoaApp::newFrame(void)
{
	UT_DEBUGMSG(("AP_CocoaApp::newFrame()\n"));
    AP_CocoaFrame * pCocoaFrame = new AP_CocoaFrame();

    if (pCocoaFrame)
		pCocoaFrame->initialize();

    return pCocoaFrame;
}

/*!
  If the user has set the preferences to save them selves on shutdown,
	save them.  
  \return This function always returns true.  
  \todo The return value should be fixed to check the return values of
	the functions it calls, and potentially handle errors.  At a
	minimum, it should return false on errors.  
*/
bool AP_CocoaApp::shutdown(void)
{
    if (m_prefs->getAutoSavePrefs())
		m_prefs->savePrefsFile();

    return true;
}

/*!
  This function returns the absolute path to the directory specified
  in the desired key.  In other words, if you want the path to the
  spelling files, you can't just get the prefs value, since that path
  isn't always absolute.  This function gives it to you in absolute
  terms.  
  \param bAppSpecific Is this key specific to the app, or is it
  general to AbiSuite?
  \param szKey A string of gchars representing the desired key
  \param pszValue pointer for the value to be returned in. 
  \return True if successful, false otherwise.  
  \todo support meaningful return values.
*/
bool AP_CocoaApp::getPrefsValueDirectory(bool bAppSpecific,
										 const gchar * szKey, std::string& value) const
{
    if (!m_prefs)
		return false;

    if (!m_prefs->getPrefsValue(szKey, value)) {
        return false;
    }

    if (value[0] == '/') {
        return true;
    }

    const gchar * dir = ((bAppSpecific) ? getAbiSuiteAppDir() : getAbiSuiteLibDir());

    value = UT_std_string_sprintf("%s/%s", dir, value.c_str());
    return true;
}

/*!
  This returns the AbiSuite application directory.
  \return A const string containting the directory path
*/
const char * AP_CocoaApp::getAbiSuiteAppDir(void) const
{
	/* Same contract as the Unix and Windows ports: installed files live with the resources. */
	return getAbiSuiteLibDir();
}

/*!
  This returns the current StringSet
  \return A const pointer to the StringSet
  \todo This function should be inilined.  
*/
const XAP_StringSet * AP_CocoaApp::getStringSet(void) const
{
    return m_pStringSet;
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

/*!
  copy the given subset of the given document to the
  system clipboard in a variety of formats.

  to minimize the effects of race-conditions, we create
  all of the buffers we need and then post them to the
  server (well sorta) all at one time.
  \param pDocRange a range of the document to be copied
*/
void AP_CocoaApp::copyToClipboard(PD_DocumentRange * pDocRange, bool /*bUseClipboard*/)
{

    UT_ByteBuf bufRTF;
    UT_ByteBuf bufHTML;
    UT_ByteBuf bufTEXT;
    UT_ByteBuf bufODT;

	// create RTF buffer to put on the clipboard
		
    IE_Exp_RTF * pExpRtf = new IE_Exp_RTF(pDocRange->m_pDoc);
    if (pExpRtf)
    {
		pExpRtf->copyToBuffer(pDocRange,&bufRTF);
		DELETEP(pExpRtf);
		UT_DEBUGMSG(("CopyToClipboard: copying %d bytes in RTF format.\n",bufRTF.getLength()));
    }

	IE_Exp_HTML * pExpHtml = new IE_Exp_HTML(pDocRange->m_pDoc);
	if (pExpHtml)
	{
		pExpHtml->set_HTML4(true);
		pExpHtml->copyToBuffer(pDocRange, &bufHTML);
		DELETEP(pExpHtml);
	}
	if (bufHTML.getLength() == 0)
	{
		pExpHtml = new IE_Exp_HTML(pDocRange->m_pDoc);
		if (pExpHtml)
		{
			pExpHtml->set_HTML4(false);
			pExpHtml->copyToBuffer(pDocRange, &bufHTML);
			DELETEP(pExpHtml);
		}
	}

	IEFileType ftODT = IE_Exp::fileTypeForMimetype(XAP_CocoaClipboard::XAP_CLIPBOARD_ODT);
	if (ftODT != IEFT_Unknown)
	{
		IE_Exp * pODT = nullptr;
		IEFileType genIEFT = IEFT_Unknown;
		GsfOutput * outBuf = gsf_output_memory_new();
		IE_Exp::constructExporter(pDocRange->m_pDoc, outBuf, ftODT, &pODT, &genIEFT);
		if (pODT && genIEFT == ftODT)
			pODT->copyToBuffer(pDocRange, &bufODT);
		DELETEP(pODT);
		g_object_unref(outBuf);
	}

    // create raw 8bit text buffer to put on the clipboard
		
    IE_Exp_Text * pExpText = new IE_Exp_Text(pDocRange->m_pDoc, "UTF-8");
    if (pExpText)
    {
		pExpText->copyToBuffer(pDocRange,&bufTEXT);
		DELETEP(pExpText);
		UT_DEBUGMSG(("CopyToClipboard: copying %d bytes in TEXTPLAIN (UTF-8) format.\n",bufTEXT.getLength()));
    }

    // NOTE: this clearData() will actually release our ownership of
    // NOTE: the CLIPBOARD property in addition to clearing any
    // NOTE: stored buffers.  I'm omitting it since we seem to get
    // NOTE: clr callback after we have done some other processing
    // NOTE: (like adding the new stuff).
    // m_pClipboard->clearData(true,false);
	
	
	m_pClipboard->prepareForText();
    if (bufRTF.getLength() > 0) {
		m_pClipboard->addData(XAP_CocoaClipboard::XAP_CLIPBOARD_RTF,(UT_Byte *)bufRTF.getPointer(0),bufRTF.getLength());
	}
    if (bufHTML.getLength() > 0) {
		m_pClipboard->addData(XAP_CocoaClipboard::XAP_CLIPBOARD_HTML,(UT_Byte *)bufHTML.getPointer(0),bufHTML.getLength());
	}
    if (bufODT.getLength() > 0) {
		m_pClipboard->addData(XAP_CocoaClipboard::XAP_CLIPBOARD_ODT,(UT_Byte *)bufODT.getPointer(0),bufODT.getLength());
	}
    if (bufTEXT.getLength() > 0) {
		m_pClipboard->addData(XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT,(UT_Byte *)bufTEXT.getPointer(0),bufTEXT.getLength());
	}
	if (getLastFocussedFrame())
	{
		FV_View * pView = static_cast<FV_View *>(getLastFocussedFrame()->getCurrentView());
		UT_ConstByteBufPtr png;
		if (pView && !pView->isSelectionEmpty())
			pView->saveSelectedImage(png);
		if (png && png->getLength() > 0)
			m_pClipboard->addData(XAP_CocoaClipboard::XAP_CLIPBOARD_IMAGE,
				(UT_Byte *)png->getPointer(0), png->getLength());
	}

    return;
}

static const char * aszFormatsAccepted[] = { XAP_CocoaClipboard::XAP_CLIPBOARD_RTF,
											 XAP_CocoaClipboard::XAP_CLIPBOARD_HTML,
											 XAP_CocoaClipboard::XAP_CLIPBOARD_ODT,
											 XAP_CocoaClipboard::XAP_CLIPBOARD_STRING,
											 XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT,
											 XAP_CocoaClipboard::XAP_CLIPBOARD_IMAGE,
											 nullptr /* must be last */ };

/*!
  paste from the system clipboard using the best-for-us format
  that is present.  try to get the content in the order listed.
*/
/* Pasteboard bytes are not C strings. Stop at a NUL without reading past iLen. */
static UT_uint32 s_clipboardTextLength(const unsigned char * data, UT_uint32 len)
{
	if (!data || len == 0)
		return 0;
	const void * end = memchr(data, '\0', len);
	if (!end)
		return len;
	return static_cast<UT_uint32>(static_cast<const unsigned char *>(end) - data);
}

// FIXME: this code is butt ugly.
void AP_CocoaApp::pasteFromClipboard(PD_DocumentRange * pDocRange, bool /*bUseClipboard*/,
									bool bHonorFormatting)
{
    const char * szFormatFound = nullptr;
    unsigned char * pData = nullptr;
    UT_uint32 iLen = 0;

    bool bFoundOne = false;
	
	if (bHonorFormatting) {
		bFoundOne = m_pClipboard->getClipboardData(aszFormatsAccepted,(void**)&pData,&iLen,&szFormatFound);
	}
	else {
		const char * formats[] = {
							XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT,
							XAP_CocoaClipboard::XAP_CLIPBOARD_STRING,
							nullptr
							};
		bFoundOne = m_pClipboard->getClipboardData(formats,(void**)&pData,&iLen,&szFormatFound);
	}
    if (!bFoundOne)
    {
		UT_DEBUGMSG(("PasteFromClipboard: did not find anything to paste.\n"));
		return;
    }
	
    if (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_RTF) == 0)
    {
		iLen = s_clipboardTextLength(pData, iLen);
		UT_DEBUGMSG(("PasteFromClipboard: pasting %d bytes in format [%s].\n",iLen,szFormatFound));

		IE_Imp_RTF * pImpRTF = new IE_Imp_RTF(pDocRange->m_pDoc);
		pImpRTF->pasteFromBuffer(pDocRange,pData,iLen);
		DELETEP(pImpRTF);
    }
	else if (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_HTML) == 0)
	{
		iLen = s_clipboardTextLength(pData, iLen);
		IE_Imp_XHTML * pImpHTML = new IE_Imp_XHTML(pDocRange->m_pDoc);
		pImpHTML->pasteFromBuffer(pDocRange, pData, iLen);
		DELETEP(pImpHTML);
	}
	else if (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_ODT) == 0)
	{
		IEFileType ieft = IE_Imp::fileTypeForMimetype(XAP_CocoaClipboard::XAP_CLIPBOARD_ODT);
		IE_Imp * pImp = nullptr;
		if (ieft != IEFT_Unknown)
			IE_Imp::constructImporter(pDocRange->m_pDoc, ieft, &pImp, nullptr);
		if (pImp)
			pImp->pasteFromBuffer(pDocRange, pData, iLen);
		DELETEP(pImp);
	}
	else if (   (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT) == 0)
		   || (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_STRING) == 0))
    {
		iLen = s_clipboardTextLength(pData, iLen);
		UT_DEBUGMSG(("PasteFromClipboard: pasting %d bytes in format [%s].\n",iLen,szFormatFound));

		IE_Imp_Text * pImpText = new IE_Imp_Text(pDocRange->m_pDoc);
		pImpText->pasteFromBuffer(pDocRange,pData,iLen);
		DELETEP(pImpText);

    }
	else if (strcmp(szFormatFound, XAP_CocoaClipboard::XAP_CLIPBOARD_IMAGE) == 0) {
		  IE_ImpGraphic * pIEG = nullptr;
		  FG_ConstGraphicPtr pFG;
		  IEGraphicFileType iegft = IEGFT_Unknown;
		  UT_Error error = UT_OK;
		  
		  XAP_Frame * pFrame = getLastFocussedFrame ();
		  
		  UT_ByteBufPtr bytes(new UT_ByteBuf(iLen));
		  
		  bytes->append (pData, iLen);
		  
		  error = IE_ImpGraphic::constructImporter(bytes, iegft, &pIEG);
		  if(error)
		  {
			  UT_DEBUGMSG(("DOM: could not construct importer (%d)\n", 
						   error));
			  FREEP(pData);
			  return;
		  }
		  
		  error = pIEG->importGraphic(bytes, pFG);
		  if(!pFG || error)
		  {
			  UT_DEBUGMSG(("DOM: could not import graphic (%d)\n", error));
			  DELETEP(pIEG);
			  FREEP(pData);
			  return;
		  }
		  
		  bytes = nullptr;
		  if (!pFrame || !pFrame->getCurrentView()) {
			  DELETEP(pIEG);
			  FREEP(pData);
			  return;
		  }
		  FV_View * pView = static_cast<FV_View*>(pFrame->getCurrentView());
		  
		  UT_UTF8String newName = UT_UTF8String_sprintf ( "paste_image_%d", UT_newNumber() ) ;
		  
		  DELETEP(pIEG);
		  
		  error = pView->cmdInsertGraphic(pFG);
		  if (error)
		  {
			  UT_DEBUGMSG(("DOM: could not insert graphic (%d)\n", error));
			  FREEP(pData);
			  return;
		  }
	}

	FREEP(pData);
    return;
}

/*!
  This should determine if we can paste from the
  cliboard. 
*/
bool AP_CocoaApp::canPasteFromClipboard(void) const
{
    // first, try to see if we can paste from the clipboard
    bool bFoundOne = m_pClipboard->hasFormats(aszFormatsAccepted);
	
	return bFoundOne;
}

/*****************************************************************/
/*****************************************************************/

/*!
 this is called by the view-listeners when the state
 of the X Selection is changed by the user on one of
 our windows.

 we need to notify the clipboard so that it can assert
 or release the X Selection.

 we remember the last view that called us so that
 clearSelection() can do it's job when another application
 asserts the X Selection.

 \param pView The view to be changed.
*/
void AP_CocoaApp::setSelectionStatus(AV_View * pView)
{

    if (m_bSelectionInFlux)
		return;
    m_bSelectionInFlux = true;

    bool bSelectionStateInThisView = ( ! pView->isSelectionEmpty() );
	
    if (m_pViewSelection && m_pFrameSelection && m_bHasSelection && (pView != m_pViewSelection))
    {
		// one window has a selection currently and another window just
		// asserted one.  we force clear the old one to enforce the X11
		// style.

		((FV_View *)m_pViewSelection)->cmdUnselectSelection();
    }

    // now fill in all of our variables for this window
    // and notify the XServer that we have/don't have a
    // selection.  if we were asked to clear the selection
    // and we match the cached value (because of the warp
    // effect on a X11 style middle mouse), we don't actually
    // tell the XServer of the release (so that the paste
    // that will immediately follow will short circut to us
    // rather than going to the server).


    if (bSelectionStateInThisView)
    {
		m_bHasSelection = bSelectionStateInThisView;
//		m_pClipboard->assertSelection();
    }
    else if (pView == m_cacheSelectionView)
    {
		// if we are going to use the cache, we do not
		// clear m_bHasSelection now.  rather, we defer
		// this and the server notification until afterwards.
		
		UT_ASSERT(m_bHasSelection);
		m_cacheDeferClear = true;
    }
    else
    {
		m_bHasSelection = bSelectionStateInThisView;
//		m_pClipboard->clearClipboard();
    }
	
    UT_DEBUGMSG(("here we go whooooo\n"));
    setViewSelection(pView);
    m_pFrameSelection = (XAP_Frame *)pView->getParentData();

    m_bSelectionInFlux = false;
    return;
}
/*!
  we intercept this so that we can erase our
  selection-related variables if necessary.
  wouldn't want to hold onto a stale frame or
  view pointer of a closed window when the
  selection is changed....
  
  /param pFrame The frame to be forgotten
  /return The return value of the XAP_App::forgetFrame call
  /sa XAP_App::forgetFrame()
*/

bool AP_CocoaApp::forgetFrame(XAP_Frame * pFrame)
{


    if (m_pFrameSelection && (pFrame==m_pFrameSelection))
    {
		m_pClipboard->clearClipboard();
		m_pFrameSelection = nullptr;
		m_pViewSelection = nullptr;
    }
	
    return XAP_App::forgetFrame(pFrame);
}

/*!
  this method goes with setSelectionStatus().
  
  we are called by the clipboard (thru the callback chain)
  in response to another application stealing the X Selection.
  
  we need to notify the view so that it can clear the screen
  as is the custom on X -- only one selection at any time.
  
  we have to watch out here because when we call up to clear
  the selection, the view will notify the view-listeners of
  the change, which may cause setSelectionStatus() to get
  called and thus update the clipboard -- this could recurse
  a while....  
*/
void AP_CocoaApp::clearSelection(void)
{
    if (m_bSelectionInFlux)
		return;
    m_bSelectionInFlux = true;
	
    if (m_pViewSelection && m_pFrameSelection && m_bHasSelection)
    {
		UT_DEBUGMSG(("crash2\n"));
		FV_View *pView = static_cast<FV_View *>(m_pViewSelection);
		pView->cmdUnselectSelection();
		m_bHasSelection = false;
    }
	
    m_bSelectionInFlux = false;
    return;
}

void AP_CocoaApp::cacheCurrentSelection(AV_View * pView)
{
    if (pView)
    {
		// remember a temporary copy of the extent of the current
		// selection in the given view.  this is intended for the
		// X11 middle mouse trick -- where we need to warp to a
		// new location and paste the current selection (not the
		// clipboard) and the act of warping clears the selection.
		
		// TODO if we ever support multiple view types, we'll have to
		// TODO change this.
		FV_View * pFVView = static_cast<FV_View *>(pView);
		pFVView->getDocumentRangeOfCurrentSelection(&m_cacheDocumentRangeOfSelection);

		m_cacheSelectionView = pView;
		UT_DEBUGMSG(("Clipboard::cacheCurrentSelection: [view %p][range %d %d]\n",
					 (void*)pFVView,
					 m_cacheDocumentRangeOfSelection.m_pos1,
					 m_cacheDocumentRangeOfSelection.m_pos2));
		m_cacheDeferClear = false;
    }
    else
    {
		if (m_cacheDeferClear)
		{
			m_cacheDeferClear = false;
			m_bHasSelection = false;
			m_pClipboard->clearClipboard();
		}
		m_cacheSelectionView = nullptr;
    }

    return;
}

/*! 
  get the current contents of the selection in the
  window last known to have a selection using one
  of the formats in the given list.

  \param formatList the list of acceptable formats
  \param ppData
  \param pLen a pointer to an integer representing the length
  \param pszFormatFound a pointer for the data to be returned in
  \return True if successful, false otherwise.
*/
bool AP_CocoaApp::getCurrentSelection(const char** formatList,
									 void ** ppData, UT_uint32 * pLen,
									 const char **pszFormatFound)
{
    int j;
	
    *ppData = nullptr;				// assume failure
    *pLen = 0;
    *pszFormatFound = nullptr;
	
    if (!m_pViewSelection || !m_pFrameSelection || !m_bHasSelection)
		return false;		// can't do it, give up.

    PD_DocumentRange dr;

    if (m_cacheSelectionView == m_pViewSelection)
    {
		dr = m_cacheDocumentRangeOfSelection;
		UT_DEBUGMSG(("Clipboard::getCurrentSelection: *using cached values* [range %d %d]\n",dr.m_pos1,dr.m_pos2));
    }
    else
    {
		// TODO if we ever support multiple view types, we'll have to
		// TODO change this.
		FV_View * pFVView = static_cast<FV_View *>(m_pViewSelection);
	
		pFVView->getDocumentRangeOfCurrentSelection(&dr);
		UT_DEBUGMSG(("Clipboard::getCurrentSelection: [view %p][range %d %d]\n", (void*)pFVView, dr.m_pos1, dr.m_pos2));
    }
	
    m_selectionByteBuf.truncate(0);

    for (j=0; (formatList[j]); j++)
    {
		UT_DEBUGMSG(("Clipboard::getCurrentSelection: considering format [%s]\n",formatList[j]));

		if (strcmp(formatList[j], XAP_CocoaClipboard::XAP_CLIPBOARD_RTF) == 0)
		{
			IE_Exp_RTF * pExpRtf = new IE_Exp_RTF(dr.m_pDoc);
			if (!pExpRtf)
				return false;		// give up on memory errors

			pExpRtf->copyToBuffer(&dr,&m_selectionByteBuf);
			DELETEP(pExpRtf);
			goto ReturnThisBuffer;
		}
			
		if (   (strcmp(formatList[j], XAP_CocoaClipboard::XAP_CLIPBOARD_TEXTPLAIN_8BIT) == 0)
			   || (strcmp(formatList[j], XAP_CocoaClipboard::XAP_CLIPBOARD_STRING) == 0))
		{
			IE_Exp_Text * pExpText = new IE_Exp_Text(dr.m_pDoc);
			if (!pExpText)
				return false;

			pExpText->copyToBuffer(&dr,&m_selectionByteBuf);
			DELETEP(pExpText);
			goto ReturnThisBuffer;
		}

		if (strcmp(formatList[j], XAP_CocoaClipboard::XAP_CLIPBOARD_HTML) == 0)
		{
			IE_Exp_HTML * pExpHtml = new IE_Exp_HTML(dr.m_pDoc);
			if (!pExpHtml)
				return false;
			pExpHtml->set_HTML4(true);
			pExpHtml->copyToBuffer(&dr, &m_selectionByteBuf);
			DELETEP(pExpHtml);
			goto ReturnThisBuffer;
		}

		if (strcmp(formatList[j], XAP_CocoaClipboard::XAP_CLIPBOARD_IMAGE) == 0)
		{
			FV_View * pFVView = static_cast<FV_View *>(m_pViewSelection);
			UT_ConstByteBufPtr png;
			if (pFVView)
				pFVView->saveSelectedImage(png);
			if (png && png->getLength() > 0)
			{
				m_selectionByteBuf.truncate(0);
				m_selectionByteBuf.append(png->getPointer(0), png->getLength());
				goto ReturnThisBuffer;
			}
		}
    }

    UT_DEBUGMSG(("Clipboard::getCurrentSelection: cannot create anything in one of requested formats.\n"));
    return false;

 ReturnThisBuffer:
    UT_DEBUGMSG(("Clipboard::getCurrentSelection: copying %d bytes in format [%s].\n",
				 m_selectionByteBuf.getLength(),formatList[j]));
    *ppData = (void *)m_selectionByteBuf.getPointer(0);
    *pLen = m_selectionByteBuf.getLength();
    *pszFormatFound = formatList[j];
    return true;
}

/*****************************************************************/

int AP_CocoaApp::main(const char * szAppName, int argc, char ** argv)
{
    // This is a static function.	

#if !GLIB_CHECK_VERSION(2,32,0)
    if (!g_thread_supported ()) {
        g_thread_init(nullptr);
    }
#endif
    
    UT_DEBUGMSG(("Build ID:\t%s\n", XAP_App::s_szBuild_ID));
    UT_DEBUGMSG(("Version:\t%s\n", XAP_App::s_szBuild_Version));
    UT_DEBUGMSG(("Build Options: \t%s\n", XAP_App::s_szBuild_Options));
    UT_DEBUGMSG(("Build Target: \t%s\n", XAP_App::s_szBuild_Target));
    UT_DEBUGMSG(("Compile Date:\t%s\n", XAP_App::s_szBuild_CompileDate));
    UT_DEBUGMSG(("Compile Time:\t%s\n", XAP_App::s_szBuild_CompileTime));
    
	/* Drain temporary Cocoa objects before the run loop starts. */
	AP_CocoaApp * pMyCocoaApp = nullptr;
	bool enterRunLoop = false;
	@autoreleasepool {
    // initialize our application.
	[XAP_CocoaApplication sharedApplication];
	
	pMyCocoaApp = new AP_CocoaApp(szAppName);
	
	{
		XAP_Args XArgs = XAP_Args(argc, argv);
		AP_Args Args = AP_Args(&XArgs, szAppName, pMyCocoaApp);
		
		Args.parseOptions();

		// Step 1: Initialize Cocoa and create the APP.
		// if the initialize fails, we don't have icons, fonts, etc.
		if (!pMyCocoaApp->initialize())
		{
			delete pMyCocoaApp;
			return -1;	// make this something standard?
		}

		// Step 2: Handle all non-window args.

		bool windowlessArgsWereSuccessful = true;
		if (!Args.doWindowlessArgs(windowlessArgsWereSuccessful))
			return windowlessArgsWereSuccessful ? 0 : 1;

		// Setup signal handlers, primarily for segfault
		// If we segfaulted before here, we *really* blew it
		
		struct sigaction sa;
		
		sa.sa_handler = signalWrapper;
		
		sigfillset(&sa.sa_mask);  // We don't want to hear about other signals
		sigdelset(&sa.sa_mask, SIGABRT); // But we will call abort(), so we can't ignore that
	/* #ifndef AIX - I presume these are always #define not extern... -fjf */
#if defined (SA_NODEFER) && defined (SA_RESETHAND)
		sa.sa_flags = SA_NODEFER | SA_RESETHAND; // Don't handle nested signals
#else
		sa.sa_flags = 0;
#endif
		
		sigaction(SIGSEGV, &sa, nullptr);
		sigaction(SIGBUS, &sa, nullptr);
		sigaction(SIGILL, &sa, nullptr);
		sigaction(SIGQUIT, &sa, nullptr);
		sigaction(SIGFPE, &sa, nullptr);
		// TODO: handle SIGABRT
		
		// this function takes care of all the command line args.
		// if some args are botched, it returns false and we should
		// continue out the door.
		// We used to check for bShowApp here.  It shouldn't be needed
		// anymore, because doWindowlessArgs was supposed to bail already. -PL
		// if (pMyCocoaApp->openCmdLineFiles(&Args))

		enterRunLoop = true;
	}
	}

	if (enterRunLoop)
		[NSApp run];

	@autoreleasepool {
		/* destroy the App.  It should take care of deleting all frames. */
		if (pMyCocoaApp)
			pMyCocoaApp->shutdown();
	}
	delete pMyCocoaApp;
	return 0;
}

GR_Graphics * AP_CocoaApp::newDefaultScreenGraphics() const
{
	XAP_Frame * pFrame = findValidFrame();
	if (pFrame) {
		AP_CocoaFrameImpl * impl = static_cast<AP_CocoaFrameImpl *>(pFrame->getFrameImpl());
		XAP_CocoaTextView * view = impl ? impl->_getDocAreaGRView() : nil;
		if (view) {
			GR_CocoaAllocInfo ai(view);
			return newGraphics(ai);
		}
	}
	return GR_CocoaGraphics::createOffscreen(64, 64);
}

void AP_CocoaApp::errorMsgBadFile(XAP_Frame * pFrame, const char * file, 
							 UT_Error error)
{
	s_CouldNotLoadFileMessage (pFrame, file, error);
}

/*!
 * A callback for AP_Args's doWindowlessArgs call which handles
 * platform-specific windowless args.
 */
void AP_CocoaApp::loadAllPlugins()
{
	const bool bSkipGuiOnly = (AP_Args::m_sPluginArgs == nullptr)
		&& (AP_Args::m_sToFormat != nullptr || AP_Args::m_sPrintTo != nullptr || AP_Args::m_iToThumb != 0);
	XAP_CocoaModule::loadAllPlugins(bSkipGuiOnly);
}

bool AP_CocoaApp::doWindowlessArgs(const AP_Args *Args, bool & bSuccess)
{
	bSuccess = true;

	return openCmdLinePlugins(Args, bSuccess);
}


static int s_signal_count = 0;

/*!
  This function actually handles signals.  The most commonly recieved
  one is SIGSEGV, the segfault signal.  We want to clean up, save the
  user's files to backup locations (currently <filename>.saved) and then
  call abort, so we still get a core dump that we can debug.
  \param sig_num the integer representing which signal we recieved
*/
void AP_CocoaApp::catchSignals(int /*sig_num*/)
{
    // Reset the signal handler 
    // (not that it matters - this is mostly for race conditions)
    signal(SIGSEGV, &XAP_App::signalWrapper);
    
    s_signal_count = s_signal_count + 1;
    if(s_signal_count > 1)
    {
		UT_DEBUGMSG(("Segfault during filesave - no file saved  \n"));
		fflush(stdout);
		abort();
    }
    
    UT_DEBUGMSG(("Oh no - we just segfaulted!\n"));

    saveRecoveryFiles();

    fflush(stdout);
    
    // Abort and dump core
    abort();
}
