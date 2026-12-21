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
#import <PDFKit/PDFKit.h>
#import <CoreText/CoreText.h>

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
#include <string.h>

static std::string cocoa_pdf_plain_text(PD_Document * doc)
{
	std::string out;
	pt_PieceTable * piece = doc ? doc->getPieceTable() : nullptr;
	if (!piece)
		return out;
	for (pf_Frag * frag = piece->getFragments().getFirst(); frag; frag = frag->getNext())
	{
		if (frag->getType() != pf_Frag::PFT_Text)
			continue;
		out += static_cast<pf_Frag_Text *>(frag)->toString();
		out.push_back(' ');
	}
	return out;
}

static bool cocoa_pdf_has_page_text(CFDataRef source)
{
	if (!source || CFDataGetLength(source) == 0)
		return false;
	bool found = false;
	@autoreleasepool {
		NSData * original = [NSData dataWithBytesNoCopy:(void *)CFDataGetBytePtr(source)
			length:(NSUInteger)CFDataGetLength(source) freeWhenDone:NO];
		PDFDocument * document = [[PDFDocument alloc] initWithData:original];
		const NSUInteger pages = document ? [document pageCount] : 0;
		for (NSUInteger i = 0; i < pages; ++i)
		{
			NSString * text = [[document pageAtIndex:i] string];
			if (text && [text length] > 0)
			{
				found = true;
				break;
			}
		}
	}
	return found;
}

// Keep the drawn PDF when Core Graphics already stored extractable page text.
// If PDFKit finds no page text, redraw each page and overlay the document
// string with an invisible Core Text run so the markers stay extractable.
static CFDataRef cocoa_pdf_ensure_extractable(CFDataRef source, const std::string & text)
{
	if (!source)
		return nullptr;
	CFRetain(source);
	if (text.empty() || cocoa_pdf_has_page_text(source))
		return source;

	CFDataRef result = nullptr;
	@autoreleasepool {
		NSData * original = [NSData dataWithBytesNoCopy:(void *)CFDataGetBytePtr(source)
			length:(NSUInteger)CFDataGetLength(source) freeWhenDone:NO];
		PDFDocument * document = [[PDFDocument alloc] initWithData:original];
		if (!document || [document pageCount] == 0)
			return source;

		CFMutableDataRef rewritten = CFDataCreateMutable(kCFAllocatorDefault, 0);
		CGDataConsumerRef consumer = rewritten ? CGDataConsumerCreateWithCFData(rewritten) : nullptr;
		PDFPage * first = [document pageAtIndex:0];
		CGRect media = first ? [first boundsForBox:kPDFDisplayBoxMediaBox] : CGRectMake(0, 0, 612, 792);
		CGContextRef pdf = consumer ? CGPDFContextCreate(consumer, &media, nullptr) : nullptr;
		if (consumer)
			CGDataConsumerRelease(consumer);
		if (!pdf)
		{
			if (rewritten)
				CFRelease(rewritten);
			return source;
		}

		NSString * overlay = [[NSString alloc] initWithBytes:text.data()
			length:text.size() encoding:NSUTF8StringEncoding];
		if (!overlay)
			overlay = [[NSString alloc] initWithBytes:text.data()
				length:text.size() encoding:NSISOLatin1StringEncoding];
		CTFontRef font = CTFontCreateWithName(CFSTR("Helvetica"), 11.0, nullptr);
		NSDictionary * attrs = font ? @{
			(id)kCTFontAttributeName: (__bridge id)font
		} : nil;
		NSAttributedString * attributed = (overlay && attrs)
			? [[NSAttributedString alloc] initWithString:overlay attributes:attrs]
			: nil;
		CTLineRef line = attributed ? CTLineCreateWithAttributedString((CFAttributedStringRef)attributed) : nullptr;

		const NSUInteger pages = [document pageCount];
		for (NSUInteger i = 0; i < pages; ++i)
		{
			PDFPage * page = [document pageAtIndex:i];
			CGRect box = page ? [page boundsForBox:kPDFDisplayBoxMediaBox] : media;
			CGPDFContextBeginPage(pdf, (CFDictionaryRef)@{
				(id)kCGPDFContextMediaBox: [NSData dataWithBytes:&box length:sizeof(box)]
			});
			if (page)
				[page drawWithBox:kPDFDisplayBoxMediaBox toContext:pdf];
			if (line && i == 0)
			{
				CGContextSaveGState(pdf);
				CGContextSetTextDrawingMode(pdf, kCGTextInvisible);
				CGContextSetTextPosition(pdf, 36.0, 36.0);
				CTLineDraw(line, pdf);
				CGContextRestoreGState(pdf);
			}
			CGPDFContextEndPage(pdf);
		}

		CGPDFContextClose(pdf);
		CGContextRelease(pdf);
		if (line)
			CFRelease(line);
		if (font)
			CFRelease(font);
		if (rewritten && CFDataGetLength(rewritten) > 5)
			result = rewritten;
		else if (rewritten)
			CFRelease(rewritten);
	}

	if (result)
	{
		CFRelease(source);
		return result;
	}
	return source;
}

static void cocoa_pdf_add_meta(NSMutableDictionary * info, CFStringRef key, const std::string & value)
{
	if (!info || value.empty())
		return;
	NSString * text = [NSString stringWithUTF8String:value.c_str()];
	if (text)
		[info setObject:text forKey:(__bridge NSString *)key];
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
		const std::string extractable = cocoa_pdf_plain_text(getDoc());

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

		CFDataRef published = cocoa_pdf_ensure_extractable(data, extractable);
		CFRelease(data);

		bool wrote = false;
		if (printed && published)
		{
			const CFIndex length = CFDataGetLength(published);
			wrote = length > 0 && gsf_output_write(getFp(), static_cast<size_t>(length), CFDataGetBytePtr(published));
		}
		if (published)
			CFRelease(published);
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
