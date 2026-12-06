
noinst_LTLIBRARIES = libxp.la

AM_CPPFLAGS = \
	$(LLM_CFLAGS) \
	-DABI_BUILD_VERSION=\"$(VERSION)\"

libxp_la_SOURCES = \
	ABI_LLM_Client.cpp \
	ABI_LLM_Client.h \
	ABI_LLM_Plugin.cpp

if TOOLKIT_COCOA
libxp_la_SOURCES += ABI_LLM_Cocoa.cpp
ABI_LLM_Cocoa.lo: AM_CXXFLAGS += -x objective-c++ -fobjc-arc
endif
