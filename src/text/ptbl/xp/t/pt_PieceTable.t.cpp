/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiWord
 * Copyright (C) 2011 Hub Figuiere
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


#include <cstring>
#include <string>

#include "tf_test.h"
#include "pt_PieceTable.h"
#include "pd_Document.h"
#include "pd_Style.h"
#include "pf_Frag_Object.h"
#include "pf_Frag_Strux.h"
#include "pf_Frag_Strux_Block.h"
#include "pf_Frag_Text.h"
#include "pf_Fragments.h"
#include "pt_Types.h"
#include "ut_vector.h"

#define TFSUITE "core.text.ptbl.piecetable"

static std::string collect_pt_text(PD_Document * doc)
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

TFTEST_MAIN("pt_PieceTable")
{
	pt_PieceTable pt(nullptr);

	TFPASS(pt.getDocument() == nullptr);

	// we need to set the state to loading.
	pt.setPieceTableState(PTS_Loading);

	const PP_PropertyVector attrs = {
		"foo", "bar"
	};

	pf_Frag_Strux *frag = nullptr;
	TFPASS(pt.appendStrux(PTX_Block, attrs, &frag));
	TFPASS(frag);
	TFPASS(frag->getType() == pf_Frag::PFT_Strux);

	TFPASS(pt.appendFmtMark());
}

TFTEST_MAIN("pt_PieceTable multi-fragment delete and undo/redo")
{
	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	PT_DocPosition startPos = 2;
	TFPASS(doc->insertSpan(startPos, std::string("Alpha Beta Gamma")));
	TFPASS(collect_pt_text(doc) == "Alpha Beta Gamma");

	// Format "Beta" as bold so the paragraph splits into 3 separate text fragments.
	const PP_PropertyVector boldProps = { "font-weight", "bold" };
	TFPASS(doc->changeSpanFmt(PTC_AddFmt, startPos + 6, startPos + 10, PP_NOPROPS, boldProps));
	TFPASS(collect_pt_text(doc) == "Alpha Beta Gamma");

	// Delete across all 3 fragments ("ha Beta Ga").
	UT_uint32 deletedCount = 0;
	doc->beginUserAtomicGlob();
	TFPASS(doc->deleteSpan(startPos + 3, startPos + 13, nullptr, deletedCount));
	doc->endUserAtomicGlob();
	TFPASS(deletedCount == 10);
	TFPASS(collect_pt_text(doc) == "Alpmma");

	// Undo must restore all 3 fragments cleanly.
	TFPASS(doc->undoCmd(1));
	TFPASS(collect_pt_text(doc) == "Alpha Beta Gamma");

	// Redo must re-apply the multi-fragment delete.
	TFPASS(doc->redoCmd(1));
	TFPASS(collect_pt_text(doc) == "Alpmma");

	doc->unref();
}

TFTEST_MAIN("pt_PieceTable table insert and atomic undo/redo")
{
	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	PT_DocPosition pos = 2;
	TFPASS(doc->insertSpan(pos, std::string("Before")));

	doc->beginUserAtomicGlob();
	PT_DocPosition tpos = pos + 6;
	TFPASS(doc->insertStrux(tpos, PTX_SectionTable));
	tpos += 1;

	const PP_PropertyVector cell0 = {
		"top-attach", "0", "bot-attach", "1", "left-attach", "0", "right-attach", "1"
	};
	TFPASS(doc->insertStrux(tpos, PTX_SectionCell, PP_NOPROPS, cell0));
	tpos += 1;
	TFPASS(doc->insertStrux(tpos, PTX_Block));
	tpos += 1;
	TFPASS(doc->insertSpan(tpos, std::string("C1")));
	tpos += 2;
	TFPASS(doc->insertStrux(tpos, PTX_EndCell));
	tpos += 1;

	const PP_PropertyVector cell1 = {
		"top-attach", "0", "bot-attach", "1", "left-attach", "1", "right-attach", "2"
	};
	TFPASS(doc->insertStrux(tpos, PTX_SectionCell, PP_NOPROPS, cell1));
	tpos += 1;
	TFPASS(doc->insertStrux(tpos, PTX_Block));
	tpos += 1;
	TFPASS(doc->insertSpan(tpos, std::string("C2")));
	tpos += 2;
	TFPASS(doc->insertStrux(tpos, PTX_EndCell));
	tpos += 1;

	TFPASS(doc->insertStrux(tpos, PTX_EndTable));
	doc->endUserAtomicGlob();

	TFPASS(collect_pt_text(doc) == "BeforeC1C2");

	// Atomic undo removes the whole table in one step.
	TFPASS(doc->undoCmd(1));
	TFPASS(collect_pt_text(doc) == "Before");

	// Redo restores the whole table.
	TFPASS(doc->redoCmd(1));
	TFPASS(collect_pt_text(doc) == "BeforeC1C2");

	doc->unref();
}

static pf_Frag * last_content_frag(PD_Document * doc)
{
	pf_Frag * last = nullptr;
	if (!doc || !doc->getPieceTable())
		return nullptr;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_EndOfDoc)
			last = f;
	}
	return last;
}

static bool used_styles_contain(PD_Document * doc, const char * name)
{
	UT_GenericVector<PD_Style *> vec;
	doc->getAllUsedStyles(&vec);
	for (UT_sint32 i = 0; i < vec.getItemCount(); ++i)
	{
		PD_Style * pStyle = vec.getNthItem(i);
		if (pStyle && pStyle->getName() && strcmp(pStyle->getName(), name) == 0)
			return true;
	}
	return false;
}

TFTEST_MAIN("pt_PieceTable last content fragment is visited")
{
	PD_Document * tableDoc = new PD_Document();
	TFPASS(tableDoc->newDocument() == UT_OK);

	PT_DocPosition tpos = 2;
	TFPASS(tableDoc->insertStrux(tpos, PTX_SectionTable));
	tpos += 1;

	const PP_PropertyVector cell0 = {
		"top-attach", "0", "bot-attach", "1", "left-attach", "0", "right-attach", "1"
	};
	TFPASS(tableDoc->insertStrux(tpos, PTX_SectionCell, PP_NOPROPS, cell0));
	tpos += 1;
	TFPASS(tableDoc->insertStrux(tpos, PTX_Block));
	tpos += 1;
	TFPASS(tableDoc->insertSpan(tpos, std::string("Cell")));
	tpos += 4;
	TFPASS(tableDoc->insertStrux(tpos, PTX_EndCell));
	tpos += 1;
	TFPASS(tableDoc->insertStrux(tpos, PTX_EndTable));

	pf_Frag_Strux * tableStrux = nullptr;
	pf_Frag_Strux * endTable = nullptr;
	for (pf_Frag * f = tableDoc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Strux)
			continue;
		pf_Frag_Strux * pfs = static_cast<pf_Frag_Strux *>(f);
		if (pfs->getStruxType() == PTX_SectionTable)
			tableStrux = pfs;
		else if (pfs->getStruxType() == PTX_EndTable)
			endTable = pfs;
	}
	TFPASS(tableStrux);
	TFPASS(endTable);
	if (!tableStrux || !endTable)
	{
		tableDoc->unref();
		return;
	}

	PT_DocPosition docEnd = 0;
	TFPASS(tableDoc->getBounds(true, docEnd));
	PT_DocPosition afterTable = tableDoc->getStruxPosition(endTable) + endTable->getLength();
	if (afterTable < docEnd)
	{
		UT_uint32 deletedCount = 0;
		TFPASS(tableDoc->deleteSpan(afterTable, docEnd, nullptr, deletedCount, true));
		endTable = nullptr;
		tableStrux = nullptr;
		for (pf_Frag * f = tableDoc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
		{
			if (f->getType() != pf_Frag::PFT_Strux)
				continue;
			pf_Frag_Strux * pfs = static_cast<pf_Frag_Strux *>(f);
			if (pfs->getStruxType() == PTX_SectionTable)
				tableStrux = pfs;
			else if (pfs->getStruxType() == PTX_EndTable)
				endTable = pfs;
		}
		TFPASS(tableStrux);
		TFPASS(endTable);
		if (!tableStrux || !endTable)
		{
			tableDoc->unref();
			return;
		}
	}

	pf_Frag * lastContent = last_content_frag(tableDoc);
	TFPASS(lastContent);
	TFPASS(lastContent->getType() == pf_Frag::PFT_Strux);
	TFPASS(static_cast<pf_Frag_Strux *>(lastContent)->getStruxType() == PTX_EndTable);
	TFPASS(tableDoc->getPieceTable()->getFragments().getLast() == lastContent);

	const pf_Frag_Strux * foundEnd = tableDoc->getEndTableStruxFromTableStrux(tableStrux);
	TFPASS(foundEnd);
	TFPASS(foundEnd == endTable);

	tableDoc->unref();

	PD_Document * styleDoc = new PD_Document();
	TFPASS(styleDoc->newDocument() == UT_OK);
	TFPASS(styleDoc->insertSpan(2, std::string("First")));

	PT_DocPosition endPos = 0;
	TFPASS(styleDoc->getBounds(true, endPos));
	TFPASS(styleDoc->insertStrux(endPos, PTX_Block));

	const PP_PropertyVector styleDef = {
		"name", "LastParaOnly",
		"type", "P",
		"basedon", "Normal",
		"followedby", "Normal"
	};
	TFPASS(styleDoc->appendStyle(styleDef));

	TFPASS(styleDoc->getBounds(true, endPos));
	const PP_PropertyVector styleAtts = {
		"style", "LastParaOnly"
	};
	TFPASS(styleDoc->changeStruxFmt(PTC_AddFmt, endPos, endPos, styleAtts, PP_NOPROPS, PTX_Block));

	pf_Frag_Strux * lastBlock = nullptr;
	for (pf_Frag * f = styleDoc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() == pf_Frag::PFT_Strux)
		{
			pf_Frag_Strux * pfs = static_cast<pf_Frag_Strux *>(f);
			if (pfs->getStruxType() == PTX_Block)
				lastBlock = pfs;
		}
	}
	TFPASS(lastBlock);
	if (!lastBlock)
	{
		styleDoc->unref();
		return;
	}

	pf_Frag * lastStyled = styleDoc->getPieceTable()->getFragments().getLast();
	TFPASS(lastStyled);
	TFPASS(lastStyled == lastBlock || lastStyled->getPrev() == lastBlock);

	PD_Style * lastBlockStyle = styleDoc->getStyleFromStrux(lastBlock);
	TFPASS(lastBlockStyle);
	TFPASS(lastBlockStyle->getName() && strcmp(lastBlockStyle->getName(), "LastParaOnly") == 0);

	TFPASS(used_styles_contain(styleDoc, "LastParaOnly"));

	TFPASS(styleDoc->removeStyle("LastParaOnly"));

	PD_Style * afterRemove = styleDoc->getStyleFromStrux(lastBlock);
	TFFAIL(afterRemove && afterRemove->getName() && strcmp(afterRemove->getName(), "LastParaOnly") == 0);
	TFFAIL(used_styles_contain(styleDoc, "LastParaOnly"));

	styleDoc->unref();
}

static UT_uint32 count_hyperlink_objects(PD_Document * doc)
{
	UT_uint32 count = 0;
	if (!doc || !doc->getPieceTable())
		return 0;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Object)
			continue;
		if (static_cast<pf_Frag_Object *>(f)->getObjectType() == PTO_Hyperlink)
			++count;
	}
	return count;
}

static UT_uint32 count_hdrftr_strux(PD_Document * doc)
{
	UT_uint32 count = 0;
	if (!doc || !doc->getPieceTable())
		return 0;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Strux)
			continue;
		if (static_cast<pf_Frag_Strux *>(f)->getStruxType() == PTX_SectionHdrFtr)
			++count;
	}
	return count;
}

TFTEST_MAIN("pt_PieceTable hyperlink on last content fragment is found")
{
	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	TFPASS(doc->insertSpan(2, std::string("Hello")));

	PT_DocPosition endPos = 0;
	TFPASS(doc->getBounds(true, endPos));
	const PP_PropertyVector href = {
		"xlink:href", "https://example.test/last"
	};
	TFPASS(doc->insertObject(endPos, PTO_Hyperlink, href, PP_NOPROPS));
	TFPASS(doc->getBounds(true, endPos));
	TFPASS(doc->insertSpan(endPos, std::string("Link")));
	TFPASS(doc->getBounds(true, endPos));
	TFPASS(doc->insertObject(endPos, PTO_Hyperlink, PP_NOPROPS, PP_NOPROPS));

	pf_Frag * lastContent = last_content_frag(doc);
	TFPASS(lastContent);
	TFPASS(lastContent->getType() == pf_Frag::PFT_Object);
	TFPASS(static_cast<pf_Frag_Object *>(lastContent)->getObjectType() == PTO_Hyperlink);
	TFPASS(doc->getPieceTable()->getFragments().getLast() == lastContent);
	TFPASS(count_hyperlink_objects(doc) == 2);

	// Inserting a block inside the hyperlink asks _findNextHyperlink to
	// locate the closing marker. If that marker is the last content
	// fragment, the old loop stopped before examining it and left a
	// duplicate end hyperlink behind.
	PT_DocPosition splitPos = lastContent->getPos() - 2;
	TFPASS(doc->insertStrux(splitPos, PTX_Block));
	TFPASS(count_hyperlink_objects(doc) == 2);
	TFPASS(collect_pt_text(doc) == "HelloLink");

	doc->unref();
}

TFTEST_MAIN("pt_PieceTable section delete still sees a trailing header")
{
	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	pf_Frag_Strux * firstSection = nullptr;
	for (pf_Frag * f = doc->getPieceTable()->getFragments().getFirst(); f; f = f->getNext())
	{
		if (f->getType() != pf_Frag::PFT_Strux)
			continue;
		pf_Frag_Strux * pfs = static_cast<pf_Frag_Strux *>(f);
		if (pfs->getStruxType() == PTX_Section)
		{
			firstSection = pfs;
			break;
		}
	}
	TFPASS(firstSection);
	if (!firstSection)
	{
		doc->unref();
		return;
	}

	TFPASS(doc->insertSpan(2, std::string("Body")));

	PT_DocPosition endPos = 0;
	TFPASS(doc->getBounds(true, endPos));
	pf_Frag_Strux * secondSection = nullptr;
	const PP_PropertyVector sectionAtts = {
		"header", "1"
	};
	TFPASS(doc->insertStrux(endPos, PTX_Section, sectionAtts, PP_NOPROPS, &secondSection));
	TFPASS(secondSection);
	if (!secondSection)
	{
		doc->unref();
		return;
	}

	const PT_DocPosition secondSectionPos = doc->getStruxPosition(secondSection);

	TFPASS(doc->getBounds(true, endPos));
	TFPASS(doc->insertStrux(endPos, PTX_Block));
	TFPASS(doc->getBounds(true, endPos));
	TFPASS(doc->insertSpan(endPos, std::string("Next")));

	const UT_uint32 hdrBefore = count_hdrftr_strux(doc);
	TFPASS(doc->getBounds(true, endPos));
	pf_Frag_Strux * header = nullptr;
	const PP_PropertyVector headerAtts = {
		"type", "header", "id", "1"
	};
	TFPASS(doc->insertStrux(endPos, PTX_SectionHdrFtr, headerAtts, PP_NOPROPS, &header));
	TFPASS(header);

	pf_Frag * lastContent = last_content_frag(doc);
	TFPASS(lastContent);
	TFPASS(lastContent == header);
	TFPASS(doc->getPieceTable()->getFragments().getLast() == lastContent);
	TFPASS(count_hdrftr_strux(doc) == hdrBefore + 1);

	// Delete the second section without including the trailing header
	// strux. The cleanup scan must still visit that last content fragment.
	const PT_DocPosition headerPos = header->getPos();
	UT_uint32 deletedCount = 0;
	TFPASS(doc->deleteSpan(secondSectionPos, headerPos, nullptr, deletedCount, true));
	TFPASS(count_hdrftr_strux(doc) == hdrBefore);
	TFPASS(collect_pt_text(doc).find("Next") == std::string::npos);
	TFPASS(collect_pt_text(doc).find("Body") != std::string::npos);

	doc->unref();
}

TFTEST_MAIN("Incomplete collaboration revision docprop is ignored")
{
	PD_Document * doc = new PD_Document();
	TFPASS(doc->newDocument() == UT_OK);

	const UT_uint32 before = static_cast<UT_uint32>(doc->getRevisions().size());
	const PP_PropertyVector incomplete = {
		"docprop", "revision",
		"revision", "7"
	};
	TFPASS(doc->changeDocPropeties(incomplete, PP_NOPROPS));
	TFPASS(doc->getRevisions().size() == before);

	const PP_PropertyVector complete = {
		"docprop", "revision",
		"revision", "7",
		"revision-desc", "collab",
		"revision-time", "100",
		"revision-ver", "1"
	};
	TFPASS(doc->changeDocPropeties(complete, PP_NOPROPS));
	TFPASS(doc->getRevisions().size() == before + 1);
	if (doc->getRevisions().size() == before + 1)
		TFPASS(doc->getRevisions().back().getId() == 7);

	doc->unref();
}
