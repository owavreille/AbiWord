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

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "ut_types.h"
#include "ut_assert.h"
#include "ut_color.h"
#include "ut_Win32OS.h"
#include "ut_Xpm2Bmp.h"
#include "xap_Win32Toolbar_Icons.h"
#include "xap_Win32App.h"
#include "ap_Win32Resources.rc2"
#include "ap_Features.h"
#include "xap_Features.h" 

#define TRANSPARENT_R	0xF0
#define TRANSPARENT_G	0
#define TRANSPARENT_B	0

// Windows 11 rewrites a 32-bit BI_RGB bitmap as BI_BITFIELDS and stores
// three DWORD masks after the header. BITMAPINFO only has room for one
// RGBQUAD, so GetDIBits writes past it and the process heap dies just
// after the window is shown.
struct XAP_Win32BitmapInfo
{
	BITMAPINFOHEADER header;
	DWORD masks[3];
};

static DWORD xap_Win32DibBytes(const BITMAPINFOHEADER & header)
{
	LONG height = header.biHeight < 0 ? -header.biHeight : header.biHeight;
	if (header.biWidth <= 0 || height <= 0 || header.biBitCount == 0)
		return 0;
	if (header.biSizeImage > 0)
		return header.biSizeImage;
	DWORD stride = ((static_cast<DWORD>(header.biWidth) * header.biBitCount + 31) / 32) * 4;
	return stride * static_cast<DWORD>(height);
}

static bool xap_Win32QueryDib(HDC hdc, HBITMAP bitmap, XAP_Win32BitmapInfo & info)
{
	memset(&info, 0, sizeof(info));
	info.header.biSize = sizeof(info.header);
	if (!GetDIBits(hdc, bitmap, 0, 0, nullptr,
				   reinterpret_cast<BITMAPINFO *>(&info), DIB_RGB_COLORS))
		return false;
	info.header.biSizeImage = xap_Win32DibBytes(info.header);
	return info.header.biSizeImage > 0;
}

static bool xap_IsKeyPixel(const BYTE * pixel)
{
	return pixel[0] == TRANSPARENT_B && pixel[1] == TRANSPARENT_G && pixel[2] == TRANSPARENT_R;
}

static void xap_WriteKeyPixel(BYTE * pixel)
{
	pixel[0] = TRANSPARENT_B;
	pixel[1] = TRANSPARENT_G;
	pixel[2] = TRANSPARENT_R;
	pixel[3] = 0;
}

// LoadImage stretches every resource to the requested rectangle and ignores
// the aspect ratio, which is why a wide line sample became a square blot.
// This copies the native pixels into that rectangle, centred, and only
// scales uniformly. A downscale averages the opaque pixels so the colour
// key does not bleed into the glyph.
static bool xap_FitIcon32(BYTE *& pixels, XAP_Win32BitmapInfo & info, LONG dstW, LONG dstH)
{
	if (info.header.biBitCount != 32 || dstW <= 0 || dstH <= 0)
		return true;

	const bool topDown = info.header.biHeight < 0;
	const LONG srcW = info.header.biWidth;
	const LONG srcH = topDown ? -info.header.biHeight : info.header.biHeight;
	if (srcW <= 0 || srcH <= 0)
		return false;
	if (srcW == dstW && srcH == dstH && !topDown)
		return true;

	const DWORD srcStride = ((static_cast<DWORD>(srcW) * 32 + 31) / 32) * 4;
	const DWORD dstStride = static_cast<DWORD>(dstW) * 4;
	const DWORD dstSize = dstStride * static_cast<DWORD>(dstH);
	BYTE * dst = static_cast<BYTE *>(malloc(dstSize));
	if (!dst)
		return false;

	for (DWORD offset = 0; offset + 4 <= dstSize; offset += 4)
		xap_WriteKeyPixel(dst + offset);

	int drawW = dstW;
	int drawH = dstH;
	if (srcW * dstH >= srcH * dstW)
	{
		drawH = static_cast<int>((static_cast<long long>(srcH) * dstW + srcW / 2) / srcW);
		if (drawH < 1)
			drawH = 1;
		if (drawH > dstH)
			drawH = dstH;
	}
	else
	{
		drawW = static_cast<int>((static_cast<long long>(srcW) * dstH + srcH / 2) / srcH);
		if (drawW < 1)
			drawW = 1;
		if (drawW > dstW)
			drawW = dstW;
	}

	const int originX = (dstW - drawW) / 2;
	const int originY = (dstH - drawH) / 2;
	const bool shrink = drawW < srcW || drawH < srcH;
	const bool upscale = drawW > srcW || drawH > srcH;

	// Detect whether the source 32-bit DIB carries a real alpha channel.
	// Legacy key-color BMPs leave alpha == 0 on every pixel, whereas RGBA BMPs
	// have non-zero alpha on visible pixels and alpha == 0 on transparent ones.
	bool srcHasAlpha = false;
	const DWORD srcBytes = srcStride * static_cast<DWORD>(srcH);
	for (DWORD off = 0; off + 4 <= srcBytes; off += 4)
	{
		if (pixels[off + 3] != 0)
		{
			srcHasAlpha = true;
			break;
		}
	}

	for (int y = 0; y < drawH; ++y)
	{
		for (int x = 0; x < drawW; ++x)
		{
			BYTE * out = dst + static_cast<DWORD>(originY + y) * dstStride
				+ static_cast<DWORD>(originX + x) * 4;

			if (upscale)
			{
				double fx = (static_cast<double>(x) + 0.5) * static_cast<double>(srcW) / static_cast<double>(drawW) - 0.5;
				double fy = (static_cast<double>(y) + 0.5) * static_cast<double>(srcH) / static_cast<double>(drawH) - 0.5;
				if (fx < 0.0)
					fx = 0.0;
				if (fy < 0.0)
					fy = 0.0;
				if (fx > static_cast<double>(srcW - 1))
					fx = static_cast<double>(srcW - 1);
				if (fy > static_cast<double>(srcH - 1))
					fy = static_cast<double>(srcH - 1);

				const int ix0 = static_cast<int>(fx);
				const int iy0 = static_cast<int>(fy);
				const int ix1 = (ix0 + 1 < srcW) ? ix0 + 1 : ix0;
				const int iy1 = (iy0 + 1 < srcH) ? iy0 + 1 : iy0;
				const double wx = fx - static_cast<double>(ix0);
				const double wy = fy - static_cast<double>(iy0);

				const int xs[2] = { ix0, ix1 };
				const int ys[2] = { iy0, iy1 };
				const double ws[4] = {
					(1.0 - wx) * (1.0 - wy),
					wx * (1.0 - wy),
					(1.0 - wx) * wy,
					wx * wy
				};

				double sumB = 0.0;
				double sumG = 0.0;
				double sumR = 0.0;
				double sumA = 0.0;
				for (int j = 0; j < 2; ++j)
				{
					const int sourceY = topDown ? srcH - 1 - ys[j] : ys[j];
					for (int i = 0; i < 2; ++i)
					{
						const double w = ws[j * 2 + i];
						if (w <= 0.0)
							continue;
						const BYTE * in = pixels + static_cast<DWORD>(sourceY) * srcStride + static_cast<DWORD>(xs[i]) * 4;
						if (xap_IsKeyPixel(in))
							continue;
						const double a = srcHasAlpha ? static_cast<double>(in[3]) : 255.0;
						if (a <= 0.0)
							continue;
						const double wa = w * (a / 255.0);
						sumB += static_cast<double>(in[0]) * wa;
						sumG += static_cast<double>(in[1]) * wa;
						sumR += static_cast<double>(in[2]) * wa;
						sumA += w * a;
					}
				}

				int outA = static_cast<int>(sumA + 0.5);
				if (outA <= 0 || sumA <= 0.0)
					continue;
				if (outA > 255)
					outA = 255;

				const double invA = 255.0 / sumA;
				int outB = static_cast<int>(sumB * invA + 0.5);
				int outG = static_cast<int>(sumG * invA + 0.5);
				int outR = static_cast<int>(sumR * invA + 0.5);
				if (outB < 0) outB = 0; else if (outB > 255) outB = 255;
				if (outG < 0) outG = 0; else if (outG > 255) outG = 255;
				if (outR < 0) outR = 0; else if (outR > 255) outR = 255;

				out[0] = static_cast<BYTE>(outB);
				out[1] = static_cast<BYTE>(outG);
				out[2] = static_cast<BYTE>(outR);
				out[3] = static_cast<BYTE>(outA);
				if (xap_IsKeyPixel(out))
					out[2] = 0xEF;
				continue;
			}

			if (!shrink)
			{
				int sx = x * srcW / drawW;
				int sy = y * srcH / drawH;
				if (sx >= srcW)
					sx = srcW - 1;
				if (sy >= srcH)
					sy = srcH - 1;
				if (topDown)
					sy = srcH - 1 - sy;
				const BYTE * in = pixels + static_cast<DWORD>(sy) * srcStride + static_cast<DWORD>(sx) * 4;
				out[0] = in[0];
				out[1] = in[1];
				out[2] = in[2];
				out[3] = in[3];
				continue;
			}

			// Exact fractional area-average supersampling respecting real 8-bit alpha.
			const double fx0 = static_cast<double>(x) * static_cast<double>(srcW) / static_cast<double>(drawW);
			const double fx1 = static_cast<double>(x + 1) * static_cast<double>(srcW) / static_cast<double>(drawW);
			const double fy0 = static_cast<double>(y) * static_cast<double>(srcH) / static_cast<double>(drawH);
			const double fy1 = static_cast<double>(y + 1) * static_cast<double>(srcH) / static_cast<double>(drawH);

			int ix0 = static_cast<int>(fx0);
			int ix1 = static_cast<int>(fx1);
			if (static_cast<double>(ix1) < fx1)
				++ix1;
			if (ix1 <= ix0)
				ix1 = ix0 + 1;
			if (ix1 > srcW)
				ix1 = srcW;

			int iy0 = static_cast<int>(fy0);
			int iy1 = static_cast<int>(fy1);
			if (static_cast<double>(iy1) < fy1)
				++iy1;
			if (iy1 <= iy0)
				iy1 = iy0 + 1;
			if (iy1 > srcH)
				iy1 = srcH;

			double sumB = 0.0;
			double sumG = 0.0;
			double sumR = 0.0;
			double sumA = 0.0;
			double totalArea = 0.0;
			for (int sy = iy0; sy < iy1; ++sy)
			{
				const double wy = (static_cast<double>(sy + 1) < fy1 ? static_cast<double>(sy + 1) : fy1)
					- (static_cast<double>(sy) > fy0 ? static_cast<double>(sy) : fy0);
				if (wy <= 0.0)
					continue;
				const int sourceY = topDown ? srcH - 1 - sy : sy;
				for (int sx = ix0; sx < ix1; ++sx)
				{
					const double wx = (static_cast<double>(sx + 1) < fx1 ? static_cast<double>(sx + 1) : fx1)
						- (static_cast<double>(sx) > fx0 ? static_cast<double>(sx) : fx0);
					if (wx <= 0.0)
						continue;
					const double w = wx * wy;
					totalArea += w;
					const BYTE * in = pixels + static_cast<DWORD>(sourceY) * srcStride + static_cast<DWORD>(sx) * 4;
					if (xap_IsKeyPixel(in))
						continue;
					const double a = srcHasAlpha ? static_cast<double>(in[3]) : 255.0;
					if (a <= 0.0)
						continue;
					const double wa = w * (a / 255.0);
					sumB += static_cast<double>(in[0]) * wa;
					sumG += static_cast<double>(in[1]) * wa;
					sumR += static_cast<double>(in[2]) * wa;
					sumA += w * a;
				}
			}
			if (totalArea <= 0.0 || sumA <= 0.0)
				continue;
			int outA = static_cast<int>(sumA / totalArea + 0.5);
			if (outA <= 0)
				continue;
			if (outA > 255)
				outA = 255;
			const double invA = 255.0 / sumA;
			int outB = static_cast<int>(sumB * invA + 0.5);
			int outG = static_cast<int>(sumG * invA + 0.5);
			int outR = static_cast<int>(sumR * invA + 0.5);
			if (outB < 0) outB = 0; else if (outB > 255) outB = 255;
			if (outG < 0) outG = 0; else if (outG > 255) outG = 255;
			if (outR < 0) outR = 0; else if (outR > 255) outR = 255;
			out[0] = static_cast<BYTE>(outB);
			out[1] = static_cast<BYTE>(outG);
			out[2] = static_cast<BYTE>(outR);
			out[3] = static_cast<BYTE>(outA);
			if (xap_IsKeyPixel(out))
				out[2] = 0xEF;
		}
	}

	free(pixels);
	pixels = dst;
	info.header.biWidth = dstW;
	info.header.biHeight = dstH;
	info.header.biSizeImage = dstSize;
	info.header.biCompression = BI_RGB;
	info.header.biBitCount = 32;
	info.header.biClrUsed = 0;
	info.header.biClrImportant = 0;
	return true;
}

struct _map_name_id
{
	const char*		name;
	DWORD		 	id;
};

// Maps icon name into win32 resource id
static struct _map_name_id s_nametoIdTable[] =
{
	// Keep this list alphabetically sorted
	{"1COLUMN", AP_RID_TI_1COLUMN},
	{"2COLUMN", AP_RID_TI_2COLUMN},
	{"3COLUMN", AP_RID_TI_3COLUMN},
	{"ADD_COLUMN", AP_RID_TI_ADD_COLUMN},
	{"ADD_ROW", AP_RID_TI_ADD_ROW},
	{"ALIGN_CENTER", AP_RID_TI_ALIGN_CENTER},
	{"ALIGN_JUSTIFY", AP_RID_TI_ALIGN_JUSTIFY},
	{"ALIGN_LEFT", AP_RID_TI_ALIGN_LEFT},
	{"ALIGN_RIGHT", AP_RID_TI_ALIGN_RIGHT},
	{"BORDER_STYLE_DASHED", AP_RID_TI_BORDER_STYLE_DASHED},
	{"BORDER_STYLE_DOTTED", AP_RID_TI_BORDER_STYLE_DOTTED},
	{"BORDER_STYLE_NONE", AP_RID_TI_BORDER_STYLE_NONE},
	{"BORDER_STYLE_SOLID", AP_RID_TI_BORDER_STYLE_SOLID},
	{"COLOR_BACK", AP_RID_TI_COLOR_BACK},
	{"COLOR_FORE", AP_RID_TI_COLOR_FORE},
	{"DELETE_COLUMN", AP_RID_TI_DELETE_COLUMN},
	{"DELETE_ROW", AP_RID_TI_DELETE_ROW},
	{"DOUBLE_SPACE", AP_RID_TI_DOUBLE_SPACE},
	{"EDIT_COPY", AP_RID_TI_EDIT_COPY},
	{"EDIT_CUT", AP_RID_TI_EDIT_CUT},
	{"EDIT_FOOTER", AP_RID_TI_EDIT_FOOTER},
	{"EDIT_HEADER", AP_RID_TI_EDIT_HEADER},
	{"EDIT_PASTE", AP_RID_TI_EDIT_PASTE},
	{"EDIT_REDO", AP_RID_TI_EDIT_REDO},
	{"EDIT_REMOVEFOOTER", AP_RID_TI_EDIT_REMOVEFOOTER},
	{"EDIT_REMOVEHEADER", AP_RID_TI_EDIT_REMOVEHEADER},
	{"EDIT_UNDO", AP_RID_TI_EDIT_UNDO},
	{"FILE_NEW", AP_RID_TI_FILE_NEW},
	{"FILE_OPEN", AP_RID_TI_FILE_OPEN},
	{"FILE_PRINT", AP_RID_TI_FILE_PRINT},
	{"FILE_PRINT_PREVIEW", AP_RID_TI_FILE_PRINT_PREVIEW},
	{"FILE_SAVE", AP_RID_TI_FILE_SAVE},
	{"FILE_SAVEAS", AP_RID_TI_FILE_SAVEAS},
	{"FMT_BOLD", AP_RID_TI_FMT_BOLD},
	{"FMT_BOOKMARK", AP_RID_TI_FMT_BOOKMARK},
	{"FMT_BOTTOMLINE", AP_RID_TI_FMT_BOTTOMLINE},
	{"FMT_DIR_OVERRIDE_LTR", AP_RID_TI_FMT_DIR_OVERRIDE_LTR},
	{"FMT_DIR_OVERRIDE_RTL", AP_RID_TI_FMT_DIR_OVERRIDE_RTL},
	{"FMT_DOM_DIRECTION", AP_RID_TI_FMT_DOM_DIRECTION},
	{"FMT_FONT", AP_RID_TI_FMT_FONT},
	{"FMT_HYPERLINK", AP_RID_TI_FMT_HYPERLINK},
	{"FMT_ITALIC", AP_RID_TI_FMT_ITALIC},
	{"FMT_OVERLINE", AP_RID_TI_FMT_OVERLINE},
	{"FMT_SIZE", AP_RID_TI_FMT_SIZE},
	{"FMT_SIZE_DECREASE", AP_RID_TI_FMT_SIZE_DECREASE},
	{"FMT_SIZE_INCREASE", AP_RID_TI_FMT_SIZE_INCREASE},
	{"FMT_STRIKE", AP_RID_TI_FMT_STRIKE},
	{"FMT_STYLE", AP_RID_TI_FMT_STYLE},
	{"FMT_SUBSCRIPT", AP_RID_TI_FMT_SUBSCRIPT},
	{"FMT_SUPERSCRIPT", AP_RID_TI_FMT_SUPERSCRIPT},
	{"FMT_TOPLINE", AP_RID_TI_FMT_TOPLINE},
	{"FMT_UNDERLINE", AP_RID_TI_FMT_UNDERLINE},
	{"FMTPAINTER", AP_RID_TI_FMTPAINTER},
	{"FT_LINEBOTTOM", AP_RID_TI_FT_LINEBOTTOM},
	{"FT_LINELEFT", AP_RID_TI_FT_LINELEFT},
	{"FT_LINERIGHT", AP_RID_TI_FT_LINERIGHT},
	{"FT_LINETOP", AP_RID_TI_FT_LINETOP},
	{"HELP", AP_RID_TI_HELP},
	{"IMG", AP_RID_TI_IMG},
	{"INDENT", AP_RID_TI_INDENT},
	{"INSERT_SYMBOL", AP_RID_TI_INSERT_SYMBOL},
	{"INSERT_TABLE", AP_RID_TI_INSERT_TABLE},
	{"LISTS_BULLETS", AP_RID_TI_LISTS_BULLETS},
	{"LISTS_NUMBERS", AP_RID_TI_LISTS_NUMBERS},
	{"LLM", AP_RID_TI_HELP},
	{"LO_Accept", AP_RID_TI_LO_Accept},
	{"LO_Annotation", AP_RID_TI_LO_Annotation},
	{"LO_Author", AP_RID_TI_LO_Author},
	{"LO_Autofit", AP_RID_TI_LO_Autofit},
	{"LO_Background", AP_RID_TI_LO_Background},
	{"LO_Border", AP_RID_TI_LO_Border},
	{"LO_Break", AP_RID_TI_LO_Break},
	{"LO_Bullets", AP_RID_TI_LO_Bullets},
	{"LO_Case", AP_RID_TI_LO_Case},
	{"LO_Columns", AP_RID_TI_LO_Columns},
	{"LO_Compare", AP_RID_TI_LO_Compare},
	{"LO_Contact", AP_RID_TI_LO_Contact},
	{"LO_Date", AP_RID_TI_LO_Date},
	{"LO_Direction", AP_RID_TI_LO_Direction},
	{"LO_Endnote", AP_RID_TI_LO_Endnote},
	{"LO_Field", AP_RID_TI_LO_Field},
	{"LO_File", AP_RID_TI_LO_File},
	{"LO_Footer", AP_RID_TI_LO_Footer},
	{"LO_Footnote", AP_RID_TI_LO_Footnote},
	{"LO_Footnotes", AP_RID_TI_LO_Footnotes},
	{"LO_Frame", AP_RID_TI_LO_Frame},
	{"LO_Fullscreen", AP_RID_TI_LO_Fullscreen},
	{"LO_Header", AP_RID_TI_LO_Header},
	{"LO_Highlight", AP_RID_TI_LO_Highlight},
	{"LO_History", AP_RID_TI_LO_History},
	{"LO_Image", AP_RID_TI_LO_Image},
	{"LO_Lock", AP_RID_TI_LO_Lock},
	{"LO_Mail", AP_RID_TI_LO_Mail},
	{"LO_Next", AP_RID_TI_LO_Next},
	{"LO_Normal", AP_RID_TI_LO_Normal},
	{"LO_Page", AP_RID_TI_LO_Page},
	{"LO_Pageno", AP_RID_TI_LO_Pageno},
	{"LO_Paragraph", AP_RID_TI_LO_Paragraph},
	{"LO_Plugin", AP_RID_TI_LO_Plugin},
	{"LO_Prev", AP_RID_TI_LO_Prev},
	{"LO_Printlayout", AP_RID_TI_LO_Printlayout},
	{"LO_Recent", AP_RID_TI_LO_Recent},
	{"LO_Reject", AP_RID_TI_LO_Reject},
	{"LO_Removefooter", AP_RID_TI_LO_Removefooter},
	{"LO_Removeheader", AP_RID_TI_LO_Removeheader},
	{"LO_Revisions", AP_RID_TI_LO_Revisions},
	{"LO_Ruler", AP_RID_TI_LO_Ruler},
	{"LO_Selectall", AP_RID_TI_LO_Selectall},
	{"LO_Selectcell", AP_RID_TI_LO_Selectcell},
	{"LO_Selectcolumn", AP_RID_TI_LO_Selectcolumn},
	{"LO_Selectrow", AP_RID_TI_LO_Selectrow},
	{"LO_Selecttable", AP_RID_TI_LO_Selecttable},
	{"LO_Share", AP_RID_TI_LO_Share},
	{"LO_Shownotes", AP_RID_TI_LO_Shownotes},
	{"LO_Showpara", AP_RID_TI_LO_Showpara},
	{"LO_Sort", AP_RID_TI_LO_Sort},
	{"LO_Status", AP_RID_TI_LO_Status},
	{"LO_Style", AP_RID_TI_LO_Style},
	{"LO_Sum", AP_RID_TI_LO_Sum},
	{"LO_Tabletotext", AP_RID_TI_LO_Tabletotext},
	{"LO_Tabs", AP_RID_TI_LO_Tabs},
	{"LO_Template", AP_RID_TI_LO_Template},
	{"LO_Textbox", AP_RID_TI_LO_Textbox},
	{"LO_Texttotable", AP_RID_TI_LO_Texttotable},
	{"LO_Toc", AP_RID_TI_LO_Toc},
	{"LO_Toolbar", AP_RID_TI_LO_Toolbar},
	{"LO_User", AP_RID_TI_LO_User},
	{"LO_Web", AP_RID_TI_LO_Web},
	{"LO_Window", AP_RID_TI_LO_Window},
	{"LO_Wordcount", AP_RID_TI_LO_Wordcount},
	{"LO_Xml", AP_RID_TI_LO_Xml},
	{"LO_Zoom", AP_RID_TI_LO_Zoom},
	{"LO_Zoom100", AP_RID_TI_LO_Zoom100},
	{"LO_Zoompage", AP_RID_TI_LO_Zoompage},
	{"LO_Zoomwidth", AP_RID_TI_LO_Zoomwidth},
	{"Menu_AbiWord_About", AP_RID_TI_Menu_AbiWord_About},
	{"Menu_AbiWord_Add_Column", AP_RID_TI_Menu_AbiWord_Add_Column},
	{"Menu_AbiWord_Add_Row", AP_RID_TI_Menu_AbiWord_Add_Row},
	{"Menu_AbiWord_Align_Center", AP_RID_TI_Menu_AbiWord_Align_Center},
	{"Menu_AbiWord_Align_Justify", AP_RID_TI_Menu_AbiWord_Align_Justify},
	{"Menu_AbiWord_Align_Left", AP_RID_TI_Menu_AbiWord_Align_Left},
	{"Menu_AbiWord_Align_Right", AP_RID_TI_Menu_AbiWord_Align_Right},
	{"Menu_AbiWord_Bold", AP_RID_TI_Menu_AbiWord_Bold},
	{"Menu_AbiWord_Book", AP_RID_TI_Menu_AbiWord_Book},
	{"Menu_AbiWord_Bookmark", AP_RID_TI_Menu_AbiWord_Bookmark},
	{"Menu_AbiWord_Bottomline", AP_RID_TI_Menu_AbiWord_Bottomline},
	{"Menu_AbiWord_Clear", AP_RID_TI_Menu_AbiWord_Clear},
	{"Menu_AbiWord_Close", AP_RID_TI_Menu_AbiWord_Close},
	{"Menu_AbiWord_Copy", AP_RID_TI_Menu_AbiWord_Copy},
	{"Menu_AbiWord_Credits", AP_RID_TI_Menu_AbiWord_Credits},
	{"Menu_AbiWord_Cut", AP_RID_TI_Menu_AbiWord_Cut},
	{"Menu_AbiWord_Delete_Column", AP_RID_TI_Menu_AbiWord_Delete_Column},
	{"Menu_AbiWord_Delete_Row", AP_RID_TI_Menu_AbiWord_Delete_Row},
	{"Menu_AbiWord_Delete_Table", AP_RID_TI_Menu_AbiWord_Delete_Table},
	{"Menu_AbiWord_Execute", AP_RID_TI_Menu_AbiWord_Execute},
	{"Menu_AbiWord_Exit", AP_RID_TI_Menu_AbiWord_Exit},
	{"Menu_AbiWord_Export", AP_RID_TI_Menu_AbiWord_Export},
	{"Menu_AbiWord_Font", AP_RID_TI_Menu_AbiWord_Font},
	{"Menu_AbiWord_Goto", AP_RID_TI_Menu_AbiWord_Goto},
	{"Menu_AbiWord_Help", AP_RID_TI_Menu_AbiWord_Help},
	{"Menu_AbiWord_Hyperlink", AP_RID_TI_Menu_AbiWord_Hyperlink},
	{"Menu_AbiWord_Img", AP_RID_TI_Menu_AbiWord_Img},
	{"Menu_AbiWord_Import", AP_RID_TI_Menu_AbiWord_Import},
	{"Menu_AbiWord_Insert_Symbol", AP_RID_TI_Menu_AbiWord_Insert_Symbol},
	{"Menu_AbiWord_Insert_Table", AP_RID_TI_Menu_AbiWord_Insert_Table},
	{"Menu_AbiWord_Italic", AP_RID_TI_Menu_AbiWord_Italic},
	{"Menu_AbiWord_Merge_Cells", AP_RID_TI_Menu_AbiWord_Merge_Cells},
	{"Menu_AbiWord_New", AP_RID_TI_Menu_AbiWord_New},
	{"Menu_AbiWord_Open", AP_RID_TI_Menu_AbiWord_Open},
	{"Menu_AbiWord_Overline", AP_RID_TI_Menu_AbiWord_Overline},
	{"Menu_AbiWord_Paste", AP_RID_TI_Menu_AbiWord_Paste},
	{"Menu_AbiWord_Preferences", AP_RID_TI_Menu_AbiWord_Preferences},
	{"Menu_AbiWord_Print", AP_RID_TI_Menu_AbiWord_Print},
	{"Menu_AbiWord_Print_Preview", AP_RID_TI_Menu_AbiWord_Print_Preview},
	{"Menu_AbiWord_Print_Setup", AP_RID_TI_Menu_AbiWord_Print_Setup},
	{"Menu_AbiWord_Properties", AP_RID_TI_Menu_AbiWord_Properties},
	{"Menu_AbiWord_Redo", AP_RID_TI_Menu_AbiWord_Redo},
	{"Menu_AbiWord_Replace", AP_RID_TI_Menu_AbiWord_Replace},
	{"Menu_AbiWord_Revert", AP_RID_TI_Menu_AbiWord_Revert},
	{"Menu_AbiWord_Save", AP_RID_TI_Menu_AbiWord_Save},
	{"Menu_AbiWord_SaveAs", AP_RID_TI_Menu_AbiWord_SaveAs},
	{"Menu_AbiWord_Search", AP_RID_TI_Menu_AbiWord_Search},
	{"Menu_AbiWord_Spellcheck", AP_RID_TI_Menu_AbiWord_Spellcheck},
	{"Menu_AbiWord_Split_Cells", AP_RID_TI_Menu_AbiWord_Split_Cells},
	{"Menu_AbiWord_Strike", AP_RID_TI_Menu_AbiWord_Strike},
	{"Menu_AbiWord_Subscript", AP_RID_TI_Menu_AbiWord_Subscript},
	{"Menu_AbiWord_Superscript", AP_RID_TI_Menu_AbiWord_Superscript},
	{"Menu_AbiWord_Topline", AP_RID_TI_Menu_AbiWord_Topline},
	{"Menu_AbiWord_Underline", AP_RID_TI_Menu_AbiWord_Underline},
	{"Menu_AbiWord_Undo", AP_RID_TI_Menu_AbiWord_Undo},
	{"MERGE_CELLS", AP_RID_TI_MERGE_CELLS},
	{"MERGEABOVE", AP_RID_TI_MERGEABOVE},
	{"MERGEBELOW", AP_RID_TI_MERGEBELOW},
	{"MERGELEFT", AP_RID_TI_MERGELEFT},
	{"MERGERIGHT", AP_RID_TI_MERGERIGHT},
	{"MIDDLE_SPACE", AP_RID_TI_MIDDLE_SPACE},
	{"OPTIONSDLG", AP_RID_TI_OPTIONSDLG},
	{"PARA_0BEFORE", AP_RID_TI_PARA_0BEFORE},
	{"PARA_12BEFORE", AP_RID_TI_PARA_12BEFORE},
	{"REVISIONS_FIND_NEXT", AP_RID_TI_REVISIONS_FIND_NEXT},
	{"REVISIONS_FIND_PREV", AP_RID_TI_REVISIONS_FIND_PREV},
	{"REVISIONS_NEW", AP_RID_TI_REVISIONS_NEW},
	{"REVISIONS_SELECT", AP_RID_TI_REVISIONS_SELECT},
	{"REVISIONS_SHOW_FINAL", AP_RID_TI_REVISIONS_SHOW_FINAL},
	{"SCRIPT_PLAY", AP_RID_TI_SCRIPT_PLAY},
	{"SEMITEM_EDIT", AP_RID_TI_SEMITEM_EDIT},
	{"SEMITEM_NEXT", AP_RID_TI_SEMITEM_NEXT},
	{"SEMITEM_PREV", AP_RID_TI_SEMITEM_PREV},
	{"SEMITEM_STYLESHEET_APPLY", AP_RID_TI_SEMITEM_STYLESHEET_APPLY},
	{"SEMITEM_THIS", AP_RID_TI_SEMITEM_THIS},
	{"SINGLE_SPACE", AP_RID_TI_SINGLE_SPACE},
	{"SPELLCHECK", AP_RID_TI_SPELLCHECK},
	{"SPLIT_CELLS", AP_RID_TI_SPLIT_CELLS},
	{"SPLITABOVE", AP_RID_TI_SPLITABOVE},
	{"SPLITBELOW", AP_RID_TI_SPLITBELOW},
	{"SPLITHORIMID", AP_RID_TI_SPLITHORIMID},
	{"SPLITLEFT", AP_RID_TI_SPLITLEFT},
	{"SPLITRIGHT", AP_RID_TI_SPLITRIGHT},
	{"SPLITVERTMID", AP_RID_TI_SPLITVERTMID},
	{"TB_ADD_COLUMN", AP_RID_TI_TB_ADD_COLUMN},
	{"TB_ADD_ROW", AP_RID_TI_TB_ADD_ROW},
	{"TB_DELETE_COLUMN", AP_RID_TI_TB_DELETE_COLUMN},
	{"TB_DELETE_ROW", AP_RID_TI_TB_DELETE_ROW},
	{"TB_MERGE_CELLS", AP_RID_TI_TB_MERGE_CELLS},
	{"TB_SPLIT_CELLS", AP_RID_TI_TB_SPLIT_CELLS},
	{"TRANSPARENTLANG", AP_RID_TI_TRANSPARENTLANG},
	{"UNINDENT", AP_RID_TI_UNINDENT},
	{"VIEW_SHOWPARA", AP_RID_TI_VIEW_SHOWPARA}
};


#ifdef DEBUG
XAP_Win32Toolbar_Icons iconswin32debug;
#endif

XAP_Win32Toolbar_Icons::XAP_Win32Toolbar_Icons(void)
{
	#if defined(DEBUG)
	// Check that the lists are in alphabetically order
	UT_uint32 range = G_N_ELEMENTS(s_nametoIdTable), i;
	UT_sint32 cmp;	

	for (i = 1; i < range; i++)
	{
		cmp = g_ascii_strcasecmp(s_nametoIdTable[i].name, s_nametoIdTable[i-1].name);
		UT_ASSERT(cmp > 0);
	}	
#endif
}

XAP_Win32Toolbar_Icons::~XAP_Win32Toolbar_Icons(void)
{
	// TODO do we need to keep some kind of list
	// TODO of the things we have created and
	// TODO handed out, so that we can delete them ??
}

#if defined(EXPORT_XPM_TO_BMP)
#include <stdio.h>

bool XAP_Win32Toolbar_Icons::saveBitmap (const char *szFilename)
{
	HBITMAP hBitmap;
	UT_RGBColor color (TRANSPARENT_R, TRANSPARENT_G, TRANSPARENT_B);
	char szName [1024];

	if (!XAP_Win32Toolbar_Icons::getBitmapForIconFromXPM (GetDesktopWindow(),
		255, 255, &color, szFilename, &hBitmap))
		return false;

	snprintf(szName, sizeof(szName), "%s.bmp", szFilename);
	strlwr (szName);

	HDC        hdc=nullptr;
	FILE*      fp=nullptr;
	LPVOID     pBuf=nullptr;
	BITMAPINFO bmpInfo;
	BITMAPFILEHEADER  bmpFileHeader;
	bool rslt = true;

	hdc=GetDC(nullptr);
	ZeroMemory(&bmpInfo,sizeof(BITMAPINFO));
	bmpInfo.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
	GetDIBits(hdc,hBitmap,0,0,nullptr,&bmpInfo,DIB_RGB_COLORS);

	if(bmpInfo.bmiHeader.biSizeImage<=0)
		bmpInfo.bmiHeader.biSizeImage=bmpInfo.bmiHeader.biWidth*abs(bmpInfo.bmiHeader.biHeight)*(bmpInfo.bmiHeader.biBitCount+7)/8;

	if((pBuf = malloc(bmpInfo.bmiHeader.biSizeImage))==nullptr) {
		return false;
	}

	bmpInfo.bmiHeader.biCompression=BI_RGB;
	int scan_lines = GetDIBits(hdc,hBitmap,0,bmpInfo.bmiHeader.biHeight,pBuf, &bmpInfo, DIB_RGB_COLORS);
	if ((fp = fopen(szName,"wb"))==nullptr) {
		return false;
	}

	bmpFileHeader.bfReserved1 = 0;
	bmpFileHeader.bfReserved2 = 0;
	bmpFileHeader.bfSize=sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER)+bmpInfo.bmiHeader.biSizeImage;
	bmpFileHeader.bfType='MB';
	bmpFileHeader.bfOffBits=sizeof(BITMAPFILEHEADER)+sizeof(BITMAPINFOHEADER);

	fwrite(&bmpFileHeader,sizeof(BITMAPFILEHEADER),1,fp);
	fwrite(&bmpInfo.bmiHeader,sizeof(BITMAPINFOHEADER),1,fp);
	fwrite(pBuf,bmpInfo.bmiHeader.biSizeImage,1,fp);

	if (hdc)
		ReleaseDC(nullptr,hdc);

	if (pBuf)
		free(pBuf);

	if (fp)
		fclose(fp);

	DeleteObject (hBitmap);

	return true;

}

#endif


bool XAP_Win32Toolbar_Icons::getBitmapForIcon(HWND /*hwnd*/,
												UT_uint32 maxWidth,
												UT_uint32 maxHeight,
												const UT_RGBColor * pColor,
												const char * szIconName,
												HBITMAP * pBitmap)
{
	if (!pBitmap)
		return false;
	*pBitmap = nullptr;
	if (!szIconName || !*szIconName)
		return false;

	XAP_Win32App * pWin32App = static_cast<XAP_Win32App *>(XAP_App::getApp());
	HINSTANCE hInst = pWin32App->getInstance();		
	UT_uint32 range = G_N_ELEMENTS(s_nametoIdTable);
	UT_sint32 middle, right = range - 1, left = 0, cmp;
	HBITMAP dibBitmap = nullptr;

	// load in our image as a DIB

	while (left <= right)
	{
		middle = (left + right) >> 1;
		cmp = g_ascii_strcasecmp(szIconName, s_nametoIdTable[middle].name);

		if (cmp == 0) {
			dibBitmap = (HBITMAP) LoadImage (hInst, MAKEINTRESOURCE (s_nametoIdTable[middle].id),
				IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
			break;
		}

		if (cmp > 0)
			left = middle + 1;
		else
			right = middle - 1;
	}

	// Search the toolbariconmap for ID to iconname
	if (dibBitmap == nullptr)
	{
		//	Format: ICONNAME_LANGCODE where LANGCODE code can be _XX (_yi) or _XXXA (_caES)
		char szBaseID[300];
		szBaseID[0] = 0;
		if (szIconName)
		{
			const size_t nameLen = strlen(szIconName);
			const size_t copyLen = nameLen >= sizeof(szBaseID) ? sizeof(szBaseID) - 1 : nameLen;
			memcpy(szBaseID, szIconName, copyLen);
			szBaseID[copyLen] = 0;
		}
		char *pLast = strrchr(szBaseID, '_');

		if (pLast)
			*pLast = '\0';

		right = range - 1;
		left = 0;

		while (left <= right)
		{
			middle = (left + right) >> 1;
			cmp = g_ascii_strcasecmp(szBaseID, s_nametoIdTable[middle].name);

			if (cmp == 0) {
				dibBitmap = (HBITMAP) LoadImage (hInst, MAKEINTRESOURCE (s_nametoIdTable[middle].id), 
					IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
				break;
			}

			if (cmp > 0)
				left = middle + 1;
			else
				right = middle - 1;
		}
	}

	if (dibBitmap == nullptr)
		return false;

	/* Applies transparency to the DIB */

	BYTE R = (BYTE) pColor->m_red;
	BYTE G = (BYTE) pColor->m_grn;
	BYTE B = (BYTE) pColor->m_blu;

	HDC hdc = GetDC(nullptr);
	XAP_Win32BitmapInfo bmpInfo;
	if (!hdc || !xap_Win32QueryDib(hdc, dibBitmap, bmpInfo))
	{
		if (hdc)
			ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}

	if (bmpInfo.header.biBitCount != 32)
	{
		const LONG srcH = bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight;
		if (bmpInfo.header.biWidth <= 0 || srcH <= 0)
		{
			ReleaseDC(nullptr, hdc);
			DeleteObject(dibBitmap);
			return false;
		}
		bmpInfo.header.biPlanes = 1;
		bmpInfo.header.biBitCount = 32;
		bmpInfo.header.biCompression = BI_RGB;
		bmpInfo.header.biClrUsed = 0;
		bmpInfo.header.biClrImportant = 0;
		bmpInfo.header.biSizeImage = static_cast<DWORD>(bmpInfo.header.biWidth) * static_cast<DWORD>(srcH) * 4;
		bmpInfo.masks[0] = 0;
		bmpInfo.masks[1] = 0;
		bmpInfo.masks[2] = 0;
	}

	LPVOID pBuf = malloc(bmpInfo.header.biSizeImage);
	if (pBuf == nullptr)
	{
		ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}

	UINT lines = static_cast<UINT>(bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight);
	if (GetDIBits(hdc, dibBitmap, 0, lines, pBuf, reinterpret_cast<BITMAPINFO *>(&bmpInfo), DIB_RGB_COLORS) == 0)
	{
		free(pBuf);
		ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}
	DeleteObject(dibBitmap);

	BYTE* buff = (BYTE *)pBuf;
	if (!xap_FitIcon32(buff, bmpInfo, static_cast<LONG>(maxWidth), static_cast<LONG>(maxHeight)))
	{
		free(buff);
		ReleaseDC(nullptr, hdc);
		return false;
	}
	pBuf = buff;
	lines = static_cast<UINT>(bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight);

	if (bmpInfo.header.biBitCount == 32)
	{
		bool hasAlpha = false;
		for (DWORD pixel = 0; pixel + 4 <= bmpInfo.header.biSizeImage; pixel += 4)
		{
			if (buff[pixel + 3] != 0)
			{
				hasAlpha = true;
				break;
			}
		}

		for (DWORD pixel = 0; pixel + 4 <= bmpInfo.header.biSizeImage; pixel += 4)
		{
			if (buff[pixel] == TRANSPARENT_B && buff[pixel + 1] == TRANSPARENT_G && buff[pixel + 2] == TRANSPARENT_R)
			{
				buff[pixel] = B;
				buff[pixel + 1] = G;
				buff[pixel + 2] = R;
				buff[pixel + 3] = 0;
				continue;
			}
			if (hasAlpha)
			{
				const BYTE a = buff[pixel + 3];
				if (a == 0)
				{
					buff[pixel] = B;
					buff[pixel + 1] = G;
					buff[pixel + 2] = R;
				}
				else if (a < 255)
				{
					const int inv = 255 - a;
					buff[pixel] = static_cast<BYTE>((buff[pixel] * a + B * inv + 127) / 255);
					buff[pixel + 1] = static_cast<BYTE>((buff[pixel + 1] * a + G * inv + 127) / 255);
					buff[pixel + 2] = static_cast<BYTE>((buff[pixel + 2] * a + R * inv + 127) / 255);
				}
			}
		}
	}

	// convert the DIB into a DDB for display purposes
	LONG height = bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight;
	if (bmpInfo.header.biWidth <= 0 || height <= 0)
	{
		free(pBuf);
		ReleaseDC(nullptr, hdc);
		return false;
	}
	*pBitmap = CreateCompatibleBitmap(hdc, bmpInfo.header.biWidth, height);
	// SetDIBits returns 0 when the bitmap was not written.
	if (!*pBitmap || SetDIBits(hdc, *pBitmap, 0, lines, pBuf, reinterpret_cast<BITMAPINFO *>(&bmpInfo), DIB_RGB_COLORS) == 0)
	{
		if (*pBitmap)
			DeleteObject(*pBitmap);
		*pBitmap = nullptr;
		free(pBuf);
		ReleaseDC(nullptr, hdc);
		return false;
	}
	free(pBuf);
	ReleaseDC(nullptr, hdc);
	return true;
}

// Returns PARGB32 DIB bitmap for use in Vista+ menus

bool XAP_Win32Toolbar_Icons::getAlphaBitmapForIcon(HWND /*hwnd*/,
												UT_uint32 maxWidth,
												UT_uint32 maxHeight,
												const char * szIconName,
												HBITMAP * pBitmap)
{
	if (!pBitmap)
		return false;
	*pBitmap = nullptr;
	if (!szIconName || !*szIconName)
		return false;

	XAP_Win32App * pWin32App = static_cast<XAP_Win32App *>(XAP_App::getApp());
	HINSTANCE hInst = pWin32App->getInstance();		
	UT_uint32 range = G_N_ELEMENTS(s_nametoIdTable);
	UT_sint32 middle, right = range - 1, left = 0, cmp;
	HBITMAP dibBitmap = nullptr;

	// load in our image as a DIB

	while (left <= right)
	{
		middle = (left + right) >> 1;
		cmp = g_ascii_strcasecmp(szIconName, s_nametoIdTable[middle].name);

		if (cmp == 0) {
			dibBitmap = (HBITMAP) LoadImage (hInst, MAKEINTRESOURCE (s_nametoIdTable[middle].id),
				IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
			break;
		}

		if (cmp > 0)
			left = middle + 1;
		else
			right = middle - 1;
	}

	// Search the toolbariconmap for ID to iconname
	if (dibBitmap == nullptr)
	{
		//	Format: ICONNAME_LANGCODE where LANGCODE code can be _XX (_yi) or _XXXA (_caES)
		char szBaseID[300];
		szBaseID[0] = 0;
		if (szIconName)
		{
			const size_t nameLen = strlen(szIconName);
			const size_t copyLen = nameLen >= sizeof(szBaseID) ? sizeof(szBaseID) - 1 : nameLen;
			memcpy(szBaseID, szIconName, copyLen);
			szBaseID[copyLen] = 0;
		}
		char *pLast = strrchr(szBaseID, '_');

		if (pLast)
			*pLast = '\0';

		right = range - 1;
		left = 0;

		while (left <= right)
		{
			middle = (left + right) >> 1;
			cmp = g_ascii_strcasecmp(szBaseID, s_nametoIdTable[middle].name);

			if (cmp == 0) {
				dibBitmap = (HBITMAP) LoadImage (hInst, MAKEINTRESOURCE (s_nametoIdTable[middle].id),
					IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
				break;
			}

			if (cmp > 0)
				left = middle + 1;
			else
				right = middle - 1;
		}
	}

	if (dibBitmap == nullptr)
		return false;

	/* Applies transparency to the DIB */

	HDC hdc = GetDC(nullptr);
	XAP_Win32BitmapInfo bmpInfo;
	if (!hdc || !xap_Win32QueryDib(hdc, dibBitmap, bmpInfo))
	{
		if (hdc)
			ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}

	if (bmpInfo.header.biBitCount != 32)
	{
		const LONG srcH = bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight;
		if (bmpInfo.header.biWidth <= 0 || srcH <= 0)
		{
			ReleaseDC(nullptr, hdc);
			DeleteObject(dibBitmap);
			return false;
		}
		bmpInfo.header.biPlanes = 1;
		bmpInfo.header.biBitCount = 32;
		bmpInfo.header.biCompression = BI_RGB;
		bmpInfo.header.biClrUsed = 0;
		bmpInfo.header.biClrImportant = 0;
		bmpInfo.header.biSizeImage = static_cast<DWORD>(bmpInfo.header.biWidth) * static_cast<DWORD>(srcH) * 4;
		bmpInfo.masks[0] = 0;
		bmpInfo.masks[1] = 0;
		bmpInfo.masks[2] = 0;
	}

	LPVOID pBuf = malloc(bmpInfo.header.biSizeImage);
	if (pBuf == nullptr)
	{
		ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}

	UINT lines = static_cast<UINT>(bmpInfo.header.biHeight < 0 ? -bmpInfo.header.biHeight : bmpInfo.header.biHeight);
	if (GetDIBits(hdc, dibBitmap, 0, lines, pBuf, reinterpret_cast<BITMAPINFO *>(&bmpInfo), DIB_RGB_COLORS) == 0)
	{
		free(pBuf);
		ReleaseDC(nullptr, hdc);
		DeleteObject(dibBitmap);
		return false;
	}
	DeleteObject(dibBitmap);

	BYTE* buff = (BYTE *)pBuf;
	if (!xap_FitIcon32(buff, bmpInfo, static_cast<LONG>(maxWidth), static_cast<LONG>(maxHeight)))
	{
		free(buff);
		ReleaseDC(nullptr, hdc);
		return false;
	}
	pBuf = buff;

	if (bmpInfo.header.biBitCount == 32)
	{
		const UT_Win32ThemeColors tc = UT_Win32GetThemeColors();
		const bool adaptDark = tc.dark && !tc.highContrast;

		bool hasAlpha = false;
		for (DWORD pixel = 0; pixel + 4 <= bmpInfo.header.biSizeImage; pixel += 4)
		{
			if (buff[pixel + 3] != 0)
			{
				hasAlpha = true;
				break;
			}
		}

		for (DWORD pixel = 0; pixel + 4 <= bmpInfo.header.biSizeImage; pixel += 4)
		{
			if (buff[pixel] == TRANSPARENT_B && buff[pixel + 1] == TRANSPARENT_G && buff[pixel + 2] == TRANSPARENT_R)
			{
				*reinterpret_cast<LPDWORD>(&buff[pixel]) = 0;
				continue;
			}

			// hbmpItem is blended only when each channel is already multiplied by alpha.
			// Legacy key-color bitmaps leave alpha at 0 on every pixel; real RGBA bitmaps
			// use alpha == 0 for transparent pixels.
			BYTE b = buff[pixel];
			BYTE g = buff[pixel + 1];
			BYTE r = buff[pixel + 2];
			BYTE a = hasAlpha ? buff[pixel + 3] : 255;
			if (a == 0)
			{
				*reinterpret_cast<LPDWORD>(&buff[pixel]) = 0;
				continue;
			}

			if (adaptDark)
			{
				const int maxC = (r > g) ? ((r > b) ? r : b) : ((g > b) ? g : b);
				const int minC = (r < g) ? ((r < b) ? r : b) : ((g < b) ? g : b);
				const int lum = (static_cast<int>(r) * 77 + static_cast<int>(g) * 150 + static_cast<int>(b) * 29) >> 8;
				if ((maxC - minC) < 28 && lum < 120)
				{
					int mapped = 242 - (lum * 14) / 119;
					if (mapped < 228)
						mapped = 228;
					else if (mapped > 242)
						mapped = 242;
					r = static_cast<BYTE>(mapped);
					g = static_cast<BYTE>(mapped);
					b = static_cast<BYTE>(mapped);
				}
			}

			buff[pixel] = static_cast<BYTE>((b * a) / 255);
			buff[pixel + 1] = static_cast<BYTE>((g * a) / 255);
			buff[pixel + 2] = static_cast<BYTE>((r * a) / 255);
			buff[pixel + 3] = a;
		}

		// GetDIBits on Windows 11 rewrites 32-bit BI_RGB as BI_BITFIELDS.
		// A menu ignores the alpha of a BI_BITFIELDS bitmap and paints the
		// transparent pixels, which are black.
		bmpInfo.header.biCompression = BI_RGB;
		bmpInfo.header.biBitCount = 32;
		bmpInfo.header.biClrUsed = 0;
		bmpInfo.header.biClrImportant = 0;
		bmpInfo.masks[0] = 0;
		bmpInfo.masks[1] = 0;
		bmpInfo.masks[2] = 0;
	}

	BITMAPINFO dib;
	memset(&dib, 0, sizeof(dib));
	dib.bmiHeader = bmpInfo.header;
	dib.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);

	LPBYTE bmbits = nullptr;
	HBITMAP r = CreateDIBSection(hdc, &dib, DIB_RGB_COLORS, (void**)&bmbits, nullptr, 0);
	if (r && bmbits) {
		memcpy(bmbits, pBuf, bmpInfo.header.biSizeImage);
		GdiFlush();
		*pBitmap = r;
	}
	free(pBuf);
	ReleaseDC(nullptr, hdc);
	return *pBitmap != nullptr;
}

typedef BOOL (WINAPI *XAP_Win32AlphaBlendFn)(
	HDC, int, int, int, int,
	HDC, int, int, int, int,
	BLENDFUNCTION);

static XAP_Win32AlphaBlendFn xap_Win32AlphaBlend(void)
{
	static XAP_Win32AlphaBlendFn fn = nullptr;
	static bool tried = false;
	if (!tried)
	{
		tried = true;
		HMODULE dll = LoadLibraryW(L"msimg32.dll");
		if (dll)
		{
			fn = reinterpret_cast<XAP_Win32AlphaBlendFn>(
				reinterpret_cast<void *>(GetProcAddress(dll, "AlphaBlend")));
			if (!fn)
				FreeLibrary(dll);
		}
	}
	return fn;
}

void XAP_Win32Toolbar_Icons::drawPremultipliedIcon(HDC hdc, HBITMAP bitmap,
	int x, int y, int width, int height, unsigned char opacity)
{
	if (!hdc || !bitmap || width <= 0 || height <= 0 || opacity == 0)
		return;
	XAP_Win32AlphaBlendFn blend = xap_Win32AlphaBlend();
	if (!blend)
		return;

	BITMAP bm;
	memset(&bm, 0, sizeof(bm));
	if (GetObject(bitmap, sizeof(bm), &bm) != sizeof(bm) ||
		!bm.bmBits || bm.bmBitsPixel != 32 || bm.bmWidth <= 0 || bm.bmHeight <= 0)
		return;

	HDC mem = CreateCompatibleDC(hdc);
	if (!mem)
		return;

	/* Un DIB créé sur l'écran, puis sélectionné dans le DC de la barre,
	 * est peint en carré noir. On le recopie dans un DIB de ce DC. */
	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bi.bmiHeader.biWidth = bm.bmWidth;
	bi.bmiHeader.biHeight = bm.bmHeight;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	void * bits = nullptr;
	HBITMAP dib = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (!dib || !bits)
	{
		if (dib)
			DeleteObject(dib);
		DeleteDC(mem);
		return;
	}

	const int srcStride = bm.bmWidthBytes > 0 ? bm.bmWidthBytes : bm.bmWidth * 4;
	const int dstStride = bm.bmWidth * 4;
	if (srcStride == dstStride)
	{
		memcpy(bits, bm.bmBits, static_cast<size_t>(dstStride) * static_cast<size_t>(bm.bmHeight));
	}
	else
	{
		const BYTE * src = static_cast<const BYTE *>(bm.bmBits);
		BYTE * dst = static_cast<BYTE *>(bits);
		const int copy = srcStride < dstStride ? srcStride : dstStride;
		for (LONG row = 0; row < bm.bmHeight; ++row)
			memcpy(dst + static_cast<size_t>(row) * static_cast<size_t>(dstStride),
				   src + static_cast<size_t>(row) * static_cast<size_t>(srcStride),
				   static_cast<size_t>(copy));
	}

	HGDIOBJ old = SelectObject(mem, dib);
	BLENDFUNCTION fn;
	fn.BlendOp = AC_SRC_OVER;
	fn.BlendFlags = 0;
	fn.SourceConstantAlpha = opacity;
	fn.AlphaFormat = AC_SRC_ALPHA;
	blend(hdc, x, y, width, height, mem, 0, 0, bm.bmWidth, bm.bmHeight, fn);
	if (old)
		SelectObject(mem, old);
	DeleteObject(dib);
	DeleteDC(mem);
}

#if defined(EXPORT_XPM_TO_BMP)

bool XAP_Win32Toolbar_Icons::getBitmapForIconFromXPM(HWND hwnd,
												UT_uint32 maxWidth,
												UT_uint32 maxHeight,
												UT_RGBColor * pColor,
												const char * szIconName,
												HBITMAP * pBitmap)
{
	UT_ASSERT(hwnd);
	UT_ASSERT(szIconName && *szIconName);
	UT_ASSERT(pBitmap);

	const char ** pIconData = nullptr;
	UT_uint32 sizeofIconData = 0;		// number of cells in the array

	bool bFound = _findIconDataByName(szIconName, &pIconData, &sizeofIconData);
	if (!bFound)
		return false;

	HDC hdc = GetDC(hwnd);
	bool bCreated = UT_Xpm2Bmp(maxWidth,maxHeight,pIconData,sizeofIconData,hdc,pColor,pBitmap);
	ReleaseDC(hwnd,hdc);

	return bCreated;
}
#endif

