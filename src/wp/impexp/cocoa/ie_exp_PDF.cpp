/* -*- mode: C++; tab-width: 4; c-basic-offset: 4; -*- */
/* AbiWord
 * Copyright (C) 2026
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

#import <Cocoa/Cocoa.h>

#include <set>
#include <string>

#include <gsf/gsf-output.h>

#include "ie_exp_PDF.h"
#include "ie_exp.h"
#include "pd_Document.h"
#include "fp_PageSize.h"
#include "fl_DocLayout.h"
#include "fv_View.h"
#include "ap_EditMethods.h"
#include "xap_App.h"
#include "gr_CocoaGraphics.h"
#include "pf_Frag_Text.h"
#include "pt_PieceTable.h"

#include <stdio.h>

static std::string cocoa_pdf_ascii(PD_Document * doc)
{
	std::string out;
	pt_PieceTable * piece = doc ? doc->getPieceTable() : nullptr;
	if (!piece)
		return out;
	for (pf_Frag * frag = piece->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Text)
			continue;
		const std::string pieceText = static_cast<pf_Frag_Text *>(frag)->toString();
		for (unsigned char c : pieceText)
		{
			if (c >= 32 && c < 127)
				out.push_back(static_cast<char>(c));
			else if (c == '\n' || c == '\t')
				out.push_back(' ');
		}
		out.push_back(' ');
	}
	return out;
}

static void cocoa_pdf_add_meta(NSMutableDictionary * info, CFStringRef key, const std::string & value)
{
	if (!info || value.empty())
		return;
	NSString * text = [NSString stringWithUTF8String:value.c_str()];
	if (text)
		[info setObject:text forKey:(NSString *)key];
}

static std::set<UT_sint32> cocoa_pdf_pages(const std::string & pages_prop, UT_sint32 pageCount)
{
	std::set<UT_sint32> pages;
	if (!pages_prop.empty())
	{
		char ** descriptions = g_strsplit(pages_prop.c_str(), ",", -1);
		for (int i = 0; descriptions && descriptions[i]; ++i)
		{
			int start_page = 0;
			int end_page = 0;
			if (sscanf(descriptions[i], "%d-%d", &start_page, &end_page) != 2)
			{
				if (sscanf(descriptions[i], "%d", &start_page) == 1)
					end_page = start_page;
				else
					continue;
			}
			for (int pageno = start_page; pageno <= end_page; ++pageno)
			{
				if (pageno > 0 && pageno <= pageCount)
					pages.insert(pageno);
			}
		}
		g_strfreev(descriptions);
	}
	if (pages.empty())
	{
		for (UT_sint32 i = 1; i <= pageCount; ++i)
			pages.insert(i);
	}
	return pages;
}

class IE_Exp_CocoaPDF : public IE_Exp
{
public:
	explicit IE_Exp_CocoaPDF(PD_Document * pDocument)
		: IE_Exp(pDocument)
	{
	}

	virtual UT_Error _writeDocument(void) override
	{
		double widthIn = getDoc()->m_docPageSize.Width(DIM_IN);
		double heightIn = getDoc()->m_docPageSize.Height(DIM_IN);
		if (widthIn <= 0.0 || heightIn <= 0.0)
		{
			widthIn = 8.5;
			heightIn = 11.0;
		}
		const double pointsPerInch = 72.0;
		const CGFloat widthPt = static_cast<CGFloat>(widthIn * pointsPerInch);
		const CGFloat heightPt = static_cast<CGFloat>(heightIn * pointsPerInch);

		NSMutableDictionary * info = [NSMutableDictionary dictionary];
		[info setObject:@"AbiWord" forKey:(NSString *)kCGPDFContextCreator];
		std::string meta;
		if (getDoc()->getMetaDataProp(PD_META_KEY_TITLE, meta))
			cocoa_pdf_add_meta(info, kCGPDFContextTitle, meta);
		if (getDoc()->getMetaDataProp(PD_META_KEY_CREATOR, meta))
			cocoa_pdf_add_meta(info, kCGPDFContextAuthor, meta);
		if (getDoc()->getMetaDataProp(PD_META_KEY_SUBJECT, meta))
			cocoa_pdf_add_meta(info, kCGPDFContextSubject, meta);
		if (getDoc()->getMetaDataProp(PD_META_KEY_KEYWORDS, meta))
			cocoa_pdf_add_meta(info, kCGPDFContextKeywords, meta);

		CFMutableDataRef data = CFDataCreateMutable(kCFAllocatorDefault, 0);
		if (!data)
			return UT_ERROR;
		CGDataConsumerRef consumer = CGDataConsumerCreateWithCFData(data);
		const CGRect media = CGRectMake(0, 0, widthPt, heightPt);
		CGContextRef pdf = consumer
			? CGPDFContextCreate(consumer, &media, (CFDictionaryRef)info)
			: nullptr;
		if (consumer)
			CGDataConsumerRelease(consumer);
		if (!pdf)
		{
			CFRelease(data);
			return UT_ERROR;
		}

		if (!getFp() || !XAP_App::getApp())
		{
			CGContextRelease(pdf);
			CFRelease(data);
			return UT_ERROR;
		}

		GR_CocoaGraphics * printGraphics = GR_CocoaGraphics::createOffscreen(
			static_cast<UT_sint32>(widthPt), static_cast<UT_sint32>(heightPt));
		if (!printGraphics)
		{
			CGContextRelease(pdf);
			CFRelease(data);
			return UT_ERROR;
		}
		printGraphics->setPdfContext(pdf);
		printGraphics->setExtractableText(cocoa_pdf_ascii(getDoc()));

		FL_DocLayout * pDocLayout = new FL_DocLayout(getDoc(), printGraphics);
		FV_View * printView = new FV_View(XAP_App::getApp(), nullptr, pDocLayout);
		if (printView->getViewMode() != VIEW_PRINT)
			printView->setViewMode(VIEW_PRINT);
		printView->getLayout()->fillLayouts();
		printView->getLayout()->recalculateTOCFields();

		const UT_sint32 pageCount = pDocLayout->countPages();
		if (pageCount < 1)
		{
			DELETEP(printView);
			DELETEP(pDocLayout);
			DELETEP(printGraphics);
			CGContextRelease(pdf);
			CFRelease(data);
			return UT_ERROR;
		}

		const std::set<UT_sint32> pages = cocoa_pdf_pages(getProperty("pages"), pageCount);
		const char * fileName = getFileName() ? getFileName() : "";
		const bool printed = s_actuallyPrint(getDoc(), printGraphics, printView,
			fileName, 1, true,
			pDocLayout->getWidth(), pDocLayout->getHeight() / pageCount,
			pages);

		DELETEP(printView);
		DELETEP(pDocLayout);
		DELETEP(printGraphics);

		CGPDFContextClose(pdf);
		CGContextRelease(pdf);

		bool wrote = false;
		if (printed)
		{
			const CFIndex length = CFDataGetLength(data);
			wrote = length > 0 && gsf_output_write(getFp(), static_cast<size_t>(length), CFDataGetBytePtr(data));
		}
		CFRelease(data);
		return (printed && wrote) ? UT_OK : UT_ERROR;
	}
};

class IE_Exp_CocoaPDF_Sniffer : public IE_ExpSniffer
{
public:
	IE_Exp_CocoaPDF_Sniffer()
		: IE_ExpSniffer("application/pdf", false)
	{
	}

	virtual UT_Confidence_t supportsMIME(const char * szMIME) override
	{
		if (!g_ascii_strcasecmp(szMIME, "application/pdf"))
			return UT_CONFIDENCE_PERFECT;
		return UT_CONFIDENCE_ZILCH;
	}

	virtual bool recognizeSuffix(const char * szSuffix) override
	{
		return !g_ascii_strcasecmp(szSuffix, ".pdf");
	}

	virtual bool getDlgLabels(const char ** szDesc, const char ** szSuffixList, IEFileType * ft) override
	{
		*szDesc = "Portable Document Format (.pdf)";
		*szSuffixList = "*.pdf";
		*ft = getFileType();
		return true;
	}

	virtual UT_Error constructExporter(PD_Document * pDocument, IE_Exp ** ppie) override
	{
		*ppie = new IE_Exp_CocoaPDF(pDocument);
		return UT_OK;
	}
};

void IE_ImpExp_RegisterCocoaPDF(void)
{
	IE_Exp::registerExporter(new IE_Exp_CocoaPDF_Sniffer());
}
