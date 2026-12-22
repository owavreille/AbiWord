/* AbiSource
 *
 * Copyright (C) 2011 Volodymyr Rudyj <vladimir.rudoy@gmail.com>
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

#include "ie_imp_EPUB.h"
#include <glib/gstdio.h>

static const size_t kMaxEpubXmlBytes = 8 * 1024 * 1024;
static const char kEpubUriSeparator[] = "/";

static GsfInput* epubChildByPath(GsfInfile* root, const char* path)
{
    if (!root || !path || !*path)
        return nullptr;

    GsfInfile* current = root;
    GsfInput* owned = nullptr;
    std::string rest(path);
    while (!rest.empty())
    {
        if (rest[0] == '/')
        {
            rest.erase(0, 1);
            continue;
        }
        const std::string::size_type slash = rest.find('/');
        const std::string name = slash == std::string::npos ? rest : rest.substr(0, slash);
        rest = slash == std::string::npos ? std::string() : rest.substr(slash + 1);
        if (name.empty() || name == ".")
            continue;
        if (!GSF_IS_INFILE(current))
        {
            if (owned)
                g_object_unref(owned);
            return nullptr;
        }
        GsfInput* child = gsf_infile_child_by_name(current, name.c_str());
        if (owned)
            g_object_unref(owned);
        if (!child)
            return nullptr;
        owned = child;
        current = GSF_INFILE(child);
    }
    return owned;
}

static bool epubHrefUnsafe(const std::string& href)
{
    if (href.empty())
        return true;
    gchar * decoded = g_uri_unescape_string(href.c_str(), "/");
    if (!decoded)
        return true;
    const std::string path(decoded);
    g_free(decoded);
    if (path.empty() || path[0] == '/' || path[0] == '\\')
        return true;
    if (path.find("..") != std::string::npos)
        return true;
    if (path.find(':') != std::string::npos)
        return true;
    return false;
}

static bool epubPathInsideDir(const char * path, const char * dir)
{
    if (!path || !*path || !dir || !*dir)
        return false;
    gchar * canonPath = g_canonicalize_filename(path, nullptr);
    gchar * canonDir = g_canonicalize_filename(dir, nullptr);
    bool inside = false;
    if (canonPath && canonDir)
    {
        const size_t dirLen = strlen(canonDir);
        inside = g_str_has_prefix(canonPath, canonDir)
            && (canonPath[dirLen] == '\0' || canonPath[dirLen] == G_DIR_SEPARATOR);
    }
    g_free(canonPath);
    g_free(canonDir);
    return inside;
}

static void removePathRecursive(const std::string& path)
{
    if (g_file_test(path.c_str(), G_FILE_TEST_IS_DIR))
    {
        GDir* dir = g_dir_open(path.c_str(), 0, NULL);
        if (dir)
        {
            const gchar* entry = NULL;
            while ((entry = g_dir_read_name(dir)) != NULL)
            {
                std::string child = path + G_DIR_SEPARATOR_S + entry;
                removePathRecursive(child);
            }
            g_dir_close(dir);
        }
        g_rmdir(path.c_str());
    }
    else
    {
        g_unlink(path.c_str());
    }
}

static void removeUriDirectoryRecursive(const std::string& uri)
{
    if (uri.empty())
        return;
    gchar* localPath = UT_go_filename_from_uri(uri.c_str());
    if (localPath)
    {
        removePathRecursive(localPath);
        g_free(localPath);
    }
}

IE_Imp_EPUB::IE_Imp_EPUB(PD_Document* pDocument) :
    IE_Imp(pDocument),
    m_epub(NULL)
{

}

IE_Imp_EPUB::~IE_Imp_EPUB()
{
    if (m_epub)
    {
        g_object_unref(G_OBJECT(m_epub));
        m_epub = NULL;
    }
    if (!m_tmpDir.empty())
    {
        removeUriDirectoryRecursive(m_tmpDir);
        m_tmpDir.clear();
    }
}

bool IE_Imp_EPUB::pasteFromBuffer(PD_DocumentRange* pDocRange,
				  const unsigned char* pData, UT_uint32 lenData, const char* /*szEncoding*/)
{
    UT_return_val_if_fail(getDoc() == pDocRange->m_pDoc,false);
    UT_return_val_if_fail(pDocRange->m_pos1 == pDocRange->m_pos2,false);

    PD_Document * newDoc = new PD_Document();
    newDoc->createRawDocument();
    IE_Imp_EPUB * pEPUBImp = new IE_Imp_EPUB(newDoc);
    //
    // Turn pData into something that can be imported by the open documenb
    // importer.
    //
    GsfInput * pInStream = gsf_input_memory_new((const guint8 *) pData,
            (gsf_off_t) lenData, FALSE);
    const UT_Error loadErr = pEPUBImp->loadFile(newDoc, pInStream);
    if (pInStream)
        g_object_unref(G_OBJECT(pInStream));
    if (loadErr != UT_OK)
    {
        delete pEPUBImp;
        UNREFP(newDoc);
        return false;
    }

    newDoc->finishRawCreation();

    IE_Imp_PasteListener * pPasteListen = new IE_Imp_PasteListener(getDoc(),
            pDocRange->m_pos1, newDoc);
    newDoc->tellListener(static_cast<PL_Listener *> (pPasteListen));
    delete pPasteListen;
    delete pEPUBImp;
    UNREFP( newDoc);
    return true;
}

UT_Error IE_Imp_EPUB::_loadFile(GsfInput* input)
{
    m_epub = gsf_infile_zip_new(input, NULL);

    if (m_epub == NULL)
    {
        UT_DEBUGMSG(("Can`t create gsf input zip object\n"));
        return UT_ERROR;
    }

    UT_Error err = UT_OK;

    UT_DEBUGMSG(("Reading metadata\n"));
    if (readMetadata() != UT_OK)
    {
        UT_DEBUGMSG(("Failed to read metadata\n"));
        err = UT_ERROR;
    }

    if (err == UT_OK)
    {
        UT_DEBUGMSG(("Reading package information\n"));
        if (readPackage() != UT_OK)
        {
            UT_DEBUGMSG(("Failed to read package information\n"));
            err = UT_ERROR;
        }
    }

    if (err == UT_OK)
    {
        UT_DEBUGMSG(("Uncompressing OPS data\n"));
        if (uncompress() != UT_OK)
        {
            UT_DEBUGMSG(("Failed to uncompress data\n"));
            err = UT_ERROR;
        }
    }

    if (err == UT_OK)
    {
        UT_DEBUGMSG(("Reading OPS data\n"));
        if (readStructure() != UT_OK)
        {
            UT_DEBUGMSG(("Failed to read OPS data\n"));
            err = UT_ERROR;
        }
    }

    removeUriDirectoryRecursive(m_tmpDir);
    m_tmpDir.clear();

    g_object_unref(G_OBJECT(m_epub));
    m_epub = NULL;

    return err;

}

UT_Error IE_Imp_EPUB::readMetadata()
{
    GsfInput* metaInf = gsf_infile_child_by_name(m_epub, "META-INF");

    if (metaInf == NULL)
    {
        UT_DEBUGMSG(("Can`t open container META-INF dir\n"));
        return UT_ERROR;
    }

    GsfInput* meta = gsf_infile_child_by_name(GSF_INFILE(metaInf),
            "container.xml");

    if (meta == NULL)
    {
        UT_DEBUGMSG(("Can`t open container metadata\n"));
        g_object_unref(G_OBJECT(metaInf));
        return UT_ERROR;
    }

    size_t metaSize = gsf_input_size(meta);

    if (metaSize == 0)
    {
        UT_DEBUGMSG(("Container metadata file is empty\n"));
        g_object_unref(G_OBJECT(meta));
        g_object_unref(G_OBJECT(metaInf));
        return UT_ERROR;
    }
    if (metaSize > kMaxEpubXmlBytes)
    {
        UT_DEBUGMSG(("Container metadata file is too large\n"));
        g_object_unref(G_OBJECT(meta));
        g_object_unref(G_OBJECT(metaInf));
        return UT_ERROR;
    }

    gchar* metaXml = (gchar*) gsf_input_read(meta, metaSize, NULL);
    if (!metaXml)
    {
        UT_DEBUGMSG(("Failed to read container.xml\n"));
        g_object_unref(G_OBJECT(meta));
        g_object_unref(G_OBJECT(metaInf));
        return UT_ERROR;
    }

    std::string rootfilePath;
    UT_XML metaParser;
    ContainerListener containerListener;
    metaParser.setListener(&containerListener);

    if (metaParser.sniff(metaXml, metaSize, "container"))
    {
        UT_DEBUGMSG(("Parsing container.xml file\n"));
        metaParser.parse(metaXml, metaSize);
    }
    else
    {
        UT_DEBUGMSG(("Incorrect container.xml file\n"));
        g_object_unref(G_OBJECT(meta));
        g_object_unref(G_OBJECT(metaInf));
        return UT_ERROR;
    }

    m_rootfilePath = containerListener.getRootFilePath();

    g_object_unref(G_OBJECT(meta));
    g_object_unref(G_OBJECT(metaInf));

    return UT_OK;
}

UT_Error IE_Imp_EPUB::readPackage()
{
    GsfInput* opf = epubChildByPath(m_epub, m_rootfilePath.c_str());

    if (opf == NULL)
    {
        UT_DEBUGMSG(("Can`t open .opf file\n"));
        return UT_ERROR;
    }

    UT_DEBUGMSG(("Getting parent\n"));
    GsfInfile* opfParent = gsf_input_container(opf);
    const char* opsDirName = opfParent ? gsf_input_name(GSF_INPUT(opfParent)) : NULL;
    m_opsDir = opsDirName ? std::string(opsDirName) : std::string();

    UT_DEBUGMSG(("OPS dir: %s\n", m_opsDir.c_str()));

    size_t opfSize = gsf_input_size(opf);
    if (opfSize == 0 || opfSize > kMaxEpubXmlBytes)
    {
        UT_DEBUGMSG(("OPF file is empty or too large\n"));
        g_object_unref(G_OBJECT(opf));
        return UT_ERROR;
    }
    gchar* opfXml = (gchar*) gsf_input_read(opf, opfSize, NULL);

    UT_XML opfParser;
    OpfListener opfListener;
    opfParser.setListener(&opfListener);
    if (opfXml && opfParser.sniff(opfXml, opfSize, "package"))
    {
        UT_DEBUGMSG(("Parsing opf file\n"));
        opfParser.parse(opfXml, opfSize);
    }
    else
    {
        UT_DEBUGMSG(("Incorrect opf file found \n"));
        g_object_unref(G_OBJECT(opf));
        return UT_ERROR;
    }

    g_object_unref(G_OBJECT(opf));
    //g_object_unref(G_OBJECT(opfParent));

    m_spine = opfListener.getSpine();
    m_manifestItems = opfListener.getManifestItems();

    return UT_OK;
}

UT_Error IE_Imp_EPUB::uncompress()
{
    gchar *tmpDirPath = g_dir_make_tmp("abiword-epub-XXXXXX", NULL);
    if (!tmpDirPath)
    {
        UT_DEBUGMSG(("Can`t create private temporary directory\n"));
        return UT_ERROR;
    }
    gchar *tmpUri = UT_go_filename_to_uri(tmpDirPath);
    g_free(tmpDirPath);
    if (!tmpUri)
    {
        UT_DEBUGMSG(("Can`t get temporary directory URI\n"));
        return UT_ERROR;
    }
    m_tmpDir = tmpUri;
    g_free(tmpUri);

    GsfInput *opsDirInput = NULL;
    if (m_opsDir.empty())
    {
        opsDirInput = GSF_INPUT(g_object_ref(G_OBJECT(m_epub)));
    }
    else
    {
        opsDirInput = gsf_infile_child_by_name(m_epub, m_opsDir.c_str());
    }
    UT_DEBUGMSG(("Child count : %d", gsf_infile_num_children(m_epub)));
    if (opsDirInput == NULL || !GSF_IS_INFILE(opsDirInput))
    {
        UT_DEBUGMSG(("Failed to open OPS dir\n"));
        if (opsDirInput)
            g_object_unref(G_OBJECT(opsDirInput));
        return UT_ERROR;
    }

    static const size_t kMaxEpubEntries = 2000;
    static const size_t kMaxEpubItemBytes = 64u * 1024u * 1024u;
    static const size_t kMaxEpubTotalBytes = 128u * 1024u * 1024u;
    size_t entriesExtracted = 0;
    size_t totalExtracted = 0;

    for (std::map<std::string, std::string>::iterator i =
            m_manifestItems.begin(); i != m_manifestItems.end(); i++)
    {
        if (entriesExtracted >= kMaxEpubEntries || totalExtracted >= kMaxEpubTotalBytes)
            break;
        const std::string& href = (*i).second;
        if (epubHrefUnsafe(href))
            continue;
        gchar * decodedHref = g_uri_unescape_string(href.c_str(), "/");
        if (!decodedHref)
            continue;
        gchar *itemFileName = UT_go_filename_from_uri(
                (m_tmpDir + kEpubUriSeparator + decodedHref).c_str());
        gchar * tmpPath = UT_go_filename_from_uri(m_tmpDir.c_str());
        if (!itemFileName || !tmpPath || !epubPathInsideDir(itemFileName, tmpPath))
        {
            g_free(decodedHref);
            g_free(itemFileName);
            g_free(tmpPath);
            continue;
        }
        g_free(tmpPath);
        GsfInput* itemInput = epubChildByPath(GSF_INFILE(opsDirInput), decodedHref);
        g_free(decodedHref);
        if (itemInput == NULL)
        {
            g_free(itemFileName);
            continue;
        }
        if (gsf_input_size(itemInput) < 0 || static_cast<size_t>(gsf_input_size(itemInput)) > kMaxEpubItemBytes)
        {
            g_object_unref(G_OBJECT(itemInput));
            g_free(itemFileName);
            continue;
        }
        GsfOutput* itemOutput = createFileByPath(itemFileName);
        if (itemOutput == NULL)
        {
            g_object_unref(G_OBJECT(itemInput));
            g_free(itemFileName);
            continue;
        }
        gsf_input_seek(itemInput, 0, G_SEEK_SET);
        size_t itemWritten = 0;
        bool writeOk = true;
        while (true)
        {
            gsf_off_t rem = gsf_input_remaining(itemInput);
            if (rem <= 0)
                break;
            size_t chunk = (rem > 65536) ? 65536u : static_cast<size_t>(rem);
            if (itemWritten + chunk > kMaxEpubItemBytes || totalExtracted + chunk > kMaxEpubTotalBytes)
            {
                writeOk = false;
                break;
            }
            guint8 const * buf = gsf_input_read(itemInput, chunk, NULL);
            if (!buf || !gsf_output_write(itemOutput, chunk, buf))
            {
                writeOk = false;
                break;
            }
            itemWritten += chunk;
            totalExtracted += chunk;
        }
        g_object_unref(G_OBJECT(itemInput));
        gsf_output_close(itemOutput);
        g_object_unref(G_OBJECT(itemOutput));
        if (!writeOk)
            g_unlink(itemFileName);
        else
            entriesExtracted++;
        g_free(itemFileName);
    }

    g_object_unref(G_OBJECT(opsDirInput));

    return UT_OK;
}

UT_Error IE_Imp_EPUB::readStructure()
{
    getDoc()->createRawDocument();
    getDoc()->finishRawCreation();

    const IEFileType xhtmlType = IE_Imp::fileTypeForSuffix(".xhtml");

    for (std::vector<std::string>::iterator i = m_spine.begin(); i
            != m_spine.end(); i++)
    {
        std::map<std::string, std::string>::iterator iter =
                m_manifestItems.find(*i);

        if (iter == m_manifestItems.end())
        {
            UT_DEBUGMSG(("Manifest item with id %s not found\n", (*i).c_str()));
            return UT_ERROR;
        }
	if (epubHrefUnsafe(iter->second))
	{
		UT_DEBUGMSG(("Unsafe EPUB spine href skipped\n"));
		return UT_ERROR;
	}
	gchar * decodedSpine = g_uri_unescape_string(iter->second.c_str(), "/");
	if (!decodedSpine)
		return UT_ERROR;
	std::string itemPath = m_tmpDir + kEpubUriSeparator + decodedSpine;
	gchar * spineFile = UT_go_filename_from_uri(itemPath.c_str());
	gchar * tmpPath = UT_go_filename_from_uri(m_tmpDir.c_str());
	const bool spineInside = spineFile && tmpPath && epubPathInsideDir(spineFile, tmpPath)
		&& g_file_test(spineFile, G_FILE_TEST_IS_REGULAR);
	g_free(decodedSpine);
	g_free(spineFile);
	g_free(tmpPath);
	if (!spineInside)
	{
		UT_DEBUGMSG(("EPUB spine path escaped or missing in temporary directory\n"));
		return UT_ERROR;
	}
        PT_DocPosition posEnd = 0;
        getDoc()->getBounds(true, posEnd);

        if (i != m_spine.begin())
        {
            getDoc()->insertStrux(posEnd, PTX_Section, PP_NOPROPS, PP_NOPROPS);
            getDoc()->insertStrux(posEnd+1, PTX_Block, PP_NOPROPS, PP_NOPROPS);
            posEnd+=2;
        }

        PD_Document *currentDoc = new PD_Document();
        currentDoc->createRawDocument();
        XAP_App::getApp()->getPrefs()->setIgnoreNextRecent();
        if (currentDoc->importFile(itemPath.c_str(),
                xhtmlType, true, false, NULL) != UT_OK)
        {
            UT_DEBUGMSG(("Failed to import file %s\n", itemPath.c_str()));
            UNREFP(currentDoc);
            return UT_ERROR;
        }

        currentDoc->finishRawCreation();

        IE_Imp_PasteListener * pPasteListener = new IE_Imp_PasteListener(
                getDoc(), posEnd, currentDoc);
        currentDoc->tellListener(static_cast<PL_Listener *> (pPasteListener));


        DELETEP(pPasteListener);
        UNREFP(currentDoc);
    }

    return UT_OK;
}

GsfOutput* IE_Imp_EPUB::createFileByPath(const char* path)
{
    if (!path || !*path)
        return NULL;

    gchar** components = g_strsplit(path, G_DIR_SEPARATOR_S, 0);
    std::string curPath;
    if (path[0] == G_DIR_SEPARATOR)
        curPath = G_DIR_SEPARATOR_S;

    int current = 0;
    GsfOutput* output = NULL;
    while (components[current] != NULL)
    {
        if (!components[current][0])
        {
            current++;
            continue;
        }

        if (!curPath.empty() && curPath[curPath.size() - 1] != G_DIR_SEPARATOR)
            curPath += G_DIR_SEPARATOR_S;
        curPath += components[current];
        current++;

        char *uri = UT_go_filename_to_uri(curPath.c_str());
        if (!uri)
            continue;
        bool fileExists = UT_go_file_exists(uri);
        bool more = false;
        for (int look = current; components[look] != NULL; ++look)
        {
            if (components[look][0])
            {
                more = true;
                break;
            }
        }
        if (!fileExists && more)
        {
            UT_go_directory_create(uri, NULL);
        }
        else if (!fileExists)
        {
            output = UT_go_file_create(uri, NULL);
            g_free(uri);
            break;
        }

        g_free(uri);
    }

    g_strfreev(components);
    return output;
}

void ContainerListener::startElement(const gchar* name, const gchar** atts)
{
    if (!UT_go_utf8_collate_casefold(name, "rootfile"))
    {
        const gchar* fullPath = UT_getAttribute("full-path", atts);
        if (fullPath)
        {
            m_rootFilePath = std::string(fullPath);
            UT_DEBUGMSG(("Found rootfile%s\n", m_rootFilePath.c_str()));
        }
    }
}

void ContainerListener::endElement(const gchar* /*name*/)
{
}

void ContainerListener::charData(const gchar* /*buffer*/, int /*length*/)
{

}

const std::string & ContainerListener::getRootFilePath() const
{
    return m_rootFilePath;
}

/*

 */

OpfListener::OpfListener() :
    m_inManifest(false),
    m_inSpine(false)
{

}

void OpfListener::startElement(const gchar* name, const gchar** atts)
{
    if (!UT_go_utf8_collate_casefold(name, "manifest"))
    {
        m_inManifest = true;
    }

    if (!UT_go_utf8_collate_casefold(name, "spine"))
    {
        m_inSpine = true;
    }

    if (m_inManifest)
    {
        if (!UT_go_utf8_collate_casefold(name, "item"))
        {
            const gchar* id = UT_getAttribute("id", atts);
            const gchar* href = UT_getAttribute("href", atts);
            if (id && href)
            {
                m_manifestItems.insert(
                       make_pair(std::string(id), std::string(href)));
                UT_DEBUGMSG(("Found manifest item: %s\n", href));
            }
        }
    }

    if (m_inSpine)
    {
        if (!UT_go_utf8_collate_casefold(name, "itemref"))
        {
            // We can ignore "linear" attribute as it said in specification
            const gchar* idref = UT_getAttribute("idref", atts);
            if (idref)
            {
                m_spine.push_back(std::string(idref));
                UT_DEBUGMSG(("Found spine itemref: %s\n", idref));
            }
        }
    }

}

void OpfListener::endElement(const gchar* name)
{
    if (!UT_go_utf8_collate_casefold(name, "manifest"))
    {
        m_inManifest = false;
    }

    if (!UT_go_utf8_collate_casefold(name, "spine"))
    {
        m_inSpine = false;
    }
}

void OpfListener::charData(const gchar* /*buffer*/, int /*length*/)
{

}

/*

 */

void NavigationListener::startElement(const gchar* /*name*/, const gchar** /*atts*/)
{

}

void NavigationListener::endElement(const gchar* /*name*/)
{

}

void NavigationListener::charData(const gchar* /*buffer*/, int /*length*/)
{

}
