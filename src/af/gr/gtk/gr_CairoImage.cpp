/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode:t; -*- */
/* AbiWord
 * Copyright (C) 2008 Dominic Lachowicz
 * Copryight (C) 2023 Hubert Figuière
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

#include "gr_CairoImage.h"
#include "gr_UnixImage.h"
#include "ut_assert.h"
#include "ut_bytebuf.h"
#include "ut_debugmsg.h"
#include "gr_CairoGraphics.h"

#include <stdlib.h>
#include <math.h>

GR_RSVGVectorImage::GR_RSVGVectorImage(const char* name) 
	: GR_CairoVectorImage(),
	  m_data(new UT_ByteBuf),
	  m_graphics(nullptr),
	  m_surface(nullptr),
	  m_image_surface(nullptr),
	  m_svg(nullptr),
	  m_scaleX(1.0), 
	  m_scaleY(1.0), 
	  m_needsNewSurface(false),
	  m_rasterImage(nullptr)
{
	if (name)
		{
			setName(name);
		}
	else
		{
			setName("SVGImage");
		}
}

GR_RSVGVectorImage::~GR_RSVGVectorImage()
{
	reset();
}

bool GR_RSVGVectorImage::convertToBuffer(UT_ConstByteBufPtr & pBB) const
{
	UT_ByteBufPtr bb(new UT_ByteBuf);

	bool bCopied = bb->append(m_data->getPointer(0), m_data->getLength());

	if (bCopied) {
		pBB = bb;
	}

	return bCopied;
}

bool GR_RSVGVectorImage::convertFromBuffer(const UT_ConstByteBufPtr & pBB,
                                           const std::string& /*mimetype*/,
										   UT_sint32 iDisplayWidth,
										   UT_sint32 iDisplayHeight) {
	reset();

	m_data->append(pBB->getPointer(0), pBB->getLength());

	bool forceScale = (iDisplayWidth != -1 && iDisplayHeight != -1);

	gboolean result;

	m_svg = rsvg_handle_new();

	GInputStream* stream = g_memory_input_stream_new_from_data(pBB->getPointer(0), pBB->getLength(), nullptr);
	result = rsvg_handle_read_stream_sync(m_svg, stream, nullptr, nullptr);
	g_object_unref(stream);
	if (!result) {
		g_object_unref(G_OBJECT(m_svg));
		m_svg = nullptr;

		return false;
	}

	double width = 0.0;
	double height = 0.0;
	rsvg_handle_get_intrinsic_size_in_pixels(m_svg, &width, &height);
	m_size.height = round(height);
	m_size.width = round(width);

	if (!forceScale)
		setupScale(m_size.width, m_size.height);
	else
		setupScale(iDisplayWidth, iDisplayHeight);

	return true;
}

void GR_RSVGVectorImage::cairoSetSource(cairo_t *cr)
{
	createImageSurface();
	if (m_image_surface == nullptr)
    {
		return;
	}

	cairo_set_source_surface(cr, m_image_surface, 0, 0);
}

void GR_RSVGVectorImage::scaleImageTo(GR_Graphics * pG, const UT_Rect & rec)
{	
	setupScale(pG->tdu(rec.width), pG->tdu(rec.height));
}

void GR_RSVGVectorImage::reset() 
{
	m_data->truncate(0);
	if (m_svg) 
	{
		g_object_unref(G_OBJECT(m_svg));
		m_svg = nullptr;
	}
	
	if (m_surface) 
    {
		cairo_surface_destroy(m_surface);
		m_surface = nullptr;
	}

	if (m_image_surface) {
		cairo_surface_destroy(m_image_surface);
		m_image_surface = nullptr;
	}
	
	m_scaleX = m_scaleY = 1.0;
	m_graphics = nullptr;
	m_needsNewSurface = false;
	memset(&m_size, 0, sizeof(RsvgDimensionData));
	DELETEP(m_rasterImage);
}

void GR_RSVGVectorImage::setupScale(UT_sint32 w, UT_sint32 h) {
	if (w == getDisplayWidth() && h == getDisplayHeight() && m_image_surface != nullptr && !m_needsNewSurface)
		return;

	setDisplaySize(w, h);
	
	m_scaleX = (m_size.width > 0) ? ((double)w / m_size.width) : 1.0;
	m_scaleY = (m_size.height > 0) ? ((double)h / m_size.height) : 1.0;
	
	m_needsNewSurface = true;
}

void GR_RSVGVectorImage::renderToSurface(cairo_surface_t* surf) {
	cairo_t* cr = cairo_create(surf);
	cairo_scale(cr, m_scaleX, m_scaleY);
	RsvgRectangle rect = { 0, 0, (double)m_size.width, (double)m_size.height };
	rsvg_handle_render_document(m_svg, cr, &rect, nullptr);
	//
	// Setup Raster Image too
	//
	UT_String name;
	getName(name);
	DELETEP(m_rasterImage);
	// librsvg 2.59 reports a GError. Ubuntu 24.04 still ships 2.58, whose
	// rsvg_handle_get_pixbuf remains the available call.
#if defined(LIBRSVG_CHECK_VERSION) && LIBRSVG_CHECK_VERSION(2, 59, 0)
	GdkPixbuf *pixbuf = rsvg_handle_get_pixbuf_and_error(m_svg, nullptr);
#else
	GdkPixbuf *pixbuf = rsvg_handle_get_pixbuf(m_svg);
#endif
	m_rasterImage = new GR_UnixImage(name.c_str(), pixbuf);
	m_rasterImage->scale(getDisplayWidth(), getDisplayHeight());
	cairo_destroy(cr);
}

void GR_RSVGVectorImage::renderToCairo(cairo_t* cr) {
	cairo_scale(cr, m_scaleX, m_scaleY);
	RsvgRectangle rect = { 0, 0, (double)m_size.width, (double)m_size.height };
	rsvg_handle_render_document(m_svg, cr, &rect, nullptr);
	cairo_new_path(cr);
}

void GR_RSVGVectorImage::createImageSurface() {
	if (!m_needsNewSurface && m_image_surface != nullptr)
		return;

	if (m_image_surface != nullptr)
    { // get rid of any previous surface
		cairo_surface_destroy(m_image_surface);
		m_image_surface = nullptr;
	}

	m_image_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
											   getDisplayWidth(),
											   getDisplayHeight());

	renderToSurface(m_image_surface);
	m_needsNewSurface = false;
}

void GR_RSVGVectorImage::createSurface(cairo_t* cairo) {
	if (!m_needsNewSurface && m_surface != nullptr && cairo == m_graphics)
		return; // already have a similar surface for this graphics at this size
	
	if (m_surface != nullptr) { // get rid of any previous surface
		cairo_surface_destroy(m_surface);
		m_surface = nullptr;
	}
	
	m_surface = cairo_surface_create_similar(cairo_get_target(cairo), 
										   CAIRO_CONTENT_COLOR_ALPHA,
										   getDisplayWidth(),
										   getDisplayHeight());
	m_graphics = cairo;
	
	// render to the similar surface once. blit subsequently.
	renderToSurface(m_surface);
	createImageSurface();
}

bool GR_RSVGVectorImage::hasAlpha(void) const
{
	return true; // assume that any SVG could contain an alpha channel
}

bool GR_RSVGVectorImage::isTransparentAt(UT_sint32 x, UT_sint32 y)
{
	if(!hasAlpha())
	{
		return false;
	}

	if (!m_image_surface)
		createImageSurface();
	UT_return_val_if_fail(m_image_surface,false);
	UT_return_val_if_fail(cairo_image_surface_get_format(m_image_surface) == CAIRO_FORMAT_ARGB32, false);

	UT_sint32 iRowStride = cairo_image_surface_get_stride(m_image_surface);
	UT_sint32 iWidth = cairo_image_surface_get_width(m_image_surface);
	UT_sint32 iHeight = cairo_image_surface_get_height(m_image_surface);
	UT_ASSERT(iRowStride/iWidth == 4);
	UT_return_val_if_fail((x>= 0) && (x < iWidth), false);
	UT_return_val_if_fail((y>= 0) && (y < iHeight), false);

	guchar * pData = cairo_image_surface_get_data(m_image_surface);
	UT_sint32 iOff = iRowStride*y;
	// CAIRO_FORMAT_ARGB32 is native-endian 0xAARRGGBB: alpha is the high byte.
	const guchar * pixel = pData + iOff + x * 4;
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
	guchar alpha = pixel[0];
#else
	guchar alpha = pixel[3];
#endif
	if(alpha == 0)
	{
		return true;
	}
	return false;
}

GR_Image *GR_RSVGVectorImage::createImageSegment(GR_Graphics * pG, const UT_Rect & rec)
{
#if 1
	// we need createImageSegment for converting inline images to positioned images via the context menu and for drawing on background images

	// TODO: can we draw the RsvgHandle to a cairo SVG surface, clip it, and return a new GR_RSVGVectorImage?
	// TODO: or do we just rasterize it?

	// For now we rasterize it
	if(!m_rasterImage || m_needsNewSurface)
	{
		createImageSurface();
	}
	return m_rasterImage->createImageSegment(pG, rec);
#else
	return nullptr;
#endif
}
