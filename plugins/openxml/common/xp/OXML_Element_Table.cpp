/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; indent-tabs-mode: t; -*- */
/* AbiSource
 *
 * Copyright (C) 2008 Firat Kiyak <firatkiyak@gmail.com>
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

#include "ut_types.h"
#include "ut_string.h"
#include "pd_Document.h"
#include "OXML_Element_Table.h"

OXML_Element_Table::OXML_Element_Table(const std::string & id)
	: OXML_Element(id, TBL_TAG, TABLE),
	m_currentRowNumber(0),
	m_currentColNumber(0)
{
}

OXML_Element_Table::~OXML_Element_Table()
{

}

UT_Error OXML_Element_Table::serialize(IE_Exp_OpenXML* exporter)
{
	UT_Error err = UT_OK;

	err = exporter->startTable(TARGET);
	if(err != UT_OK)
		return err;

	err = this->serializeProperties(exporter);
	if(err != UT_OK)
		return err;

	//set the row numbers
	OXML_ElementVector::size_type i;
	unsigned int rowIdx = 0;
	OXML_ElementVector children = getChildren();
	for (i = 0; i < children.size(); i++)
	{
		if (children[i]->getTag() == TR_TAG)
		{
			OXML_Element_Row* r = static_cast<OXML_Element_Row*>(children[i].get());
			r->setRowNumber(rowIdx++);
		}
	}

	err = this->serializeChildren(exporter);
	if(err != UT_OK)
		return err;

	return exporter->finishTable(TARGET);
}

UT_Error OXML_Element_Table::serializeProperties(IE_Exp_OpenXML* exporter)
{
	UT_Error err = UT_OK;
	const gchar* szValue = nullptr;

	if(getProperty("table-column-props", szValue) == UT_OK)
	{
		std::string col(szValue);
		std::string token("");

		std::string::size_type prev = -1;
		std::string::size_type pos = col.find_first_of("/");
		
		while (pos != std::string::npos) 
		{
			token = col.substr(prev+1, pos-prev-1);
			columnWidth.push_back(token);
			prev = pos;	
			pos = col.find_first_of("/", pos + 1);
		}
	}

	if(getProperty("table-row-heights", szValue) == UT_OK)
	{
		std::string rowHeights(szValue);
		std::string token("");

		std::string::size_type prev = -1;
		std::string::size_type pos = rowHeights.find_first_of("/");
		
		while (pos != std::string::npos) 
		{
			token = rowHeights.substr(prev+1, pos-prev-1);
			rowHeight.push_back(token);
			prev = pos;	
			pos = rowHeights.find_first_of("/", pos + 1);
		}
	}

	err = exporter->startTableProperties(TARGET);
	if(err != UT_OK)
		return err;

	if(getProperty("background-color", szValue) == UT_OK)
	{
		err = exporter->setBackgroundColor(TARGET, szValue);
		if(err != UT_OK)
			return err;
	}

	err = exporter->startTableBorderProperties(TARGET);
	if(err != UT_OK)
		return err;

	const gchar* borderType = nullptr;
	const gchar* color = nullptr;
	const gchar* size = nullptr;

	//left border
	borderType = "single";
	if(getProperty("left-style", szValue) == UT_OK)
	{
		if(strcmp(szValue, "1") != 0)
		{
			 borderType = "dashed";
		}
	}

	color = nullptr;
	if(getProperty("left-color", szValue) == UT_OK)
	{
		color = szValue;
	}

	size = nullptr;
	if(getProperty("left-thickness", szValue) == UT_OK)
	{
		size = szValue;
	}

	err = exporter->setTableBorder(TARGET, "left", borderType, color, size);
	if(err != UT_OK)
		return err;

	//right border
	borderType = "single";
	if(getProperty("right-style", szValue) == UT_OK)
	{
		if(strcmp(szValue, "1") != 0)
		{
			 borderType = "dashed";
		}
	}

	color = nullptr;
	if(getProperty("right-color", szValue) == UT_OK)
	{
		color = szValue;
	}

	size = nullptr;
	if(getProperty("right-thickness", szValue) == UT_OK)
	{
		size = szValue;
	}
	err = exporter->setTableBorder(TARGET, "right", borderType, color, size);
	if(err != UT_OK)
		return err;

	//top border
	borderType = "single";
	if(getProperty("top-style", szValue) == UT_OK)
	{
		if(strcmp(szValue, "1") != 0)
		{
			 borderType = "dashed";
		}
	}

	color = nullptr;
	if(getProperty("top-color", szValue) == UT_OK)
	{
		color = szValue;
	}

	size = nullptr;
	if(getProperty("top-thickness", szValue) == UT_OK)
	{
		size = szValue;
	}
	err = exporter->setTableBorder(TARGET, "top", borderType, color, size);
	if(err != UT_OK)
		return err;

	//bottom border
	borderType = "single";
	if(getProperty("bot-style", szValue) == UT_OK)
	{
		if(strcmp(szValue, "1") != 0)
		{
			 borderType = "dashed";
		}
	}

	color = nullptr;
	if(getProperty("bot-color", szValue) == UT_OK)
	{
		color = szValue;
	}

	size = nullptr;
	if(getProperty("bot-thickness", szValue) == UT_OK)
	{
		size = szValue;
	}
	err = exporter->setTableBorder(TARGET, "bottom", borderType, color, size);
	if(err != UT_OK)
		return err;


	err = exporter->finishTableBorderProperties(TARGET);
	if(err != UT_OK)
		return err;

	err = exporter->finishTableProperties(TARGET);
	if(err != UT_OK)
		return err;

	if(!columnWidth.empty())
	{
		err = exporter->startTableGrid(TARGET);
		if(err != UT_OK)
			return err;
		for(size_t col = 0; col < columnWidth.size(); ++col)
		{
			err = exporter->setGridCol(TARGET, columnWidth[col].c_str());
			if(err != UT_OK)
				return err;
		}
		err = exporter->finishTableGrid(TARGET);
		if(err != UT_OK)
			return err;
	}
	return UT_OK;
}

UT_Error OXML_Element_Table::serializeChildren(IE_Exp_OpenXML* exporter)
{
	UT_Error ret = UT_OK;

	OXML_ElementVector::size_type i;
	OXML_ElementVector children = getChildren();
	int rowNumber = 0;
	for (i = 0; i < children.size(); i++)
	{
		if (children[i]->getTag() != BOOK_TAG && children[i]->getTag() != CMT_TAG)
			m_currentRowNumber = rowNumber++;
		ret = children[i]->serialize(exporter);
		if(ret != UT_OK)
			return ret;
	}

	return ret;
}

UT_Error OXML_Element_Table::addChildrenToPT(PD_Document * pDocument)
{
	UT_Error ret = UT_OK;
	UT_Error temp = UT_OK;
	std::vector<OXML_Element*>::size_type i;
	OXML_ElementVector children = getChildren();
	int rowNumber = 0;
	
	for (i = 0; i < children.size(); i++)
	{
		if(children[i]->getTag() != BOOK_TAG && children[i]->getTag() != CMT_TAG)
		{
			m_currentRowNumber = rowNumber++;
			temp = children[i]->addToPT(pDocument);
			if (temp != UT_OK)
				ret = temp;
		}
	}
	return ret;
}

UT_Error OXML_Element_Table::addToPT(PD_Document * pDocument)
{
	UT_Error ret = UT_OK;

	const gchar * bgColor = nullptr;
	if(getProperty("background-color", bgColor) != UT_OK)
		bgColor = nullptr;

	//OpenXML supports bookmarks anywhere in the tables
	//We will append children bookmarks that go inside table here
	//to point to the beginning of table instead of correct locations
	//TODO: this needs to be fixed in piece table?
	OXML_ElementVector children = getChildren();
	OXML_ElementVector::size_type i;
	for (i = 0; i < children.size(); i++)
	{
		if(bgColor)
		{
			children[i]->setProperty("background-color", bgColor); //apply directly to row
		}
					
		if(children[i]->getTag() == BOOK_TAG || children[i]->getTag() == CMT_TAG)
		{
			ret = children[i]->addToPT(pDocument);
			if (ret != UT_OK)
				return ret;
		}
	}

	// Apply Word-like default cell padding if tblCellMar was not specified.
	const gchar* szMargin = nullptr;
	if(getProperty("cell-margin-left", szMargin) != UT_OK || !szMargin)
		setProperty("cell-margin-left", "0.08in");
	if(getProperty("cell-margin-right", szMargin) != UT_OK || !szMargin)
		setProperty("cell-margin-right", "0.08in");
	if(getProperty("cell-margin-top", szMargin) != UT_OK || !szMargin)
		setProperty("cell-margin-top", "0.03in");
	if(getProperty("cell-margin-bottom", szMargin) != UT_OK || !szMargin)
		setProperty("cell-margin-bottom", "0.03in");

	// Propagate insideH / insideV borders to interior cell edges.
	const gchar * inHStyle = nullptr, * inHColor = nullptr, * inHThick = nullptr;
	const gchar * inVStyle = nullptr, * inVColor = nullptr, * inVThick = nullptr;
	getProperty("insideH-style", inHStyle);
	getProperty("insideH-color", inHColor);
	getProperty("insideH-thickness", inHThick);
	getProperty("insideV-style", inVStyle);
	getProperty("insideV-color", inVColor);
	getProperty("insideV-thickness", inVThick);

	const UT_sint32 numRows = static_cast<UT_sint32>(m_rows.size());
	UT_sint32 numCols = static_cast<UT_sint32>(columnWidth.size());
	if(inHStyle || inHColor || inHThick || inVStyle || inVColor || inVThick)
	{
		for(OXML_Element_Row * pRow : m_rows)
		{
			if(!pRow)
				continue;
			for(const OXML_SharedElement & child : pRow->getChildren())
			{
				if(!child || child->getTag() != TC_TAG)
					continue;
				OXML_Element_Cell * pCell = static_cast<OXML_Element_Cell *>(child.get());
				if(pCell->getRight() > numCols)
					numCols = pCell->getRight();
			}
		}
		auto applyBorder = [](OXML_Element_Cell * cell, const std::string & side,
							  const gchar * style, const gchar * color, const gchar * thick) {
			if(style)
				cell->setProperty(side + "-style", style);
			if(color)
				cell->setProperty(side + "-color", color);
			if(thick)
				cell->setProperty(side + "-thickness", thick);
		};
		for(OXML_Element_Row * pRow : m_rows)
		{
			if(!pRow)
				continue;
			for(const OXML_SharedElement & child : pRow->getChildren())
			{
				if(!child || child->getTag() != TC_TAG)
					continue;
				OXML_Element_Cell * pCell = static_cast<OXML_Element_Cell *>(child.get());
				if(inHStyle || inHColor || inHThick)
				{
					if(pCell->getTop() > 0)
						applyBorder(pCell, "top", inHStyle, inHColor, inHThick);
					if(pCell->getBottom() < numRows)
						applyBorder(pCell, "bot", inHStyle, inHColor, inHThick);
				}
				if(inVStyle || inVColor || inVThick)
				{
					if(pCell->getLeft() > 0)
						applyBorder(pCell, "left", inVStyle, inVColor, inVThick);
					if(pCell->getRight() < numCols)
						applyBorder(pCell, "right", inVStyle, inVColor, inVThick);
				}
			}
		}
	}

	const PP_PropertyVector atts = getAttributesWithProps();
	if(!pDocument->appendStrux(PTX_SectionTable, atts))
		return UT_ERROR;

	ret = addChildrenToPT(pDocument);
	if(ret != UT_OK)
		return ret;

	if(!pDocument->appendStrux(PTX_EndTable, PP_NOPROPS))
		return UT_ERROR;

	return ret;
}

int OXML_Element_Table::getCurrentRowNumber() const
{
	return m_currentRowNumber;
}

int OXML_Element_Table::getCurrentColNumber() const
{
	return m_currentColNumber;
}

void OXML_Element_Table::setCurrentRowNumber(int row)
{
	m_currentRowNumber = row;
}

void OXML_Element_Table::setCurrentColNumber(int col)
{
	m_currentColNumber = col;
}

void OXML_Element_Table::incrementCurrentRowNumber()
{
	m_currentRowNumber++;
}

void OXML_Element_Table::incrementCurrentColNumber()
{
	m_currentColNumber++;
}

void OXML_Element_Table::addRow(OXML_Element_Row* row)
{
	m_rows.push_back(row);
	row->inheritProperties(this);
}

std::string OXML_Element_Table::getColumnWidth(int colIndex) const
{
	if((colIndex < 0) || (colIndex >= (int)columnWidth.size()))
		return "0in"; 
	return columnWidth.at(colIndex);
}

std::string OXML_Element_Table::getRowHeight(int rowIndex) const
{
	if((rowIndex < 0) || (rowIndex >= (int)rowHeight.size()))
		return "0in"; 
	return rowHeight.at(rowIndex);
}

bool OXML_Element_Table::incrementBottomVerticalMergeStart(const OXML_SharedElement_Cell& cell)
{
	std::vector<OXML_Element_Row*>::reverse_iterator rit;
	for( rit=m_rows.rbegin(); rit < m_rows.rend(); ++rit )
	{
		OXML_Element_Row* pRow = *rit;
		if(pRow->incrementBottomVerticalMergeStart(cell))
			return true;
	}
	return false;	
}

bool OXML_Element_Table::incrementRightHorizontalMergeStart(const OXML_SharedElement_Cell& cell)
{
	for (auto rit = m_rows.rbegin(); rit < m_rows.rend(); ++rit)
	{
		auto pRow = *rit;
		if (pRow->incrementRightHorizontalMergeStart(cell))
			return true;

		cell->setTop(cell->getTop()-1); //decrement top if we can't find the starting cell in this row
	}
	return false;
}

void OXML_Element_Table::addMissingCell(unsigned int rowNumber, const OXML_SharedElement_Cell& cell)
{
	OXML_ElementVector::size_type i;
	unsigned int rowIdx = 0;
	OXML_ElementVector children = getChildren();
	for (i = 0; i < children.size(); i++)
	{
		if (children[i]->getTag() == TR_TAG)
		{
			if(rowIdx == rowNumber)
			{
				OXML_Element_Row* r = static_cast<OXML_Element_Row*>(children[i].get());
				r->addMissingCell(cell);
				return;
			}
			rowIdx++;
		}
	}
}

void OXML_Element_Table::applyStyle(OXML_SharedStyle style)
{
	inheritProperties(style.get());
}
