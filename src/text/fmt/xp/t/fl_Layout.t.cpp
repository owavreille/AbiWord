/* AbiWord Layout, Section, Table, Page & View Unit Tests
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "tf_test.h"
#include "xap_App.h"
#include "xap_Dictionary.h"
#include "pd_Document.h"
#include "pd_DocumentRDF.h"
#include "pf_Frag.h"
#include "pf_Frag_Object.h"
#include "pf_Frag_Strux.h"
#include "pf_Frag_Text.h"
#include "po_Bookmark.h"
#include "pt_PieceTable.h"
#include "pt_Types.h"
#include "fl_DocLayout.h"
#include "fl_BlockLayout.h"
#include "fl_SectionLayout.h"
#include "fl_Squiggles.h"
#include "fl_TableLayout.h"
#include "fp_Page.h"
#include "fp_TableContainer.h"
#include "fv_View.h"
#include "gr_Graphics.h"
#include "spell_manager.h"
#include "ut_path.h"
#include "ut_string_class.h"
#include "ut_vector.h"

#define TFSUITE "core.text.fmt.layout"

namespace {

struct TestGraphicsHolder
{
	GR_Graphics * pG;
	TestGraphicsHolder()
		: pG(GR_Graphics::newNullGraphics())
	{
	}

	~TestGraphicsHolder()
	{
		delete pG;
		pG = nullptr;
	}
};

static std::string layout_collect_doc_text(PD_Document * doc)
{
	std::string out;
	if (!doc || !doc->getPieceTable())
		return out;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() == pf_Frag::PFT_Text)
			out += static_cast<const pf_Frag_Text *>(f)->toString();
	}
	return out;
}

static PT_DocPosition layout_first_block_content(PD_Document * doc)
{
	if (!doc || !doc->getPieceTable())
		return 2;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(f)->getStruxType() == PTX_Block)
			return f->getPos() + f->getLength();
	}
	return 2;
}

static PT_DocPosition layout_document_end(PD_Document * doc)
{
	pf_Frag * last = doc ? doc->getLastFrag() : nullptr;
	if (!last)
		return 0;
	return last->getPos() + last->getLength();
}

static bool find_bookmark_range(PD_Document * doc, const char * name,
								PT_DocPosition & startPos, PT_DocPosition & endPos)
{
	startPos = 0;
	endPos = 0;
	bool foundStart = false;
	bool foundEnd = false;
	if (!doc || !doc->getPieceTable() || !name)
		return false;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Object)
			continue;
		pf_Frag_Object * obj = static_cast<pf_Frag_Object *>(f);
		if (obj->getObjectType() != PTO_Bookmark)
			continue;
		po_Bookmark * bookmark = obj->getBookmark();
		if (!bookmark || strcmp(bookmark->getName(), name) != 0)
			continue;
		if (bookmark->getBookmarkType() == po_Bookmark::POBOOKMARK_START)
		{
			startPos = f->getPos();
			foundStart = true;
		}
		else if (bookmark->getBookmarkType() == po_Bookmark::POBOOKMARK_END)
		{
			endPos = f->getPos();
			foundEnd = true;
		}
	}
	return foundStart && foundEnd && endPos > startPos;
}

static std::string text_between(PD_Document * doc, PT_DocPosition startPos, PT_DocPosition endPos)
{
	std::string out;
	if (!doc || !doc->getPieceTable() || endPos <= startPos)
		return out;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		PT_DocPosition fragStart = f->getPos();
		PT_DocPosition fragEnd = fragStart + f->getLength();
		if (fragEnd <= startPos || fragStart >= endPos)
			continue;
		if (f->getType() != pf_Frag::PFT_Text)
			continue;
		std::string text = static_cast<const pf_Frag_Text *>(f)->toString();
		UT_uint32 from = (startPos > fragStart) ? (startPos - fragStart) : 0;
		UT_uint32 to = (endPos < fragEnd) ? (endPos - fragStart) : f->getLength();
		if (from < to && to <= text.size())
			out += text.substr(from, to - from);
	}
	return out;
}

static int count_rdf_anchors(PD_Document * doc)
{
	int count = 0;
	if (!doc || !doc->getPieceTable())
		return 0;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Object)
			continue;
		if (static_cast<pf_Frag_Object *>(f)->getObjectType() == PTO_RDFAnchor)
			++count;
	}
	return count;
}

static bool find_text_span(PD_Document * doc, const char * needle,
						   PT_DocPosition & startPos, UT_uint32 & length)
{
	startPos = 0;
	length = 0;
	if (!doc || !doc->getPieceTable() || !needle)
		return false;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Text)
			continue;
		std::string text = static_cast<const pf_Frag_Text *>(f)->toString();
		std::string::size_type at = text.find(needle);
		if (at == std::string::npos)
			continue;
		startPos = f->getPos() + static_cast<PT_DocPosition>(at);
		length = static_cast<UT_uint32>(strlen(needle));
		return true;
	}
	return false;
}

static int parse_test_field_updates(const std::string & text)
{
	const std::string marker = "test field text (";
	std::string::size_type at = text.find(marker);
	if (at == std::string::npos)
		return -1;
	at += marker.size();
	int value = 0;
	bool any = false;
	while (at < text.size() && text[at] >= '0' && text[at] <= '9')
	{
		any = true;
		value = value * 10 + (text[at] - '0');
		++at;
	}
	return any ? value : -1;
}

} // namespace

TFTEST_MAIN("FL_DocLayout + FV_View table insertion formats immediately")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	// Page geometry sanity (fp_Page)
	TFPASS(pLayout->countPages() >= 1);
	fp_Page * pPage = pLayout->getNthPage(0);
	TFPASS(pPage != nullptr);
	if (pPage)
	{
		TFPASS(pPage->getWidth() > 0);
		TFPASS(pPage->getHeight() > 0);
	}

	// Regression guard: inserting a table in the body must format it immediately
	// (no stale format-queue flag leaving the table invisible until another edit).
	pView->cmdInsertTable(2, 3, PP_NOPROPS);

	fl_DocSectionLayout * pDSL = pLayout->getFirstSection();
	TFPASS(pDSL != nullptr);
	fl_TableLayout * pTL = nullptr;
	if (pDSL)
	{
		for (fl_ContainerLayout * pCL = pDSL->getFirstLayout(); pCL; pCL = pCL->getNext())
		{
			if (pCL->getContainerType() == FL_CONTAINER_TABLE)
			{
				pTL = static_cast<fl_TableLayout *>(pCL);
				break;
			}
		}
	}
	TFPASS(pTL != nullptr);
	if (pTL)
	{
		fp_TableContainer * pTab = static_cast<fp_TableContainer *>(pTL->getFirstContainer());
		TFPASS(pTab != nullptr);
		if (pTab)
		{
			TFPASS(pTab->getNumRows() == 2);
			TFPASS(pTab->getNumCols() == 3);
			TFPASS(pTab->getHeight() > 0);
		}
	}

	// Typing inside the newly inserted cell + Undo/Redo must keep layout consistent.
	TFPASS(pView->cmdCharInsert("CellText", false));
	pLayout->updateLayout();
	TFPASS(pLayout->countPages() >= 1);

	pView->cmdUndo(1);
	pLayout->updateLayout();
	pView->cmdRedo(1);
	pLayout->updateLayout();

	// Switching view modes must preserve pages cleanly.
	pView->setViewMode(VIEW_NORMAL);
	TFPASS(pLayout->countPages() >= 1);
	pView->setViewMode(VIEW_WEB);
	TFPASS(pLayout->countPages() >= 1);
	pView->setViewMode(VIEW_PRINT);
	TFPASS(pLayout->countPages() >= 1);

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("bookmark on a selection keeps the last character in range")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	TFPASS(pView->cmdCharInsert("ABCDEF", false));
	PT_DocPosition body = layout_first_block_content(doc);
	pView->setPoint(body + 1);
	pView->extSelHorizontal(true, 3); // "BCD"
	TFPASS(pView->cmdInsertBookmark("selmark") == UT_OK);

	PT_DocPosition bmStart = 0;
	PT_DocPosition bmEnd = 0;
	TFPASS(find_bookmark_range(doc, "selmark", bmStart, bmEnd));
	TFPASS(text_between(doc, bmStart + 1, bmEnd) == "BCD");

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("xmlid insertion is undone in a single Undo")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	TFPASS(pView->cmdCharInsert("ABCDEF", false));
	PT_DocPosition body = layout_first_block_content(doc);
	pView->cmdSelect(body + 1, body + 4); // "BCD"
	TFPASS(pView->cmdInsertXMLID("selid") == UT_OK);

	PD_DocumentRDFHandle rdf = doc->getDocumentRDF();
	TFPASS(rdf.get() != nullptr);
	std::set<std::string> ids;
	if (rdf)
		rdf->getAllIDs(ids);
	TFPASS(ids.count("selid") == 1);
	TFPASS(count_rdf_anchors(doc) == 2);

	if (rdf)
	{
		std::pair<PT_DocPosition, PT_DocPosition> range = rdf->getIDRange("selid");
		TFPASS(range.second > range.first);
		TFPASS(text_between(doc, range.first + 1, range.second) == "BCD");
	}

	pView->cmdUndo(1);
	ids.clear();
	if (rdf)
		rdf->getAllIDs(ids);
	TFPASS(ids.count("selid") == 0);
	TFPASS(count_rdf_anchors(doc) == 0);
	TFPASS(layout_collect_doc_text(doc) == "ABCDEF");

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("redo recalculates a test field")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	pView->cmdInsertField("test");
	pLayout->updateLayout();
	TFPASS(layout_collect_doc_text(doc).find("test field text") != std::string::npos);
	TFPASS(pView->cmdCharInsert("xyz", false));

	pView->cmdUndo(1);
	pLayout->updateLayout();
	int updatesAfterUndo = parse_test_field_updates(layout_collect_doc_text(doc));
	TFPASS(updatesAfterUndo > 0);

	pView->cmdRedo(1);
	pLayout->updateLayout();
	int updatesAfterRedo = parse_test_field_updates(layout_collect_doc_text(doc));
	TFPASS(updatesAfterRedo > updatesAfterUndo);
	TFPASS(layout_collect_doc_text(doc).find("xyz") != std::string::npos);

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("Delete at end of text frame reduces content")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);
	TFPASS(doc->insertSpan(layout_first_block_content(doc), std::string("Body")));

	pf_Frag_Strux * tb = nullptr;
	const PP_PropertyVector tbProps = {
		"frame-type", "textbox",
		"frame-width", "2in",
		"frame-height", "1in",
		"position-to", "column-above-text",
		"frame-col-xpos", "0.5in",
		"frame-col-ypos", "2in"
	};
	TFPASS(doc->insertStrux(layout_document_end(doc), PTX_SectionFrame, PP_NOPROPS, tbProps, &tb));
	TFPASS(tb != nullptr);
	TFPASS(doc->insertStrux(layout_document_end(doc), PTX_Block));
	TFPASS(doc->insertSpan(layout_document_end(doc), std::string("CadreXYZ")));
	TFPASS(doc->insertStrux(layout_document_end(doc), PTX_EndFrame));

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	PT_DocPosition frameText = 0;
	UT_uint32 frameLen = 0;
	TFPASS(find_text_span(doc, "CadreXYZ", frameText, frameLen));
	TFPASS(frameLen == 8);
	pView->setPoint(frameText + frameLen - 1);
	TFPASS(pView->isInFrame(pView->getPoint()));

	pView->cmdCharDelete(true, 1);
	pLayout->updateLayout();

	std::string text = layout_collect_doc_text(doc);
	TFPASS(text.find("CadreXYZ") == std::string::npos);
	TFPASS(text.find("CadreXY") != std::string::npos);
	TFPASS(text.find("Body") != std::string::npos);

	bool sawEndFrame = false;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() == pf_Frag::PFT_Strux &&
			static_cast<pf_Frag_Strux *>(f)->getStruxType() == PTX_EndFrame)
		{
			sawEndFrame = true;
			break;
		}
	}
	TFPASS(sawEndFrame);

	delete pView;
	delete pLayout;
	doc->unref();
}

#if defined(TOOLKIT_COCOA)
#include <cstring>
#import <Cocoa/Cocoa.h>
#include "gr_CocoaFont.h"
#include "gr_CocoaImage.h"
#include "ut_bytebuf.h"

namespace {

static bool s_coverageContains(const UT_NumberVector& coverage, UT_uint32 ch)
{
	for (UT_sint32 i = 0; i + 1 < coverage.size(); i += 2)
	{
		const UT_uint32 begin = coverage[i];
		const UT_uint32 length = coverage[i + 1];
		if (ch >= begin && ch < begin + length)
			return true;
	}
	return false;
}

static UT_ConstByteBufPtr s_pngWithTransparentCorner()
{
	NSBitmapImageRep* rep = [[NSBitmapImageRep alloc]
		initWithBitmapDataPlanes:NULL
					  pixelsWide:2
					  pixelsHigh:2
				   bitsPerSample:8
				 samplesPerPixel:4
						hasAlpha:YES
						isPlanar:NO
				  colorSpaceName:NSCalibratedRGBColorSpace
					 bytesPerRow:8
					bitsPerPixel:32];
	if (!rep)
		return UT_ConstByteBufPtr();
	unsigned char* bits = [rep bitmapData];
	if (!bits)
		return UT_ConstByteBufPtr();
	memset(bits, 0, 16);
	/* Pixel (0,0) stays transparent. The other pixels are opaque red. */
	for (int i = 1; i < 4; ++i)
	{
		bits[i * 4 + 0] = 255;
		bits[i * 4 + 3] = 255;
	}
	NSData* png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
	if (!png || png.length == 0)
		return UT_ConstByteBufPtr();
	UT_ByteBufPtr bb(new UT_ByteBuf);
	if (!bb->append(static_cast<const UT_Byte*>(png.bytes), static_cast<UT_uint32>(png.length)))
		return UT_ConstByteBufPtr();
	return bb;
}

} // namespace

TFTEST_MAIN("Cocoa font coverage includes BMP ranges and Latin-1 measurement")
{
	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	GR_Font* pFont = gfx.pG->findFont("Helvetica", "normal", "", "normal", "", "12pt", "fr-FR");
	TFPASS(pFont != nullptr);
	if (!pFont)
		return;

	gfx.pG->setFont(pFont);
	TFPASS(gfx.pG->measureUnRemappedChar('A') > 0);
	TFPASS(gfx.pG->measureUnRemappedChar(0x00E9) > 0);
	TFPASS(pFont->doesGlyphExist('A'));
	TFPASS(!pFont->doesGlyphExist(0x10FFFE));

	UT_NumberVector coverage;
	gfx.pG->getCoverage(coverage);
	TFPASS(coverage.size() >= 2);
	TFPASS((coverage.size() % 2) == 0);
	TFPASS(s_coverageContains(coverage, 'A'));
}

TFTEST_MAIN("Cocoa invalid raster buffer is rejected")
{
	GR_CocoaImage image("invalid");
	TFPASS(!image.convertFromBuffer(UT_ConstByteBufPtr(), "image/png", 8, 8));

	UT_ByteBufPtr bad(new UT_ByteBuf);
	const UT_Byte bytes[] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 1, 2, 3 };
	TFPASS(bad->append(bytes, sizeof(bytes)));
	TFPASS(!image.convertFromBuffer(bad, "image/png", 8, 8));
	TFPASS(image.getNSImage() == nil);
}

TFTEST_MAIN("Cocoa image transparency uses pixel dimensions")
{
	UT_ConstByteBufPtr png = s_pngWithTransparentCorner();
	TFPASS(png.get() != nullptr);
	if (!png)
		return;

	GR_CocoaImage image("alpha");
	TFPASS(image.convertFromBuffer(png, "image/png", 4, 4));
	TFPASS(image.hasAlpha());
	TFPASS(image.getDisplayWidth() == 4);
	TFPASS(image.getDisplayHeight() == 4);
	TFPASS(image.isTransparentAt(0, 0));
	TFPASS(!image.isTransparentAt(3, 3));
}

TFTEST_MAIN("Cocoa getFontHeight survives a cleared GUI font")
{
	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	GR_Font* gui = gfx.pG->getGUIFont();
	TFPASS(gui != nullptr);
	gfx.pG->setFont(gui);
	gfx.pG->setZoomPercentage(120);
	TFPASS(gfx.pG->getFontHeight() == 0);
}
#endif

namespace {

static PT_DocPosition layout_first_strux_pos(PD_Document * doc, PTStruxType kind)
{
	if (!doc || !doc->getPieceTable())
		return 0;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(f)->getStruxType() == kind)
			return f->getPos();
	}
	return 0;
}

static fl_HdrFtrSectionLayout * layout_find_hdrftr(FL_DocLayout * pLayout)
{
	if (!pLayout)
		return nullptr;
	fl_DocSectionLayout * pDSL = pLayout->getFirstSection();
	if (pDSL && pDSL->getHeader())
		return pDSL->getHeader();
	for (fl_ContainerLayout * pCL = pDSL; pCL; pCL = pCL->getNext())
	{
		if (pCL->getContainerType() == FL_CONTAINER_HDRFTR)
			return static_cast<fl_HdrFtrSectionLayout *>(pCL);
	}
	return nullptr;
}

static bool layout_write_all(FILE * out, const char * data, size_t len)
{
	return out && std::fwrite(data, 1, len, out) == len;
}

static void layout_spellcheck_block(fl_BlockLayout * pBL)
{
	if (!pBL)
		return;
#ifdef ENABLE_SPELL
	for (int i = 0; i < 16; ++i)
	{
		if (pBL->checkSpelling())
			break;
	}
#endif
}

} // namespace

TFTEST_MAIN("header formatAll keeps a visible paragraph and reformats the header")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);
	TFPASS(doc->insertSpan(layout_first_block_content(doc), std::string("VisibleBody")));

	const PT_DocPosition sectionPos = layout_first_strux_pos(doc, PTX_Section);
	const PP_PropertyVector sectionAtts = {"header", "1"};
	const PP_PropertyVector sectionProps = {
		"page-margin-top", "1in",
		"page-margin-header", "0.5in"
	};
	TFPASS(doc->changeStruxFmt(PTC_AddFmt, sectionPos, sectionPos,
		sectionAtts, sectionProps, PTX_Section));

	pf_Frag_Strux * header = nullptr;
	const PP_PropertyVector headerAtts = {"type", "header", "id", "1"};
	TFPASS(doc->insertStrux(layout_document_end(doc), PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &header));
	TFPASS(header != nullptr);
	if (header)
	{
		const PT_DocPosition headerAt = header->getPos() + header->getLength();
		TFPASS(doc->insertStrux(headerAt, PTX_Block));
		TFPASS(doc->insertSpan(headerAt + 1, std::string("HeaderText")));
	}

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();

	TFPASS(pLayout->countPages() >= 1);
	TFPASS(layout_collect_doc_text(doc).find("VisibleBody") != std::string::npos);

	fl_DocSectionLayout * pDSL = pLayout->getFirstSection();
	TFPASS(pDSL != nullptr);
	fl_BlockLayout * pBody = pDSL ? pDSL->getFirstBlock() : nullptr;
	TFPASS(pBody != nullptr);
	if (pBody)
		TFPASS(pBody->getFirstContainer() != nullptr);

	fl_HdrFtrSectionLayout * pHdr = layout_find_hdrftr(pLayout);
	TFPASS(pHdr != nullptr);
	if (pHdr)
	{
		pHdr->format();
		TFPASS(pHdr->getNewContainer() != nullptr);
		pHdr->format();
		pLayout->formatAll();
		TFPASS(pLayout->countPages() >= 1);
	}

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("header format survives a missing column and a null doc section")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);
	TFPASS(doc->insertSpan(layout_first_block_content(doc), std::string("Body")));

	const PT_DocPosition sectionPos = layout_first_strux_pos(doc, PTX_Section);
	const PP_PropertyVector sectionAtts = {"header", "1"};
	TFPASS(doc->changeStruxFmt(PTC_AddFmt, sectionPos, sectionPos,
		sectionAtts, PP_NOPROPS, PTX_Section));

	pf_Frag_Strux * header = nullptr;
	const PP_PropertyVector headerAtts = {"type", "header", "id", "1"};
	TFPASS(doc->insertStrux(layout_document_end(doc), PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &header));
	TFPASS(header != nullptr);
	if (header)
	{
		const PT_DocPosition headerAt = header->getPos() + header->getLength();
		TFPASS(doc->insertStrux(headerAt, PTX_Block));
		TFPASS(doc->insertSpan(headerAt + 1, std::string("Hdr")));
	}

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();
	TFPASS(pLayout->countPages() >= 1);

	fl_DocSectionLayout * pDSL = pLayout->getFirstSection();
	fl_HdrFtrSectionLayout * pHdr = layout_find_hdrftr(pLayout);
	TFPASS(pDSL != nullptr);
	TFPASS(pHdr != nullptr);

	if (pDSL && pHdr)
	{
		pDSL->collapse();
		TFPASS(pDSL->getFirstContainer() == nullptr);
		TFPASS(pHdr->getNewContainer() != nullptr);
		pHdr->addValidPages();
		pHdr->format();

		pLayout->formatAll();
		TFPASS(pLayout->countPages() >= 1);

		pHdr->setDocSectionLayout(nullptr);
		TFPASS(pHdr->getDocSectionLayout() == nullptr);
		TFPASS(pHdr->getNewContainer() != nullptr);
		pHdr->addValidPages();
		pHdr->format();
	}

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("XAP_Dictionary loads UTF-8 custom words and survives save reload")
{
	const std::string dictPath = UT_createTmpFile("abiword-custom-dic", ".dic");
	TFPASS(!dictPath.empty());
	if (dictPath.empty())
		return;

	FILE * out = std::fopen(dictPath.c_str(), "wb");
	TFPASS(out != nullptr);
	if (!out)
	{
		std::remove(dictPath.c_str());
		return;
	}

	const char utf8Words[] = "привет\ncafé\n";
	TFPASS(layout_write_all(out, utf8Words, sizeof(utf8Words) - 1));
	std::fclose(out);

	{
		XAP_Dictionary dict(dictPath.c_str());
		TFPASS(dict.load());

		UT_UCS4String privet("привет");
		UT_UCS4String cafe("café");
		TFPASS(dict.isWord(privet.ucs4_str(), static_cast<UT_uint32>(privet.size())));
		TFPASS(dict.isWord(cafe.ucs4_str(), static_cast<UT_uint32>(cafe.size())));
		TFPASS(dict.addWord("niño"));

		UT_GenericVector<UT_UCS4Char *> suggestions;
		dict.suggestWord(&suggestions, cafe.ucs4_str(), 0);
		TFPASS(suggestions.getItemCount() == 0);
		TFPASS(dict.save());
	}

	{
		XAP_Dictionary reloaded(dictPath.c_str());
		TFPASS(reloaded.load());
		UT_UCS4String privet("привет");
		UT_UCS4String cafe("café");
		UT_UCS4String nino("niño");
		TFPASS(reloaded.isWord(privet.ucs4_str(), static_cast<UT_uint32>(privet.size())));
		TFPASS(reloaded.isWord(cafe.ucs4_str(), static_cast<UT_uint32>(cafe.size())));
		TFPASS(reloaded.isWord(nino.ucs4_str(), static_cast<UT_uint32>(nino.size())));

		UT_GenericVector<UT_UCS4Char *> suggestions;
		reloaded.suggestWord(&suggestions, privet.ucs4_str(), 0);
		TFPASS(suggestions.getItemCount() == 0);
		reloaded.suggestWord(nullptr, privet.ucs4_str(), static_cast<UT_uint32>(privet.size()));
	}

	std::remove(dictPath.c_str());

	const std::string crlfPath = UT_createTmpFile("abiword-custom-dic-crlf", ".dic");
	TFPASS(!crlfPath.empty());
	if (crlfPath.empty())
		return;

	FILE * crlfOut = std::fopen(crlfPath.c_str(), "wb");
	TFPASS(crlfOut != nullptr);
	if (!crlfOut)
	{
		std::remove(crlfPath.c_str());
		return;
	}

	const char crlfWords[] = "привет\r\ncafé\r\nniño\r\n";
	TFPASS(layout_write_all(crlfOut, crlfWords, sizeof(crlfWords) - 1));
	std::fclose(crlfOut);

	{
		XAP_Dictionary crlfDict(crlfPath.c_str());
		TFPASS(crlfDict.load());
		UT_UCS4String privet("привет");
		UT_UCS4String cafe("café");
		UT_UCS4String nino("niño");
		TFPASS(crlfDict.isWord(privet.ucs4_str(), static_cast<UT_uint32>(privet.size())));
		TFPASS(crlfDict.isWord(cafe.ucs4_str(), static_cast<UT_uint32>(cafe.size())));
		TFPASS(crlfDict.isWord(nino.ucs4_str(), static_cast<UT_uint32>(nino.size())));
	}

	std::remove(crlfPath.c_str());
}

TFTEST_MAIN("personal dictionary is consulted by layout spell check")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	UT_UCS4String custom("ZxqwvutAbiSpell");
	TFPASS(app->addWordToDict(custom.ucs4_str(), static_cast<UT_uint32>(custom.size())));
	TFPASS(app->isWordInDict(custom.ucs4_str(), static_cast<UT_uint32>(custom.size())));

	UT_UCS4String cafe("café");
	TFPASS(app->addWordToDict(cafe.ucs4_str(), static_cast<UT_uint32>(cafe.size())));
	TFPASS(app->isWordInDict(cafe.ucs4_str(), static_cast<UT_uint32>(cafe.size())));

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);
	TFPASS(doc->insertSpan(layout_first_block_content(doc), std::string("ZxqwvutAbiSpell")));

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();
	TFPASS(pLayout->countPages() >= 1);

	fl_BlockLayout * pBL = pView->getCurrentBlock();
	if (!pBL && pLayout->getFirstSection())
		pBL = pLayout->getFirstSection()->getFirstBlock();
	TFPASS(pBL != nullptr);
	layout_spellcheck_block(pBL);
#ifdef ENABLE_SPELL
	if (pBL && pBL->getSpellSquiggles())
		TFPASS(pBL->getSpellSquiggles()->get(0).get() == nullptr);
#endif

	delete pView;
	delete pLayout;
	doc->unref();
}

TFTEST_MAIN("spell checker language cache follows FV_View layout")
{
	XAP_App * app = XAP_App::getApp();
	TFPASS(app != nullptr);
	if (!app)
		return;

	TestGraphicsHolder gfx;
	TFPASS(gfx.pG != nullptr);
	if (!gfx.pG)
		return;

	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	const PT_DocPosition body = layout_first_block_content(doc);
	TFPASS(doc->insertSpan(body, std::string("hello bonjour monde")));
	const PP_PropertyVector langEn = {"lang", "en-US"};
	const PP_PropertyVector langFr = {"lang", "fr-FR"};
	TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + 5, PP_NOPROPS, langEn));
	TFPASS(doc->changeSpanFmt(PTC_AddFmt, body + 6, body + 13, PP_NOPROPS, langFr));

	FL_DocLayout * pLayout = new FL_DocLayout(doc, gfx.pG);
	FV_View * pView = new FV_View(app, nullptr, pLayout);
	pLayout->fillLayouts();
	pLayout->formatAll();
	TFPASS(pLayout->countPages() >= 1);

	fl_BlockLayout * pBL = pView->getBlockAtPosition(body);
	if (!pBL && pLayout->getFirstSection())
		pBL = pLayout->getFirstSection()->getFirstBlock();
	TFPASS(pBL != nullptr);

	layout_spellcheck_block(pBL);
#ifdef ENABLE_SPELL
	SpellChecker * lastAfterMixed = SpellManager::instance().lastDictionary();
#endif

	TFPASS(doc->changeSpanFmt(PTC_AddFmt, body + 14, body + 19, PP_NOPROPS, langEn));
	pLayout->updateLayout();
	layout_spellcheck_block(pBL);

	TFPASS(doc->changeSpanFmt(PTC_RemoveFmt, body, body + 19, PP_NOPROPS, langEn));
	TFPASS(doc->changeSpanFmt(PTC_RemoveFmt, body + 6, body + 13, PP_NOPROPS, langFr));
	pLayout->updateLayout();
	layout_spellcheck_block(pBL);

	TFPASS(doc->changeSpanFmt(PTC_AddFmt, body, body + 19, PP_NOPROPS, langEn));
	pLayout->updateLayout();
	layout_spellcheck_block(pBL);
#ifdef ENABLE_SPELL
	if (lastAfterMixed)
	{
		SpellChecker * lastAfterEnglish = SpellManager::instance().lastDictionary();
		TFPASS(lastAfterEnglish != nullptr);
		if (lastAfterEnglish)
			TFPASS(lastAfterEnglish->getLanguage() == "en-US");
	}
#endif

	delete pView;
	delete pLayout;
	doc->unref();
}
