/* AbiSource Program Utilities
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


#ifndef UT_Win32OS_H
#define UT_Win32OS_H

#include <windows.h>
#include "ut_types.h"
#include <wchar.h>

OSVERSIONINFOW& UT_GetWinVersion(void);
bool UT_IsWinVista(void);
bool UT_IsWinNT(void);
bool UT_IsWin2K(void);
bool UT_IsWin95(void);

DLGTEMPLATE * WINAPI UT_LockDlgRes(HINSTANCE hinst, LPCWSTR lpszResName);

wchar_t * UT_GetDefaultPrinterName();

HDC  UT_GetDefaultPrinterDC();


ATOM UT_RegisterClassEx(UINT style, WNDPROC wndproc, HINSTANCE hInstance,
 						HICON hIcon, HCURSOR hCursor, HBRUSH hbrBackground, HICON hIconSm,
						const wchar_t * menu, const wchar_t * name);


// NB: the default value for bForceANSI is intentionally set to true, otherwise the
// tooltips do not work, see bug 8976
HWND UT_CreateWindowEx(DWORD dwExStyle, const wchar_t* lpClassName, const wchar_t* lpWindowName, DWORD dwStyle,
					   int x, int y, int nWidth, int nHeight,
					   HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam);


LRESULT UT_DefWindowProc(HWND hWnd, UINT Msg, WPARAM wParam,LPARAM lParam);
BOOL UT_SetWindowText(HWND hWnd, const wchar_t * lpString);

BOOL UT_GetMessage(LPMSG lpMsg,HWND hWnd,UINT wMsgFilterMin,UINT wMsgFilterMax);

LRESULT UT_DispatchMessage(const MSG *lpmsg);

void UT_Win32Trace(const char * step);
void UT_Win32TraceF(const char * fmt, ...);
void UT_Win32TraceHeap(const char * step);

struct UT_Win32ThemeColors {
	COLORREF chromeBg;
	COLORREF surfaceBg;
	COLORREF text;
	COLORREF textMuted;
	COLORREF textDisabled;
	COLORREF border;
	COLORREF controlBorder;
	COLORREF hoverFill;
	COLORREF pressedFill;
	COLORREF checkedFill;
	COLORREF checkedBorder;
	bool dark;
	bool highContrast;
};

// AppsUseLightTheme, read through advapi32 so the link line stays unchanged.
bool UT_Win32AppsUseDarkTheme(void);
// Fluent Light / Dark / High-Contrast palette for Win32 chrome.
ABI_EXPORT UT_Win32ThemeColors UT_Win32GetThemeColors();
// Opt the process into dark-mode popup menus and controls on Windows 10 1903+.
ABI_EXPORT void UT_Win32InitDarkMode();
// Flush cached uxtheme menu themes after a system theme change.
ABI_EXPORT void UT_Win32FlushMenuThemes();
// Drop the cached theme after WM_SETTINGCHANGE.
void UT_Win32NoteThemeChanged(void);
// Caption theme, rounded corners, and the window material. Menus stay system menus.
void UT_Win32ApplyCaptionTheme(HWND hwnd);
// DarkMode_Explorer in dark mode, default Visual Styles in light / high-contrast mode.
void UT_Win32ApplyWindowTheme(HWND hwnd);
// Disable visual styles on custom-painted chrome containers (e.g. ReBarWindow32)
// so DarkMode_Explorer does not paint pure-black band/background strips.
void UT_Win32ApplyFlatChromeTheme(HWND hwnd);
// NONCLIENTMETRICS for one window DPI. SystemParametersInfo itself is not
// per-monitor; the fonts are scaled when ForDpi is absent.
// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfofordpi
bool UT_Win32GetNonClientMetrics(NONCLIENTMETRICSW * metrics, int dpi);
// GetSystemMetrics follows the system DPI. The per-window call is loaded by
// name so the Windows 2000 target stays.
// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetricsfordpi
int UT_Win32GetSystemMetricsForDpi(int index, int dpi);
// GetDpiForWindow when the process can see it, otherwise the window DC.
int UT_Win32WindowDpi(HWND hwnd);
// Dialog text is UTF-16. The A entry points convert through the ANSI code
// page. destChars is the byte capacity, including the NUL.
// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getwindowtextw
void UT_Win32GetWindowTextUtf8(HWND hwnd, char * dest, int destChars);
// Workspace around the page. High contrast uses the system workspace.
// Otherwise the button face, which is the dialog background. A dark
// Windows theme has no public workspace color, so the frame reuses the
// same dark surface as its command bar.
COLORREF UT_Win32WorkspaceColor(void);
// Recreate the status font from the current NONCLIENTMETRICS and DPI.
void UT_Win32RefreshStatusFont(HWND bar);
#endif /* UT_Win32OS_H */
