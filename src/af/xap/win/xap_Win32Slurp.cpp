/* AbiSource Application Framework
 * Copyright (C) 1998 AbiSource, Inc.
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

#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ut_types.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ut_go_file.h"
#include "ut_Win32LocaleString.h"
#include "xap_Frame.h"
#include "xap_Win32App.h"
#include "xap_Win32Slurp.h"
#include "xap_Prefs.h"

//////////////////////////////////////////////////////////////////
// "Slurp" (aka "Leech") refers to the ability of an application
// to receive DDE messages to open a document.  For example, the
// user can double-click on a foo.abw document in Windows Explorer
// and (if we're properly registered with the system) it will hand
// the document to us (either to an existing process or launch an
// instance and then hand it to us).
//
// The less-than-polite name for this file reflects that amount of
// pain endured in writing the code -- and the amount of time
// required to find any documentation on the subject (search MSDN
// for: "SAMPLE: How to Use File Associations", Article ID Q1222787,
// August 5, 1996.
//
// It appears that the above cited document is not quite correct
// (or rather is not aging well)...  The examples show setting
// on "HKEY_CLASSES_ROOT\<foo>" to "File_assoc", but this string
// is the value used by WindowsExplorer and the FileOpen dialog
// to describe the document type.
//////////////////////////////////////////////////////////////////

#define MY_DDE_TOPICNAME				L"System"

// DDE does not provide us with an instance handle in the callback
// to get back to our class member data.  Therefore (and since we
// are only creating one of these classes), we make a static reference
// to the only instance we create.

static XAP_Win32Slurp * s_Slurp = nullptr;

//////////////////////////////////////////////////////////////////

XAP_Win32Slurp::XAP_Win32Slurp(XAP_Win32App * pApp)
{
	UT_ASSERT(!s_Slurp);
	
	m_pApp = pApp;
	m_bInitialized = false;
	m_bAcceptOpens = false;
	m_szPendingPath = nullptr;
	s_Slurp = this;
	m_hszServerName = nullptr;
	m_hszTopic = nullptr;
}

XAP_Win32Slurp::~XAP_Win32Slurp(void)
{
	UT_ASSERT_HARMLESS(s_Slurp);
	FREEP(m_szPendingPath);
	s_Slurp = nullptr;
}

static HDDEDATA CALLBACK s_DdeServerCallback(UINT uType, UINT uFmt, HCONV hConv,
											 HSZ hsz1, HSZ hsz2, HDDEDATA hData,
											 ULONG_PTR dwData1, ULONG_PTR dwData2)
{
	return s_Slurp->doCallback(uType,uFmt,hConv,hsz1,hsz2,hData,
							   static_cast<DWORD>(dwData1), static_cast<DWORD>(dwData2));
}

HDDEDATA CALLBACK XAP_Win32Slurp::doCallback(UINT uType, UINT /*uFmt*/, HCONV /*hConv*/,
											 HSZ hsz1, HSZ hsz2, HDDEDATA hData,
											 DWORD /*dwData1*/, DWORD /*dwData2*/)
{
#ifdef DEBUG
	UINT xtypf	= (uType & 0x000f);
	UINT xtyp	= (uType & XTYP_MASK);
	UINT xclass	= (uType & XCLASS_MASK);

	UT_DEBUGMSG(("DDEML callback received [0x%x 0x%x 0x%x]\n",xclass,xtyp,xtypf));
#endif

	switch (uType)
	{
	case XTYP_DISCONNECT:
		return nullptr;

	case XTYP_CONNECT:
		{
			// grant connection request iff it matches my [ServerName,Topic]
			bool bAccept = (DdeCmpStringHandles(hsz2, m_hszServerName) == 0 &&
			                DdeCmpStringHandles(hsz1, m_hszTopic) == 0);
			UT_DEBUGMSG(("DDEML connect [accepted %d]\n",bAccept));
			return (HDDEDATA)bAccept;
		}

	case XTYP_EXECUTE:
		processCommand(hData);
		return (HDDEDATA)DDE_FACK;			// we handled the command

	case XTYP_ERROR:
		UT_DEBUGMSG(("DDEML error in callback\n"));
		return nullptr;

	default:
		return nullptr;
	}
}

bool XAP_Win32Slurp::connectSlurper(void)
{
	if (m_bInitialized)					// only do this once !!
		return false;
	
	// Register us with the DDE Management Library (DDEML).

	m_idDdeServerInst = 0;
	UINT nDdeRtnStatus = DdeInitializeW(&m_idDdeServerInst,
									   s_DdeServerCallback,
									   (  APPCMD_FILTERINITS
										| CBF_SKIP_CONNECT_CONFIRMS
										| CBF_FAIL_SELFCONNECTIONS
										| CBF_FAIL_POKES),
									   0);
	if (nDdeRtnStatus != DMLERR_NO_ERROR)
	{
		UT_DEBUGMSG(("Unable to initialize DDEML [%d]\n",nDdeRtnStatus));
		return false;
	}

	// create two registered strings.
	// the "ServerName" must match the value in the registry under the key:
	// HKEY_CLASSES_ROOT\<xxx>\shell\open\ddeexec\application
	//
	// the "TopicName" must match the value in the key:
	// HKEY_CLASSES_ROOT\<xxx>\shell\open\ddeexec\topic
	
	m_hszServerName = DdeCreateStringHandleW(m_idDdeServerInst, 
		L"AbiWord",
		CP_WINUNICODE);
	m_hszTopic = DdeCreateStringHandleW(m_idDdeServerInst, MY_DDE_TOPICNAME, CP_WINUNICODE);

	// register the server Name
	HDDEDATA bRegistered = DdeNameService(m_idDdeServerInst, m_hszServerName, nullptr, DNS_REGISTER);
	if (!bRegistered)
	{
		UT_DEBUGMSG(("Unable to register NameService with DDEML.\n"));
		return false;
	}

	m_bInitialized = true;
	return true;
}

bool XAP_Win32Slurp::disconnectSlurper(void)
{
	if (m_hszServerName)
		DdeFreeStringHandle(m_idDdeServerInst,m_hszServerName);
	if (m_hszTopic)
		DdeFreeStringHandle(m_idDdeServerInst,m_hszTopic);
	
	DdeUninitialize(m_idDdeServerInst);
	m_idDdeServerInst = 0;

	m_bInitialized = false;
	return true;
}

static bool s_ddePathRefused(const char * path)
{
	if (!path || !path[0])
		return true;
	if ((path[0] == '\\' && path[1] == '\\') || (path[0] == '/' && path[1] == '/'))
		return true;

	const char * base = path;
	for (const char * p = path; *p; ++p)
		if (*p == '\\' || *p == '/')
			base = p + 1;

	char name[8];
	size_t n = 0;
	for (; base[n] && base[n] != '.' && n + 1 < sizeof(name); ++n)
		name[n] = static_cast<char>(g_ascii_toupper(static_cast<guchar>(base[n])));
	name[n] = 0;
	if (strcmp(name, "CON") == 0 || strcmp(name, "PRN") == 0
	    || strcmp(name, "AUX") == 0 || strcmp(name, "NUL") == 0)
		return true;
	if (n == 4 && name[3] >= '1' && name[3] <= '9'
	    && (strncmp(name, "COM", 3) == 0 || strncmp(name, "LPT", 3) == 0))
		return true;
	return false;
}

void XAP_Win32Slurp::processCommand(HDDEDATA hData)
{
	DWORD bufSize = DdeGetData(hData,nullptr,0,0);
	// A zero result is a failed call or an empty execute. Either way there
	// is no command to read, and the callback must not free hData.
	if (bufSize == 0)
		return;

	char * pBuf = (char *)UT_calloc(sizeof(char),bufSize+100);
	if (!pBuf)
	{
		UT_DEBUGMSG(("No memory to allocate DDE buffer [size %d]\n",bufSize));
		return;
	}

	// A zero result means the copy failed. The buffer stays zero-filled,
	// but there is no command to interpret.
	if (DdeGetData(hData,(LPBYTE)pBuf,bufSize+99,0) == 0)
	{
		FREEP(pBuf);
		return;
	}
	UT_Win32LocaleString wstr;
	UT_UTF8String astr;
	wstr.fromLocale((LPCWSTR)pBuf);
	astr=wstr.utf8_str();
	UT_DEBUGMSG(("DDEML received command '%s'\n",astr.utf8_str()));

	// we expect something of the form:
	//     [Open("<pathname>")]
	// if anything more complicated is needed, it may be a
	// good idea to use a regex library
	// TODO failures just goto Finished. Some error reporting
	// TODO would be nice

	// pointer to work through the incoming string
	const char * next = astr.utf8_str();

	// pointer used to copy into command and pathname
	char * dest = nullptr;

	// chomp the [
	if ( *next++ != '[' )
		goto Finished;

	// find the next sequence of non ( characters
	// this will be the dde command
	char command[1024];
	dest = command;
	for ( ; *next && *next != '(' && dest < command + sizeof(command) - 1; ++next )
	{
		*dest++ = *next;
	}
	*dest = 0;
	if (*next != '(')
		goto Finished;

	// chomp the ( and the "
	if ( *next++ != '(' ) goto Finished;
	if ( *next++ != '"' ) goto Finished;
	// go until the next " to get the parameter
	// " are not allowed in filenames, so we should be safe here
	char pathname[4096];
	dest = pathname;
	for ( ; *next && *next != '"' && dest < pathname + sizeof(pathname) - 1; ++next )
	{
		*dest++ = *next;
	}
	*dest = 0;
	if (*next != '"')
		goto Finished;
	
	// chomp the ", ), and ]
	if ( *next++ != '"' ) goto Finished;
	if ( *next++ != ')' ) goto Finished;
	if ( *next++ != ']' ) goto Finished;
	
	// now do something useful with the command and its parameter
	if (g_ascii_strcasecmp(command,"open") == 0)
		{
			if (!*pathname)
			{
				UT_DEBUGMSG(("No pathname given in DDE Open command.\n"));
				goto Finished;
			}
			if (s_ddePathRefused(pathname))
			{
				UT_DEBUGMSG(("DDE Open refused a device or UNC path.\n"));
				goto Finished;
			}

			// ask the application to load this document into a window....

			if (!m_bAcceptOpens)
			{
				FREEP(m_szPendingPath);
				m_szPendingPath = g_strdup(pathname);
				goto Finished;
			}
			_openPath(pathname);
			goto Finished;
		}

Finished:
	FREEP(pBuf);
	// XTYP_EXECUTE owns hData. DDEML frees it when the callback returns.
	// https://learn.microsoft.com/en-us/windows/win32/dataxchg/dynamic-data-exchange-management-library
}

void XAP_Win32Slurp::acceptFileOpens(void)
{
	m_bAcceptOpens = true;
	if (m_szPendingPath)
	{
		char * pending = m_szPendingPath;
		m_szPendingPath = nullptr;
		_openPath(pending);
		FREEP(pending);
	}
}

void XAP_Win32Slurp::_openPath(const char * pathname)
{
	if (!pathname || !*pathname)
		return;

	char *uri = UT_go_filename_to_uri(pathname);
	XAP_App *p_app = XAP_App::getApp();
	if (!p_app)
	{
		FREEP(uri);
		return;
	}

	const char * pending = p_app->getPendingOpenUri();
	if (pending && uri && p_app->sameDocumentName(pending, uri))
	{
		FREEP(uri);
		return;
	}

	UT_sint32 ndx = uri ? p_app->findFrame(uri) : -1;
	UT_Error error = UT_OK;
	if (ndx >= 0)
	{
		XAP_Frame * existing = p_app->getFrame(ndx);
		if (existing && !existing->isDirty())
		{
			existing->raise();
			FREEP(uri);
			return;
		}
	}
	if ((ndx < 0) || (p_app->getFrame(ndx) && p_app->getFrame(ndx)->isDirty()))
		error = static_cast<XAP_Win32App *>(p_app)->fileOpen(p_app->getLastFocussedFrame(), uri);

	if(error != UT_OK)
	{
		UT_DEBUGMSG(("Could not load document given in DDE Open command [%s].\n", uri ? uri : pathname));
	}

	FREEP(uri);
}

///////////////////////////////////////////////////////////////////
// Stuff to deal with loading the registry with our file
// associations and DDE commands.
///////////////////////////////////////////////////////////////////

typedef enum { X_Error, X_CreatedKey, X_ExistingKey } XX_Status;

static XX_Status _fetchKey(HKEY k1, const char * szSubKey, HKEY * pkNew)
{
	DWORD dwDisposition;
	LONG eResult = RegCreateKeyExA(k1, szSubKey, 0, nullptr,
				      REG_OPTION_NON_VOLATILE, KEY_READ | KEY_WRITE,
				      nullptr,
				      pkNew, &dwDisposition);
	if (eResult != ERROR_SUCCESS)
	{
		UT_DEBUGMSG(("Could not open key [%s]\n",szSubKey));
		return X_Error;
	}

	switch (dwDisposition)
	{
	default:
		UT_ASSERT(UT_SHOULD_NOT_HAPPEN);
		if (*pkNew)
			RegCloseKey(*pkNew);
		*pkNew = nullptr;
		return X_Error;

	case REG_CREATED_NEW_KEY:
		return X_CreatedKey;

	case REG_OPENED_EXISTING_KEY:
		return X_ExistingKey;
	}
}

// RegQueryValueEx copies the stored bytes. A REG_SZ value is not required
// to end with a NUL, and a value that fills the buffer leaves no room to add one.
// https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-regqueryvalueexw
static bool _terminateRegSzA(char *buf, DWORD cap, DWORD len)
{
	if (!buf || len >= cap)
		return false;
	buf[len] = '\0';
	return true;
}

static bool _terminateRegSzW(void *buf, DWORD cap, DWORD len)
{
	if (!buf || (len % sizeof(wchar_t)) != 0 || len >= cap)
		return false;
	static_cast<wchar_t *>(buf)[len / sizeof(wchar_t)] = L'\0';
	return true;
}

void XAP_Win32Slurp::stuffRegistry(const char * szSuffix,
								   const char * szApplicationName,
								   LPCWSTR szExePathname,
								   const char * szContentType)
{
	// load the system registry if there's no info
	// for us already present for the given suffix.
	// we assume that the string contains the dot.
	//
	// TODO consider raising a dialog asking if they
	// TODO want us to override any existing settings
	// TODO if they currently don't point to us.  like
	// TODO MSFT and NSCP currently (politely) fight
	// TODO for the .html suffix....
	//
	// we construct the following pattern in the registry:
	//
	// HKEY_CLASSES_ROOT\<suffix> = <foo>
	// HKEY_CLASSES_ROOT\<suffix>\Content Type = <content_type>
	// HKEY_CLASSES_ROOT\<foo> = <application_name> ## " Document"
	// HKEY_CLASSES_ROOT\<foo>\shell\open\command = <exe_pathname>
	// HKEY_CLASSES_ROOT\<foo>\shell\open\ddeexec = [Open("%1")]
	// HKEY_CLASSES_ROOT\<foo>\shell\open\ddeexec\application = <application_name>
	// HKEY_CLASSES_ROOT\<foo>\shell\open\ddeexec\topic = System
	// HKEY_CLASSES_ROOT\<foo>\DefaultIcon = <exe_pathname,2>

#define VALUE_DDEEXEC_OPEN			"[Open(\"%1\")]"
#define FORMAT_OUR_INDIRECTION		"AbiSuite.%s"
#define CONTENT_TYPE_KEY			"Content Type"
#define DOCUMENT_ICON_POSITION	2
#define xx(s)					((LPBYTE)(s)),(strlen(s)+1)
#define xxw(s)					((LPBYTE)(s)),((lstrlenW(s)+1)<<1)
	
	char buf[1024];
	WCHAR wbuf[2048];
	char bufOurFoo[1024];
	WCHAR bufOurFooValue[1024];
	WCHAR bufDefaultIconValue[1024];
	DWORD dType;
	LONG eResult;
	ULONG len;
	bool bUpdateContentType;
	bool bCreateOrOverwrite = false;

	HKEY hKeyClassesRoot = nullptr;
	HKEY hKeyFoo = nullptr;
	HKEY hKeySuffix = nullptr;
	HKEY hKeyShell = nullptr;
	HKEY hKeyCommand = nullptr;
	HKEY hKeyOpen = nullptr;
	HKEY hKeyDdeExec = nullptr;
	HKEY hKeyApplication = nullptr;
	HKEY hKeyTopic = nullptr;
	HKEY hKeyDefaultIcon = nullptr;
	UT_Win32LocaleString tmpl;
	char tdbuf[512];
	int written = 0;

	if (!szApplicationName)
		goto CleanupMess;
	// Write per-user file associations under HKCU\Software\Classes so
	// registration succeeds without UAC elevation (merged into HKCR).
	if (_fetchKey(HKEY_CURRENT_USER, "Software\\Classes", &hKeyClassesRoot) == X_Error)
		goto CleanupMess;
	written = snprintf(bufOurFoo, sizeof(bufOurFoo), "AbiSuite.%s", szApplicationName);
	if (written < 0 || static_cast<size_t>(written) >= sizeof(bufOurFoo))
		goto CleanupMess;
	strtok(bufOurFoo," ");				// trim key at first whitespace

	written = snprintf(tdbuf, sizeof(tdbuf), "%s Document", szApplicationName);
	if (written < 0 || static_cast<size_t>(written) >= sizeof(tdbuf))
		goto CleanupMess;
	tmpl.fromUTF8(tdbuf);
	wcsncpy(bufOurFooValue, tmpl.c_str() ? tmpl.c_str() : L"", G_N_ELEMENTS(bufOurFooValue) - 1);
	bufOurFooValue[G_N_ELEMENTS(bufOurFooValue) - 1] = 0;
	
	///////////////////////////////////////////////////////////////////
	// See if someone has claimed this suffix.
	// HKCU\Software\Classes\<suffix> = <foo>
	///////////////////////////////////////////////////////////////////

	switch ( _fetchKey(hKeyClassesRoot,szSuffix,&hKeySuffix) )
	{
	case X_Error:
		goto CleanupMess;

	case X_CreatedKey:					// we are free to create what we want.
		bCreateOrOverwrite = true;
		break;
		
	case X_ExistingKey:					// see what's already there 
		{
			///////////////////////////////////////////////////////////////////
			// HKCU\Software\Classes\<suffix> = <foo>
			// was already present.  Verify the value.
			///////////////////////////////////////////////////////////////////

			len = sizeof(buf);
			eResult = RegQueryValueExA(hKeySuffix,nullptr,nullptr,&dType,(LPBYTE)buf,&len);

			if ((eResult != ERROR_SUCCESS) || (dType != REG_SZ) || (len==0)
			    || !_terminateRegSzA(buf, sizeof(buf), len))
			{
				bCreateOrOverwrite = true;
				break;					// bogus data, overwrite it.
			}
			
			UT_DEBUGMSG(("Registry: suffix [HKCU\\Software\\Classes\\%s] --> [%s]\n",
						 szSuffix,buf));

			if (g_ascii_strcasecmp(buf,bufOurFoo) != 0)	// we didn't create this so ask first.
			{
				if (!_askForStealFromAnotherApplication())
					goto CleanupMess;

				bCreateOrOverwrite = true;
				break;
			}
		}
	}

	if (bCreateOrOverwrite)
	{
		///////////////////////////////////////////////////////////////////
		// Set the value <foo> in 
		// HKCU\Software\Classes\<suffix> = <foo>
		///////////////////////////////////////////////////////////////////

		UT_ASSERT(hKeySuffix);
		eResult = RegSetValueExA(hKeySuffix,nullptr,0,REG_SZ,xx(bufOurFoo));

		UT_DEBUGMSG(("Register: HKCU\\Software\\Classes\\%s <-- %s [error %ld]\n",
					 szSuffix,bufOurFoo,eResult));

		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
	}

	///////////////////////////////////////////////////////////////////
	// See if "HKCU\Software\Classes\<suffix>\Content Type" is present
	// as a value under the current key.
	///////////////////////////////////////////////////////////////////

	bUpdateContentType = true;
	len = sizeof(buf);
	eResult = RegQueryValueExA(hKeySuffix,CONTENT_TYPE_KEY,nullptr,&dType,(LPBYTE)buf,&len);
	if ((eResult == ERROR_SUCCESS) && (dType == REG_SZ) && _terminateRegSzA(buf, sizeof(buf), len))
	{
		UT_DEBUGMSG(("Registry: Existing ContentType [%s]\n",buf));
		if (g_ascii_strcasecmp(buf,szContentType) == 0)
			bUpdateContentType = false;
		else							// we didn't create this so ask first.
			bUpdateContentType = (_askForStealMimeFromAnotherApplication());
	}

	if (bUpdateContentType)				// bogus or stale data, overwrite it.
	{
		///////////////////////////////////////////////////////////////////
		// Set the value <content_type> in 
		// HKCU\Software\Classes\<suffix>\Content Type = <content_type>
		///////////////////////////////////////////////////////////////////

		UT_ASSERT(hKeySuffix);
		eResult = RegSetValueExA(hKeySuffix,CONTENT_TYPE_KEY,0,REG_SZ,xx(szContentType));

		UT_DEBUGMSG(("Register: HKCU\\Software\\Classes\\%s\\Content Type <-- %s [error %ld]\n",
					 szSuffix,szContentType,eResult));

		// content-type is not a critical field, so if it fails we just go on.
		// if (eResult != ERROR_SUCCESS) goto CleanupMess;
	}
	
	///////////////////////////////////////////////////////////////////
	// Verify that the suffix indirection is defined.
	// HKCU\Software\Classes\<foo> = ...
	///////////////////////////////////////////////////////////////////

	switch ( _fetchKey(hKeyClassesRoot,bufOurFoo,&hKeyFoo) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:
		UT_ASSERT(hKeyFoo);
		len = sizeof(wbuf);
		eResult = RegQueryValueExW(hKeyFoo, nullptr, nullptr, &dType, reinterpret_cast<LPBYTE>(wbuf), &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzW(wbuf, sizeof(wbuf), len) && (lstrcmpiW(wbuf,bufOurFooValue)==0))
			break;					// already has correct value, no need to overwrite.

		/* otherwise, replace the value */
		/* fall thru intended */

	case X_CreatedKey:
		UT_ASSERT(hKeyFoo);
		eResult = RegSetValueExW(hKeyFoo, nullptr, 0, REG_SZ, xxw(bufOurFooValue));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}
		
	///////////////////////////////////////////////////////////////////
	// Inspect the command path
	// HKCU\Software\Classes\<foo>\shell\open\command = <exe_pathname>
	///////////////////////////////////////////////////////////////////
	WCHAR commandPathWithParam[2048];
	if (static_cast<size_t>(lstrlenW(szExePathname)) + 8 >= G_N_ELEMENTS(commandPathWithParam))
		goto CleanupMess;
	_snwprintf(commandPathWithParam, G_N_ELEMENTS(commandPathWithParam), L"\"%ls\" \"%%1\"", szExePathname);
	commandPathWithParam[G_N_ELEMENTS(commandPathWithParam) - 1] = L'\0';

	if (_fetchKey(hKeyFoo,"shell",&hKeyShell) == X_Error)
		goto CleanupMess;
	if (_fetchKey(hKeyShell,"open",&hKeyOpen) == X_Error)
		goto CleanupMess;
	switch ( _fetchKey(hKeyOpen,"command",&hKeyCommand) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:	
		UT_ASSERT(hKeyCommand);
		len = sizeof(wbuf);
		eResult = RegQueryValueExW(hKeyCommand, nullptr, nullptr, &dType, reinterpret_cast<LPBYTE>(wbuf), &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzW(wbuf, sizeof(wbuf), len))
		{
			if (lstrcmpiW(wbuf,commandPathWithParam) == 0)
				break;					// already has correct value, no need to overwrite.
			
			const size_t cmdBytes = static_cast<size_t>(lstrlenW(commandPathWithParam)) * sizeof(WCHAR);
			if (cmdBytes <= sizeof(wbuf) && memcmp(wbuf, commandPathWithParam, cmdBytes) == 0)
			{
				// Path name is the same but has extra at the end.
				// Probably "%1"

				// Fall throught to update path name.
			}
			else
			{
				
				if (!_askForUpdateExePathname())
					goto CleanupMess;
			}
		}

		/* otherwise, replace the value */
		/* fall thru intended */
		
	case X_CreatedKey:
		UT_ASSERT(hKeyCommand);
		eResult = RegSetValueExW(hKeyCommand,nullptr,0,REG_SZ,xxw(commandPathWithParam));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}

	///////////////////////////////////////////////////////////////////
	// Inspect the ddeexec key
	// HKCU\Software\Classes\<foo>\shell\open\ddeexec = [Open(%1)]
	///////////////////////////////////////////////////////////////////

	switch ( _fetchKey(hKeyOpen,"ddeexec",&hKeyDdeExec) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:	
		UT_ASSERT(hKeyDdeExec);
		len = sizeof(buf);
		eResult = RegQueryValueExA(hKeyDdeExec, nullptr, nullptr, &dType, (LPBYTE)buf, &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzA(buf, sizeof(buf), len) && (g_ascii_strcasecmp(buf,VALUE_DDEEXEC_OPEN)==0))
			break;						// already has correct value, no need to overwrite.

		/* otherwise, replace the value */
		/* fall thru intended */
		
	case X_CreatedKey:
		UT_ASSERT(hKeyDdeExec);
		eResult = RegSetValueExA(hKeyDdeExec, nullptr, 0, REG_SZ, xx(VALUE_DDEEXEC_OPEN));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}

	///////////////////////////////////////////////////////////////////
	// Inspect the application key
	// HKCU\Software\Classes\<foo>\shell\open\ddeexec\application = <application_name>
	///////////////////////////////////////////////////////////////////

	switch ( _fetchKey(hKeyDdeExec,"application",&hKeyApplication) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:	
		UT_ASSERT(hKeyApplication);
		len = sizeof(buf);
		eResult = RegQueryValueExA(hKeyApplication, nullptr, nullptr, &dType, (LPBYTE)buf, &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzA(buf, sizeof(buf), len) && (g_ascii_strcasecmp(buf,szApplicationName)==0))
			break;						// already has correct value, no need to overwrite.

		/* otherwise, replace the value */
		/* fall thru intended */
		
	case X_CreatedKey:
		UT_ASSERT(hKeyApplication);
		eResult = RegSetValueExA(hKeyApplication,nullptr,0,REG_SZ,xx(szApplicationName));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}

	///////////////////////////////////////////////////////////////////
	// Inspect the topic key
	// HKCU\Software\Classes\<foo>\shell\open\ddeexec\topic = System
	///////////////////////////////////////////////////////////////////

	switch ( _fetchKey(hKeyDdeExec,"topic",&hKeyTopic) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:	
		UT_ASSERT(hKeyTopic);
		len = sizeof(wbuf);
		eResult = RegQueryValueExW(hKeyTopic, nullptr, nullptr, &dType, reinterpret_cast<LPBYTE>(wbuf), &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzW(wbuf, sizeof(wbuf), len) && (wcsicmp(wbuf,MY_DDE_TOPICNAME)==0))
			break;						// already has correct value, no need to overwrite.

		/* otherwise, replace the value */
		/* fall thru intended */
		
	case X_CreatedKey:
		UT_ASSERT(hKeyTopic);
		eResult = RegSetValueExW(hKeyTopic,nullptr,0,REG_SZ,xxw(MY_DDE_TOPICNAME));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}

	///////////////////////////////////////////////////////////////////
	// Set the default icon for the suffix (this is for Explorer et al.
	// HKCU\Software\Classes\<foo>\DefaultIcon = <exe_pathname,2>
	///////////////////////////////////////////////////////////////////

	if (static_cast<size_t>(lstrlenW(szExePathname)) + 16 >= G_N_ELEMENTS(bufDefaultIconValue))
		goto CleanupMess;
	wsprintfW(bufDefaultIconValue,L"\"%s\",%d",szExePathname,DOCUMENT_ICON_POSITION);
	switch ( _fetchKey(hKeyFoo,"DefaultIcon",&hKeyDefaultIcon) )
	{
	case X_Error:
		goto CleanupMess;

	case X_ExistingKey:	
		UT_ASSERT(hKeyDefaultIcon);
		len = sizeof(wbuf);
		eResult = RegQueryValueExW(hKeyDefaultIcon, nullptr, nullptr, &dType, reinterpret_cast<LPBYTE>(wbuf), &len);
		if ((eResult==ERROR_SUCCESS) && (dType==REG_SZ) && _terminateRegSzW(wbuf, sizeof(wbuf), len) && (lstrcmpiW(wbuf,bufDefaultIconValue)==0))
			break;						// already has correct value, no need to overwrite.

		/* otherwise, replace the value */
		/* fall thru intended */
		
	case X_CreatedKey:
		UT_ASSERT(hKeyDefaultIcon);
		eResult = RegSetValueExW(hKeyDefaultIcon,nullptr,0,REG_SZ,xxw(bufDefaultIconValue));
		if (eResult != ERROR_SUCCESS)
			goto CleanupMess;
		break;
	}
		
	///////////////////////////////////////////////////////////////////
	// Success.
	///////////////////////////////////////////////////////////////////

	UT_DEBUGMSG(("Successfully stuffed the registry for suffix [%s].\n",szSuffix));
	
CleanupMess:

#define KILLKEY(k)		do { if (k) RegCloseKey(k); (k) = nullptr; } while (0)

	KILLKEY(hKeyFoo);
	KILLKEY(hKeySuffix);
	KILLKEY(hKeyShell);
	KILLKEY(hKeyCommand);
	KILLKEY(hKeyOpen);
	KILLKEY(hKeyDdeExec);
	KILLKEY(hKeyApplication);
	KILLKEY(hKeyTopic);
	KILLKEY(hKeyDefaultIcon);
	KILLKEY(hKeyClassesRoot);

	return;
}

bool XAP_Win32Slurp::_askForStealFromAnotherApplication(void) const
{
	// TODO install a real dialog that asks the user and
	// TODO allows us to set preference value for never
	// TODO asking again or always steal or whatever...

	UT_DEBUGMSG(("Registry: Suffix not ours.\n"));
	bool bResult = false;

#ifdef DEBUG	
	bResult = true;
#endif
	
	return bResult;
}

bool XAP_Win32Slurp::_askForStealMimeFromAnotherApplication(void) const
{
	// TODO install a real dialog that asks the user and
	// TODO allows us to set preference value for never
	// TODO asking again or always steal or whatever...
	
	UT_DEBUGMSG(("Registry: MIME type not ours.\n"));
	bool bResult = false;

#ifdef DEBUG	
	bResult = true;
#endif

	return bResult;
}

bool XAP_Win32Slurp::_askForUpdateExePathname(void) const
{
	// TODO install a real dialog that asks the user if
	// TODO we want to change the pathname of the exe in
	// TODO the association and to set preference values
	// TODO to never asking again or always set it or
	// TODO whatever...

	UT_DEBUGMSG(("Registry: Need to update EXE pathname...\n"));
	bool bResult = false;

	return bResult;
}

