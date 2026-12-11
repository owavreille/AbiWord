/* AbiWord Win32 Graphics, Font Metrics & Image Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cstring>
#include <string>

#include <windows.h>

#include "tf_test.h"
#include "xap_App.h"
#include "gr_Painter.h"
#include "gr_Win32Graphics.h"
#include "gr_Win32Image.h"
#include "ut_bytebuf.h"

#define TFSUITE "core.af.gr.win"

TFTEST_MAIN("GR_Win32Graphics screen DC font measurement")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	HDC memDC = CreateCompatibleDC(nullptr);
	TFPASS(memDC != nullptr);
	if (!memDC)
		return;

	GR_Win32AllocInfo ai(memDC, static_cast<HWND>(nullptr));
	GR_Graphics * pG = app->newGraphics(ai);
	TFPASS(pG != nullptr);
	if (pG)
	{
		GR_Font * pFont = pG->findFont("Arial", "normal", "", "normal", "", "12pt", "fr-FR");
		TFPASS(pFont != nullptr);
		if (pFont)
		{
			pG->setFont(pFont);
			TFPASS(pG->getFontAscent() > 0);
			TFPASS(pG->getFontHeight() >= pG->getFontAscent());
			TFPASS(pG->measureUnRemappedChar('A') > 0);
			TFPASS(pG->measureUnRemappedChar(0x00E9) > 0); // 'é'
		}
		delete pG;
	}

	DeleteDC(memDC);
}

TFTEST_MAIN("GR_Win32Font mixed sizes on metafile DC keep own metrics")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	HDC refDC = CreateDCW(L"DISPLAY", nullptr, nullptr, nullptr);
	TFPASS(refDC != nullptr);
	if (!refDC)
		return;

	RECT rc = { 0, 0, 21000, 29700 }; // A4 in 0.01 mm
	HDC emfDC = CreateEnhMetaFileW(refDC, nullptr, &rc, L"AbiWord\0UnitTest\0\0");
	TFPASS(emfDC != nullptr);
	if (emfDC)
	{
		DOCINFOW di;
		std::memset(&di, 0, sizeof(di));
		di.cbSize = sizeof(di);
		di.lpszDocName = L"AbiWord Test";

		GR_Win32AllocInfo ai(emfDC, &di, nullptr);
		GR_Graphics * pG = app->newGraphics(ai);
		TFPASS(pG != nullptr);
		if (pG)
		{
			GR_Font * bigBold = pG->findFont("Arial", "normal", "", "bold", "", "24pt", "fr-FR");
			GR_Font * smallItalic = pG->findFont("Arial", "italic", "", "normal", "", "9pt", "fr-FR");
			TFPASS(bigBold != nullptr);
			TFPASS(smallItalic != nullptr);
			if (bigBold && smallItalic)
			{
				// Select and measure the large bold font first, then query the
				// small italic font on the same metafile DC (regression guard
				// for _updateFontYMetrics measuring whichever face was selected).
				pG->setFont(bigBold);
				const UT_uint32 bigHeight = pG->getFontHeight(bigBold);
				const UT_uint32 smallHeight = pG->getFontHeight(smallItalic);
				const UT_uint32 bigAscent = pG->getFontAscent(bigBold);
				const UT_uint32 smallAscent = pG->getFontAscent(smallItalic);

				TFPASS(bigHeight > 0);
				TFPASS(smallHeight > 0);
				TFPASS(smallHeight < bigHeight);
				TFPASS(smallAscent < bigAscent);
			}
			delete pG;
		}

		HENHMETAFILE hmf = CloseEnhMetaFile(emfDC);
		if (hmf)
			DeleteEnhMetaFile(hmf);
	}

	DeleteDC(refDC);
}

TFTEST_MAIN("GR_Win32Image PNG RGBA decode and alpha detection")
{
	// Minimal valid 1x1 semi-transparent red RGBA PNG (70 bytes, verified CRCs).
	static const unsigned char kPng1x1Rgba[] = {
		0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
		0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
		0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4,
		0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41,
		0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0xD0,
		0x00, 0x00, 0x04, 0x81, 0x01, 0x80, 0x2C, 0x55,
		0xCE, 0xB0, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45,
		0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82
	};

	UT_ByteBufPtr pBB(new UT_ByteBuf());
	pBB->append(kPng1x1Rgba, sizeof(kPng1x1Rgba));

	GR_Win32Image img("test_1x1.png");
	const bool ok = img.convertFromBuffer(pBB, "image/png", 64, 64);
	TFPASS(ok);
	if (ok)
	{
		TFPASS(img.hasAlpha());
		TFPASS(img.getDisplayWidth() == 64);
		TFPASS(img.getDisplayHeight() == 64);

		// Exercise premultiplied HBITMAP cache + AlphaBlend drawImage path on a real DC.
		XAP_App * app = XAP_App::getApp();
		HDC screenDC = GetDC(nullptr);
		HDC memDC = CreateCompatibleDC(screenDC);
		HBITMAP bmp = screenDC ? CreateCompatibleBitmap(screenDC, 128, 128) : nullptr;
		if (app && memDC && bmp)
		{
			HGDIOBJ oldBmp = SelectObject(memDC, bmp);
			GR_Win32AllocInfo ai(memDC, static_cast<HWND>(nullptr));
			GR_Graphics * pG = app->newGraphics(ai);
			TFPASS(pG != nullptr);
			if (pG)
			{
				UT_Rect target(0, 0, pG->tlu(32), pG->tlu(32));
				img.scaleImageTo(pG, target);
				{
					GR_Painter painter(pG);
					painter.drawImage(&img, pG->tlu(8), pG->tlu(8));
				}
				delete pG;
			}
			SelectObject(memDC, oldBmp);
		}
		if (bmp)
			DeleteObject(bmp);
		if (memDC)
			DeleteDC(memDC);
		if (screenDC)
			ReleaseDC(nullptr, screenDC);
	}
}

TFTEST_MAIN("GR_Win32Graphics zoom, clip, draw primitives and metafile ref DC")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	HDC bestDC = GR_Win32Graphics::createbestmetafilehdc();
	TFPASS(bestDC != nullptr);
	if (bestDC)
	{
		TFPASS(GetDeviceCaps(bestDC, LOGPIXELSY) > 0);
		DeleteDC(bestDC);
	}

	HDC screenDC = GetDC(nullptr);
	HDC memDC = CreateCompatibleDC(screenDC);
	HBITMAP bmp = screenDC ? CreateCompatibleBitmap(screenDC, 256, 256) : nullptr;
	TFPASS(memDC != nullptr && bmp != nullptr);
	if (memDC && bmp)
	{
		HGDIOBJ oldBmp = SelectObject(memDC, bmp);
		GR_Win32AllocInfo ai(memDC, static_cast<HWND>(nullptr));
		GR_Graphics * pG = app->newGraphics(ai);
		TFPASS(pG != nullptr);
		if (pG)
		{
			TFPASS(pG->queryProperties(GR_Graphics::DGP_SCREEN));
			TFPASS(!pG->queryProperties(GR_Graphics::DGP_PAPER));

			GR_Font * font = pG->findFont("Arial", "normal", "", "normal", "", "12pt", "fr-FR");
			TFPASS(font != nullptr);
			if (font)
			{
				pG->setFont(font);
				const UT_UCS4Char sample[] = { 'A', 0x00E9, 0x1F600, 'Z' };
				const UT_uint32 zooms[] = { 50, 100, 150, 200, 100 };
				for (UT_uint32 z : zooms)
				{
					pG->setZoomPercentage(z);
					TFPASS(pG->getZoomPercentage() == z);
					UT_Rect clip(0, 0, pG->tlu(200), pG->tlu(200));
					pG->setClipRect(&clip);
					{
						GR_Painter painter(pG);
						painter.fillRect(UT_RGBColor(255, 255, 255), 0, 0, pG->tlu(100), pG->tlu(50));
						painter.drawLine(0, 0, pG->tlu(80), pG->tlu(40));
						painter.drawChars(sample, 0, 4, pG->tlu(4), pG->tlu(4), nullptr);
					}
					pG->setClipRect(nullptr);
				}
			}
			delete pG;
		}
		SelectObject(memDC, oldBmp);
	}
	if (bmp)
		DeleteObject(bmp);
	if (memDC)
		DeleteDC(memDC);
	if (screenDC)
		ReleaseDC(nullptr, screenDC);
}

TFTEST_MAIN("GR_Win32Graphics applyPageSetupToDevMode switches portrait and landscape")
{
	DEVMODEW dm;
	std::memset(&dm, 0, sizeof(dm));
	dm.dmSize = sizeof(dm);
	dm.dmFields = DM_ORIENTATION | DM_PAPERSIZE | DM_COPIES | DM_DUPLEX;
	dm.dmOrientation = DMORIENT_PORTRAIT;
	dm.dmPaperSize = DMPAPER_A4;
	dm.dmCopies = 3;
	dm.dmDuplex = DMDUP_VERTICAL;

	// A4 landscape: oriented width = 297.0 mm (2970), height = 210.0 mm (2100).
	TFPASS(GR_Win32Graphics::applyPageSetupToDevMode(&dm, false, 2970, 2100));
	TFPASS((dm.dmFields & DM_ORIENTATION) != 0);
	TFPASS(dm.dmOrientation == DMORIENT_LANDSCAPE);
	TFPASS((dm.dmFields & DM_PAPERSIZE) != 0);
	TFPASS(dm.dmPaperSize == DMPAPER_A4);
	// Unrelated fields must be preserved.
	TFPASS(dm.dmCopies == 3);
	TFPASS(dm.dmDuplex == DMDUP_VERTICAL);

	// Re-applying identical landscape setup is a no-op.
	TFPASS(!GR_Win32Graphics::applyPageSetupToDevMode(&dm, false, 2970, 2100));

	// Switching back to A4 portrait updates orientation and keeps paper size.
	TFPASS(GR_Win32Graphics::applyPageSetupToDevMode(&dm, true, 2100, 2970));
	TFPASS(dm.dmOrientation == DMORIENT_PORTRAIT);
	TFPASS(dm.dmPaperSize == DMPAPER_A4);

	// Custom landscape size (250 mm x 150 mm) uses portrait physical dimensions (1500 x 2500).
	TFPASS(GR_Win32Graphics::applyPageSetupToDevMode(&dm, false, 2500, 1500));
	TFPASS(dm.dmOrientation == DMORIENT_LANDSCAPE);
	TFPASS((dm.dmFields & DM_PAPERSIZE) == 0);
	TFPASS((dm.dmFields & (DM_PAPERWIDTH | DM_PAPERLENGTH)) == (DM_PAPERWIDTH | DM_PAPERLENGTH));
	TFPASS(dm.dmPaperWidth == 1500);
	TFPASS(dm.dmPaperLength == 2500);
}
