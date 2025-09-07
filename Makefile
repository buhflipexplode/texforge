# SPDX-License-Identifier: 0BSD
#
# POSIX make (works with GNU make and bmake).
#
#   make [all]            build makeinfo and install-info
#   make check            run the test suite (tests/run.sh)
#   make install          install under $(DESTDIR)$(PREFIX)
#   make uninstall
#   make clean
#
# Override on the command line, for example:
#   make PREFIX=/usr DESTDIR=/tmp/stage install
#   TEXFORGE_DIFF=1 make check     # also compare against the real tools

CC = cc
STD = -std=c99
WARN = -Wall -Wextra -pedantic
CFLAGS = -O2
CPPFLAGS =
LDFLAGS =

PREFIX = /usr/local
BINDIR = $(PREFIX)/bin
MANDIR = $(PREFIX)/share/man
DESTDIR =

HDRS = src/posix.h src/util.h src/version.h src/texi.h src/backend.h \
	src/outname.h src/dirfile.h

MAKEINFO_OBJ = src/makeinfo.o src/texi.o src/outname.o src/backend.o \
	src/back_info.o src/back_text.o src/back_html.o src/back_xml.o \
	src/util.o

INSTALLINFO_OBJ = src/install-info.o src/dirfile.o src/util.o

.SUFFIXES: .c .o

all: makeinfo install-info

.c.o:
	$(CC) $(STD) $(WARN) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<

$(MAKEINFO_OBJ) $(INSTALLINFO_OBJ): $(HDRS)

makeinfo: $(MAKEINFO_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(MAKEINFO_OBJ)

install-info: $(INSTALLINFO_OBJ)
	$(CC) $(LDFLAGS) -o $@ $(INSTALLINFO_OBJ)

check: all
	TEXFORGE_BUILD=`pwd` sh tests/run.sh

install: all
	mkdir -p $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR)/man1
	cp makeinfo $(DESTDIR)$(BINDIR)/makeinfo
	cp install-info $(DESTDIR)$(BINDIR)/install-info
	chmod 755 $(DESTDIR)$(BINDIR)/makeinfo $(DESTDIR)$(BINDIR)/install-info
	rm -f $(DESTDIR)$(BINDIR)/texi2any
	ln -s makeinfo $(DESTDIR)$(BINDIR)/texi2any
	cp man/makeinfo.1 $(DESTDIR)$(MANDIR)/man1/makeinfo.1
	cp man/install-info.1 $(DESTDIR)$(MANDIR)/man1/install-info.1
	chmod 644 $(DESTDIR)$(MANDIR)/man1/makeinfo.1 \
		$(DESTDIR)$(MANDIR)/man1/install-info.1
	rm -f $(DESTDIR)$(MANDIR)/man1/texi2any.1
	ln -s makeinfo.1 $(DESTDIR)$(MANDIR)/man1/texi2any.1

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/makeinfo $(DESTDIR)$(BINDIR)/texi2any \
		$(DESTDIR)$(BINDIR)/install-info
	rm -f $(DESTDIR)$(MANDIR)/man1/makeinfo.1 \
		$(DESTDIR)$(MANDIR)/man1/texi2any.1 \
		$(DESTDIR)$(MANDIR)/man1/install-info.1

clean:
	rm -f makeinfo install-info src/*.o
