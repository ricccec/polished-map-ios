# Needs FLTK's fltk-config on PATH, and libpng and libxpm visible to pkg-config.
UNAME := $(shell uname)
ifeq ($(UNAME), Darwin)
MACOS = 1
endif

DESTDIR =
PREFIX = /usr/local

polishedmap = polishedmap
polishedmapd = polishedmapd

ifdef MACOS
CXX ?= clang
else
CXX ?= g++
endif
LD = $(CXX)
RM = rm -rf

srcdir = src
resdir = res
tmpdir = tmp
debugdir = tmp/debug
testdebugdir = tmp/test-debug
smokedebugdir = tmp/smoke-debug
bindir = bin

# Sources live in subfolders of src/; add every src subdir (and res) to the
# include path so the existing #include "foo.h" lines resolve regardless of
# which folder a header lives in.
INCDIRS := $(shell find $(srcdir) -type d) $(resdir)
INCFLAGS := $(addprefix -I,$(INCDIRS))

ifdef MACOS
CXXFLAGS = -std=c++17 --stdlib=libc++ -isystem ./include -isystem /usr/include $(INCFLAGS) -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -D_THREAD_SAFE -D_REENTRANT -Wno-narrowing
else
CXXFLAGS = -std=c++17 $(INCFLAGS) $(shell fltk-config --use-images --cxxflags)
endif
LDFLAGS = $(shell fltk-config --use-images --ldflags) $(shell pkg-config --libs libpng xpm)

RELEASEFLAGS = -DNDEBUG -O3 -flto -march=native
DEBUGFLAGS = -DDEBUG -D_DEBUG -O0 -g -ggdb3 -Wall -Wextra -pedantic -Wno-unknown-pragmas -Wno-sign-compare -Wno-unused-parameter
SANITIZEFLAGS = -fsanitize=address

COMMON = $(shell find $(srcdir) -name '*.h') $(wildcard $(resdir)/*.xpm)
SOURCES = $(shell find $(srcdir) -name '*.cpp')
OBJECTS = $(SOURCES:$(srcdir)/%.cpp=$(tmpdir)/%.o)
DEBUGOBJECTS = $(SOURCES:$(srcdir)/%.cpp=$(debugdir)/%.o)
TESTDEBUGOBJECTS = $(SOURCES:$(srcdir)/%.cpp=$(testdebugdir)/%.o)
SMOKEDEBUGOBJECTS = $(SOURCES:$(srcdir)/%.cpp=$(smokedebugdir)/%.o)
testdir = tests
testtmpdir = tmp/test
TESTSOURCES = $(shell find $(testdir) -name '*.cpp' -not -path '$(testdir)/vendor/*' -not -path '$(testdir)/smoke/*')
SMOKEOBJECT = $(testtmpdir)/smoke/smoke-run.o
TESTOBJECTS = $(TESTSOURCES:$(testdir)/%.cpp=$(testtmpdir)/%.o)
APPMAINOBJECT = $(debugdir)/app/main.o
TESTAPPMAINOBJECT = $(testdebugdir)/app/main.o
SMOKEAPPMAINOBJECT = $(smokedebugdir)/app/main.o
TESTTARGET = $(bindir)/polishedmap-tests
SMOKETARGET = $(bindir)/polishedmap-smoke
TARGET = $(bindir)/$(polishedmap)
DEBUGTARGET = $(bindir)/$(polishedmapd)
DESKTOP = "$(DESTDIR)$(PREFIX)/share/applications/Polished Map.desktop"

.PHONY: all $(polishedmap) $(polishedmapd) release debug test smoke check clean install uninstall

.SUFFIXES: .o .cpp

all: $(polishedmap)

$(polishedmap): release
$(polishedmapd): debug

release: CXXFLAGS += $(RELEASEFLAGS)
release: $(TARGET)

debug: CXXFLAGS += $(DEBUGFLAGS)
debug: $(DEBUGTARGET)

$(TARGET): $(OBJECTS)
	@mkdir -p $(@D)
	$(LD) -o $@ $^ $(LDFLAGS)

$(DEBUGTARGET): $(DEBUGOBJECTS)
	@mkdir -p $(@D)
	$(LD) -o $@ $^ $(LDFLAGS)

$(tmpdir)/%.o: $(srcdir)/%.cpp $(COMMON)
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) -o $@ $<

$(debugdir)/%.o: $(srcdir)/%.cpp $(COMMON)
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) -o $@ $<

test: CXXFLAGS += $(DEBUGFLAGS) $(SANITIZEFLAGS) -isystem $(testdir)/vendor -I$(testdir)/fitness -DSOURCE_ROOT=\"$(CURDIR)/$(srcdir)\"
test: LDFLAGS += $(SANITIZEFLAGS)
test: $(TESTTARGET)
	./$(TESTTARGET)

$(TESTTARGET): $(TESTOBJECTS) $(filter-out $(TESTAPPMAINOBJECT),$(TESTDEBUGOBJECTS))
	@mkdir -p $(@D)
	$(LD) -o $@ $^ $(LDFLAGS)

$(testtmpdir)/%.o: $(testdir)/%.cpp $(COMMON)
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) -o $@ $<

$(testdebugdir)/%.o: $(srcdir)/%.cpp $(COMMON)
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) -o $@ $<

$(smokedebugdir)/%.o: $(srcdir)/%.cpp $(COMMON)
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) -o $@ $<

smoke: CXXFLAGS += $(DEBUGFLAGS) -DPROJECT_ROOT=\"$(CURDIR)\"
smoke: $(SMOKETARGET)
	./$(SMOKETARGET) $(if $(ACCEPT),--accept)

$(SMOKETARGET): $(SMOKEOBJECT) $(filter-out $(SMOKEAPPMAINOBJECT),$(SMOKEDEBUGOBJECTS))
	@mkdir -p $(@D)
	$(LD) -o $@ $^ $(LDFLAGS)

check: test smoke

clean:
	$(RM) $(TARGET) $(DEBUGTARGET) $(TESTTARGET) $(SMOKETARGET) $(OBJECTS) $(DEBUGOBJECTS) $(TESTDEBUGOBJECTS) $(SMOKEDEBUGOBJECTS) $(TESTOBJECTS) $(SMOKEOBJECT)
	$(RM) $(testdebugdir) $(smokedebugdir)

ifdef MACOS

# TODO: install and uninstall

else

install: release
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(polishedmap)
	mkdir -p $(DESTDIR)$(PREFIX)/share/pixmaps
	cp $(resdir)/app.xpm $(DESTDIR)$(PREFIX)/share/pixmaps/polishedmap48.xpm
	cp $(resdir)/app-icon.xpm $(DESTDIR)$(PREFIX)/share/pixmaps/polishedmap16.xpm
	mkdir -p $(DESTDIR)$(PREFIX)/share/applications
	echo "[Desktop Entry]" > $(DESKTOP)
	echo "Name=Polished Map" >> $(DESKTOP)
	echo "Comment=Edit pokecrystal maps and tilesets" >> $(DESKTOP)
	echo "Icon=$(PREFIX)/share/pixmaps/polishedmap48.xpm" >> $(DESKTOP)
	echo "Exec=$(PREFIX)/bin/$(polishedmap)" >> $(DESKTOP)
	echo "Type=Application" >> $(DESKTOP)
	echo "Terminal=false" >> $(DESKTOP)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(polishedmap)
	rm -f $(DESTDIR)$(PREFIX)/share/pixmaps/polishedmap48.xpm
	rm -f $(DESTDIR)$(PREFIX)/share/pixmaps/polishedmap16.xpm
	rm -f $(DESKTOP)

endif
