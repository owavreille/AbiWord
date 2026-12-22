/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiWord
 * Copyright (C) 2026 AbiSource, Inc.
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

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "ie_impGraphic_Metafile.h"

#include "fg_GraphicRaster.h"
#include "ut_bytebuf.h"
#include "ut_debugmsg.h"

#include <png.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace {

constexpr UT_uint32 kMaxMetafileBytes = 64u * 1024u * 1024u;
constexpr int kMaxRasterEdge = 4096;
constexpr int kRasterScale = 3;
constexpr int kMaxPenPixels = 64;
constexpr UT_uint32 kMaxPolyPoints = 100000;

#ifdef TOOLKIT_WIN
static const UT_Confidence_t s_metafileConfidence = UT_CONFIDENCE_SOSO;
#else
static const UT_Confidence_t s_metafileConfidence = UT_CONFIDENCE_PERFECT;
#endif

static IE_SuffixConfidence s_suffixConfidence[] = {
	{ "emf", s_metafileConfidence },
	{ "wmf", s_metafileConfidence },
	{ "", UT_CONFIDENCE_ZILCH }
};

static IE_MimeConfidence s_mimeConfidence[] = {
	{ IE_MIME_MATCH_FULL, "image/emf", s_metafileConfidence },
	{ IE_MIME_MATCH_FULL, "image/x-emf", s_metafileConfidence },
	{ IE_MIME_MATCH_FULL, "image/wmf", s_metafileConfidence },
	{ IE_MIME_MATCH_FULL, "image/x-wmf", s_metafileConfidence },
	{ IE_MIME_MATCH_BOGUS, "", UT_CONFIDENCE_ZILCH }
};

static bool abi_is_emf(const UT_Byte * data, UT_uint32 len)
{
	if (!data || len < 88)
		return false;
	const UT_uint32 type = static_cast<UT_uint32>(data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24));
	const UT_uint32 size = static_cast<UT_uint32>(data[4] | (data[5] << 8) | (data[6] << 16) | (data[7] << 24));
	return type == 1 && size >= 88 && size <= len && std::memcmp(data + 40, " EMF", 4) == 0;
}

static bool abi_is_wmf(const UT_Byte * data, UT_uint32 len)
{
	if (!data || len < 18)
		return false;
	if (data[0] == 0xD7 && data[1] == 0xCD && data[2] == 0xC6 && data[3] == 0x9A)
		return len >= 40;
	const UT_uint16 type = static_cast<UT_uint16>(data[0] | (data[1] << 8));
	const UT_uint16 headerSize = static_cast<UT_uint16>(data[2] | (data[3] << 8));
	return (type == 1 || type == 2) && headerSize == 9;
}

static UT_sint32 abi_i32(const UT_Byte * p, UT_uint32 off)
{
	return static_cast<UT_sint32>(p[off] | (p[off + 1] << 8) | (p[off + 2] << 16) | (p[off + 3] << 24));
}

static UT_uint32 abi_u32(const UT_Byte * p, UT_uint32 off)
{
	return static_cast<UT_uint32>(p[off] | (p[off + 1] << 8) | (p[off + 2] << 16) | (p[off + 3] << 24));
}

static UT_sint16 abi_i16(const UT_Byte * p, UT_uint32 off)
{
	return static_cast<UT_sint16>(p[off] | (p[off + 1] << 8));
}

static UT_uint16 abi_u16(const UT_Byte * p, UT_uint32 off)
{
	return static_cast<UT_uint16>(p[off] | (p[off + 1] << 8));
}

struct PointD {
	double x;
	double y;
};

struct GdiObject {
	enum Kind { Brush, Pen } kind;
	UT_Byte r, g, b;
	int style; // brush: 0 solid, 1 null; pen: width, 0 = null
};

class MetafileRasterizer {
public:
	bool renderEmf(const UT_Byte * data, UT_uint32 len);
	bool renderWmf(const UT_Byte * data, UT_uint32 len);
	bool writePng(UT_ByteBuf & out) const;
	int width() const { return m_width; }
	int height() const { return m_height; }

private:
	bool initCanvas(int left, int top, int right, int bottom);
	void mapPoint(double x, double y, double & dx, double & dy) const;
	PointD toPixel(double x, double y) const;
	void setPixel(int x, int y, UT_Byte r, UT_Byte g, UT_Byte b, UT_Byte a = 255);
	bool clipContains(double x, double y) const;
	bool pathContains(const std::vector<std::vector<PointD>> & polys, double x, double y, bool winding) const;
	void fillPolys(const std::vector<std::vector<PointD>> & polys, UT_Byte r, UT_Byte g, UT_Byte b, bool winding);
	void strokePolys(const std::vector<std::vector<PointD>> & polys, UT_Byte r, UT_Byte g, UT_Byte b, int width);
	void flattenCubic(const PointD & p0, const PointD & p1, const PointD & p2, const PointD & p3, std::vector<PointD> & out) const;
	void ensureSubpath();
	void closeFigure();
	void selectObject(UT_uint32 handle);
	void createBrush(UT_uint32 handle, UT_uint32 style, UT_uint32 color);
	void createPen(UT_uint32 handle, UT_uint32 style, int width, UT_uint32 color);
	void blitDib(const UT_Byte * rec, UT_uint32 size, bool stretch);
	void blitDibBits(int xDest, int yDest, int cxDest, int cyDest,
					 int xSrc, int ySrc, int cxSrc, int cySrc,
					 const UT_Byte * bmi, UT_uint32 cbBmi,
					 const UT_Byte * bits, UT_uint32 cbBits);
	void blitPackedDib(int xDest, int yDest, int cxDest, int cyDest,
					   int xSrc, int ySrc, int cxSrc, int cySrc,
					   const UT_Byte * dib, UT_uint32 cbDib);
	void drawLogicalPoly(const std::vector<PointD> & logical, bool polygon, bool bezier);
	void handleEmfRecord(UT_uint32 type, const UT_Byte * rec, UT_uint32 size);
	void handleWmfRecord(UT_uint16 func, const UT_Byte * rec, UT_uint32 size);
	void saveDc();
	void restoreDc();
	void drawBox(int left, int top, int right, int bottom, bool ellipse);

	struct DcState {
		double winOrgX = 0, winOrgY = 0, winExtX = 1, winExtY = 1;
		double viewOrgX = 0, viewOrgY = 0, viewExtX = 1, viewExtY = 1;
		double curX = 0, curY = 0;
		double m11 = 1, m12 = 0, m21 = 0, m22 = 1, dx = 0, dy = 0;
		int mapMode = 1;
		int fillMode = 1;
		UT_uint32 brushHandle = 0x80000000;
		UT_uint32 penHandle = 0x80000007;
		bool inPath = false;
		std::vector<std::vector<PointD>> path;
		std::vector<PointD> * sub = nullptr;
		std::vector<std::vector<PointD>> clip;
		bool hasClip = false;
	};

	std::vector<UT_Byte> m_pixels;
	int m_width = 0;
	int m_height = 0;
	int m_left = 0;
	int m_top = 0;
	int m_scale = kRasterScale;
	DcState m_dc;
	std::vector<DcState> m_stack;
	std::map<UT_uint32, GdiObject> m_objects;
	std::vector<UT_uint32> m_wmfSlots;
	UT_uint32 m_wmfNextHandle = 0x10000;
	UT_uint32 allocWmfSlot(UT_uint32 handleHint);
};

bool MetafileRasterizer::initCanvas(int left, int top, int right, int bottom)
{
	if (right < left)
		std::swap(left, right);
	if (bottom < top)
		std::swap(top, bottom);
	const std::int64_t w64 = static_cast<std::int64_t>(right) - static_cast<std::int64_t>(left) + 1;
	const std::int64_t h64 = static_cast<std::int64_t>(bottom) - static_cast<std::int64_t>(top) + 1;
	if (w64 <= 0 || h64 <= 0)
		return false;
	int w = static_cast<int>(std::min<std::int64_t>(w64, kMaxRasterEdge));
	int h = static_cast<int>(std::min<std::int64_t>(h64, kMaxRasterEdge));
	m_scale = kRasterScale;
	while ((w * m_scale > kMaxRasterEdge || h * m_scale > kMaxRasterEdge) && m_scale > 1)
		--m_scale;
	m_left = left;
	m_top = top;
	m_width = std::max(1, w * m_scale);
	m_height = std::max(1, h * m_scale);
	m_pixels.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height) * 4, 255);
	return true;
}

void MetafileRasterizer::mapPoint(double x, double y, double & dx, double & dy) const
{
	const double wx = m_dc.m11 * x + m_dc.m21 * y + m_dc.dx;
	const double wy = m_dc.m12 * x + m_dc.m22 * y + m_dc.dy;
	const double winExtX = m_dc.winExtX == 0.0 ? 1.0 : m_dc.winExtX;
	const double winExtY = m_dc.winExtY == 0.0 ? 1.0 : m_dc.winExtY;
	dx = (wx - m_dc.winOrgX) * m_dc.viewExtX / winExtX + m_dc.viewOrgX;
	dy = (wy - m_dc.winOrgY) * m_dc.viewExtY / winExtY + m_dc.viewOrgY;
}

PointD MetafileRasterizer::toPixel(double x, double y) const
{
	double dx = 0, dy = 0;
	mapPoint(x, y, dx, dy);
	return { (dx - m_left) * m_scale, (dy - m_top) * m_scale };
}

void MetafileRasterizer::setPixel(int x, int y, UT_Byte r, UT_Byte g, UT_Byte b, UT_Byte a)
{
	if (x < 0 || y < 0 || x >= m_width || y >= m_height)
		return;
	UT_Byte * p = &m_pixels[(static_cast<size_t>(y) * m_width + x) * 4];
	if (a >= 255)
	{
		p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
		return;
	}
	const int ia = 255 - a;
	p[0] = static_cast<UT_Byte>((r * a + p[0] * ia) / 255);
	p[1] = static_cast<UT_Byte>((g * a + p[1] * ia) / 255);
	p[2] = static_cast<UT_Byte>((b * a + p[2] * ia) / 255);
	p[3] = 255;
}

bool MetafileRasterizer::pathContains(const std::vector<std::vector<PointD>> & polys, double x, double y, bool winding) const
{
	if (!winding)
	{
		bool inside = false;
		for (const auto & poly : polys)
		{
			const size_t n = poly.size();
			if (n < 3)
				continue;
			size_t j = n - 1;
			for (size_t i = 0; i < n; ++i)
			{
				const double yi = poly[i].y, yj = poly[j].y;
				if ((yi > y) != (yj > y))
				{
					const double xint = (poly[j].x - poly[i].x) * (y - yi) / (yj - yi) + poly[i].x;
					if (x < xint)
						inside = !inside;
				}
				j = i;
			}
		}
		return inside;
	}

	int wn = 0;
	for (const auto & poly : polys)
	{
		const size_t n = poly.size();
		if (n < 3)
			continue;
		size_t j = n - 1;
		for (size_t i = 0; i < n; ++i)
		{
			const double yi = poly[i].y, yj = poly[j].y;
			if (yi <= y)
			{
				if (yj > y && (poly[j].x - poly[i].x) * (y - yi) - (x - poly[i].x) * (yj - yi) > 0)
					++wn;
			}
			else if (yj <= y && (poly[j].x - poly[i].x) * (y - yi) - (x - poly[i].x) * (yj - yi) < 0)
			{
				--wn;
			}
			j = i;
		}
	}
	return wn != 0;
}

bool MetafileRasterizer::clipContains(double x, double y) const
{
	if (!m_dc.hasClip)
		return true;
	return pathContains(m_dc.clip, x, y, true);
}

void MetafileRasterizer::fillPolys(const std::vector<std::vector<PointD>> & polys, UT_Byte r, UT_Byte g, UT_Byte b, bool winding)
{
	if (polys.empty() || m_pixels.empty())
		return;
	double minx = 1e9, miny = 1e9, maxx = -1e9, maxy = -1e9;
	for (const auto & poly : polys)
	{
		for (const auto & p : poly)
		{
			minx = std::min(minx, p.x); miny = std::min(miny, p.y);
			maxx = std::max(maxx, p.x); maxy = std::max(maxy, p.y);
		}
	}
	const int x0 = std::max(0, static_cast<int>(std::floor(minx)));
	const int y0 = std::max(0, static_cast<int>(std::floor(miny)));
	const int x1 = std::min(m_width - 1, static_cast<int>(std::ceil(maxx)));
	const int y1 = std::min(m_height - 1, static_cast<int>(std::ceil(maxy)));
	struct Hit {
		double x;
		int dir;
	};
	std::vector<Hit> hits;
	for (int y = y0; y <= y1; ++y)
	{
		const double py = y + 0.5;
		hits.clear();
		for (const auto & poly : polys)
		{
			const size_t n = poly.size();
			if (n < 2)
				continue;
			size_t j = n - 1;
			for (size_t i = 0; i < n; ++i)
			{
				const double yi = poly[i].y, yj = poly[j].y;
				if ((yi > py) != (yj > py))
				{
					const double xint = (poly[j].x - poly[i].x) * (py - yi) / (yj - yi) + poly[i].x;
					hits.push_back({ xint, (yj > yi) ? 1 : -1 });
				}
				j = i;
			}
		}
		if (hits.size() < 2)
			continue;
		std::sort(hits.begin(), hits.end(), [](const Hit & a, const Hit & b) { return a.x < b.x; });
		auto fillSpan = [&](double left, double right) {
			const int xa = std::max(x0, static_cast<int>(std::ceil(left - 0.5)));
			const int xb = std::min(x1, static_cast<int>(std::floor(right - 0.5)));
			for (int x = xa; x <= xb; ++x)
			{
				if (clipContains(x + 0.5, py))
					setPixel(x, y, r, g, b);
			}
		};
		if (!winding)
		{
			for (size_t i = 0; i + 1 < hits.size(); i += 2)
				fillSpan(hits[i].x, hits[i + 1].x);
		}
		else
		{
			int wn = 0;
			for (size_t i = 0; i + 1 < hits.size(); ++i)
			{
				wn += hits[i].dir;
				if (wn != 0)
					fillSpan(hits[i].x, hits[i + 1].x);
			}
		}
	}
}

void MetafileRasterizer::strokePolys(const std::vector<std::vector<PointD>> & polys, UT_Byte r, UT_Byte g, UT_Byte b, int width)
{
	if (width <= 0)
		return;
	const int rad = std::min(kMaxPenPixels, std::max(1, width));
	const double minX = -static_cast<double>(rad);
	const double minY = -static_cast<double>(rad);
	const double maxX = static_cast<double>(m_width + rad);
	const double maxY = static_cast<double>(m_height + rad);
	const int maxSteps = std::max(1, m_width + m_height + 2 * rad + 2);
	for (const auto & poly : polys)
	{
		for (size_t i = 1; i < poly.size(); ++i)
		{
			const PointD a = poly[i - 1];
			const PointD c = poly[i];
			if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(c.x) || !std::isfinite(c.y))
				continue;
			const double segDx = c.x - a.x;
			const double segDy = c.y - a.y;
			double t0 = 0.0, t1 = 1.0;
			auto clipEdge = [&](double p, double q) -> bool {
				if (p == 0.0)
					return q >= 0.0;
				const double u = q / p;
				if (p < 0.0)
				{
					if (u > t1) return false;
					if (u > t0) t0 = u;
				}
				else
				{
					if (u < t0) return false;
					if (u < t1) t1 = u;
				}
				return true;
			};
			if (!clipEdge(-segDx, a.x - minX) || !clipEdge(segDx, maxX - a.x)
				|| !clipEdge(-segDy, a.y - minY) || !clipEdge(segDy, maxY - a.y))
				continue;
			const double x0 = a.x + segDx * t0;
			const double y0 = a.y + segDy * t0;
			const double dx = segDx * (t1 - t0);
			const double dy = segDy * (t1 - t0);
			const double len = std::hypot(dx, dy);
			if (!std::isfinite(len))
				continue;
			const int steps = std::min(maxSteps, std::max(1, static_cast<int>(std::ceil(len))));
			for (int s = 0; s <= steps; ++s)
			{
				const double t = static_cast<double>(s) / steps;
				const int cx = static_cast<int>(std::lround(x0 + dx * t));
				const int cy = static_cast<int>(std::lround(y0 + dy * t));
				for (int oy = -rad; oy <= rad; ++oy)
					for (int ox = -rad; ox <= rad; ++ox)
						if (ox * ox + oy * oy <= rad * rad && clipContains(cx + ox + 0.5, cy + oy + 0.5))
							setPixel(cx + ox, cy + oy, r, g, b);
			}
		}
	}
}

void MetafileRasterizer::flattenCubic(const PointD & p0, const PointD & p1, const PointD & p2, const PointD & p3, std::vector<PointD> & out) const
{
	if (out.size() >= 65536)
		return;
	constexpr int n = 8;
	for (int i = 1; i <= n; ++i)
	{
		const double t = static_cast<double>(i) / n;
		const double u = 1.0 - t;
		out.push_back({
			u*u*u*p0.x + 3*u*u*t*p1.x + 3*u*t*t*p2.x + t*t*t*p3.x,
			u*u*u*p0.y + 3*u*u*t*p1.y + 3*u*t*t*p2.y + t*t*t*p3.y
		});
	}
}

void MetafileRasterizer::ensureSubpath()
{
	if (!m_dc.sub)
	{
		if (m_dc.path.size() >= 4096)
			return;
		m_dc.path.push_back({ toPixel(m_dc.curX, m_dc.curY) });
		m_dc.sub = &m_dc.path.back();
	}
}

void MetafileRasterizer::closeFigure()
{
	if (m_dc.sub && m_dc.sub->size() > 1)
		m_dc.sub->push_back(m_dc.sub->front());
}

void MetafileRasterizer::selectObject(UT_uint32 handle)
{
	if (handle & 0x80000000u)
	{
		const UT_uint32 stock = handle & 0xffu;
		if (stock <= 5)
			m_dc.brushHandle = handle;
		else
			m_dc.penHandle = handle;
		return;
	}
	auto it = m_objects.find(handle);
	if (it == m_objects.end())
		return;
	if (it->second.kind == GdiObject::Brush)
		m_dc.brushHandle = handle;
	else
		m_dc.penHandle = handle;
}

void MetafileRasterizer::createBrush(UT_uint32 handle, UT_uint32 style, UT_uint32 color)
{
	GdiObject obj;
	obj.kind = GdiObject::Brush;
	obj.r = static_cast<UT_Byte>(color & 0xff);
	obj.g = static_cast<UT_Byte>((color >> 8) & 0xff);
	obj.b = static_cast<UT_Byte>((color >> 16) & 0xff);
	obj.style = (style == 1) ? 1 : 0;
	m_objects[handle] = obj;
}

UT_uint32 MetafileRasterizer::allocWmfSlot(UT_uint32 handleHint)
{
	for (size_t i = 0; i < m_wmfSlots.size(); ++i)
	{
		if (m_wmfSlots[i] == 0)
		{
			m_wmfSlots[i] = handleHint;
			return static_cast<UT_uint32>(i);
		}
	}
	m_wmfSlots.push_back(handleHint);
	return static_cast<UT_uint32>(m_wmfSlots.size() - 1);
}

void MetafileRasterizer::createPen(UT_uint32 handle, UT_uint32 style, int width, UT_uint32 color)
{
	GdiObject obj;
	obj.kind = GdiObject::Pen;
	obj.r = static_cast<UT_Byte>(color & 0xff);
	obj.g = static_cast<UT_Byte>((color >> 8) & 0xff);
	obj.b = static_cast<UT_Byte>((color >> 16) & 0xff);
	obj.style = ((style & 0x0fu) == 5) ? 0 : std::max(1, width);
	m_objects[handle] = obj;
}

static bool abi_brush_color(const std::map<UT_uint32, GdiObject> & objects, UT_uint32 handle, UT_Byte & r, UT_Byte & g, UT_Byte & b)
{
	if (handle & 0x80000000u)
	{
		switch (handle & 0xffu)
		{
		case 0: r = g = b = 255; return true;
		case 1: r = g = b = 192; return true;
		case 2: r = g = b = 128; return true;
		case 3: r = g = b = 64; return true;
		case 4: r = g = b = 0; return true;
		case 5: return false;
		default: r = g = b = 0; return true;
		}
	}
	auto it = objects.find(handle);
	if (it == objects.end() || it->second.kind != GdiObject::Brush || it->second.style == 1)
		return false;
	r = it->second.r; g = it->second.g; b = it->second.b;
	return true;
}

static bool abi_pen_color(const std::map<UT_uint32, GdiObject> & objects, UT_uint32 handle, UT_Byte & r, UT_Byte & g, UT_Byte & b, int & width)
{
	if (handle & 0x80000000u)
	{
		width = 1;
		switch (handle & 0xffu)
		{
		case 6: r = g = b = 255; return true;
		case 7: r = g = b = 0; return true;
		case 8: return false;
		default: r = g = b = 0; return true;
		}
	}
	auto it = objects.find(handle);
	if (it == objects.end() || it->second.kind != GdiObject::Pen || it->second.style <= 0)
		return false;
	r = it->second.r; g = it->second.g; b = it->second.b; width = it->second.style;
	return true;
}

void MetafileRasterizer::drawBox(int left, int top, int right, int bottom, bool ellipse)
{
	std::vector<std::vector<PointD>> poly(1);
	if (!ellipse)
	{
		poly[0] = { toPixel(left, top), toPixel(right, top), toPixel(right, bottom), toPixel(left, bottom), toPixel(left, top) };
	}
	else
	{
		const double cx = (static_cast<double>(left) + static_cast<double>(right)) * 0.5;
		const double cy = (static_cast<double>(top) + static_cast<double>(bottom)) * 0.5;
		const double rx = std::fabs(static_cast<double>(right) - static_cast<double>(left)) * 0.5;
		const double ry = std::fabs(static_cast<double>(bottom) - static_cast<double>(top)) * 0.5;
		for (int i = 0; i <= 32; ++i)
		{
			const double a = (2.0 * 3.141592653589793 * i) / 32.0;
			poly[0].push_back(toPixel(cx + rx * std::cos(a), cy + ry * std::sin(a)));
		}
	}
	UT_Byte cr, cg, cb;
	if (abi_brush_color(m_objects, m_dc.brushHandle, cr, cg, cb))
		fillPolys(poly, cr, cg, cb, m_dc.fillMode == 2);
	int pw = 1;
	if (abi_pen_color(m_objects, m_dc.penHandle, cr, cg, cb, pw))
		strokePolys(poly, cr, cg, cb, pw * m_scale);
}

void MetafileRasterizer::drawLogicalPoly(const std::vector<PointD> & logical, bool polygon, bool bezier)
{
	std::vector<std::vector<PointD>> poly(1);
	if (!logical.empty())
		m_dc.curX = logical.front().x, m_dc.curY = logical.front().y;
	if (bezier)
	{
		if (!logical.empty())
			poly[0].push_back(toPixel(logical[0].x, logical[0].y));
		for (size_t i = 1; i + 2 < logical.size(); i += 3)
		{
			const PointD p0 = poly[0].back();
			flattenCubic(p0, toPixel(logical[i].x, logical[i].y), toPixel(logical[i + 1].x, logical[i + 1].y), toPixel(logical[i + 2].x, logical[i + 2].y), poly[0]);
			m_dc.curX = logical[i + 2].x; m_dc.curY = logical[i + 2].y;
		}
	}
	else
	{
		for (const auto & p : logical)
			poly[0].push_back(toPixel(p.x, p.y));
		if (polygon && !poly[0].empty())
			poly[0].push_back(poly[0].front());
	}
	UT_Byte cr, cg, cb;
	if (polygon && abi_brush_color(m_objects, m_dc.brushHandle, cr, cg, cb))
		fillPolys(poly, cr, cg, cb, m_dc.fillMode == 2);
	int pw = 1;
	if (abi_pen_color(m_objects, m_dc.penHandle, cr, cg, cb, pw))
		strokePolys(poly, cr, cg, cb, pw * m_scale);
}

void MetafileRasterizer::blitDib(const UT_Byte * rec, UT_uint32 size, bool stretch)
{
	if (stretch)
	{
		if (size < 80)
			return;
		const UT_uint32 offBmi = abi_u32(rec, 48);
		const UT_uint32 cbBmi = abi_u32(rec, 52);
		const UT_uint32 offBits = abi_u32(rec, 56);
		UT_uint32 cbBits = abi_u32(rec, 60);
		if (offBmi > size || cbBmi > size - offBmi || offBits > size)
			return;
		if (cbBits > size - offBits)
			cbBits = size - offBits;
		blitDibBits(abi_i32(rec, 24), abi_i32(rec, 28), abi_i32(rec, 72), abi_i32(rec, 76),
					abi_i32(rec, 32), abi_i32(rec, 36), abi_i32(rec, 40), abi_i32(rec, 44),
					rec + offBmi, cbBmi, rec + offBits, cbBits);
		return;
	}
	if (size < 100)
		return;
	const int cxDest = abi_i32(rec, 32);
	const int cyDest = abi_i32(rec, 36);
	const UT_uint32 offBmi = abi_u32(rec, 84);
	const UT_uint32 cbBmi = abi_u32(rec, 88);
	const UT_uint32 offBits = abi_u32(rec, 92);
	UT_uint32 cbBits = abi_u32(rec, 96);
	if (offBmi > size || cbBmi > size - offBmi || offBits > size)
		return;
	if (cbBits > size - offBits)
		cbBits = size - offBits;
	blitDibBits(abi_i32(rec, 24), abi_i32(rec, 28), cxDest, cyDest,
				abi_i32(rec, 44), abi_i32(rec, 48), cxDest, cyDest,
				rec + offBmi, cbBmi, rec + offBits, cbBits);
}

void MetafileRasterizer::blitPackedDib(int xDest, int yDest, int cxDest, int cyDest,
									   int xSrc, int ySrc, int cxSrc, int cySrc,
									   const UT_Byte * dib, UT_uint32 cbDib)
{
	if (!dib || cbDib < 40)
		return;
	const UT_uint32 biSize = abi_u32(dib, 0);
	if (biSize < 40 || biSize > cbDib)
		return;
	const int bitCount = abi_u16(dib, 14);
	UT_uint32 colors = abi_u32(dib, 32);
	if (bitCount > 0 && bitCount <= 8 && colors == 0)
		colors = 1u << bitCount;
	const UT_uint64 cbBmi64 = static_cast<UT_uint64>(biSize) + static_cast<UT_uint64>(colors) * 4u;
	if (cbBmi64 > cbDib)
		return;
	const UT_uint32 cbBmi = static_cast<UT_uint32>(cbBmi64);
	blitDibBits(xDest, yDest, cxDest, cyDest, xSrc, ySrc, cxSrc, cySrc,
				dib, cbBmi, dib + cbBmi, cbDib - cbBmi);
}

void MetafileRasterizer::blitDibBits(int xDest, int yDest, int cxDest, int cyDest,
									 int xSrc, int ySrc, int cxSrc, int cySrc,
									 const UT_Byte * bmi, UT_uint32 cbBmi,
									 const UT_Byte * bits, UT_uint32 cbBits)
{
	if (!bmi || !bits || cbBmi < 40)
		return;
	const UT_uint32 biSize = abi_u32(bmi, 0);
	const int dibW = abi_i32(bmi, 4);
	const int rawDibH = abi_i32(bmi, 8);
	const int bitCount = abi_u16(bmi, 14);
	const bool topDown = rawDibH < 0;
	const UT_sint64 dibH64 = topDown ? -static_cast<UT_sint64>(rawDibH) : static_cast<UT_sint64>(rawDibH);
	if (dibW <= 0 || dibW > 65536 || dibH64 <= 0 || dibH64 > 65536
		|| (bitCount != 1 && bitCount != 8 && bitCount != 24 && bitCount != 32))
		return;
	const int dibH = static_cast<int>(dibH64);
	if (cxSrc == 0) cxSrc = dibW;
	if (cySrc == 0) cySrc = dibH;
	if (cxDest == 0) cxDest = cxSrc;
	if (cyDest == 0) cyDest = cySrc;

	const UT_uint64 stride64 = ((static_cast<UT_uint64>(dibW) * static_cast<UT_uint64>(bitCount) + 31u) / 32u) * 4u;
	if (stride64 == 0 || stride64 > static_cast<UT_uint64>(cbBits) + 4u
		|| stride64 * static_cast<UT_uint64>(dibH) > static_cast<UT_uint64>(cbBits) + 4u)
		return;
	const size_t stride = static_cast<size_t>(stride64);

	const PointD p0 = toPixel(static_cast<double>(xDest), static_cast<double>(yDest));
	const PointD p1 = toPixel(static_cast<double>(xDest) + static_cast<double>(cxDest),
							  static_cast<double>(yDest) + static_cast<double>(cyDest));
	if (!std::isfinite(p0.x) || !std::isfinite(p0.y) || !std::isfinite(p1.x) || !std::isfinite(p1.y))
		return;
	const double dx0 = std::min(p0.x, p1.x);
	const double dy0 = std::min(p0.y, p1.y);
	const double dx1 = std::max(p0.x, p1.x);
	const double dy1 = std::max(p0.y, p1.y);
	const double dw = std::max(1.0, dx1 - dx0);
	const double dh = std::max(1.0, dy1 - dy0);
	const int yStart = (dy0 <= 0.0) ? 0 : (dy0 >= m_height ? m_height : static_cast<int>(dy0));
	const int yEnd = (dy1 <= 0.0) ? 0 : (dy1 >= m_height ? m_height : static_cast<int>(std::ceil(dy1)));
	const int xStart = (dx0 <= 0.0) ? 0 : (dx0 >= m_width ? m_width : static_cast<int>(dx0));
	const int xEnd = (dx1 <= 0.0) ? 0 : (dx1 >= m_width ? m_width : static_cast<int>(std::ceil(dx1)));

	for (int y = yStart; y < yEnd; ++y)
	{
		const double v = (y + 0.5 - dy0) / dh;
		const double syD = static_cast<double>(ySrc) + v * static_cast<double>(cySrc);
		if (!std::isfinite(syD) || syD < 0.0 || syD >= dibH)
			continue;
		const int sy = static_cast<int>(syD);
		if (sy < 0 || sy >= dibH)
			continue;
		const int row = topDown ? sy : (dibH - 1 - sy);
		for (int x = xStart; x < xEnd; ++x)
		{
			if (!clipContains(x + 0.5, y + 0.5))
				continue;
			const double u = (x + 0.5 - dx0) / dw;
			const double sxD = static_cast<double>(xSrc) + u * static_cast<double>(cxSrc);
			if (!std::isfinite(sxD) || sxD < 0.0 || sxD >= dibW)
				continue;
			const int sx = static_cast<int>(sxD);
			if (sx < 0 || sx >= dibW)
				continue;
			UT_Byte r = 0, g = 0, b = 0, a = 255;
			if (bitCount == 24)
			{
				const size_t o = static_cast<size_t>(row) * stride + static_cast<size_t>(sx) * 3u;
				if (o + 2u >= cbBits)
					continue;
				b = bits[o]; g = bits[o + 1]; r = bits[o + 2];
			}
			else if (bitCount == 32)
			{
				const size_t o = static_cast<size_t>(row) * stride + static_cast<size_t>(sx) * 4u;
				if (o + 3u >= cbBits)
					continue;
				b = bits[o]; g = bits[o + 1]; r = bits[o + 2]; a = bits[o + 3] ? bits[o + 3] : 255;
			}
			else if (bitCount == 8)
			{
				const size_t o = static_cast<size_t>(row) * stride + static_cast<size_t>(sx);
				if (o >= cbBits)
					continue;
				const UT_Byte idx = bits[o];
				UT_uint32 colors = abi_u32(bmi, 32);
				if (colors == 0)
					colors = 256;
				const UT_uint32 palOff = (biSize >= 40 && biSize <= cbBmi) ? biSize : 40;
				if (idx < colors && palOff + (static_cast<UT_uint32>(idx) + 1u) * 4u <= cbBmi)
				{
					const UT_uint32 p = palOff + static_cast<UT_uint32>(idx) * 4u;
					b = bmi[p];
					g = bmi[p + 1];
					r = bmi[p + 2];
				}
				else
				{
					r = g = b = idx;
				}
			}
			else
			{
				const size_t o = static_cast<size_t>(row) * stride + static_cast<size_t>(sx / 8);
				if (o >= cbBits)
					continue;
				const bool on = (bits[o] & (0x80 >> (sx % 8))) != 0;
				r = g = b = on ? 255 : 0;
			}
			setPixel(x, y, r, g, b, a);
		}
	}
}

void MetafileRasterizer::saveDc()
{
	if (m_stack.size() >= 64)
		return;
	m_stack.push_back(m_dc);
	m_stack.back().sub = nullptr;
}

void MetafileRasterizer::restoreDc()
{
	if (m_stack.empty())
		return;
	m_dc = m_stack.back();
	m_dc.sub = m_dc.path.empty() ? nullptr : &m_dc.path.back();
	m_stack.pop_back();
}

void MetafileRasterizer::handleEmfRecord(UT_uint32 type, const UT_Byte * rec, UT_uint32 size)
{
	switch (type)
	{
	case 9: if (size >= 16) { m_dc.winExtX = abi_i32(rec, 8); m_dc.winExtY = abi_i32(rec, 12); } break;
	case 10: if (size >= 16) { m_dc.winOrgX = abi_i32(rec, 8); m_dc.winOrgY = abi_i32(rec, 12); } break;
	case 11: if (size >= 16) { m_dc.viewExtX = abi_i32(rec, 8); m_dc.viewExtY = abi_i32(rec, 12); } break;
	case 12: if (size >= 16) { m_dc.viewOrgX = abi_i32(rec, 8); m_dc.viewOrgY = abi_i32(rec, 12); } break;
	case 17: if (size >= 12) m_dc.mapMode = static_cast<int>(abi_u32(rec, 8)); break;
	case 19: if (size >= 12) m_dc.fillMode = static_cast<int>(abi_u32(rec, 8)); break;
	case 27:
		if (size < 16)
			break;
		m_dc.curX = abi_i32(rec, 8); m_dc.curY = abi_i32(rec, 12);
		if (m_dc.inPath)
		{
			m_dc.path.push_back({ toPixel(m_dc.curX, m_dc.curY) });
			m_dc.sub = &m_dc.path.back();
		}
		break;
	case 33: saveDc(); break;
	case 34: restoreDc(); break;
	case 35:
		if (size >= 32)
		{
			float f[6];
			std::memcpy(f, rec + 8, sizeof(f));
			m_dc.m11 = f[0]; m_dc.m12 = f[1]; m_dc.m21 = f[2]; m_dc.m22 = f[3]; m_dc.dx = f[4]; m_dc.dy = f[5];
		}
		break;
	case 36:
		if (size >= 36)
		{
			float f[6];
			std::memcpy(f, rec + 8, sizeof(f));
			const UT_uint32 mode = abi_u32(rec, 32);
			if (mode == 1)
			{
				m_dc.m11 = 1; m_dc.m12 = 0; m_dc.m21 = 0; m_dc.m22 = 1; m_dc.dx = 0; m_dc.dy = 0;
			}
			else
			{
				const double n11 = m_dc.m11 * f[0] + m_dc.m12 * f[2];
				const double n12 = m_dc.m11 * f[1] + m_dc.m12 * f[3];
				const double n21 = m_dc.m21 * f[0] + m_dc.m22 * f[2];
				const double n22 = m_dc.m21 * f[1] + m_dc.m22 * f[3];
				const double ndx = m_dc.dx * f[0] + m_dc.dy * f[2] + f[4];
				const double ndy = m_dc.dx * f[1] + m_dc.dy * f[3] + f[5];
				m_dc.m11 = n11; m_dc.m12 = n12; m_dc.m21 = n21; m_dc.m22 = n22; m_dc.dx = ndx; m_dc.dy = ndy;
			}
		}
		break;
	case 37: if (size >= 12) selectObject(abi_u32(rec, 8)); break;
	case 38:
		if (size >= 28)
			createPen(abi_u32(rec, 8), abi_u32(rec, 12), abi_i32(rec, 16), abi_u32(rec, 24));
		break;
	case 39:
		if (size >= 24)
			createBrush(abi_u32(rec, 8), abi_u32(rec, 12), abi_u32(rec, 16));
		break;
	case 40: if (size >= 12) m_objects.erase(abi_u32(rec, 8)); break;
	case 42:
	case 43:
		if (size >= 24)
			drawBox(abi_i32(rec, 8), abi_i32(rec, 12), abi_i32(rec, 16), abi_i32(rec, 20), type == 42);
		break;
	case 54:
		if (size >= 16)
		{
			const double x = abi_i32(rec, 8), y = abi_i32(rec, 12);
			std::vector<std::vector<PointD>> poly(1);
			poly[0] = { toPixel(m_dc.curX, m_dc.curY), toPixel(x, y) };
			m_dc.curX = x; m_dc.curY = y;
			if (m_dc.inPath)
			{
				ensureSubpath();
				m_dc.sub->push_back(toPixel(x, y));
			}
			else
			{
				UT_Byte cr, cg, cb; int pw = 1;
				if (abi_pen_color(m_objects, m_dc.penHandle, cr, cg, cb, pw))
					strokePolys(poly, cr, cg, cb, pw * m_scale);
			}
		}
		break;
	case 59: m_dc.inPath = true; m_dc.path.clear(); m_dc.sub = nullptr; break;
	case 60: m_dc.inPath = false; break;
	case 61: closeFigure(); break;
	case 62:
	case 63:
	case 64:
		{
			UT_Byte cr, cg, cb;
			if ((type == 62 || type == 63) && abi_brush_color(m_objects, m_dc.brushHandle, cr, cg, cb))
				fillPolys(m_dc.path, cr, cg, cb, m_dc.fillMode == 2);
			int pw = 1;
			if ((type == 63 || type == 64) && abi_pen_color(m_objects, m_dc.penHandle, cr, cg, cb, pw))
				strokePolys(m_dc.path, cr, cg, cb, pw * m_scale);
			m_dc.path.clear(); m_dc.sub = nullptr;
		}
		break;
	case 67:
		m_dc.clip = m_dc.path;
		m_dc.hasClip = !m_dc.clip.empty();
		m_dc.path.clear(); m_dc.sub = nullptr;
		break;
	case 75:
		if (size >= 16 && abi_u32(rec, 8) == 0 && abi_u32(rec, 12) == 5)
		{
			m_dc.clip.clear();
			m_dc.hasClip = false;
		}
		break;
	case 76: blitDib(rec, size, false); break;
	case 81: blitDib(rec, size, true); break;
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 85:
	case 86:
	case 87:
	case 88:
	case 89:
		if (size >= 28)
		{
			const bool pts16 = type >= 85;
			const UT_uint32 n = abi_u32(rec, 24);
			const UT_uint32 stride = pts16 ? 4u : 8u;
			if (n == 0 || n > kMaxPolyPoints || n > (size - 28) / stride)
				break;
			std::vector<PointD> logical;
			logical.reserve(n);
			for (UT_uint32 i = 0; i < n; ++i)
			{
				if (pts16)
					logical.push_back({ static_cast<double>(abi_i16(rec, 28 + i * 4)), static_cast<double>(abi_i16(rec, 30 + i * 4)) });
				else
					logical.push_back({ static_cast<double>(abi_i32(rec, 28 + i * 8)), static_cast<double>(abi_i32(rec, 32 + i * 8)) });
			}
			const bool bezierTo = (type == 5 || type == 88);
			const bool lineTo = (type == 6 || type == 89);
			const bool bezier = (type == 2 || type == 85);
			const bool polygon = (type == 3 || type == 86);
			if (bezierTo || lineTo)
			{
				if (lineTo)
				{
					for (const auto & p : logical)
					{
						m_dc.curX = p.x; m_dc.curY = p.y;
						if (m_dc.inPath)
						{
							ensureSubpath();
							m_dc.sub->push_back(toPixel(p.x, p.y));
						}
					}
				}
				else
				{
					for (UT_uint32 i = 0; i + 2 < n; i += 3)
					{
						const PointD p0 = toPixel(m_dc.curX, m_dc.curY);
						const PointD p1 = toPixel(logical[i].x, logical[i].y);
						const PointD p2 = toPixel(logical[i + 1].x, logical[i + 1].y);
						const PointD p3 = toPixel(logical[i + 2].x, logical[i + 2].y);
						m_dc.curX = logical[i + 2].x; m_dc.curY = logical[i + 2].y;
						if (m_dc.inPath)
						{
							ensureSubpath();
							flattenCubic(p0, p1, p2, p3, *m_dc.sub);
						}
					}
				}
			}
			else
			{
				drawLogicalPoly(logical, polygon, bezier);
			}
		}
		break;
	case 95:
		if (size >= 52)
			createPen(abi_u32(rec, 8), abi_u32(rec, 28), static_cast<int>(abi_u32(rec, 32)), abi_u32(rec, 40));
		break;
	default:
		break;
	}
}

bool MetafileRasterizer::renderEmf(const UT_Byte * data, UT_uint32 len)
{
	if (!abi_is_emf(data, len))
		return false;
	const int left = abi_i32(data, 8);
	const int top = abi_i32(data, 12);
	const int right = abi_i32(data, 16);
	const int bottom = abi_i32(data, 20);
	if (!initCanvas(left, top, right, bottom))
		return false;

	UT_uint32 off = 0;
	while (off + 8 <= len)
	{
		const UT_uint32 type = abi_u32(data, off);
		const UT_uint32 size = abi_u32(data, off + 4);
		if (size < 8 || size > len - off)
			return false;
		if (type != 1)
			handleEmfRecord(type, data + off, size);
		off += size;
		if (type == 14)
			break;
	}
	return true;
}

void MetafileRasterizer::handleWmfRecord(UT_uint16 func, const UT_Byte * rec, UT_uint32 size)
{
	auto param = [&](UT_uint32 i) -> UT_sint16 {
		return (6 + i * 2 + 1 < size) ? abi_i16(rec, 6 + i * 2) : 0;
	};
	switch (func)
	{
	case 0x020B: m_dc.winOrgY = param(0); m_dc.winOrgX = param(1); break;
	case 0x020C: m_dc.winExtY = param(0); m_dc.winExtX = param(1); break;
	case 0x020D: m_dc.viewOrgY = param(0); m_dc.viewOrgX = param(1); break;
	case 0x020E: m_dc.viewExtY = param(0); m_dc.viewExtX = param(1); break;
	case 0x0103: m_dc.mapMode = param(0); break;
	case 0x0106: m_dc.fillMode = param(0); break;
	case 0x0214: m_dc.curX = param(1); m_dc.curY = param(0); break;
	case 0x012D:
		{
			const UT_uint16 idx = static_cast<UT_uint16>(param(0));
			if (idx < m_wmfSlots.size() && m_wmfSlots[idx])
				selectObject(m_wmfSlots[idx]);
		}
		break;
	case 0x01F0:
		{
			const UT_uint16 idx = static_cast<UT_uint16>(param(0));
			if (idx < m_wmfSlots.size() && m_wmfSlots[idx])
			{
				m_objects.erase(m_wmfSlots[idx]);
				m_wmfSlots[idx] = 0;
			}
		}
		break;
	case 0x02FC:
		if (size >= 14)
		{
			const UT_uint32 handle = m_wmfNextHandle++;
			createBrush(handle, abi_u16(rec, 6), abi_u32(rec, 8));
			allocWmfSlot(handle);
		}
		break;
	case 0x02FA:
		if (size >= 16)
		{
			const UT_uint32 handle = m_wmfNextHandle++;
			createPen(handle, abi_u16(rec, 6), abi_i16(rec, 8), abi_u32(rec, 12));
			allocWmfSlot(handle);
		}
		break;
	case 0x0213:
		{
			const double x = param(1), y = param(0);
			std::vector<std::vector<PointD>> poly(1);
			poly[0] = { toPixel(m_dc.curX, m_dc.curY), toPixel(x, y) };
			m_dc.curX = x; m_dc.curY = y;
			UT_Byte cr, cg, cb; int pw = 1;
			if (abi_pen_color(m_objects, m_dc.penHandle, cr, cg, cb, pw))
				strokePolys(poly, cr, cg, cb, pw * m_scale);
		}
		break;
	case 0x041B:
	case 0x0418:
		if (size >= 14)
			drawBox(param(3), param(2), param(1), param(0), func == 0x0418);
		break;
	case 0x0325:
	case 0x0324:
		if (size >= 8)
		{
			const UT_uint16 n = abi_u16(rec, 6);
			if (static_cast<UT_uint32>(n) > (size - 8) / 4)
				break;
			std::vector<PointD> logical;
			logical.reserve(n);
			for (UT_uint16 i = 0; i < n; ++i)
				logical.push_back({ static_cast<double>(abi_i16(rec, 8 + i * 4)), static_cast<double>(abi_i16(rec, 10 + i * 4)) });
			drawLogicalPoly(logical, func == 0x0324, false);
		}
		break;
	case 0x0940:
		if (size >= 62 && abi_u32(rec, 0) != ((func >> 8) + 3u))
		{
			const int width = abi_i16(rec, 16);
			const int height = abi_i16(rec, 14);
			blitPackedDib(abi_i16(rec, 20), abi_i16(rec, 18), width, height,
						  abi_i16(rec, 12), abi_i16(rec, 10), width, height,
						  rec + 22, size - 22);
		}
		break;
	case 0x0B41:
		if (size >= 66 && abi_u32(rec, 0) != ((func >> 8) + 3u))
		{
			blitPackedDib(abi_i16(rec, 24), abi_i16(rec, 22), abi_i16(rec, 20), abi_i16(rec, 18),
						  abi_i16(rec, 16), abi_i16(rec, 14), abi_i16(rec, 12), abi_i16(rec, 10),
						  rec + 26, size - 26);
		}
		break;
	case 0x0F43:
		if (size >= 68)
		{
			blitPackedDib(abi_i16(rec, 26), abi_i16(rec, 24), abi_i16(rec, 22), abi_i16(rec, 20),
						  abi_i16(rec, 18), abi_i16(rec, 16), abi_i16(rec, 14), abi_i16(rec, 12),
						  rec + 28, size - 28);
		}
		break;
	default:
		break;
	}
}

bool MetafileRasterizer::renderWmf(const UT_Byte * data, UT_uint32 len)
{
	if (!abi_is_wmf(data, len))
		return false;
	UT_uint32 off = 0;
	int left = 0, top = 0, right = 1000, bottom = 1000;
	if (data[0] == 0xD7 && data[1] == 0xCD && data[2] == 0xC6 && data[3] == 0x9A)
	{
		left = abi_i16(data, 6);
		top = abi_i16(data, 8);
		right = abi_i16(data, 10);
		bottom = abi_i16(data, 12);
		off = 22;
	}
	if (off + 18 > len)
		return false;
	if (!initCanvas(left, top, right, bottom))
		return false;
	m_dc.winExtX = std::max(1, right - left);
	m_dc.winExtY = std::max(1, bottom - top);
	m_dc.viewExtX = m_dc.winExtX;
	m_dc.viewExtY = m_dc.winExtY;
	off += 18;
	while (off + 6 <= len)
	{
		const UT_uint32 words = abi_u32(data, off);
		const UT_uint16 func = abi_u16(data, off + 4);
		if (words < 3 || words > (len - off) / 2)
			break;
		const UT_uint32 size = words * 2;
		handleWmfRecord(func, data + off, size);
		off += size;
		if (func == 0)
			break;
	}
	return true;
}

static void abi_png_write(png_structp png_ptr, png_bytep data, png_size_t length)
{
	UT_ByteBuf * bb = static_cast<UT_ByteBuf *>(png_get_io_ptr(png_ptr));
	bb->append(data, static_cast<UT_uint32>(length));
}

bool MetafileRasterizer::writePng(UT_ByteBuf & out) const
{
	if (m_width <= 0 || m_height <= 0 || m_pixels.empty())
		return false;
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
	if (!png)
		return false;
	png_infop info = png_create_info_struct(png);
	if (!info)
	{
		png_destroy_write_struct(&png, nullptr);
		return false;
	}
	if (setjmp(png_jmpbuf(png)))
	{
		png_destroy_write_struct(&png, &info);
		return false;
	}
	png_set_write_fn(png, &out, abi_png_write, nullptr);
	png_set_IHDR(png, info, m_width, m_height, 8, PNG_COLOR_TYPE_RGB_ALPHA,
				 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(png, info);
	for (int y = 0; y < m_height; ++y)
		png_write_row(png, const_cast<png_bytep>(&m_pixels[static_cast<size_t>(y) * m_width * 4]));
	png_write_end(png, info);
	png_destroy_write_struct(&png, &info);
	return out.getLength() > 0;
}

} // namespace

const IE_SuffixConfidence * IE_ImpGraphicMetafile_Sniffer::getSuffixConfidence()
{
	return s_suffixConfidence;
}

const IE_MimeConfidence * IE_ImpGraphicMetafile_Sniffer::getMimeConfidence()
{
	return s_mimeConfidence;
}

UT_Confidence_t IE_ImpGraphicMetafile_Sniffer::recognizeContents(const char * szBuf, UT_uint32 iNumbytes)
{
	const UT_Byte * data = reinterpret_cast<const UT_Byte *>(szBuf);
	if (abi_is_emf(data, iNumbytes) || abi_is_wmf(data, iNumbytes))
		return s_metafileConfidence;
	return UT_CONFIDENCE_ZILCH;
}

bool IE_ImpGraphicMetafile_Sniffer::getDlgLabels(const char ** pszDesc, const char ** pszSuffixList, IEGraphicFileType * ft)
{
	*pszDesc = "Windows Metafile (.emf, .wmf)";
	*pszSuffixList = "*.emf; *.wmf";
	*ft = getType();
	return true;
}

UT_Error IE_ImpGraphicMetafile_Sniffer::constructImporter(IE_ImpGraphic ** ppieg)
{
	*ppieg = new IE_ImpGraphic_Metafile();
	return *ppieg ? UT_OK : UT_IE_NOMEMORY;
}

UT_Error IE_ImpGraphic_Metafile::importGraphic(const UT_ConstByteBufPtr & pBB, FG_ConstGraphicPtr & pfg)
{
	if (!pBB || pBB->getLength() == 0 || pBB->getLength() > kMaxMetafileBytes)
		return UT_IE_FAKETYPE;

	MetafileRasterizer raster;
	const UT_Byte * data = pBB->getPointer(0);
	const UT_uint32 len = pBB->getLength();
	bool ok = false;
	if (abi_is_emf(data, len))
		ok = raster.renderEmf(data, len);
	else if (abi_is_wmf(data, len))
		ok = raster.renderWmf(data, len);
	if (!ok)
		return UT_IE_FAKETYPE;

	UT_ByteBufPtr png(new UT_ByteBuf);
	if (!raster.writePng(*png))
		return UT_ERROR;

	FG_GraphicRasterPtr rasterGraphic(new FG_GraphicRaster);
	if (!rasterGraphic || !rasterGraphic->setRaster_PNG(png))
		return UT_IE_FAKETYPE;
	pfg = std::move(rasterGraphic);
	return UT_OK;
}
