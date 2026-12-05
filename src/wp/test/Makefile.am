## AbiSource Applications
## Copyright (C) 2001 Sam Tobin-Hochstadt
## Copyright (C) 2023 Hubert Figuière
##
## This program is free software; you can redistribute it and/or
## modify it under the terms of the GNU General Public License
## as published by the Free Software Foundation; either version 2
## of the License, or (at your option) any later version.
##
## This program is distributed in the hope that it will be useful,
## but WITHOUT ANY WARRANTY; without even the implied warranty of
## MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
## GNU General Public License for more details.
##
## You should have received a copy of the GNU General Public License
## along with this program; if not, write to the Free Software
## Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
## 02110-1301 USA.

if TOOLKIT_COCOA
# Darwin est aussi PLATFORM_UNIX. La suite GTK ne se compile pas ici :
# le même harnais XP est lancé par le port AppKit.
TESTS = cocoa/testwrap.sh

check_SCRIPTS = testwrap.sh-stamp cocoa/testwrap.sh
check_PROGRAMS = AbiWord-test

AbiWord_test_CPPFLAGS = $(WP_CPPFLAGS) \
	-x objective-c++ \
	-DABIWORD_DATADIR="\"$(ABIWORD_DATADIR)\"" \
	-I$(top_srcdir)/src/af/tf/xp/

AbiWord_test_LDADD = \
	$(top_builddir)/src/libabiword-@ABIWORD_SERIES@.la \
	$(top_builddir)/src/af/tf/libabiword-@ABIWORD_SERIES@-test.la \
	$(DEPS_LIBS)

AbiWord_test_SOURCES = cocoa/test_main.cpp
AbiWord_test_CXXFLAGS = -fobjc-arc

testwrap.sh-stamp: cocoa/testwrap.sh
	chmod a+x cocoa/testwrap.sh
	touch $@
else
if PLATFORM_UNIX
TESTS = unix/testwrap.sh

check_SCRIPTS = testwrap.sh-stamp unix/testwrap.sh
check_PROGRAMS = AbiWord-test

AbiWord_test_CPPFLAGS = $(WP_CPPFLAGS) \
	-DABIWORD_DATADIR="\"$(ABIWORD_DATADIR)\"" \
	-I$(top_srcdir)/src/af/tf/xp/

AbiWord_test_LDFLAGS =  -L$(top_builddir)/src -labiword-@ABIWORD_SERIES@ \
	-L$(top_builddir)/src/af/tf -labiword-@ABIWORD_SERIES@-test

AbiWord_test_LDADD =  $(DEPS_LIBS)

AbiWord_test_SOURCES = unix/test_main.cpp \
	unix/all_test_unix.h

testwrap.sh-stamp: unix/testwrap.sh
	chmod a+x unix/testwrap.sh
	touch $@
else
if PLATFORM_WIN
check_PROGRAMS = AbiWord-test

AbiWord_test_CPPFLAGS = $(WP_CPPFLAGS) \
	-DABIWORD_DATADIR="\"$(ABIWORD_DATADIR)\"" \
	-I$(top_srcdir)/src/af/tf/xp/

AbiWord_test_LDFLAGS = -mconsole

AbiWord_test_LDADD = \
	$(top_builddir)/src/libabiword-@ABIWORD_SERIES@.la \
	$(top_builddir)/src/af/tf/libabiword-@ABIWORD_SERIES@-test.la \
	$(DEPS_LIBS) -lgdi32 -luser32

AbiWord_test_SOURCES = win/test_main.cpp \
	win/all_test_win.h
endif
endif
endif

CLEANFILES = vgcore.* \
	supp.txt \
	testwrap.sh-stamp \
	tf-vgdump

EXTRA_DIST = \
	xp/main.cpp \
	xp/all_test.h \
	win/test_main.cpp \
	win/all_test_win.h \
	cocoa/test_main.cpp \
	cocoa/testwrap.sh.in
