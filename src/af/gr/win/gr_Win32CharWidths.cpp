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
#include "ut_Win32OS.h"
#include "gr_Win32CharWidths.h"
#include "gr_Graphics.h"
#include "ut_debugmsg.h"
#include "ut_OverstrikingChars.h"
#include "ut_vector.h"
#include "ut_endian.h"
#include "ut_Win32OS.h"

//////////////////////////////////////////////////////////////////

void GR_Win32CharWidths::setCharWidthsOfRange(HDC hdc, UT_UCS4Char c0, UT_UCS4Char c1)
{
	if(m_vRanges.getItemCount() == 0)
	{
		_retrieveFontInfo(hdc);
	}
	
	UINT k;
	int w;
#ifdef DEBUG
	DWORD iErrorCode = 0;
#endif

	// Windows NT and Windows 95 support the Unicode Font file. 
	// All of the Unicode glyphs can be rendered if the glyph is found in
	// the font file. However, Windows 95 does  not support the Unicode 
	// characters other than the characters for which the particular codepage
	// of the font file is defined.
	// Reference Microsoft knowledge base:
	// Q145754 - PRB ExtTextOutW or TextOutW Unicode Text Output Is Blank
	if (UT_IsWinNT())
	{
		// Prefetch contiguous BMP widths in batches to avoid one GDI syscall per glyph.
		const UINT kBatchSize = 256;
		int batchWidths[kBatchSize];
		UINT batchStart = 1;
		UINT batchEnd = 0;

		for (k=c0; k<=c1; k++)
		{
			if(k == 0x200B || k == 0xFEFF || k == UCS_LIGATURE_PLACEHOLDER)
				setWidth(k,0);
			else if(!_doesGlyphExist(k))
			{
				setWidth(k,GR_CW_ABSENT);
			}
			else if (k > 0xFFFF)
			{
				wchar_t units[2];
				units[0] = static_cast<wchar_t>(0xD800 + ((k - 0x10000) >> 10));
				units[1] = static_cast<wchar_t>(0xDC00 + ((k - 0x10000) & 0x3FF));
				SIZE Size;
				memset(&Size, 0, sizeof(Size));
				if (!GetTextExtentPoint32W(hdc, units, 2, &Size))
					Size.cx = 0;
				setWidth(k, Size.cx);
				continue;
			}
			else
			{
				if (k < batchStart || k > batchEnd)
				{
					batchStart = k;
					UINT maxBmp = (c1 > 0xFFFF) ? 0xFFFF : static_cast<UINT>(c1);
					batchEnd = (batchStart + kBatchSize - 1 < maxBmp) ? (batchStart + kBatchSize - 1) : maxBmp;
					memset(batchWidths, 0, sizeof(int) * (batchEnd - batchStart + 1));
					if (!GetCharWidth32W(hdc, batchStart, batchEnd, batchWidths))
					{
						batchStart = 1;
						batchEnd = 0;
					}
				}
				w = (k >= batchStart && k <= batchEnd) ? batchWidths[k - batchStart] : 0;
#ifdef DEBUG
				ABC abc;
				memset(&abc, 0, sizeof(abc));
				int iRes = GetCharABCWidthsW(hdc,k,k,&abc);
				UT_UNUSED(iRes);
#endif
				// handle overstriking chars here
				UT_uint32 iOver = UT_isOverstrikingChar(k);
				if(!w || iOver != UT_NOT_OVERSTRIKING)
				{
					iOver &= UT_OVERSTRIKING_TYPE;

					if(iOver == UT_OVERSTRIKING_RIGHT)
					{
						w = 0;
					}
					else
					{
						ABC abc;
						memset(&abc, 0, sizeof(abc));
						int iRes = GetCharABCWidthsW(hdc,k,k,&abc);
						UT_ASSERT( iRes );

						if (!iRes)
						{
							w = 0;
						}
						else if(iOver == UT_OVERSTRIKING_LEFT)
						{
							UT_ASSERT( abc.abcB <  GR_OC_MAX_WIDTH);
							w = abc.abcB | GR_OC_LEFT_FLUSHED;
						}
						else
						{
							w = abc.abcB /*+ abc.abcA + abc.abcC*/;
							w = -w;
						}
					}
				}
				
				setWidth(k,w);
			}
		}
	}
	else
	{
		HFONT hFont = (HFONT) GetCurrentObject(hdc, OBJ_FONT);
		LOGFONTW aLogFont;
		memset(&aLogFont, 0, sizeof(aLogFont));
		// GetObjectW writes the LOGFONT only when it returns the full size.
		const int gotFont = GetObjectW(hFont, sizeof(aLogFont), &aLogFont);
		UT_ASSERT(gotFont == sizeof(aLogFont));
		UT_DebugOnly<int> iRes = 0;

		xxx_UT_DEBUGMSG(("gr_Win32Graphics::getCharWidth: extra interchar. spacing %d\n", GetTextCharacterExtra(hdc)));
		
		if(gotFont == sizeof(aLogFont) && aLogFont.lfCharSet == SYMBOL_CHARSET)
		{
			// Symbol character handling
			for (k=c0; k<=c1; k++)
			{
				if(!_doesGlyphExist(k))
				{
					setWidth(k,GR_CW_ABSENT);
				}
				else
				{
					SIZE Size;
					memset(&Size, 0, sizeof(Size));
					WCHAR wc = static_cast<WCHAR>(k);
					if (!GetTextExtentPoint32W(hdc, &wc, 1, &Size))
						Size.cx = 0;
					setWidth(k, Size.cx);
				}
			}
		}
		else
		{
			// Unicode font and default character sets
			for (k=c0; k<=c1; k++)
			{
				if(k == 0x200B || k == 0xFEFF || k == UCS_LIGATURE_PLACEHOLDER)
					setWidth(k,0);
				else if(!_doesGlyphExist(k))
				{
					setWidth(k,GR_CW_ABSENT);
				}
				else
				{
					SIZE Size;
					wchar_t units[2];
					int unitCount = 1;
					if (k > 0xFFFF)
					{
						units[0] = static_cast<wchar_t>(0xD800 + ((k - 0x10000) >> 10));
						units[1] = static_cast<wchar_t>(0xDC00 + ((k - 0x10000) & 0x3FF));
						unitCount = 2;
					}
					else
						units[0] = static_cast<wchar_t>(k);

					memset(&Size, 0, sizeof(Size));
					if (!GetTextExtentPoint32W(hdc, units, unitCount, &Size))
						Size.cx = 0;
					// handle overstriking chars here
					UT_uint32 iOver = UT_isOverstrikingChar(k);
					if(k <= 0xFFFF && (!Size.cx ||  iOver != UT_NOT_OVERSTRIKING))
					{
						iOver &= UT_OVERSTRIKING_TYPE;

						if(iOver == UT_OVERSTRIKING_RIGHT)
						{
							Size.cx = 0;
						}
						else
						{
							ABC abc;
							iRes = GetCharABCWidthsW(hdc,k,k,&abc);

							// I have commented out the assert below,
							// because when the function above is called for
							// the first time, it seems to always
							// return 0, even though it fills the abc
							// structure with reasonable values,
							// Tomas, June 22, 2003
							// UT_ASSERT( iRes );
#ifdef DEBUG
							if(!iRes)
							{
								iErrorCode = GetLastError();
							}
#endif

							if(iOver == UT_OVERSTRIKING_LEFT)
							{
								UT_ASSERT( abc.abcB <  GR_OC_MAX_WIDTH);
								Size.cx = abc.abcB | GR_OC_LEFT_FLUSHED;
							}
							else
							{
								Size.cx = abc.abcB;
								Size.cx = -Size.cx;
							}
						}
					}
				
#ifdef DEBUG
					if(iErrorCode)
					{
						// FormatMessageW leaves the pointer unchanged when it returns 0.
						wchar_t * wide = nullptr;
						char narrow[256];
						narrow[0] = '\0';
						if (FormatMessageW(
									  FORMAT_MESSAGE_ALLOCATE_BUFFER |
									  FORMAT_MESSAGE_FROM_SYSTEM |
									  FORMAT_MESSAGE_IGNORE_INSERTS,
									  nullptr,
									  iErrorCode,
									  MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
									  (LPWSTR) &wide,
									  0,
									  nullptr) != 0 && wide)
						{
							WideCharToMultiByte(CP_UTF8, 0, wide, -1, narrow, static_cast<int>(sizeof(narrow)), nullptr, nullptr);
							narrow[sizeof(narrow) - 1] = '\0';
							LocalFree(wide);
						}
						UT_DEBUGMSG(("char width error: 0x%08lx %s\n", static_cast<unsigned long>(iErrorCode), narrow));
					}
#endif
					setWidth(k,Size.cx);
					xxx_UT_DEBUGMSG(("gr_Win32Graphics::getCharWidths: 0x%x: Size.cx %d\n", k, Size.cx));
				}
			}
		}
	}
}

bool GR_Win32CharWidths::_doesGlyphExist(UT_UCS4Char g)
{
	for(UT_sint32 i = 0; i < m_vRanges.getItemCount() - 1; i+=2)
	{
		if((UT_uint32)m_vRanges.getNthItem(i) > g)
			return false;

		if((UT_uint32)m_vRanges.getNthItem(i+1)>= g)
			return true;
	}

	return false;
}

// the following macros and some of the code below is based on Pango
#define MAKE_TT_TABLE_NAME(c1, c2, c3, c4) \
   (((UT_uint32)c4) << 24 | ((UT_uint32)c3) << 16 | ((UT_uint32)c2) << 8 | ((UT_uint32)c1))

#define CMAP (MAKE_TT_TABLE_NAME('c','m','a','p'))

// need to do Big to little endian conversions
#ifdef UT_LITTLE_ENDIAN		
#define DO_BE2LE(x) x = ((x << 8) | (x >> 8))
#define DO_BE2LE32(x) x = ((x << 24) | (x >> 24) |   \
						   ((x & 0x00ff0000) >> 8) | ((x & 0x0000ff00) << 8))
#else
#define DO_BE2LE(x)
#define DO_BE2LE32(x)
#endif

struct CmapSpan
{
	UT_uint32 start;
	UT_uint32 end;
};

void GR_Win32CharWidths::_retrieveFontInfo(HDC hdc)
{
	// retrieve CMAP table for this font
	UT_Win32TraceF("cmap hdc=%p", (void*)hdc);
	DWORD iTableSize = GetFontData(hdc, CMAP, 0, nullptr, 0);
	UT_Win32TraceF("cmap-size %lu", (unsigned long)iTableSize);
	char * buff = nullptr, * p = nullptr, * tableEnd = nullptr;
	CmapSpan * supplementary = nullptr;
	UT_uint32 supplementaryCount = 0;
	UT_uint16 i, j, k;
	UT_uint16 iTCount;
	UT_uint32 iOffset;
	UT_uint16 iFormat;
	
	if(!iTableSize || iTableSize==GDI_ERROR)
		goto end_processing;
	
	buff = new char[iTableSize];
	if(!buff)
		goto end_processing;
	
	if(GDI_ERROR == GetFontData(hdc, CMAP, 0, (LPVOID)buff, iTableSize))
		goto end_processing;

	// The header is version + table count. A short table must not be parsed:
	// the loop below byte-swaps the segment arrays in place.
	if (iTableSize < 4)
		goto end_processing;

	{
		const unsigned char * base = reinterpret_cast<const unsigned char *>(buff);
		const UT_uint16 tableCount = static_cast<UT_uint16>((base[2] << 8) | base[3]);
		for (UT_uint16 table = 0; table < tableCount; ++table)
		{
			const unsigned char * rec = base + 4 + table * 8;
			if (rec + 8 > base + iTableSize)
				break;
			const UT_uint16 platform = static_cast<UT_uint16>((rec[0] << 8) | rec[1]);
			const UT_uint16 encoding = static_cast<UT_uint16>((rec[2] << 8) | rec[3]);
			const UT_uint32 offset = (static_cast<UT_uint32>(rec[4]) << 24)
				| (static_cast<UT_uint32>(rec[5]) << 16)
				| (static_cast<UT_uint32>(rec[6]) << 8)
				| rec[7];
			if (platform != 3 || encoding != 10)
				continue;
			if (offset > iTableSize || iTableSize - offset < 16)
				continue;
			const unsigned char * sub = base + offset;
			const UT_uint16 format = static_cast<UT_uint16>((sub[0] << 8) | sub[1]);
			if (format != 12)
				continue;
			UT_uint32 groups = (static_cast<UT_uint32>(sub[12]) << 24)
				| (static_cast<UT_uint32>(sub[13]) << 16)
				| (static_cast<UT_uint32>(sub[14]) << 8)
				| sub[15];
			if (groups > (iTableSize - offset - 16) / 12)
				groups = (iTableSize - offset - 16) / 12;
			supplementary = new CmapSpan[groups ? groups : 1];
			for (UT_uint32 group = 0; group < groups; ++group)
			{
				const unsigned char * g = sub + 16 + group * 12;
				const UT_uint32 start = (static_cast<UT_uint32>(g[0]) << 24)
					| (static_cast<UT_uint32>(g[1]) << 16)
					| (static_cast<UT_uint32>(g[2]) << 8)
					| g[3];
				const UT_uint32 end = (static_cast<UT_uint32>(g[4]) << 24)
					| (static_cast<UT_uint32>(g[5]) << 16)
					| (static_cast<UT_uint32>(g[6]) << 8)
					| g[7];
				if (start <= end)
				{
					supplementary[supplementaryCount].start = start;
					supplementary[supplementaryCount].end = end;
					++supplementaryCount;
				}
			}
			break;
		}
	}

	// now process the data in the table ...
	p = buff;
	tableEnd = buff + iTableSize;
	
	iTCount = *((UT_uint16*)&buff[2]);
	DO_BE2LE(iTCount);
	
	p += 4;
	
	
	for(i = 0; i < iTCount; i++)
	{
		if (p < buff || p + 8 > tableEnd)
			break;

		UT_uint16 iPlatform = *((UT_uint16*)p);
		DO_BE2LE(iPlatform);
		p += 2;

		UT_uint16 iId = *((UT_uint16*)p);
		DO_BE2LE(iId);
		p += 2;

		if(iPlatform == 3 && iId == 1)
		{
			iOffset = *((UT_uint32*)p);
			DO_BE2LE32(iOffset);

			p += 4;

			// format 4 header plus end, start, delta and range arrays.
			// Byte-swapping those arrays writes into the allocation.
			if (iOffset > iTableSize || iTableSize - iOffset < 14)
				break;

			iFormat = *((UT_uint16*)(&buff[0]+iOffset));
			DO_BE2LE(iFormat);


			if(iFormat != 4)
			{
				continue;
			}

			p = &buff[0] + iOffset + 2;

			UT_uint16 iLength = *((UT_uint16*)p);
			DO_BE2LE(iLength);
			
			p += 4;

			UT_uint16 iSegCount = *((UT_uint16*)p);
			DO_BE2LE(iSegCount);
			iSegCount /= 2;

			p += 8;

			size_t segBytes = (size_t)iSegCount * 2;
			if (iSegCount == 0 || p < buff || (size_t)(tableEnd - p) < segBytes * 4 + 2)
				break;

			UT_uint16 * pEnd = (UT_uint16*)p;
			p += 2*iSegCount + 2;

			UT_uint16 * pStart = (UT_uint16*)p;
			p += 2*iSegCount;
			
			//UT_uint16 * pDelta = (UT_uint16*)p;
			p += 2*iSegCount;
			
			UT_uint16 * pRangeOffset = (UT_uint16*)p;
			p += 2*iSegCount;

			for(j = 0; j < iSegCount; j++)
			{
				DO_BE2LE(pRangeOffset[j]);
				DO_BE2LE(pStart[j]);
				DO_BE2LE(pEnd[j]);

				if(pRangeOffset[j] == 0)
				{
					m_vRanges.addItem(pStart[j]);
					m_vRanges.addItem(pEnd[j]);
				}
				else
				{
					UT_uint16 iStartChar = pStart[j];
					for(k = pStart[j]; k <= pEnd[j]; k++)
					{
						if(pStart[j] == 0xffff && pEnd[j] == 0xffff)
						{
							// pEnd[j] == 0xffff indicates the last
							// segment; according to the docs this
							// segment need not, but can, contain any
							// valid mappings, and the docs do
							// not. Presumably if the segement
							// contains more than on character there
							// are some valid mapings, if not, i.e.,
							// If pStart[j] == 0xffff, we will
							// assume that the mapping is not valid
							// Tomas, Oct 25, 2003
							break;
						}
						
						UT_uint16 * pGlyph = pRangeOffset[j] / 2 + (k - pStart[j]) + &pRangeOffset[j];
						// The glyph id must stay inside the cmap table. A Windows 11
						// font can otherwise make this walk off the allocation.
						if (reinterpret_cast<char *>(pGlyph) < buff ||
						    reinterpret_cast<char *>(pGlyph + 1) > buff + iTableSize ||
						    *pGlyph == 0)
						{
							// this character is not present, dump
							// everyting up to here
							if(k > iStartChar)
							{
								m_vRanges.addItem(iStartChar);
								m_vRanges.addItem(k-1);
							}
							iStartChar = k + 1;
						}
					}

					if(iStartChar <= k - 1)
					{
						// dump what is left over
						m_vRanges.addItem(iStartChar);
						m_vRanges.addItem(k-1);
					}
				}
			}
			// not interested in any further tables
		}
		else if(iPlatform == 3 && iId == 0)
		{
			// symbol font
			m_vRanges.addItem(0x20);
			m_vRanges.addItem(0x255);
		}
		else
		{
			// move past the offset long
			p += 4;
		}

	}

	for (UT_uint32 span = 0; span < supplementaryCount; ++span)
	{
		m_vRanges.addItem(static_cast<UT_sint32>(supplementary[span].start));
		m_vRanges.addItem(static_cast<UT_sint32>(supplementary[span].end));
	}

	// g_free the table data
	UT_Win32Trace("cmap-free");
	delete [] buff;
	UT_Win32TraceHeap("cmap-free");

 end_processing:
	delete [] supplementary;
	supplementary = nullptr;
	UT_Win32TraceF("cmap-end ranges=%d", (int)m_vRanges.getItemCount());
	// sanity check
	if(m_vRanges.getItemCount() == 0)
	{
		UT_DEBUGMSG(("GR_Win32CharWidths::_retrieveFontInfo: no ranges in font!!!\n"));
		// just assume everything is present
		m_vRanges.addItem(0);
		m_vRanges.addItem(0xffffffff);
	}
#ifdef DEBUG
	for(UT_sint32 n = 0; n < m_vRanges.getItemCount() - 1; n += 2)
	{
		xxx_UT_DEBUGMSG(("GR_Win32CharWidths::_retrieveFontInfo: range 0x%04x - 0x%04x\n",
					 m_vRanges.getNthItem(n), m_vRanges.getNthItem(n+1)));
	}
	
#endif
}

#undef MAKE_TT_TABLE_NAME
#undef CMAP
#undef DO_BE2LE
