/* -*- mode: C++; tab-width: 2; c-basic-offset: 2; indent-tabs-mode: nil; -*- */
/*
 * © 2016 Hubert Figuière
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

#include <glib.h>

#include "tf_test.h"

#include "fl_AutoNum.h"
#include "pd_Document.h"
#include "pf_Frag_Strux.h"
#include "pt_Types.h"
#include "ut_string_class.h"

#define TFSUITE "core.text.fmt.autonum"

namespace {

static const char *AUTONUM_DATA_FILE =
  "/test/wp/table.abw";

}

PD_Document *makeDocument()
{
  std::string data_file;
  TFPASS(TF_Test::ensure_test_data(AUTONUM_DATA_FILE, data_file));

  PD_Document* doc = new PD_Document;

  UT_Error err = doc->readFromFile(data_file.c_str(), IEFT_Unknown, nullptr);
  TFPASSEQ(err, UT_OK);
  return doc;
}

TFTEST_MAIN("fl_AutoNum")
{
  PD_Document* pDoc = makeDocument();
  FV_View *pView = nullptr;

  fl_AutoNumPtr autoNum = std::make_shared<fl_AutoNum>(2, 0, NUMBERED_LIST, 1, "*", ".",
                                                       pDoc, pView);

  pDoc->addList(autoNum);

  fl_AutoNumPtr listTwo = pDoc->getListByID(2);
  TFPASS(listTwo == autoNum);

  autoNum->fixHierarchy();
  TFPASS(!autoNum->isDirty());

  TFPASS(autoNum->getType() == NUMBERED_LIST);
  TFPASS(strcmp(autoNum->getDelim(), "*") == 0);
  autoNum->setDelim("&");
  TFPASS(strcmp(autoNum->getDelim(), "&") == 0);
  TFPASS(autoNum->isDirty());

  TFPASS(strcmp(autoNum->getDecimal(), ".") == 0);
  autoNum->setDecimal(",");
  TFPASS(strcmp(autoNum->getDecimal(), ",") == 0);
  TFPASS(autoNum->isDirty());

  pDoc->addList(autoNum);
  autoNum->fixHierarchy();
//  autoNum->update(0);
//  TFPASS(!autoNum->isDirty());


  std::vector<std::string> attr;
  autoNum->getAttributes(attr, false);
  TFPASS(!attr.empty());

  pDoc->unref();
}

TFTEST_MAIN("fl_AutoNum labels stay inside their buffers")
{
  char * letter = fl_AutoNum::dec2ascii(0, 'A');
  TFPASSEQ(letter, "A");
  g_free(letter);

  letter = fl_AutoNum::dec2ascii(25, 'A');
  TFPASSEQ(letter, "Z");
  g_free(letter);

  letter = fl_AutoNum::dec2ascii(26, 'A');
  TFPASSEQ(letter, "AA");
  g_free(letter);

  letter = fl_AutoNum::dec2ascii(-4, 'A');
  TFPASSEQ(letter, "A");
  g_free(letter);

  letter = fl_AutoNum::dec2ascii(2000000000, 'A');
  TFPASS(letter != nullptr);
  TFPASS(strlen(letter) == 63);
  g_free(letter);

  char * roman = fl_AutoNum::dec2roman(1, false);
  TFPASSEQ(roman, "I");
  g_free(roman);

  roman = fl_AutoNum::dec2roman(4, false);
  TFPASSEQ(roman, "IV");
  g_free(roman);

  roman = fl_AutoNum::dec2roman(3999, false);
  TFPASSEQ(roman, "MMMCMXCIX");
  g_free(roman);

  roman = fl_AutoNum::dec2roman(4000, false);
  TFPASSEQ(roman, "4000");
  g_free(roman);

  roman = fl_AutoNum::dec2roman(4000, true);
  TFPASSEQ(roman, "4000");
  g_free(roman);

  roman = fl_AutoNum::dec2roman(-8, false);
  TFPASSEQ(roman, "");
  g_free(roman);

  UT_UCS4Char hebrew[100];
  UT_uint32 point = 0;
  fl_AutoNum::dec2hebrew(hebrew, &point, 2000000000);
  TFPASS(point < 100);
}

TFTEST_MAIN("A list item is stored once and a missing block has no label")
{
  PD_Document * pDoc = makeDocument();
  FV_View * pView = nullptr;
  fl_AutoNumPtr autoNum = std::make_shared<fl_AutoNum>(9001, 0, NUMBERED_LIST, 1, ".", ".",
                                                       pDoc, pView);
  pDoc->addList(autoNum);

  const pf_Frag_Strux * block = nullptr;
  TFPASS(pDoc->getStruxOfTypeFromPosition(2, PTX_Block, &block));
  if (block)
  {
    pf_Frag_Strux * item = const_cast<pf_Frag_Strux *>(block);
    autoNum->addItem(item);
    TFPASS(autoNum->getNumLabels() == 1);
    autoNum->addItem(item);
    TFPASS(autoNum->getNumLabels() == 1);
    TFPASS(autoNum->getPositionInList(item) == 0);
    TFPASS(autoNum->getPositionInList(nullptr) == -1);
  }
  TFPASS(!autoNum->doesItemHaveLabel(nullptr));

  pDoc->unref();
}

TFTEST_MAIN("Nested lists keep parent and child numbering")
{
  PD_Document * pDoc = new PD_Document();
  TFPASS(pDoc->newDocument() == UT_OK);

  PT_DocPosition endPos = 0;
  TFPASS(pDoc->getBounds(true, endPos));
  TFPASS(pDoc->insertStrux(endPos, PTX_Block));
  TFPASS(pDoc->getBounds(true, endPos));
  TFPASS(pDoc->insertStrux(endPos, PTX_Block));
  TFPASS(pDoc->getBounds(true, endPos));
  TFPASS(pDoc->insertStrux(endPos, PTX_Block));

  const pf_Frag_Strux * block0 = nullptr;
  TFPASS(pDoc->getStruxOfTypeFromPosition(2, PTX_Block, &block0));
  const pf_Frag_Strux * block1 = nullptr;
  TFPASS(block0 && pDoc->getNextStruxOfType(block0, PTX_Block, &block1));
  const pf_Frag_Strux * block2 = nullptr;
  TFPASS(block1 && pDoc->getNextStruxOfType(block1, PTX_Block, &block2));
  const pf_Frag_Strux * block3 = nullptr;
  TFPASS(block2 && pDoc->getNextStruxOfType(block2, PTX_Block, &block3));

  fl_AutoNumPtr parent = std::make_shared<fl_AutoNum>(9101, 0, NUMBERED_LIST, 1, "%L.", ".",
                                                      pDoc, nullptr);
  fl_AutoNumPtr child = std::make_shared<fl_AutoNum>(9102, 9101, NUMBERED_LIST, 1, "%L.", ".",
                                                     pDoc, nullptr);
  pDoc->addList(parent);
  pDoc->addList(child);

  if (block0 && block1 && block2 && block3)
  {
    pf_Frag_Strux * item0 = const_cast<pf_Frag_Strux *>(block0);
    pf_Frag_Strux * item1 = const_cast<pf_Frag_Strux *>(block1);
    pf_Frag_Strux * item2 = const_cast<pf_Frag_Strux *>(block2);
    pf_Frag_Strux * item3 = const_cast<pf_Frag_Strux *>(block3);

    parent->addItem(item0);
    parent->addItem(item3);
    child->addItem(item1);
    child->addItem(item2);
    child->setParentItem(item0);
    child->fixHierarchy();
    parent->fixHierarchy();
    parent->update(0);
    child->update(0);

    TFPASS(parent->getNumLabels() == 2);
    TFPASS(child->getNumLabels() == 2);
    TFPASS(child->getParentItem() == item0);
    TFPASS(parent->getValue(item0) == 1);
    TFPASS(parent->getValue(item3) == 2);
    TFPASS(child->getValue(item1) == 1);
    TFPASS(child->getValue(item2) == 2);

    const UT_UCS4Char * parentLabel = parent->getLabel(item0);
    TFPASS(parentLabel != nullptr);
    const std::string parentText = parentLabel ? UT_UTF8String(parentLabel).utf8_str() : "";
    const UT_UCS4Char * childLabel = child->getLabel(item1);
    TFPASS(childLabel != nullptr);
    const std::string childText = childLabel ? UT_UTF8String(childLabel).utf8_str() : "";
    TFPASSEQ(parentText.c_str(), "1.");
    TFPASSEQ(childText.c_str(), "1.1.");
  }

  pDoc->unref();
}
