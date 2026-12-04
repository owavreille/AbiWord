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


#include <string>

#include "tf_test.h"
#include "pt_PieceTable.h"
#include "pd_Document.h"
#include "pf_Frag_Strux_Block.h"
#include "pf_Frag_Text.h"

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
