/* AbiSource Application Framework
 * Copyright (C) 1998,1999 AbiSource, Inc.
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

#include <string>

#include "ut_assert.h"
#include "ut_debugmsg.h"
#include "ut_string.h"
#include "ut_growbuf.h"
#include "ut_hash.h"
#include "ut_vector.h"
#include "ut_string_class.h"

#include "xap_Dictionary.h"

namespace {

bool s_mapDictWord(const UT_UCS4Char * pWord, UT_uint32 len,
				   UT_UCS4Char * copy, std::string & utf8Key)
{
	if (!pWord || !len || !copy)
		return false;

	for (UT_uint32 i = 0; i < len; i++)
	{
		UT_UCS4Char currentChar = pWord[i];
		if (currentChar == UCS_RQUOTE)
			currentChar = '\'';
		copy[i] = currentChar;
	}
	copy[len] = 0;

	UT_UTF8String utf8(copy, len);
	utf8Key = utf8.utf8_str() ? utf8.utf8_str() : "";
	return !utf8Key.empty();
}

} // namespace

/*****************************************************************/
/*****************************************************************/

/*
	Dictionary is an alphabetic list of words, one per line.  
	Import/export as a plain text file formatted in UTF-8.
	We allow either LF or CR or CRLF line termination.

	(This code shamelessly cribbed from the impexp for UTF-8.)
*/

/*****************************************************************/
/*****************************************************************/

XAP_Dictionary::XAP_Dictionary(const char * szFilename)
	: m_bLoaded(false),
	  m_bDirty(false),
	  m_hashWords(29),
	  m_fp(nullptr)
{
	UT_ASSERT(szFilename && *szFilename);
	m_szFilename = g_strdup(szFilename);
}

XAP_Dictionary::~XAP_Dictionary()
{
	if (m_fp)
		_closeFile();

	FREEP(m_szFilename);

  	//UT_HASH_PURGEDATA(UT_UCS4Char *, (&m_hashWords), g_free);
	m_hashWords.freeData();
#if 0
	UT_StringPtrMap::UT_Cursor _hc1(&m_hashWords);
	for (UT_UCS4Char * _hval1 = const_cast<UT_UCS4Char *>(reinterpret_cast<const UT_UCS4Char *>(_hc1.first())); _hc1.is_valid(); _hval1 = const_cast<UT_UCS4Char *>(reinterpret_cast<const UT_UCS4Char *>(_hc1.next())) )
	{ 
		if (_hval1)
			g_free (_hval1);
	}
#endif
}

const char * XAP_Dictionary::getShortName(void) const
{
	// TODO: get just the filename (no path), for use in UI
	return nullptr;
}

/*****************************************************************/
/*****************************************************************/

bool XAP_Dictionary::_openFile(const char * mode)
{
	UT_ASSERT(!m_fp);

	// TODO add code to make a backup of the original file, if it exists.
	
	m_fp = fopen(m_szFilename,mode);
	return (m_fp != nullptr);
}

UT_uint32 XAP_Dictionary::_writeBytes(const UT_Byte * pBytes, UT_uint32 length)
{
	UT_ASSERT(m_fp);
	UT_ASSERT(pBytes);
	UT_ASSERT(length);
	
	return fwrite(pBytes,sizeof(UT_Byte),length,m_fp);
}

bool XAP_Dictionary::_writeBytes(const UT_Byte * sz)
{
	UT_ASSERT(m_fp);
	UT_ASSERT(sz);
	int length = strlen(reinterpret_cast<const char *>(sz));
	UT_ASSERT(length);
	
	return (_writeBytes(sz,length)==static_cast<UT_uint32>(length));
}

bool XAP_Dictionary::_closeFile(void)
{
	if (m_fp)
		fclose(m_fp);
	m_fp = nullptr;
	return true;
}

void XAP_Dictionary::_abortFile(void)
{
	// abort the write.
	// TODO close the file and do any restore and/or cleanup.

	_closeFile();
	return;
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

void XAP_Dictionary::_ensureLoaded(void) const
{
	if (!m_bLoaded)
	{
		const_cast<XAP_Dictionary *>(this)->load();
	}
}

bool XAP_Dictionary::load(void)
{
	if (m_bLoaded)
		return true;
	m_bLoaded = true;

	UT_ASSERT(m_hashWords.size() == 0);

	// Binary mode keeps UTF-8 bytes and file sizes exact. On Windows, text
	// mode rewrites CRLF and makes a whole-file fread shorter than ftell().
	if (!_openFile("rb"))
		return false;

	if (!_parseUTF8())
	{
		_abortFile();
		return false;
	}
	_closeFile();

//
// Hardwire in some words that should be in the English Language :-)
//
	addWord("AbiWord");
	addWord("AbiSource");
	m_bDirty = false;
	return true;
}

#define X_ReturnIfFail(exp)		do { bool b = (exp); if (!b) return (false); } while (0)

bool XAP_Dictionary::_parseUTF8(void)
{
	UT_GrowBuf gbBlock(1024);
	bool bEatLF = false;
	gchar buf[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

	if (!m_fp)
		return false;
	if (fseek(m_fp, 0, SEEK_END) != 0)
		return false;
	const long fileSize = ftell(m_fp);
	if (fileSize < 0)
		return false;
	if (fseek(m_fp, 0, SEEK_SET) != 0)
		return false;

	std::string data;
	data.resize(static_cast<size_t>(fileSize));
	if (fileSize > 0 &&
		fread(&data[0], 1, static_cast<size_t>(fileSize), m_fp) != static_cast<size_t>(fileSize))
		return false;

	for (size_t i = 0; i < data.size(); )
	{
		buf[0] = data[i];
		switch (buf[0])
		{
		case '\r':
		case '\n':
			++i;
			if ((buf[0] == '\n') && bEatLF)
			{
				bEatLF = false;
				break;
			}

			if (buf[0] == '\r')
			{
				bEatLF = true;
			}

			if (gbBlock.getLength() > 0)
			{
				X_ReturnIfFail(addWord(reinterpret_cast<UT_UCS4Char*>(gbBlock.getPointer(0)), gbBlock.getLength()));
				gbBlock.truncate(0);
			}
			break;

		default:
			bEatLF = false;

			{
				const unsigned char lead = static_cast<unsigned char>(buf[0]);
				gint expected = 0;
				if (lead < 0x80)
					expected = 1;
				else if ((lead & 0xE0) == 0xC0)
					expected = 2;
				else if ((lead & 0xF0) == 0xE0)
					expected = 3;
				else if ((lead & 0xF8) == 0xF0)
					expected = 4;
				else
					return false;

				if (i + static_cast<size_t>(expected) > data.size())
					return false;
				if (expected > 1)
					memcpy(buf + 1, data.data() + i + 1, static_cast<size_t>(expected - 1));
				i += static_cast<size_t>(expected);

				buf[expected] = 0;
				const UT_UCS4Char uc = g_utf8_get_char_validated(buf, expected);
				if (static_cast<UT_sint32>(uc) < 0)
					return false;

				UT_UCS4Char stored = uc;
				X_ReturnIfFail(gbBlock.ins(gbBlock.getLength(), reinterpret_cast<UT_GrowBufElement*>(&stored), 1));
			}
			break;
		}
	}

	if (gbBlock.getLength() > 0)
	{
		X_ReturnIfFail(addWord(reinterpret_cast<UT_UCS4Char*>(gbBlock.getPointer(0)), gbBlock.getLength()));
	}

	return true;
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

bool XAP_Dictionary::save(void)
{
	if (!m_bDirty)
		return true;

	if (!_openFile("wb"))
		return false;

	auto pVec = m_hashWords.enumerate();
	UT_ASSERT(pVec);

	UT_uint32 size = pVec->size();

	for (UT_uint32 i = 0; i < size; i++)
	{
		UT_UCS4Char * pWord = pVec->getNthItem(i);
		_outputUTF8(pWord, UT_UCS4_strlen(pWord));
		_writeBytes(reinterpret_cast<const UT_Byte *>("\n"));
	}

	_closeFile();

	m_bDirty = false;

	return true;
}

void XAP_Dictionary::_outputUTF8(const UT_UCS4Char * data, UT_uint32 length)
{
	UT_String buf;
	const UT_UCS4Char * pData;

	for (pData = data; (pData<data+length); /**/)
	{
		if (*pData > 0x007f)
		{
			gchar outbuf[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
			g_unichar_to_utf8(*pData++, outbuf);
			buf += outbuf;
		}
		else
		{
			buf += (char)*pData++;
		}
	}

	_writeBytes(reinterpret_cast<const UT_Byte *>(buf.c_str()),buf.size());
}

//////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////

bool XAP_Dictionary::addWord(const UT_UCS4Char * pWord, UT_uint32 len)
{
	_ensureLoaded();
	if (!pWord || !len)
		return false;

	UT_UCS4Char * copy = static_cast<UT_UCS4Char *>(UT_calloc(len+1, sizeof(UT_UCS4Char)));
	if (!copy)
	{
		UT_DEBUGMSG(("mem failure adding word to dictionary\n"));
		return false;
	}

	std::string utf8Key;
	if (!s_mapDictWord(pWord, len, copy, utf8Key))
	{
		FREEP(copy);
		return false;
	}

	if(!m_hashWords.insert(utf8Key.c_str(), copy))
		FREEP(copy);

	// TODO: is this right?
	m_bDirty = true;
	return true;
}

bool XAP_Dictionary::addWord(const char * word)
{
	_ensureLoaded();
	if (!word || !*word)
		return false;

	UT_UCS4String ucs4(word);
	if (ucs4.empty())
		return false;

	return addWord(ucs4.ucs4_str(), static_cast<UT_uint32>(ucs4.size()));
}


/*!
 * Returns true if the word given is found in the users custom dictionary.
\param const UT_UCS4Char * pWord the word to look for suggestion for
\param UT_uint32 len the length of the word
\returns UT_Vector * pVecSuggestions this a vector of suggestions.
The returner is responsible for deleting these words. 
*/
void XAP_Dictionary::suggestWord(UT_GenericVector<UT_UCS4Char *> * pVecSuggestions, const UT_UCS4Char * pWord, UT_uint32 len)
{
  if (!pVecSuggestions || !pWord || len == 0)
	return;

  _ensureLoaded();
  //
  // Get the words in the local dictionary
  //
  auto pVec = m_hashWords.enumerate();
  UT_ASSERT(pVec);
  if (!pVec)
	return;
  UT_uint32 i=0;
  UT_uint32 count = pVec->getItemCount();
  //
  // Turn our word into a NUL teminated string
  //
  UT_UCS4Char * pszWord = static_cast<UT_UCS4Char*>(UT_calloc(len+1, sizeof(UT_UCS4Char)));
  if (!pszWord)
	return;
  for(i=0; i< len; i++)
  {
    pszWord[i] = pWord[i];
  }
  pszWord[len] = 0;
  //
  // Loop over all the words in our custom doctionary and add them to the 
  //the suggestions if they're possibilities.
  //
  for(i=0; i< count; i++)
  {
    UT_UCS4Char * pszDict = pVec->getNthItem(i);
    if (!pszDict)
	  continue;
    UT_UCS4Char * pszReturn = nullptr;
    float lenDict = static_cast<float>(UT_UCS4_strlen(pszDict));
    if (lenDict <= 0.0f)
	  continue;
    UT_uint32 wordInDict = countCommonChars(pszDict,pszWord);
    UT_uint32 dictInWord = countCommonChars(pszWord,pszDict);
    float flen = static_cast<float>(len);
    float frac1 = (static_cast<float>(wordInDict)) / flen;
    float frac2 = (static_cast<float>(dictInWord)) / lenDict;

    if((frac1 > 0.8) && (frac2 > 0.8))
    {
	  UT_UCS4_cloneString(&pszReturn, pszDict);
	  pVecSuggestions->addItem(pszReturn);
    }
  }
  FREEP(pszWord);
}

/*!
 * This method counts the number of common characters in pszNeedle found in
 * pszHaystack. Every time character in pszNeedle is found in pszHaystack the 
 * score is incremented by 1.
 */
UT_uint32 XAP_Dictionary::countCommonChars( UT_UCS4Char *pszHaystack,UT_UCS4Char * pszNeedle)
{
    UT_uint32 lenNeedle =  UT_UCS4_strlen(pszNeedle);
    UT_UCS4Char oneChar[2];
    oneChar[1] = 0;
    UT_uint32 i=0;
    UT_uint32 score =0;
    for(i=0; i< lenNeedle; i++)
    {
      oneChar[0] = pszNeedle[i];
      if (UT_UCS4_strstr(pszHaystack,oneChar) != nullptr)
      {
	  score++;
      }
    }
    return score;
}

bool XAP_Dictionary::isWord(const UT_UCS4Char * pWord, UT_uint32 len) const
{
	_ensureLoaded();
	if (!pWord || !len)
		return false;

	UT_UCS4Char * copy = static_cast<UT_UCS4Char *>(UT_calloc(len+1, sizeof(UT_UCS4Char)));
	if (!copy)
	{
		UT_DEBUGMSG(("mem failure looking up word in dictionary\n"));
		return false;
	}

	std::string utf8Key;
	const bool mapped = s_mapDictWord(pWord, len, copy, utf8Key);
	FREEP(copy);
	if (!mapped)
		return false;

	return m_hashWords.contains(utf8Key.c_str(), nullptr);
}

