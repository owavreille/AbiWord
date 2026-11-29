/* AbiWord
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

#include <stdio.h>
#include <windows.h>
#include "ut_types.h"
#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_Win32OS.h"
#include "ap_Win32LeftRuler.h"
#include "gr_Win32Graphics.h"
#include "xap_Win32App.h"
#include "ap_Win32Frame.h"
#include "ut_Win32LocaleString.h"
#include "ut_misc.h"
#include "ut_unicode.h"
#include "fv_View.h"

/*****************************************************************/

#define GWL(hwnd)		(AP_Win32LeftRuler*)GetWindowLongPtrW((hwnd), GWLP_USERDATA)
#define SWL(hwnd, f)	((void)SetWindowLongPtrW((hwnd), GWLP_USERDATA,(LONG_PTR)(f)))

#define ENSUREP(p)		do { UT_ASSERT_HARMLESS(p); if (!p) goto Cleanup; } while (0)

static wchar_t s_LeftRulerWndClassName[256];

/*****************************************************************/

AP_Win32LeftRuler::AP_Win32LeftRuler(XAP_Frame * pFrame)
	: AP_LeftRuler(pFrame)
{
	m_pG = nullptr;
	m_hwndLeftRuler = nullptr;
	m_bReleasingCapture = false;
}

AP_Win32LeftRuler::~AP_Win32LeftRuler(void)
{
	if (getView())
		reinterpret_cast<FV_View *>(getView())->setLeftRuler(nullptr);

	if (m_hwndLeftRuler && IsWindow(m_hwndLeftRuler))
		SWL(m_hwndLeftRuler, nullptr);

	DELETEP(m_pG);

	if (m_hwndLeftRuler)
	{
		if (IsWindow(m_hwndLeftRuler))
			DestroyWindow(m_hwndLeftRuler);
		m_hwndLeftRuler = nullptr;
	}
}

void AP_Win32LeftRuler::setView(AV_View * pView)
{
	AP_LeftRuler::setView(pView);

	DELETEP(m_pG);
	GR_Win32AllocInfo ai(GetDC(m_hwndLeftRuler), m_hwndLeftRuler);
	GR_Win32Graphics * pG = (GR_Win32Graphics *)XAP_App::getApp()->newGraphics(ai);
	
	m_pG = pG;
	UT_return_if_fail (m_pG);

	pG->init3dColors();
}

/*****************************************************************/

bool AP_Win32LeftRuler::registerClass(XAP_Win32App * app)
{
	ATOM a;
	UT_Win32LocaleString str;
 	
	str.fromASCII (app->getApplicationName());
	// register class for the left ruler
	swprintf(s_LeftRulerWndClassName, L"%sLeftRuler",  str.c_str());

	a = UT_RegisterClassEx(CS_DBLCLKS | CS_OWNDC, AP_Win32LeftRuler::_LeftRulerWndProc, app->getInstance(),
						   nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr,
						   nullptr, s_LeftRulerWndClassName);
	if (!a)
	{
		UT_DEBUGMSG(("Left ruler window class was not registered\n"));
	}

	return true;
}

HWND AP_Win32LeftRuler::createWindow(HWND hwndContainer,
									UT_uint32 left, UT_uint32 top,
									UT_uint32 height)
{
		
	XAP_Win32App * app = static_cast<XAP_Win32App *>(XAP_App::getApp());
	m_hwndLeftRuler = UT_CreateWindowEx(0, s_LeftRulerWndClassName, nullptr,
									 WS_CHILD | WS_VISIBLE,
									 left, top, s_iFixedWidth, height,
									 hwndContainer, nullptr, app->getInstance(), nullptr);
	UT_return_val_if_fail (m_hwndLeftRuler, nullptr);
	SWL(m_hwndLeftRuler, this);
	
	
	DELETEP(m_pG);
	GR_Win32AllocInfo ai(GetDC(m_hwndLeftRuler), m_hwndLeftRuler);
	GR_Win32Graphics * pG = (GR_Win32Graphics *)XAP_App::getApp()->newGraphics(ai);

	m_pG = pG;
	UT_return_val_if_fail (pG, nullptr);
	pG->init3dColors();
	
	RECT rSize;
	memset(&rSize, 0, sizeof(rSize));
	if (!GetClientRect(m_hwndLeftRuler, &rSize))
	{
		rSize.right = s_iFixedWidth;
		rSize.bottom = static_cast<LONG>(height);
	}
	setHeight(rSize.bottom);
	setWidth(rSize.right);

	return m_hwndLeftRuler;
}

static EV_EditModifierState s_GetEMS(WPARAM fwKeys)
{
	EV_EditModifierState ems = 0;

	if (fwKeys & MK_SHIFT)
		ems |= EV_EMS_SHIFT;
	if (fwKeys & MK_CONTROL)
		ems |= EV_EMS_CONTROL;
	if (GetKeyState(VK_MENU) & 0x8000)
		ems |= EV_EMS_ALT;

	return ems;
}
	
LRESULT CALLBACK AP_Win32LeftRuler::_LeftRulerWndProc(HWND hwnd, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
	// this is a static member function.

	AP_Win32LeftRuler * pRuler = GWL(hwnd);

	if (!pRuler)
		return UT_DefWindowProc(hwnd, iMsg, wParam, lParam);

	GR_Win32Graphics * pG = static_cast<GR_Win32Graphics *>(pRuler->m_pG);
		
	switch (iMsg)
	{
	case WM_CAPTURECHANGED:
		if (!pRuler->m_bReleasingCapture && reinterpret_cast<HWND>(lParam) != hwnd)
			pRuler->mouseRelease(0, EV_EMB_BUTTON1,
				UT_ruler_capture_cancel_x(static_cast<int>(pRuler->getWidth())), 0);
		return 0;

	case WM_LBUTTONDOWN:
		SetCapture(hwnd);
		pRuler->mousePress(s_GetEMS(wParam),EV_EMB_BUTTON1,pG->tlu(signedLoWord(lParam)), pG->tlu(signedHiWord(lParam)));
		{
			pG->handleSetCursorMessage();
		}
		return 0;
		
	case WM_MBUTTONDOWN:
		SetCapture(hwnd);
		pRuler->mousePress(s_GetEMS(wParam),EV_EMB_BUTTON2,pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		{
			pG->handleSetCursorMessage();
		}
		return 0;
		
	case WM_RBUTTONDOWN:
		SetCapture(hwnd);
		pRuler->mousePress(s_GetEMS(wParam),EV_EMB_BUTTON3,pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		{
			pG->handleSetCursorMessage();
		}
		return 0;
		
	case WM_MOUSEMOVE:
		pRuler->mouseMotion(s_GetEMS(wParam),pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		return 0;

	case WM_LBUTTONUP:
		if (GetCapture() == hwnd)
		{
			pRuler->m_bReleasingCapture = true;
			ReleaseCapture();
			pRuler->m_bReleasingCapture = false;
		}
		pRuler->mouseRelease(s_GetEMS(wParam),EV_EMB_BUTTON1,pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		return 0;

	case WM_MBUTTONUP:
		if (GetCapture() == hwnd)
		{
			pRuler->m_bReleasingCapture = true;
			ReleaseCapture();
			pRuler->m_bReleasingCapture = false;
		}
		pRuler->mouseRelease(s_GetEMS(wParam),EV_EMB_BUTTON2,pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		return 0;
		
	case WM_RBUTTONUP:
		if (GetCapture() == hwnd)
		{
			pRuler->m_bReleasingCapture = true;
			ReleaseCapture();
			pRuler->m_bReleasingCapture = false;
		}
		pRuler->mouseRelease(s_GetEMS(wParam),EV_EMB_BUTTON3,pG->tlu(signedLoWord(lParam)),pG->tlu(signedHiWord(lParam)));
		return 0;

	case WM_LBUTTONDBLCLK:
	case WM_MBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
		return 0;

	case WM_PAINT:
		{
			UT_Win32Trace("left-paint");
			UT_Win32TraceHeap("left-paint");
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);
			UT_Win32TraceF("left-begin hdc=%p l=%ld t=%ld r=%ld b=%ld",
						   (void*)hdc, ps.rcPaint.left, ps.rcPaint.top,
						   ps.rcPaint.right, ps.rcPaint.bottom);
			if (!hdc || !pG)
			{
				UT_Win32Trace("left-skip");
				EndPaint(hwnd, &ps);
				return 0;
			}
			UT_Rect r(ps.rcPaint.left,ps.rcPaint.top,
					  ps.rcPaint.right-ps.rcPaint.left+1,
					  ps.rcPaint.bottom-ps.rcPaint.top+1);
			HDC previous = pG->swapDC(hdc);
			UT_Win32Trace("left-draw");
			pRuler->drawImmediate(&r);
			UT_Win32Trace("left-end");
			UT_Win32TraceHeap("left-end");
			pG->swapDC(previous);
			EndPaint(hwnd,&ps);
			UT_Win32TraceHeap("left-endpaint");
			return 0;
		}

	case WM_SYSCOLORCHANGE:
		{
			if (pG)
				pG->init3dColors();
			InvalidateRect(hwnd, nullptr, TRUE);
			return 0;
		}

	case WM_SETCURSOR:
		{
			if (pG)
			{
				pG->handleSetCursorMessage();
				return 1;
			}
			break;
		}
	default:
		break;
	}

	return UT_DefWindowProc(hwnd, iMsg, wParam, lParam);
}
