/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */

/* AbiSource
 * 
 * Copyright (C) 2007 Philippe Milot <PhilMilot@gmail.com>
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
#include <ie_imp_OpenXML_Sniffer.h>

// Internal includes
#include <ie_imp_OpenXML.h>
#include <ie_imp_OpenXML_Encrypted.h>
#include <string>

/**
 * Constructor
 * 
 */
IE_Imp_OpenXML_Sniffer::IE_Imp_OpenXML_Sniffer () :
    IE_ImpSniffer("OpenXML::OXML")
{
    
}

/**
 * Destructor
 * 
 */
IE_Imp_OpenXML_Sniffer::~IE_Imp_OpenXML_Sniffer ()
{
}

// supported suffixes
static IE_SuffixConfidence IE_Imp_OpenXML_Sniffer__SuffixConfidence[] = {
	{ "docx", 	UT_CONFIDENCE_PERFECT 	},
	{ "dotx", 	UT_CONFIDENCE_PERFECT 	},
	{ "docm", 	UT_CONFIDENCE_PERFECT 	},
	{ "dotm", 	UT_CONFIDENCE_PERFECT 	},
	{ "", 	UT_CONFIDENCE_ZILCH 	}
};

const IE_SuffixConfidence * IE_Imp_OpenXML_Sniffer::getSuffixConfidence ()
{
	return IE_Imp_OpenXML_Sniffer__SuffixConfidence;
}

// supported mimetypes
static IE_MimeConfidence IE_Imp_OpenXML_Sniffer__MimeConfidence[] = {
	{ IE_MIME_MATCH_FULL, 	"application/vnd.openxmlformats-officedocument.wordprocessingml.document", 	UT_CONFIDENCE_GOOD 	},
	{ IE_MIME_MATCH_FULL, 	"application/vnd.openxmlformats-officedocument.wordprocessingml.template", 	UT_CONFIDENCE_GOOD 	},
	{ IE_MIME_MATCH_FULL, 	"application/vnd.ms-word.document", 	UT_CONFIDENCE_SOSO 	}, //will this interfere with doc import?
	{ IE_MIME_MATCH_FULL, 	"application/vnd.ms-word.template", 	UT_CONFIDENCE_SOSO 	},
	{ IE_MIME_MATCH_BOGUS, 	"", 										UT_CONFIDENCE_ZILCH }
};

const IE_MimeConfidence * IE_Imp_OpenXML_Sniffer::getMimeConfidence ()
{
	return IE_Imp_OpenXML_Sniffer__MimeConfidence;
}

/**
 * Recognize the contents as best we can
 * 
 */
UT_Confidence_t IE_Imp_OpenXML_Sniffer::recognizeContents (GsfInput * input)
{
	UT_Confidence_t confidence = UT_CONFIDENCE_ZILCH;

	GsfInfile * zip;

	zip = gsf_infile_zip_new (input, nullptr);
	if (zip != nullptr)
	{
		GsfInput* pInput = gsf_infile_child_by_name(zip, "[Content_Types].xml");

		if (pInput) 
		{
			const gsf_off_t size = gsf_input_size(pInput);
			if (size > 0 && size < 1024 * 1024)
			{
				const guint8 * bytes = gsf_input_read(pInput, static_cast<size_t>(size), nullptr);
				if (bytes)
				{
					std::string types;
					if (size >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
					{
						for (gsf_off_t i = 2; i + 1 < size; i += 2)
						{
							if (bytes[i + 1] == 0)
								types.push_back(static_cast<char>(bytes[i]));
						}
					}
					else if (size >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
					{
						for (gsf_off_t i = 2; i + 1 < size; i += 2)
						{
							if (bytes[i] == 0)
								types.push_back(static_cast<char>(bytes[i + 1]));
						}
					}
					else
						types.assign(reinterpret_cast<const char *>(bytes), static_cast<size_t>(size));
					if (types.find("wordprocessingml.document.main+xml") != std::string::npos ||
						types.find("wordprocessingml.template.main+xml") != std::string::npos ||
						types.find("wordprocessingml.document.macroEnabled.main+xml") != std::string::npos ||
						types.find("wordprocessingml.template.macroEnabled.main+xml") != std::string::npos)
						confidence = UT_CONFIDENCE_PERFECT;
				}
			}
			g_object_unref (G_OBJECT (pInput));
		}
		g_object_unref (G_OBJECT (zip));
	}

	if (confidence == UT_CONFIDENCE_ZILCH && openxml_encrypted_ole(input))
		confidence = UT_CONFIDENCE_PERFECT;

	return confidence;
}

/**
 * Construct an importer for ourselves
 * 
 */
UT_Error IE_Imp_OpenXML_Sniffer::constructImporter (
										PD_Document* pDocument,
										IE_Imp** ppie)
{
	IE_Imp_OpenXML* p = new IE_Imp_OpenXML(pDocument);
	*ppie = p;
  
	return UT_OK;
}

/**
 * Get the dialog labels
 * 
 */
bool IE_Imp_OpenXML_Sniffer::getDlgLabels (const char ** szDesc,
										const char ** szSuffixList,
										IEFileType * ft)
{
	*szDesc = "Office Open XML (.docx, .dotx, .docm, .dotm)";
	*szSuffixList = "*.docx; *.dotx; *.docm; *.dotm";
	*ft = getFileType();
  
	return true;
}

