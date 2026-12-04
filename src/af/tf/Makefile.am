
AM_CPPFLAGS = \
	$(AF_CPPFLAGS)

if TOOLKIT_COCOA
# Do not install on macOS. XXX figure out how this can be run.
noinst_LTLIBRARIES = libabiword-@ABIWORD_SERIES@-test.la
else
lib_LTLIBRARIES = libabiword-@ABIWORD_SERIES@-test.la
endif

libabiword_@ABIWORD_SERIES@_test_la_CPPFLAGS = \
	$(AM_CPPFLAGS) \
	-DTF_TEST_BUILD

libabiword_@ABIWORD_SERIES@_test_la_LDFLAGS = \
	-no-undefined

# Windows DLLs cannot have undefined references. glib and gio are used
# by the harness, and the symbols must be exported for AbiWord-test.exe.
if PLATFORM_WIN
libabiword_@ABIWORD_SERIES@_test_la_LDFLAGS += $(DEPS_LIBS)
endif

libabiword_@ABIWORD_SERIES@_test_la_SOURCES = \
	xp/tf_test.cpp \
	xp/tf_test.h \
	$(null)
