#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#ifdef TOOLKIT_COCOA

#import <Cocoa/Cocoa.h>
#import <Security/Security.h>

#include <cstring>
#include <string>

#include "xav_View.h"
#include "ev_EditMethod.h"
#include "xap_App.h"
#include "xap_Frame.h"
#include "xap_Strings.h"
#include "xap_CocoaAppController.h"
#include "xap_CocoaDialog_Utilities.h"
#include "xap_CocoaFrameImpl.h"

#include "ABI_LLM_Client.h"

static bool french_ui()
{
	XAP_App * app = XAP_App::getApp();
	const XAP_StringSet * labels = app ? app->getStringSet() : nullptr;
	const char * language = labels ? labels->getLanguageName() : nullptr;
	return language && std::strncmp(language, "fr", 2) == 0;
}

static NSString * tr(const char * english, const char * french)
{
	return [NSString stringWithUTF8String:(french_ui() ? french : english)];
}

static std::string utf8(NSString * text)
{
	const char * bytes = text ? [text UTF8String] : nullptr;
	return bytes ? std::string(bytes) : std::string();
}

static void focus_frame(XAP_Frame * frame)
{
	if (!frame || !frame->getFrameImpl())
		return;
	NSWindow * window = static_cast<XAP_CocoaFrameImpl *>(frame->getFrameImpl())->getTopLevelWindow();
	if (window)
		[window makeKeyAndOrderFront:nil];
}

@interface AbiLLMSheet : NSWindow <NSWindowDelegate>
@property (nonatomic) BOOL accepted;
@end

@implementation AbiLLMSheet

- (instancetype)initWithTitle:(NSString *)title contentSize:(NSSize)size resizable:(BOOL)resizable
{
	NSRect frame = NSMakeRect(0, 0, size.width, size.height);
	NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable;
	if (resizable)
		style |= NSWindowStyleMaskResizable;
	self = [super initWithContentRect:frame styleMask:style backing:NSBackingStoreBuffered defer:NO];
	if (self) {
		self.title = title;
		self.releasedWhenClosed = NO;
		self.delegate = self;
		self.accepted = NO;
		self.restorable = NO;
		if (resizable) {
			[self setContentMinSize:NSMakeSize(420, 280)];
			[self setContentMaxSize:NSMakeSize(900, 800)];
		}
	}
	return self;
}

- (void)accept:(id)sender
{
	(void)sender;
	self.accepted = YES;
	XAP_CocoaStopModal();
}

- (void)cancel:(id)sender
{
	(void)sender;
	self.accepted = NO;
	XAP_CocoaStopModal();
}

- (BOOL)windowShouldClose:(NSWindow *)sender
{
	(void)sender;
	self.accepted = NO;
	XAP_CocoaStopModal();
	return NO;
}

@end

static NSTextField * addLabel(NSView * content, NSString * title, NSRect frame, NSTextAlignment alignment = NSTextAlignmentRight)
{
	NSTextField * label = [[NSTextField alloc] initWithFrame:frame];
	label.stringValue = title;
	label.bezeled = NO;
	label.drawsBackground = NO;
	label.editable = NO;
	label.selectable = NO;
	label.alignment = alignment;
	label.font = [NSFont systemFontOfSize:13];
	label.autoresizingMask = NSViewMaxXMargin | NSViewMinYMargin;
	[content addSubview:label];
	return label;
}

static NSTextField * addField(NSView * content, NSString * value, NSRect frame, BOOL secure)
{
	NSTextField * field = secure
		? [[NSSecureTextField alloc] initWithFrame:frame]
		: [[NSTextField alloc] initWithFrame:frame];
	field.stringValue = value ? value : @"";
	field.font = [NSFont systemFontOfSize:13];
	field.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
	[content addSubview:field];
	return field;
}

static NSTextView * addText(NSView * content, NSString * value, NSRect frame, BOOL editable)
{
	NSScrollView * scroll = [[NSScrollView alloc] initWithFrame:frame];
	scroll.hasVerticalScroller = YES;
	scroll.autohidesScrollers = YES;
	scroll.borderType = NSBezelBorder;
	scroll.drawsBackground = YES;
	scroll.backgroundColor = [NSColor textBackgroundColor];
	scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

	NSSize contentSize = [NSScrollView contentSizeForFrameSize:frame.size
		horizontalScrollerClass:nil
		verticalScrollerClass:[NSScroller class]
		borderType:NSBezelBorder
		controlSize:NSControlSizeRegular
		scrollerStyle:NSScrollerStyleOverlay];
	NSTextView * text = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, contentSize.width, contentSize.height)];
	text.minSize = NSMakeSize(contentSize.width, contentSize.height);
	text.maxSize = NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
	text.verticallyResizable = YES;
	text.horizontallyResizable = NO;
	text.autoresizingMask = NSViewWidthSizable;
	text.textContainer.containerSize = NSMakeSize(contentSize.width, CGFLOAT_MAX);
	text.textContainer.widthTracksTextView = YES;
	text.font = [NSFont systemFontOfSize:13];
	text.textColor = [NSColor textColor];
	text.backgroundColor = [NSColor textBackgroundColor];
	text.richText = NO;
	text.importsGraphics = NO;
	text.editable = editable;
	text.selectable = YES;
	text.string = value ? value : @"";
	if (!editable)
		text.textContainerInset = NSMakeSize(12, 8);
	scroll.documentView = text;
	[content addSubview:scroll];
	return text;
}

static NSButton * makeButton(NSString * title, id target, SEL action, BOOL isDefault)
{
	NSButton * button = [NSButton buttonWithTitle:title target:target action:action];
	button.bezelStyle = NSBezelStyleRounded;
	[button sizeToFit];
	NSRect frame = button.frame;
	if (frame.size.width < 108)
		frame.size.width = 108;
	frame.size.height = 28;
	button.frame = frame;
	button.keyEquivalent = isDefault ? @"\r" : @"\033";
	button.autoresizingMask = NSViewMinXMargin | NSViewMaxYMargin;
	return button;
}

static void placeButtons(NSView * content, NSButton * cancel, NSButton * ok)
{
	const CGFloat width = content.bounds.size.width;
	CGFloat x = width - 16 - ok.frame.size.width;
	ok.frame = NSMakeRect(x, 14, ok.frame.size.width, 28);
	x -= 8 + cancel.frame.size.width;
	cancel.frame = NSMakeRect(x, 14, cancel.frame.size.width, 28);
	[content addSubview:cancel];
	[content addSubview:ok];
	ok.nextKeyView = cancel;
	cancel.nextKeyView = ok;
}

bool abi_llm_cocoa_ask_settings(XAP_Frame * frame, ABI_LLM_Settings & settings)
{
	focus_frame(frame);
	AbiLLMSheet * sheet = [[AbiLLMSheet alloc] initWithTitle:tr("LLM Assistant", "Assistant LLM")
		contentSize:NSMakeSize(520, 348)
		resizable:NO];
	NSView * content = sheet.contentView;
	const CGFloat labelX = 16;
	const CGFloat labelW = 110;
	const CGFloat fieldX = 134;
	const CGFloat fieldW = 370;
	const CGFloat rowH = 24;
	CGFloat y = 348 - 20 - rowH;

	NSString * values[4] = {
		[NSString stringWithUTF8String:settings.provider.c_str()],
		[NSString stringWithUTF8String:settings.endpoint.c_str()],
		[NSString stringWithUTF8String:settings.model.c_str()],
		[NSString stringWithUTF8String:settings.apiKey.c_str()]
	};
	NSString * titles[4] = {
		tr("Provider", "Fournisseur"),
		tr("Endpoint", "Adresse"),
		tr("Model", "Modèle"),
		tr("API Key", "Clé API")
	};
	NSTextField * fields[4];
	for (int i = 0; i < 4; ++i) {
		addLabel(content, titles[i], NSMakeRect(labelX, y, labelW, rowH));
		fields[i] = addField(content, values[i], NSMakeRect(fieldX, y, fieldW, rowH), i == 3);
		y -= 32;
	}
	addLabel(content, tr("Prompt", "Consigne"), NSMakeRect(labelX, y, labelW, rowH));
	NSTextView * prompt = addText(content,
		[NSString stringWithUTF8String:settings.prompt.c_str()],
		NSMakeRect(fieldX, 52, fieldW, y - 56),
		YES);

	NSButton * cancel = makeButton(tr("Cancel", "Annuler"), sheet, @selector(cancel:), NO);
	NSButton * save = makeButton(tr("Save", "Enregistrer"), sheet, @selector(accept:), YES);
	placeButtons(content, cancel, save);
	sheet.defaultButtonCell = (NSButtonCell *)save.cell;
	for (int i = 0; i < 3; ++i)
		fields[i].nextKeyView = fields[i + 1];
	fields[3].nextKeyView = prompt;
	prompt.nextKeyView = save;
	sheet.initialFirstResponder = fields[0];

	XAP_CocoaRunModal(sheet);
	const bool accepted = sheet.accepted;
	if (accepted) {
		settings.provider = utf8(fields[0].stringValue);
		settings.endpoint = utf8(fields[1].stringValue);
		settings.model = utf8(fields[2].stringValue);
		settings.apiKey = utf8(fields[3].stringValue);
		settings.prompt = utf8(prompt.string);
		fields[3].stringValue = @"";
	}
	return accepted;
}

bool abi_llm_cocoa_ask_request(XAP_Frame * frame, std::string & question)
{
	focus_frame(frame);
	AbiLLMSheet * sheet = [[AbiLLMSheet alloc] initWithTitle:tr("Ask the assistant", "Demande à l'assistant")
		contentSize:NSMakeSize(520, 240)
		resizable:YES];
	NSView * content = sheet.contentView;
	addLabel(content, tr("Request", "Demande"), NSMakeRect(16, 202, 240, 22), NSTextAlignmentLeft);
	NSTextView * request = addText(content,
		[NSString stringWithUTF8String:question.c_str()],
		NSMakeRect(16, 52, 488, 142),
		YES);
	NSButton * cancel = makeButton(tr("Cancel", "Annuler"), sheet, @selector(cancel:), NO);
	NSButton * send = makeButton(tr("Send", "Envoyer"), sheet, @selector(accept:), YES);
	placeButtons(content, cancel, send);
	sheet.defaultButtonCell = (NSButtonCell *)send.cell;
	sheet.initialFirstResponder = request;

	XAP_CocoaRunModal(sheet);
	const bool accepted = sheet.accepted;
	if (accepted)
		question = utf8(request.string);
	return accepted;
}

bool abi_llm_cocoa_review_proposal(XAP_Frame * frame, const std::string & proposal)
{
	focus_frame(frame);
	AbiLLMSheet * sheet = [[AbiLLMSheet alloc] initWithTitle:tr("Assistant proposal", "Proposition de l'assistant")
		contentSize:NSMakeSize(680, 520)
		resizable:YES];
	NSView * content = sheet.contentView;
	addText(content,
		[NSString stringWithUTF8String:proposal.c_str()],
		NSMakeRect(16, 52, 648, 452),
		NO);
	NSButton * decline = makeButton(tr("Decline", "Refuser"), sheet, @selector(cancel:), NO);
	NSButton * accept = makeButton(tr("Accept", "Accepter"), sheet, @selector(accept:), YES);
	placeButtons(content, decline, accept);
	sheet.defaultButtonCell = (NSButtonCell *)accept.cell;
	sheet.initialFirstResponder = accept;

	XAP_CocoaRunModal(sheet);
	return sheet.accepted;
}

static void invoke_method(const char * name)
{
	XAP_App * app = XAP_App::getApp();
	if (!app)
		return;
	XAP_Frame * frame = app->getLastFocussedFrame();
	AV_View * view = frame ? frame->getCurrentView() : nullptr;
	EV_EditMethodContainer * methods = app->getEditMethodContainer();
	EV_EditMethod * method = methods ? methods->findEditMethodByName(name) : nullptr;
	if (method)
		method->Fn(view, nullptr);
}

@interface AbiLLMMenuTarget : NSObject
- (void)configure:(id)sender;
- (void)ask:(id)sender;
- (void)quickProofread:(id)sender;
- (void)quickSummarize:(id)sender;
- (void)quickTranslate:(id)sender;
- (void)quickRephrase:(id)sender;
@end

@implementation AbiLLMMenuTarget

- (void)configure:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmConfigureAction");
	});
}

- (void)ask:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmAskAction");
	});
}

- (void)quickProofread:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmQuickProofread");
	});
}

- (void)quickSummarize:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmQuickSummarize");
	});
}

- (void)quickTranslate:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmQuickTranslate");
	});
}

- (void)quickRephrase:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmQuickRephrase");
	});
}

- (void)detectLocalModels:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmDetectLocalModels");
	});
}

- (void)resetHistory:(id)sender
{
	(void)sender;
	dispatch_async(dispatch_get_main_queue(), ^{
		invoke_method("llmResetHistory");
	});
}

- (BOOL)validateMenuItem:(NSMenuItem *)menuItem
{
	(void)menuItem;
	XAP_App * app = XAP_App::getApp();
	return app && app->getLastFocussedFrame() ? YES : NO;
}

@end

static AbiLLMMenuTarget * s_menuTarget = nil;
static NSMenuItem * s_configureItem = nil;
static NSMenuItem * s_askItem = nil;
static NSMenuItem * s_proofreadItem = nil;
static NSMenuItem * s_summarizeItem = nil;
static NSMenuItem * s_translateItem = nil;
static NSMenuItem * s_rephraseItem = nil;
static NSMenuItem * s_detectItem = nil;
static NSMenuItem * s_resetHistoryItem = nil;

static NSMenuItem * menuItem(NSString * title, NSString * tip, SEL action, NSString * key = @"")
{
	NSMenuItem * item = [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:key];
	if (key.length > 0)
		item.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
	item.target = s_menuTarget;
	item.toolTip = tip;
	return item;
}

void abi_llm_cocoa_install_menus()
{
	if (s_configureItem)
		return;
	XAP_CocoaAppController * controller = (XAP_CocoaAppController *)[NSApp delegate];
	if (!controller)
		return;
	s_menuTarget = [[AbiLLMMenuTarget alloc] init];
	s_configureItem = menuItem(
		tr("LLM Assistant (Configure)...", "Assistant LLM (configurer)..."),
		tr("Configure the provider, model, and API key", "Configurer le fournisseur, le modèle et la clé"),
		@selector(configure:));
	s_askItem = menuItem(
		tr("Ask LLM Assistant...", "Demander à l'assistant LLM..."),
		tr("Send a request to the LLM assistant", "Envoyer une demande à l'assistant LLM"),
		@selector(ask:), @"l");
	s_proofreadItem = menuItem(
		tr("LLM: Proofread Selection", "LLM : Corriger l'orthographe et le style"),
		tr("Proofread and improve spelling and style of the selection", "Corriger l'orthographe et améliorer le style de la sélection"),
		@selector(quickProofread:), @"p");
	s_summarizeItem = menuItem(
		tr("LLM: Summarize Selection", "LLM : Résumer"),
		tr("Summarize the selected text or document", "Résumer la sélection ou le document"),
		@selector(quickSummarize:), @"s");
	s_translateItem = menuItem(
		tr("LLM: Translate (FR <-> EN)", "LLM : Traduire (FR <-> EN)"),
		tr("Translate the selected text between French and English", "Traduire la sélection entre le français et l'anglais"),
		@selector(quickTranslate:), @"t");
	s_rephraseItem = menuItem(
		tr("LLM: Rephrase Selection", "LLM : Reformuler"),
		tr("Rephrase the selected text more clearly", "Reformuler la sélection plus clairement"),
		@selector(quickRephrase:), @"r");
	s_detectItem = menuItem(
		tr("LLM: Detect Local Models (Ollama / llama.cpp)", "LLM : Détecter les modèles locaux (Ollama / llama.cpp)"),
		tr("Scan local Ollama and llama.cpp servers for available models", "Rechercher les modèles disponibles sur Ollama et llama.cpp"),
		@selector(detectLocalModels:));
	s_resetHistoryItem = menuItem(
		tr("LLM: Reset Document History", "LLM : Réinitialiser l'historique du document"),
		tr("Clear multi-turn conversation history for this document", "Effacer l'historique conversationnel de ce document"),
		@selector(resetHistory:), @"k");
	[controller appendPluginMenuItem:s_configureItem];
	[controller appendPluginMenuItem:s_askItem];
	[controller appendPluginMenuItem:s_proofreadItem];
	[controller appendPluginMenuItem:s_summarizeItem];
	[controller appendPluginMenuItem:s_translateItem];
	[controller appendPluginMenuItem:s_rephraseItem];
	[controller appendPluginMenuItem:s_detectItem];
	[controller appendPluginMenuItem:s_resetHistoryItem];
}

void abi_llm_cocoa_remove_menus()
{
	XAP_CocoaAppController * controller = (XAP_CocoaAppController *)[NSApp delegate];
	if (controller && s_resetHistoryItem)
		[controller removePluginMenuItem:s_resetHistoryItem];
	if (controller && s_detectItem)
		[controller removePluginMenuItem:s_detectItem];
	if (controller && s_rephraseItem)
		[controller removePluginMenuItem:s_rephraseItem];
	if (controller && s_translateItem)
		[controller removePluginMenuItem:s_translateItem];
	if (controller && s_summarizeItem)
		[controller removePluginMenuItem:s_summarizeItem];
	if (controller && s_proofreadItem)
		[controller removePluginMenuItem:s_proofreadItem];
	if (controller && s_askItem)
		[controller removePluginMenuItem:s_askItem];
	if (controller && s_configureItem)
		[controller removePluginMenuItem:s_configureItem];
	s_resetHistoryItem = nil;
	s_detectItem = nil;
	s_rephraseItem = nil;
	s_translateItem = nil;
	s_summarizeItem = nil;
	s_proofreadItem = nil;
	s_askItem = nil;
	s_configureItem = nil;
	s_menuTarget = nil;
}

bool abi_llm_cocoa_lookup_key(const std::string & account, std::string & out)
{
	out.clear();
	NSString * acct = [NSString stringWithUTF8String:(account.empty() ? "ApiKey" : account.c_str())];
	NSDictionary * query = @{
		(__bridge id)kSecClass : (__bridge id)kSecClassGenericPassword,
		(__bridge id)kSecAttrService : @"com.abisource.AbiWord.LLM",
		(__bridge id)kSecAttrAccount : acct ?: @"ApiKey",
		(__bridge id)kSecReturnData : @YES,
		(__bridge id)kSecMatchLimit : (__bridge id)kSecMatchLimitOne,
	};
	CFTypeRef result = nullptr;
	const OSStatus status = SecItemCopyMatching((__bridge CFDictionaryRef)query, &result);
	if (status != errSecSuccess || !result)
		return false;
	NSData * data = (__bridge_transfer NSData *)result;
	if (![data isKindOfClass:[NSData class]])
		return false;
	out.assign(static_cast<const char *>(data.bytes), data.length);
	return true;
}

bool abi_llm_cocoa_store_key(const std::string & account, const std::string & plain)
{
	NSString * acct = [NSString stringWithUTF8String:(account.empty() ? "ApiKey" : account.c_str())];
	NSDictionary * query = @{
		(__bridge id)kSecClass : (__bridge id)kSecClassGenericPassword,
		(__bridge id)kSecAttrService : @"com.abisource.AbiWord.LLM",
		(__bridge id)kSecAttrAccount : acct ?: @"ApiKey",
	};
	if (plain.empty())
	{
		const OSStatus status = SecItemDelete((__bridge CFDictionaryRef)query);
		return status == errSecSuccess || status == errSecItemNotFound;
	}
	NSData * secret = [NSData dataWithBytes:plain.data() length:plain.size()];
	NSDictionary * update = @{
		(__bridge id)kSecValueData : secret,
	};
	OSStatus status = SecItemUpdate((__bridge CFDictionaryRef)query, (__bridge CFDictionaryRef)update);
	if (status == errSecItemNotFound)
	{
		NSMutableDictionary * add = [query mutableCopy];
		add[(__bridge id)kSecValueData] = secret;
		add[(__bridge id)kSecAttrLabel] = @"AbiWord LLM API Key";
		status = SecItemAdd((__bridge CFDictionaryRef)add, nullptr);
	}
	return status == errSecSuccess;
}

#endif
