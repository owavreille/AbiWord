/* AbiSource
 * 
 * Copyright (C) 2005 Daniel d'Andrada T. de Carvalho
 * <daniel.carvalho@indt.org.br>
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
 
// Class definition include
#include "ODi_Abi_Data.h"
#include "ODc_Crypto.h"

// AbiWord includes
#include "ut_unicode.h"
#include "pd_Document.h"
#include "pt_Types.h"
#include "ie_impGraphic.h"
#include "fg_GraphicRaster.h"
#include "ie_math_convert.h"

// External includes
#include <cstring>
#include <glib-object.h>
#include <glib.h>

namespace {
constexpr gsf_off_t kOdfMaxStreamBytes = 256 * 1024 * 1024;
constexpr guint64 kOdfMaxTotalDecompressedBytes = 512ULL * 1024 * 1024;
constexpr size_t kOdfMaxStreamsRead = 4096;
} // namespace

/**
 * Constructor
 */
ODi_Abi_Data::ODi_Abi_Data(PD_Document* pDocument, GsfInfile* pGsfInfile) :
    m_pAbiDocument (pDocument), m_pGsfInfile (pGsfInfile),
    m_pCryptoInfo(nullptr), m_pPassword(nullptr),
    m_pTotalDecompressedBytes(nullptr), m_pTotalStreamsRead(nullptr) {
}

void ODi_Abi_Data::setCrypto(const std::map<std::string, ODc_CryptoInfo>* cryptoInfo,
                             const std::string* password)
{
    m_pCryptoInfo = cryptoInfo;
    m_pPassword = password;
}

void ODi_Abi_Data::setDecompressBudget(guint64* pTotalBytes, size_t* pTotalStreams)
{
    m_pTotalDecompressedBytes = pTotalBytes;
    m_pTotalStreamsRead = pTotalStreams;
}

bool ODi_Abi_Data::_accountDecompressedBytes(gsf_off_t streamSize)
{
    if (streamSize < 0 || streamSize > kOdfMaxStreamBytes)
        return false;
    if (m_pTotalStreamsRead) {
        if (*m_pTotalStreamsRead >= kOdfMaxStreamsRead)
            return false;
    }
    const guint64 bytes = static_cast<guint64>(streamSize);
    if (m_pTotalDecompressedBytes) {
        if (bytes > kOdfMaxTotalDecompressedBytes - *m_pTotalDecompressedBytes)
            return false;
        *m_pTotalDecompressedBytes += bytes;
    }
    if (m_pTotalStreamsRead)
        ++(*m_pTotalStreamsRead);
    return true;
}


/**
 * Adds an data item (<d> tag) in the AbiWord document for the specified image.
 * 
 * Code mainly from Dom Lachowicz and/or Robert Staudinger.
 * 
 * @param rDataId Receives the id that has been given to the added data item.
 * @param ppAtts The attributes of a <draw:image> element.
 */
bool ODi_Abi_Data::addImageDataItem(UT_String& rDataId, const gchar** ppAtts) {
    
    const gchar* pHRef = UT_getAttribute ("xlink:href", ppAtts);
    if (!pHRef || !*pHRef)
        return false;

    UT_Error error = UT_OK;
    UT_ByteBufPtr img_buf(new UT_ByteBuf);
    GsfInfile* pPictures_dir = nullptr;
    UT_uint32 imageID;
    
    // The subdirectory that holds the picture. e.g: "ObjectReplacements" or "Pictures"
    UT_String dirName;
    
    // The file name of the picture. e.g.: "Object 1" or "10000201000000D100000108FF0E3707.png" 
    UT_String fileName;
    
    auto it = m_href_to_id.find(pHRef);
    if (it != m_href_to_id.end() && !it->second.empty()) {
        // This image was already added.
        // Use the existing data item id.
        rDataId = it->second;
        return true;
    }
    
    // Get a new, unique, ID.
    imageID = m_pAbiDocument->getUID(UT_UniqueId::Image);
    UT_String_sprintf(rDataId, "%d", imageID);

    _splitDirectoryAndFileName(pHRef, dirName, fileName);

    if (fileName.empty()) {
        return false;
    }

    std::string packagePath;
    if (dirName.empty()) {
        packagePath = fileName.c_str();
        error = _loadStream(m_pGsfInfile, fileName.c_str(), img_buf, packagePath.c_str());
    } else {
        GsfInput* pDirChild = gsf_infile_child_by_name(m_pGsfInfile, dirName.c_str());
        if (!pDirChild || !GSF_IS_INFILE(pDirChild)) {
            if (pDirChild)
                g_object_unref(G_OBJECT(pDirChild));
            return false;
        }
        pPictures_dir = GSF_INFILE(pDirChild);
        packagePath = std::string(dirName.c_str()) + "/" + fileName.c_str();
        error = _loadStream(pPictures_dir, fileName.c_str(), img_buf, packagePath.c_str());
        g_object_unref (G_OBJECT (pPictures_dir));
    }

    if (error != UT_OK) {
        return false;
    }

    if (!_storeImageBuffer(rDataId, img_buf))
        return false;

    m_href_to_id[pHRef] = rDataId.c_str();
    return true;
}

bool ODi_Abi_Data::addImageFromBase64(UT_String& rDataId, const std::string& base64)
{
    if (base64.empty())
        return false;

    gsize decodedLen = 0;
    guchar * decoded = g_base64_decode(base64.c_str(), &decodedLen);
    if (!decoded || decodedLen == 0)
    {
        g_free(decoded);
        return false;
    }

    UT_ByteBufPtr img_buf(new UT_ByteBuf);
    img_buf->append(reinterpret_cast<const UT_Byte *>(decoded), static_cast<UT_uint32>(decodedLen));
    g_free(decoded);

    UT_uint32 imageID = m_pAbiDocument->getUID(UT_UniqueId::Image);
    UT_String_sprintf(rDataId, "%d", imageID);
    return _storeImageBuffer(rDataId, img_buf);
}

bool ODi_Abi_Data::_storeImageBuffer(UT_String& rDataId, const UT_ByteBufPtr& img_buf)
{
    UT_Error error = UT_OK;
    FG_ConstGraphicPtr pFG;
    UT_ConstByteBufPtr pPictData;

    // Builds pImporter from img_buf
    error = IE_ImpGraphic::loadGraphic (img_buf, IEGFT_Unknown, pFG);
    if ((error != UT_OK) || !pFG) {
        // pictData is already freed in ~FG_Graphic
      return false;
    }

    // Builds pPictData from pFG
    // TODO: can we get back a vector graphic?
    pPictData = pFG->getBuffer();

    if (!pPictData) {
        // i don't think that this could ever happen, but...
        UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
        return false;
    }

    //
    // Create the data item.
    //

    if (!m_pAbiDocument->createDataItem(rDataId.c_str(),
                                        false,
                                        pPictData,
                                        pFG->getMimeType(),
                                        nullptr)) {
            
        UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
        return false;
    }

    return true;
}

/**
 * Adds an data item (<d> tag) in the AbiWord document for the specified image.
 * 
 * Code mainly from Dom Lachowicz and/or Robert Staudinger.
 * 
 * @param rDataId Receives the id that has been given to the added data item.
 * @param ppAtts The attributes of a <draw:image> element.
 */
bool ODi_Abi_Data::addObjectDataItem(UT_String& rDataId, const gchar** ppAtts, int& pto_Type) {
    
    const gchar* pHRef = UT_getAttribute ("xlink:href", ppAtts);
    UT_return_val_if_fail(pHRef && *pHRef, false);

    UT_Error error = UT_OK;
    GsfInfile* pObjects_dir = nullptr;
    UT_uint32 objectID;

    // The subdirectory that holds the picture. e.g: "ObjectReplacements" or "Pictures"
    UT_String dirName;
    
    // The file name of the picture. e.g.: "Object 1" or "10000201000000D100000108FF0E3707.png" 
    UT_String fileName;

    auto it = m_href_to_id.find(pHRef);
    if (it != m_href_to_id.end() && !it->second.empty()) {
        // This object was already added.
        // Use the existing data item id.
        rDataId = it->second;
        pto_Type = (rDataId.length() >= 9 && strncmp(rDataId.c_str(), "MathLatex", 9) == 0)
            ? PTO_Math : PTO_Image;
        return pto_Type == PTO_Math;
    }

    // Get a new, unique, ID.
    objectID = m_pAbiDocument->getUID(UT_UniqueId::Math);
    UT_String_sprintf(rDataId, "MathLatex%d", objectID);

    std::string rLatexId;
    rLatexId.assign("LatexMath");
    rLatexId.append((rDataId.substr(9,rDataId.length()-8)).c_str());

    _splitDirectoryAndFileName(pHRef, dirName, fileName);

    // Loads object_buf
    UT_ByteBufPtr object_buf(new UT_ByteBuf);
    if (dirName.empty()) {
        if (fileName.empty()) {
            return false;
        }
        GsfInput* pChild = gsf_infile_child_by_name(m_pGsfInfile, fileName.c_str());
        if (!pChild) {
            return false;
        }
        if (GSF_IS_INFILE(pChild)) {
            std::string objectPath = std::string(fileName.c_str()) + "/content.xml";
            error = _loadStream(GSF_INFILE(pChild), "content.xml", object_buf, objectPath.c_str());
            g_object_unref(G_OBJECT(pChild));
        } else {
            g_object_unref(G_OBJECT(pChild));
            error = _loadStream(m_pGsfInfile, fileName.c_str(), object_buf, fileName.c_str());
        }
    } else {
        if (fileName.empty()) {
            fileName = "content.xml";
        }
        GsfInput* pDirChild = gsf_infile_child_by_name(m_pGsfInfile, dirName.c_str());
        if (!pDirChild || !GSF_IS_INFILE(pDirChild)) {
            if (pDirChild)
                g_object_unref(G_OBJECT(pDirChild));
            return false;
        }
        pObjects_dir = GSF_INFILE(pDirChild);
        std::string objectPath = std::string(dirName.c_str()) + "/" + fileName.c_str();
        error = _loadStream(pObjects_dir, fileName.c_str(), object_buf, objectPath.c_str());
        g_object_unref (G_OBJECT (pObjects_dir));
    }

    if (error != UT_OK) {
        return false;
    }

    const char* objectBytes = object_buf->getLength()
        ? reinterpret_cast<const char*>(object_buf->getPointer(0)) : nullptr;
    bool looksLikeMath = false;
    if (objectBytes)
    {
        const char* p = objectBytes;
        const char* end = objectBytes + object_buf->getLength();
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
        while (p < end && *p == '<')
        {
            if (p + 1 < end && (p[1] == '?' || p[1] == '!'))
            {
                const char* close = static_cast<const char*>(memchr(p, '>', static_cast<size_t>(end - p)));
                if (!close)
                    break;
                p = close + 1;
                while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
                    ++p;
                continue;
            }
            looksLikeMath =
                (end - p >= 5 && strncmp(p, "<math", 5) == 0) ||
                (end - p >= 9 && strncmp(p, "<mml:math", 9) == 0) ||
                (end - p >= 10 && strncmp(p, "<math:math", 10) == 0);
            break;
        }
    }
    if (!looksLikeMath)
        return false;

#if 0
	// check to ensure that we're seeing math. this can probably be made smarter.
    // changed the math_header to include the simple math tag, as DOC_TYPE has become obsolete
    static const char math_header[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<math";

    // keepin an option for old documents as well which might have DOC_TYPE
    static const char math_header_old[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE math:math";

    // for math from odt generated in MS Word
    static const char math_ms[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<mml:math";
     
    if (((object_buf->getLength () > strlen (math_header)) && (strncmp ((const char*)object_buf->getPointer (0), math_header, strlen (math_header)) != 0)) && ((object_buf->getLength () > strlen (math_header_old)) && (strncmp ((const char*)object_buf->getPointer (0), math_header_old, strlen (math_header_old)) != 0)) && ((object_buf->getLength () > strlen (math_ms)) && (strncmp ((const char*)object_buf->getPointer (0), math_ms, strlen (math_ms)) != 0)))
    {
    	delete object_buf;
        return false;
    }
#endif
	char *content_type = g_content_type_guess(nullptr, object_buf->getPointer(0),
	                                          object_buf->getLength(), nullptr);
	char *mime_type = nullptr;
	if (content_type)
	{
		mime_type = g_content_type_get_mime_type(content_type);
		g_free(content_type);
	}
	UT_DEBUGMSG(("Object Mime Type is %s\n", mime_type));
	g_free(mime_type);
    //
    // Create the data item.
    //

    UT_ByteBufPtr latexBuf(new UT_ByteBuf);
    UT_UTF8String PbMathml((const char*)(object_buf->getPointer(0)), object_buf->getLength());
    UT_UTF8String PbLatex,Pbitex;
	
    if (!m_pAbiDocument->createDataItem(rDataId.c_str(), false, object_buf,"application/mathml+xml", nullptr))
    {            
        UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
        return false;
    }  

    if(convertMathMLtoLaTeX(PbMathml, PbLatex) && convertLaTeXtoEqn(PbLatex,Pbitex))
    {
        
	// Conversion of MathML to LaTeX and the Equation Form suceeds
	latexBuf->ins(0, reinterpret_cast<const UT_Byte *>(Pbitex.utf8_str()), static_cast<UT_uint32>(Pbitex.byteLength()));
	if(!m_pAbiDocument->createDataItem(rLatexId.c_str(), false, latexBuf, "", nullptr))
	{
	    UT_ASSERT_HARMLESS(UT_SHOULD_NOT_HAPPEN);
	    return false;
	}
    }

    // Add this id to the cache only after createDataItem() succeeds.
    m_href_to_id[pHRef] = rDataId.c_str();
    pto_Type = PTO_Math;
    return true;
}


/**
 * Code from Dom Lachowicz and/or Robert Staudinger.
 */
UT_Error ODi_Abi_Data::_loadStream (GsfInfile* oo,
                                   const char* stream,
                                   const UT_ByteBufPtr & buf,
                                   const char* packagePath)
{
    guint8 const *data = nullptr;
    size_t len = 0;

    buf->truncate(0);
    GsfInput * input = gsf_infile_child_by_name(oo, stream);

    if (!input){
    	return UT_ERROR;
    }

    if (m_pCryptoInfo && m_pPassword && packagePath && *packagePath)
    {
        auto pos = m_pCryptoInfo->find(packagePath);
        if (pos == m_pCryptoInfo->end() && packagePath[0] == '.' && packagePath[1] == '/')
            pos = m_pCryptoInfo->find(packagePath + 2);
        if (pos != m_pCryptoInfo->end())
        {
            GsfInput * decrypted = nullptr;
            UT_Error decryptErr = ODc_Crypto::decrypt(input, pos->second, m_pPassword->c_str(), &decrypted);
            g_object_unref(G_OBJECT(input));
            if (decryptErr != UT_OK || !decrypted)
                return decryptErr != UT_OK ? decryptErr : UT_ERROR;
            input = decrypted;
        }
    }
  
    if (!_accountDecompressedBytes(gsf_input_size(input))) {
        g_object_unref (G_OBJECT (input));
        return UT_ERROR;
    }

    if (gsf_input_size (input) > 0) {
        len = gsf_input_remaining (input);
        if (len > 0) {
            if (nullptr == (data = gsf_input_read (input, len, nullptr))) {
                g_object_unref (G_OBJECT (input));
                return UT_ERROR;
            }
            buf->append((const UT_Byte *)data, len);
        }
    }
  
    g_object_unref (G_OBJECT (input));
    return UT_OK;
}

/**
 * Takes a string like "./ObjectReplacements/Object 1" and split it into
 * subdirectory name ("ObjectReplacements") and file name ("Object 1").
 */
void ODi_Abi_Data::_splitDirectoryAndFileName(const gchar* pHRef, UT_String& dirName, UT_String& fileName) const {
    dirName.clear();
    fileName.clear();
    const UT_OdfHref part = UT_odf_href(pHRef);
    if (!pHRef || !*pHRef)
        return;
    UT_String href = pHRef;
    if (part.dirLen > 0)
        dirName = href.substr(part.dirAt, part.dirLen);
    if (part.fileLen > 0)
        fileName = href.substr(part.fileAt, part.fileLen);
}
