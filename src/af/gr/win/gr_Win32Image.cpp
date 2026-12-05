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

// *sigh* lots and lots of defines needed to not make the compiler try to
// parse over 512KB (and then some) of include files...
#define WIN32_LEAN_AND_MEAN
#define NOUSER
#define NOHELP
#define NOSYSPARAMSINFO
#define NOWINABLE
#define NOMETAFILE
//#define NOTEXTMETRIC
#define NOGDICAPMASKS
#define NOSERVICE
#define NOIME
#define NOMCX
#include <windows.h>
#include <climits>
#include <cstdint>

#include "gr_Win32Graphics.h"
#include "gr_Win32Image.h"
#include "png.h"
#include "ut_jpeg.h"

#include "ut_assert.h"
#include "ut_bytebuf.h"


GR_Win32Image::GR_Win32Image(const char* szName)
:	m_pDIB(nullptr)
,	m_bHasAlpha(false)
,	m_hPremulBitmap(nullptr)
{
	if (szName)
	{
	  setName( szName );
	}
	else
	{
		
	  setName( "Win32Image" );
	}
}

struct _bb
{
	UT_ConstByteBufPtr pBB;
	UT_uint32 iCurPos;
};

static void _png_read(png_structp png_ptr, png_bytep data, png_size_t length)
{
	struct _bb* p = (struct _bb*) png_get_io_ptr(png_ptr);
	if (!p || !p->pBB)
	{
		png_error(png_ptr, "PNG read failed");
		return;
	}

	const UT_uint32 size = p->pBB->getLength();
	if (p->iCurPos > size || length > (png_size_t)(size - p->iCurPos))
	{
		// libpng requires the callback to longjmp when it cannot supply
		// the requested bytes. Reading past a truncated buffer faults
		// before the setjmp handler in _convertFromPNG can run.
		png_error(png_ptr, "PNG truncated");
		return;
	}

	const UT_Byte* pBytes = p->pBB->getPointer(0);
	memcpy(data, pBytes + p->iCurPos, length);
	p->iCurPos += (UT_uint32)length;
}


/*! 
 * Returns true if pixel at point (x,y) in device units is transparent.
 * See gr_UnixImage.cpp for how it's done in GTK.
 */
bool	GR_Win32Image::isTransparentAt(UT_sint32 x, UT_sint32 y)
{
	if (!m_bHasAlpha || !m_pDIB || m_pDIB->bmiHeader.biBitCount != 32)
		return false;

	const UT_sint32 dispW = getDisplayWidth();
	const UT_sint32 dispH = getDisplayHeight();
	const UT_sint32 dibW = m_pDIB->bmiHeader.biWidth;
	const UT_sint32 dibH = m_pDIB->bmiHeader.biHeight;
	if (dispW <= 0 || dispH <= 0 || dibW <= 0 || dibH <= 0)
		return false;
	if (x < 0 || y < 0 || x >= dispW || y >= dispH)
		return false;

	const UT_sint32 sx = (UT_sint32)(((double)x * dibW) / dispW);
	const UT_sint32 sy = (UT_sint32)(((double)y * dibH) / dispH);
	if (sx < 0 || sy < 0 || sx >= dibW || sy >= dibH)
		return false;

	const UT_uint32 stride = (UT_uint32)dibW * 4;
	const UT_Byte *bits = ((const UT_Byte *)m_pDIB) + m_pDIB->bmiHeader.biSize;
	const UT_Byte *pixel = bits + (UT_uint32)(dibH - 1 - sy) * stride + (UT_uint32)sx * 4;
	return pixel[3] == 0;
}

/*!
 * Returns true if there is any transparency in the image.
 */ 
bool GR_Win32Image::hasAlpha(void) const
{
	return m_bHasAlpha;
}

bool GR_Win32Image::convertFromBuffer(const UT_ConstByteBufPtr & pBB, const std::string& mimetype, UT_sint32 iDisplayWidth, UT_sint32 iDisplayHeight)
{
	if (mimetype == "image/png")
		return _convertFromPNG(pBB, iDisplayWidth, iDisplayHeight);
	else if (mimetype == "image/jpeg")
		return _convertFromJPEG(pBB, iDisplayWidth, iDisplayHeight);
	return false;
}

GR_Win32Image::~GR_Win32Image()
{
	clearPremultipliedBitmap();
	g_free(m_pDIB);
}

void GR_Win32Image::setDIB(BITMAPINFO *pDIB)
{
	clearPremultipliedBitmap();
	if (m_pDIB && m_pDIB != pDIB)
		g_free(m_pDIB);
	m_pDIB = pDIB;
	if (m_pDIB)
		setDisplaySize(m_pDIB->bmiHeader.biWidth, abs(m_pDIB->bmiHeader.biHeight));
}

void GR_Win32Image::clearPremultipliedBitmap(void)
{
	if (m_hPremulBitmap)
	{
		DeleteObject(m_hPremulBitmap);
		m_hPremulBitmap = nullptr;
	}
}

HBITMAP GR_Win32Image::getPremultipliedBitmap(HDC hdc)
{
	if (m_hPremulBitmap)
		return m_hPremulBitmap;

	if (!hdc || !m_pDIB || !m_bHasAlpha || m_pDIB->bmiHeader.biBitCount != 32)
		return nullptr;

	const int srcW = m_pDIB->bmiHeader.biWidth;
	const int srcH = m_pDIB->bmiHeader.biHeight;
	if (srcW <= 0 || srcH <= 0)
		return nullptr;

	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bi.bmiHeader.biWidth = srcW;
	bi.bmiHeader.biHeight = srcH;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	void *bits = nullptr;
	HBITMAP hbmp = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (!hbmp || !bits)
	{
		if (hbmp)
			DeleteObject(hbmp);
		return nullptr;
	}

	const UT_uint32 iSizeOfColorData = m_pDIB->bmiHeader.biClrUsed * sizeof(RGBQUAD);
	const UT_Byte *src = reinterpret_cast<const UT_Byte *>(m_pDIB) + m_pDIB->bmiHeader.biSize + iSizeOfColorData;
	const UT_uint32 count = static_cast<UT_uint32>(srcW) * static_cast<UT_uint32>(srcH);
	UT_Byte *dst = static_cast<UT_Byte *>(bits);
	for (UT_uint32 i = 0; i < count; ++i)
	{
		const UT_Byte a = src[3];
		dst[0] = static_cast<UT_Byte>((src[0] * a + 127) / 255);
		dst[1] = static_cast<UT_Byte>((src[1] * a + 127) / 255);
		dst[2] = static_cast<UT_Byte>((src[2] * a + 127) / 255);
		dst[3] = a;
		src += 4;
		dst += 4;
	}

	m_hPremulBitmap = hbmp;
	return m_hPremulBitmap;
}

static void _png_write(png_structp png_ptr, png_bytep data, png_size_t length)
{
	UT_ByteBuf* pBB = (UT_ByteBuf*) png_get_io_ptr(png_ptr);

	pBB->ins(pBB->getLength(), data, length);
}

static void _png_flush(png_structp /*png_ptr*/)
{
}

#if 0 //these don't seem to be used

static void _png_warning(png_structp png_ptr, png_const_charp message)
{
}

static void _png_error(png_structp png_ptr, png_const_charp message)
{
}

#endif

bool GR_Win32Image::convertToBuffer(UT_ConstByteBufPtr& ppBB) const
{
	/*
	  The purpose of this routine is to convert our DIB (m_pDIB)
	  into a PNG image, storing it in a ByteBuf and returning it
	  to the caller.
	*/
	if (!m_pDIB)
		return false;

	// Create our bytebuf
	UT_ByteBufPtr pBB(new UT_ByteBuf());

	png_structp png_ptr;
	png_infop info_ptr;
	UT_Byte* volatile pData = nullptr;

	// initialize some libpng stuff
	png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, (png_voidp)nullptr,
									  (png_error_ptr)nullptr, (png_error_ptr)nullptr);
	if (!png_ptr)
		return false;

	info_ptr = png_create_info_struct(png_ptr);
	if (!info_ptr)
	{
		png_destroy_write_struct(&png_ptr, (png_infopp)nullptr);
		return false;
	}

	// libpng will longjmp back to here if a fatal error occurs
	if (setjmp(png_jmpbuf(png_ptr)))
	{
		/* If we get here, we had a problem reading the file */
		g_free(pData);
		png_destroy_write_struct(&png_ptr, &info_ptr);
		ppBB = UT_ByteBufPtr();
		
		return false;
	}

	// We want libpng to write to our ByteBuf, not stdio
	png_set_write_fn(png_ptr, (void *)pBB.get(), _png_write, _png_flush);

	if (m_pDIB->bmiHeader.biWidth <= 0 ||
		m_pDIB->bmiHeader.biHeight == 0 ||
		m_pDIB->bmiHeader.biHeight == INT_MIN)
	{
		png_destroy_write_struct(&png_ptr, &info_ptr);
		return false;
	}

	UT_uint32 iWidth = m_pDIB->bmiHeader.biWidth;
	UT_uint32 iHeight;

	/*
	  DIBs are usually bottom-up (backwards, if you ask me), but
	  sometimes they are top-down.
	*/
	bool		bTopDown = false;

	if (m_pDIB->bmiHeader.biHeight < 0)
	{
		iHeight = -(m_pDIB->bmiHeader.biHeight);
		bTopDown = true;
	}
	else
	{
		iHeight =  (m_pDIB->bmiHeader.biHeight);
	}
	
	const bool withAlpha = (m_pDIB->bmiHeader.biBitCount == 32);
	const UT_uint32 samples = withAlpha ? 4 : 3;

	png_set_IHDR(png_ptr,
				 info_ptr,
				 iWidth,
				 iHeight,
				 8,
				 withAlpha ? PNG_COLOR_TYPE_RGB_ALPHA : PNG_COLOR_TYPE_RGB,
				 PNG_INTERLACE_NONE,
				 PNG_COMPRESSION_TYPE_BASE,
				 PNG_FILTER_TYPE_BASE);

	/* Write the file header information.  REQUIRED */
	png_write_info(png_ptr, info_ptr);

	/*
	  The next big thing is writing out all of the pixels into the PNG
	  file.  We've got quite a bit of code here to handle various kinds
	  of DIB images.
	*/
	
	const UT_uint32 nColors = m_pDIB->bmiHeader.biClrUsed
		? m_pDIB->bmiHeader.biClrUsed
		: (m_pDIB->bmiHeader.biBitCount <= 8 ? (1u << m_pDIB->bmiHeader.biBitCount) : 0);
	UT_uint32 iSizeOfColorData = nColors * sizeof(RGBQUAD);
	RGBQUAD* pColors = (RGBQUAD*) (((unsigned char*) m_pDIB) + m_pDIB->bmiHeader.biSize);
	UT_Byte* pBits = ((unsigned char*) m_pDIB) + m_pDIB->bmiHeader.biSize + iSizeOfColorData;
	
	pData = (UT_Byte*) g_try_malloc((size_t)iWidth * (size_t)iHeight * (size_t)samples);
	if (!pData)
	{
		png_destroy_write_struct(&png_ptr, &info_ptr);
		return false;
	}
		
	UT_uint32 	iRow;
	UT_uint32 	iCol;
	UT_Byte* 	pRow;
	UT_uint32 	iBytesInRow;

	/*
	  We can handle a DIB in either 4-bit, 8-bit, or 24-bit format.
	  The way we do this is allocate a single 24-bit buffer, and
	  regardless of what the format of the DIB is, we convert it to
	  our 24-bit buffer.  Below, we will copy our 24-bit buffer into
	  the PNG file.
	*/
	switch (m_pDIB->bmiHeader.biBitCount)
	{
	case 4:
	{
		iBytesInRow = iWidth / 2;
		if (iWidth % 2)
		{
			iBytesInRow++;
		}

		if (iBytesInRow % 4)
		{
			iBytesInRow += (4 - (iBytesInRow % 4));
		}
		
		for (iRow = 0; iRow<iHeight; iRow++)
		{
			if (bTopDown)
			{
				pRow = pBits + iRow * iBytesInRow;
			}
			else
			{
				pRow = pBits + (iHeight - iRow - 1) * iBytesInRow;
			}

			for (iCol=0; iCol<iWidth; iCol++)
			{
				UT_Byte byt = pRow[iCol / 2];
				UT_Byte pixel;
				if (iCol % 2)
				{
					pixel = byt & 0xf;
				}
				else
				{
					pixel = byt >> 4;
				}

				UT_ASSERT(pixel < nColors);
				if (pixel < nColors)
				{
					pData[(iRow*iWidth + iCol)*3 + 0] = pColors[pixel].rgbRed;
					pData[(iRow*iWidth + iCol)*3 + 1] = pColors[pixel].rgbGreen;
					pData[(iRow*iWidth + iCol)*3 + 2] = pColors[pixel].rgbBlue;
				}
				else
				{
					pData[(iRow*iWidth + iCol)*3 + 0] = 0;
					pData[(iRow*iWidth + iCol)*3 + 1] = 0;
					pData[(iRow*iWidth + iCol)*3 + 2] = 0;
				}
			}
		}

		break;
	}
	
	case 8:
	{
		iBytesInRow = iWidth;
		if (iBytesInRow % 4)
		{
			iBytesInRow += (4 - (iBytesInRow % 4));
		}

		for (iRow = 0; iRow<iHeight; iRow++)
		{
			if (bTopDown)
			{
				pRow = pBits + iRow * iBytesInRow;
			}
			else
			{
				pRow = pBits + (iHeight - iRow - 1) * iBytesInRow;
			}

			for (iCol=0; iCol<iWidth; iCol++)
			{
				UT_Byte pixel = pRow[iCol];

				UT_ASSERT(pixel < nColors);
				if (pixel < nColors)
				{
					pData[(iRow*iWidth + iCol)*3 + 0] = pColors[pixel].rgbRed;
					pData[(iRow*iWidth + iCol)*3 + 1] = pColors[pixel].rgbGreen;
					pData[(iRow*iWidth + iCol)*3 + 2] = pColors[pixel].rgbBlue;
				}
				else
				{
					pData[(iRow*iWidth + iCol)*3 + 0] = 0;
					pData[(iRow*iWidth + iCol)*3 + 1] = 0;
					pData[(iRow*iWidth + iCol)*3 + 2] = 0;
				}
			}
		}

		break;
	}

	case 24:
	{
		iBytesInRow = iWidth * 3;
		if (iBytesInRow % 4)
		{
			iBytesInRow += (4 - (iBytesInRow % 4));
		}

		for (iRow = 0; iRow<iHeight; iRow++)
		{
			if (bTopDown)
			{
				pRow = pBits + iRow * iBytesInRow;
			}
			else
			{
				pRow = pBits + (iHeight - iRow - 1) * iBytesInRow;
			}

			for (iCol=0; iCol<iWidth; iCol++)
			{
				pData[(iRow*iWidth + iCol)*3 + 0] = pRow[iCol*3 + 2];
				pData[(iRow*iWidth + iCol)*3 + 1] = pRow[iCol*3 + 1];
				pData[(iRow*iWidth + iCol)*3 + 2] = pRow[iCol*3 + 0];
			}
		}

		break;
	}

	case 32:
	{
		iBytesInRow = iWidth * 4;

		for (iRow = 0; iRow<iHeight; iRow++)
		{
			if (bTopDown)
			{
				pRow = pBits + iRow * iBytesInRow;
			}
			else
			{
				pRow = pBits + (iHeight - iRow - 1) * iBytesInRow;
			}

			for (iCol=0; iCol<iWidth; iCol++)
			{
				pData[(iRow*iWidth + iCol)*4 + 0] = pRow[iCol*4 + 2];
				pData[(iRow*iWidth + iCol)*4 + 1] = pRow[iCol*4 + 1];
				pData[(iRow*iWidth + iCol)*4 + 2] = pRow[iCol*4 + 0];
				pData[(iRow*iWidth + iCol)*4 + 3] = pRow[iCol*4 + 3];
			}
		}

		break;
	}

	default:
		// there are DIB formats we do not support.
		UT_ASSERT_HARMLESS(UT_TODO);
		g_free(pData);
		pData = nullptr;
		png_destroy_write_struct(&png_ptr, &info_ptr);
		return false;
	}

	/*
	  Now that we have converted the image to a normalized 24-bit
	  representation, we can save it out to the PNG file.
	*/
	for (UT_uint32 i=0; i<iHeight; i++)
	{
		UT_Byte *pngRow = pData + i * iWidth * samples;

		png_write_rows(png_ptr, &pngRow, 1);
	}

	/*
	  We then g_free our 24-bit buffer.
	*/
	g_free(pData);
	pData = nullptr;

	/*
	  Wrap things up with libpng
	*/
	png_write_end(png_ptr, info_ptr);

	/* clean up after the write, and g_free any memory allocated */
	png_destroy_write_struct(&png_ptr, &info_ptr);

	// And pass the ByteBuf back to our caller
	ppBB = pBB;

	return true;
}

/*!
 * The idea is to create a
 * new image from the rectangular segment in device units defined by 
 * UT_Rect rec. The Image should be deleted by the calling routine.
 */
GR_Image * GR_Win32Image::createImageSegment(GR_Graphics * pG,const UT_Rect & rec)
{
	const int bpp = m_pDIB ? m_pDIB->bmiHeader.biBitCount / 8 : 0;
	UT_return_val_if_fail(pG && m_pDIB && (bpp == 3 || bpp == 4), nullptr);
	UT_return_val_if_fail(getDisplayWidth() > 0 && getDisplayHeight() > 0, nullptr);

	// the ration of x and y coords for the graphics class
	double fXYRatio = ((GR_Win32Graphics *)pG)->getXYRatio();

	// We have three different coordinate systems here:
	//   
	//   rec: the requested segment size, in layout units
	//   
	//   m_pDIB->bmiHeader.biHeight/Width(): physical size of the bitmap
	//
	//   getDisplayWidth()/Height() : size in device units for which this image was to be
	//                                rendered
	//
	// From these we need to work out the size/offset of the segment in the DIB
	// coordinaces

	// these are the DIB physical dimensions of the original
	const bool bTopDown = (m_pDIB->bmiHeader.biHeight < 0);
	UT_sint32 dH = abs(m_pDIB->bmiHeader.biHeight);
	UT_sint32 dW = m_pDIB->bmiHeader.biWidth;
	UT_return_val_if_fail(dW > 0 && dH > 0, nullptr);

	// this is the internal scaling of the orginal DIB, which we need to workout
	// relationship between display units and DIB units; we need to use separate factors
	// for x and y axis, since the proportions of the DIB have no formal relationship to
	// the dimensions of the displayed rectangle (e.g., the display image could be
	// cropped).
	
	double fDibScaleFactorX = (double) dW / (double)getDisplayWidth();
	double fDibScaleFactorY = (double) dH / (double)getDisplayHeight();

	// these are the requested dimensions in device units
	UT_sint32 widthDU = (UT_sint32)((double)pG->tdu(rec.width) * fXYRatio);
	UT_sint32 heightDU = pG->tdu(rec.height);
	UT_sint32 xDU = (UT_sint32)((double)pG->tdu(rec.left) * fXYRatio);
	UT_sint32 yDU = pG->tdu(rec.top);

	// now convert the DUs into DIB units -- these are the values we need to work with
	// when copying the image segment
	UT_sint32 widthDIB = (UT_sint32)((double)widthDU * fDibScaleFactorX);
	UT_sint32 heightDIB = (UT_sint32)((double)heightDU * fDibScaleFactorY);
	UT_sint32 xDIB = (UT_sint32)((double)xDU * fDibScaleFactorX);
	UT_sint32 yDIB = (UT_sint32)((double)yDU * fDibScaleFactorY);
	
	if(xDIB < 0)
	{
		xDIB = 0;
	}
	if(yDIB < 0)
	{
		yDIB = 0;
	}
	if(xDIB >= dW)
	{
		xDIB = dW - 1;
	}
	if(yDIB >= dH)
	{
		yDIB = dH - 1;
	}

	if(heightDIB > dH)
	{
		heightDIB = dH;
	}
	if(widthDIB > dW)
	{
		widthDIB = dW;
	}
	if(xDIB + widthDIB > dW)
	{
		widthDIB = dW - xDIB;
	}
	if(yDIB + heightDIB > dH)
	{
		heightDIB = dH - yDIB;
	}
	if(widthDIB < 1)
	{
		if (xDIB >= dW)
			xDIB = dW - 1;
		widthDIB = 1;
	}
	if(heightDIB < 1)
	{
		if (yDIB >= dH)
			yDIB = dH - 1;
		heightDIB = 1;
	}
	
	UT_String sName("");
	getName(sName);
    UT_String sSub("");
	UT_String_sprintf(sSub,"_segment_%d_%d_%d_%d",xDIB,yDIB,widthDIB,heightDIB);
	sName += sSub;
	GR_Win32Image * pImage = new GR_Win32Image(sName.c_str());

	UT_return_val_if_fail( pImage, nullptr );
	
	// now allocate memory -- mostly copied from convertFromBuffer()
	if (widthDIB <= 0 || heightDIB <= 0 || bpp == 0)
	{
		delete pImage;
		return nullptr;
	}
	uint64_t bytesInRow = static_cast<uint64_t>(widthDIB) * static_cast<uint64_t>(bpp);
	if (bytesInRow % 4ULL)
		bytesInRow += (4ULL - (bytesInRow % 4ULL));
	if (bytesInRow > UINT32_MAX || static_cast<uint64_t>(heightDIB) > (UINT32_MAX - sizeof(BITMAPINFOHEADER)) / bytesInRow)
	{
		delete pImage;
		return nullptr;
	}
	const UT_uint32 iBytesInRow = static_cast<UT_uint32>(bytesInRow);
	const size_t totalBytes = sizeof(BITMAPINFOHEADER) + static_cast<size_t>(heightDIB) * static_cast<size_t>(iBytesInRow);

	pImage->m_pDIB = (BITMAPINFO*) g_try_malloc(totalBytes);
	if (!pImage->m_pDIB)
	{
		delete pImage;
		return nullptr;
	}
	pImage->m_bHasAlpha = m_bHasAlpha;

	// simply copy the base header
	memcpy(pImage->m_pDIB, m_pDIB, sizeof(BITMAPINFOHEADER));

	// now set the image size ...
	pImage->setDisplaySize(widthDU, heightDU);
	pImage->m_pDIB->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	pImage->m_pDIB->bmiHeader.biClrUsed = 0;
	pImage->m_pDIB->bmiHeader.biWidth = widthDIB;
	pImage->m_pDIB->bmiHeader.biHeight = heightDIB;
	pImage->m_pDIB->bmiHeader.biSizeImage = 0;

	// now copy the bitmap bits
	// the rows in both maps are/need to be padded to 4-bytes
	// NB: in bottom-up DIBs lines are numbered from bottom up, while in top-down DIBs
	// (biHeight < 0) lines are numbered from top to bottom. Output is always bottom-up.

	// how wide is a row in the orignal ?
	UT_uint32 iOrigRowBytes = dW * bpp;
	if(iOrigRowBytes%4)
		iOrigRowBytes += (4 - iOrigRowBytes%4);

	// what are the coords in the orginal we want?
	UT_uint32 iByteWidth = widthDIB * bpp;
	UT_uint32 iLeft = xDIB * bpp;
	UT_uint32 iRight = iLeft + iByteWidth;
	UT_uint32 iRightPadded = iRight + (iBytesInRow - iByteWidth);

	const UT_uint32 nColors = m_pDIB->bmiHeader.biClrUsed
		? m_pDIB->bmiHeader.biClrUsed
		: (m_pDIB->bmiHeader.biBitCount <= 8 ? (1u << m_pDIB->bmiHeader.biBitCount) : 0);
	const UT_uint32 iSizeOfColorData = nColors * sizeof(RGBQUAD);
	UT_Byte * pBits1 = ((UT_Byte*)m_pDIB) + m_pDIB->bmiHeader.biSize + iSizeOfColorData;
	UT_Byte * pBits2 = ((UT_Byte*)pImage->m_pDIB) + sizeof(BITMAPINFOHEADER);

	for (UT_sint32 r = 0; r < heightDIB; r++)
	{
		const UT_uint32 iSrcRow = bTopDown
			? static_cast<UT_uint32>(yDIB + heightDIB - 1 - r)
			: static_cast<UT_uint32>(dH - yDIB - heightDIB + r);
		memcpy(pBits2, pBits1 + iSrcRow * iOrigRowBytes + iLeft, iByteWidth);
		pBits2 += iByteWidth;
		
		// now the padding ...
		for(UT_uint32 iPad = iRight; iPad < iRightPadded; iPad++, pBits2++)
		{
			*pBits2 = 0;
		}
	}
	
	return static_cast<GR_Image *>(pImage);
}

bool GR_Win32Image::_convertFromPNG(const UT_ConstByteBufPtr& pBB, UT_sint32 iDisplayWidth, UT_sint32 iDisplayHeight)
{
	png_structp png_ptr;
	png_infop info_ptr;
	png_uint_32 width, height;
	int bit_depth, color_type, interlace_type;

	png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, (void*) nullptr,
									 nullptr, nullptr);

	if (png_ptr == nullptr)
	{
		return false;
	}

	/* Allocate/initialize the memory for image information.  REQUIRED. */
	info_ptr = png_create_info_struct(png_ptr);
	if (info_ptr == nullptr)
	{
		png_destroy_read_struct(&png_ptr, (png_infopp)nullptr, (png_infopp)nullptr);
		return false;
	}

	/* Set error handling if you are using the setjmp/longjmp method (this is
	 * the normal method of doing things with libpng).  REQUIRED unless you
	 * set up your own error handlers in the png_create_read_struct() earlier.
	 */
	if (setjmp(png_jmpbuf(png_ptr)))
	{
		/* Free all of the memory associated with the png_ptr and info_ptr */
		png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)nullptr);
		clearPremultipliedBitmap();
		FREEP(m_pDIB);
		m_bHasAlpha = false;

		/* If we get here, we had a problem reading the file */
		return false;
	}

	struct _bb myBB;
	myBB.pBB = pBB;
	myBB.iCurPos = 0;
	
	png_set_read_fn(png_ptr, (void *)&myBB, _png_read);

	/* The call to png_read_info() gives us all of the information from the
	 * PNG file before the first IDAT (image data chunk).  REQUIRED
	 */
	png_read_info(png_ptr, info_ptr);

	png_get_IHDR(png_ptr, info_ptr, &width, &height, &bit_depth, &color_type,
				 &interlace_type, nullptr, nullptr);

	/* Extract multiple pixels with bit depths of 1, 2, and 4 from a single
	 * byte into separate bytes (useful for paletted and grayscale images).
	 */
	png_set_packing(png_ptr);

	/* Expand paletted colors into true RGB triplets */
	png_set_expand(png_ptr);

	/*  If we've got images with 16 bits per channel, we don't need that
		much precision.  We'll do fine with 8 bits per channel */
	png_set_strip_16(png_ptr);

	/*  For simplicity, treat grayscale as RGB */
	png_set_gray_to_rgb(png_ptr);

	/*
	  Keep a straight BGRA buffer when the file has an alpha channel or a
	  transparency chunk. Opaque files stay 24-bit.
	*/
	const bool hasAlpha = ((color_type & PNG_COLOR_MASK_ALPHA) != 0)
		|| (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS) != 0);
	if (!hasAlpha)
		png_set_strip_alpha(png_ptr);

	/*  We want libpng to deinterlace the image for us */
	UT_uint32 iInterlacePasses = png_set_interlace_handling(png_ptr);

	/* flip the RGB pixels to BGR (or RGBA to BGRA) */
	png_set_bgr(png_ptr);

	if (width == 0 || height == 0 || width > 16384 || height > 16384)
	{
		png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)nullptr);
		return false;
	}

	const size_t bytesPerPixel = hasAlpha ? 4 : 3;
	size_t iBytesInRow = (size_t)width * bytesPerPixel;
	if (iBytesInRow % 4)
	{
		iBytesInRow += (4 - (iBytesInRow % 4));
	}
	const size_t totalImageBytes = (size_t)height * iBytesInRow;
	if (totalImageBytes > 0x7fffffffu - sizeof(BITMAPINFOHEADER))
	{
		png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)nullptr);
		return false;
	}

	clearPremultipliedBitmap();
	FREEP(m_pDIB);
	m_pDIB = (BITMAPINFO*) g_try_malloc(sizeof(BITMAPINFOHEADER) + totalImageBytes);
	if (!m_pDIB)
	{
		png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)nullptr);
		return false;
	}

	/*
	  Note that we do NOT create a DIB of iDisplayWidth,iDisplayHeight, since
	  DIBs can be stretched automatically by the Win32 API.  So we simply remember
	  the display size for drawing later.
	*/

	setDisplaySize(iDisplayWidth, iDisplayHeight);

	m_pDIB->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	m_pDIB->bmiHeader.biWidth = width;
	m_pDIB->bmiHeader.biHeight = height;
	m_pDIB->bmiHeader.biPlanes = 1;
	m_pDIB->bmiHeader.biBitCount = hasAlpha ? 32 : 24;
	m_bHasAlpha = hasAlpha;
	m_pDIB->bmiHeader.biCompression = BI_RGB;
	m_pDIB->bmiHeader.biSizeImage = 0;
	m_pDIB->bmiHeader.biXPelsPerMeter = 0;
	m_pDIB->bmiHeader.biYPelsPerMeter = 0;
	m_pDIB->bmiHeader.biClrUsed = 0;
	m_pDIB->bmiHeader.biClrImportant = 0;

	UT_Byte* pBits = ((unsigned char*) m_pDIB) + m_pDIB->bmiHeader.biSize;

	for (; iInterlacePasses; iInterlacePasses--)
	{
		for (UT_uint32 iRow = 0; iRow < height; iRow++)
		{
			UT_Byte* pRow = pBits + (height - iRow - 1) * iBytesInRow;

			png_read_rows(png_ptr, &pRow, nullptr, 1);
		}
	}

	/* read rest of file, and get additional chunks in info_ptr - REQUIRED */
	png_read_end(png_ptr, info_ptr);

	/* clean up after the read, and g_free any memory allocated - REQUIRED */
	png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)nullptr);

	return true;
}

bool GR_Win32Image::_convertFromJPEG(const UT_ConstByteBufPtr& pBB, UT_sint32 iDisplayWidth, UT_sint32 iDisplayHeight)
{
	UT_sint32 iImageWidth;
	UT_sint32 iImageHeight;

	// Get the size of the jpeg image. This is a bit of a performance
	// issue, as it starts decoding the jpeg (though it does not actually decode it)
	// while we also do that in UT_JPEG_getRGBData below.
	// This however allows us to decode the image data directly into the DIB we
	// create below, which saves us a potentially huge memory copy.
	if (!UT_JPEG_getDimensions(pBB, iImageWidth, iImageHeight))
		return false;
	if (iImageWidth <= 0 || iImageHeight <= 0 || iImageWidth > 16384 || iImageHeight > 16384)
		return false;

	size_t iBytesInRow = (size_t)iImageWidth * 3;
	if (iBytesInRow % 4)
	{
		iBytesInRow += (4 - (iBytesInRow % 4));
	}
	const size_t totalImageBytes = (size_t)iImageHeight * iBytesInRow;
	if (totalImageBytes > 0x7fffffffu - sizeof(BITMAPINFOHEADER))
		return false;

	clearPremultipliedBitmap();
	FREEP(m_pDIB);
	m_pDIB = (BITMAPINFO*) g_try_malloc(sizeof(BITMAPINFOHEADER) + totalImageBytes);
	if (!m_pDIB)
		return false;

	/*
	  Note that we do NOT create a DIB of iDisplayWidth,iDisplayHeight, since
	  DIBs can be stretched automatically by the Win32 API.  So we simply remember
	  the display size for drawing later.
	*/

	setDisplaySize(iDisplayWidth, iDisplayHeight);

	m_pDIB->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	m_pDIB->bmiHeader.biWidth = iImageWidth;
	m_pDIB->bmiHeader.biHeight = iImageHeight;
	m_pDIB->bmiHeader.biPlanes = 1;
	m_pDIB->bmiHeader.biBitCount = 24;
	m_bHasAlpha = false;
	m_pDIB->bmiHeader.biCompression = BI_RGB;
	m_pDIB->bmiHeader.biSizeImage = 0;
	m_pDIB->bmiHeader.biXPelsPerMeter = 0;
	m_pDIB->bmiHeader.biYPelsPerMeter = 0;
	m_pDIB->bmiHeader.biClrUsed = 0;
	m_pDIB->bmiHeader.biClrImportant = 0;

	UT_Byte* pBuf = ((unsigned char*) m_pDIB) + m_pDIB->bmiHeader.biSize;
	
	if (!UT_JPEG_getRGBData(pBB, pBuf, iBytesInRow, true, true))
	{
		FREEP(m_pDIB);
		return false;
	}
	
	return true;
}
