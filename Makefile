# Second Reality on macOS: make builds second, the whole demo (./second),
# with each part a module it loads (parts/srpart_<program>.so, a bundle
# running on second's shared code), and each part as a program of its own,
# installed in its directory and run from there (cd alku && ./alku).
#
# Needs the Xcode command line tools and SDL2: Homebrew's (brew install
# sdl2, found with sdl2-config) or SDL2.framework in /Library/Frameworks.
# stb_image.h is downloaded into build/ the first time, unless STB_DIR says
# where one is.
#
# The music plays through claudemod's replayer when it's there (CLAUDEMOD,
# a directory with xmplayer.h and its sources; its music overlay, O,
# modoverlay.cpp, draws with font5x7.h, the copy in claudemod or else one in FONT5X7, by default
# font5x7 beside claudemod). Without it, the demo runs silent:
# common/music_stub.c keeps the music's time so the parts still sync. With
# it, fast (-u, Space) plays the music time-stretched with fastsound
# (FASTSOUND, a directory with fastsound.c and fastsound.h: ../fastsound/src
# if it's there, else they're downloaded into build/ the first time).
#
#   make                   build everything
#   make CLAUDEMOD=        build without the replayer, even if it's there
#   make clean

CC		?= cc
CXX		?= c++
AR		?= ar
B		:= build

CFLAGS		?= -g -O3
WARNINGS	:= -Wall -Wno-unknown-pragmas -Wno-deprecated-declarations
OPTS		:= -ffast-math -fno-finite-math-only -funroll-loops -fno-common \
		   -fno-strict-aliasing
CPPFLAGS	+= -DNDEBUG -MMD -MP -Icommon -Idis -Ivisu
LDLIBS		+= -lm

# SDL2
SDL2_CONFIG	?= $(shell command -v sdl2-config 2>/dev/null)
ifneq ($(SDL2_CONFIG),)
SDL_CFLAGS	:= $(shell $(SDL2_CONFIG) --cflags)
SDL_LIBS	:= $(shell $(SDL2_CONFIG) --libs)
else
SDL_CFLAGS	:= -F/Library/Frameworks -I/Library/Frameworks/SDL2.framework/Headers
SDL_LIBS	:= -F/Library/Frameworks -framework SDL2 -Wl,-rpath,/Library/Frameworks
endif
CPPFLAGS	+= $(SDL_CFLAGS)
LDLIBS		+= $(SDL_LIBS) -framework OpenGL -framework Cocoa

# stb_image
STB_DIR		?= $(firstword $(wildcard ../sdk/stb) $(B)/stb)
STB_URL		:= https://raw.githubusercontent.com/nothings/stb/master/stb_image.h

# The music: claudemod's replayer, or the stub
FASTSOUND	?= $(firstword $(patsubst %/fastsound.h,%,$(wildcard ../fastsound/src/fastsound.h)) $(B)/fastsound-src)
FASTSOUND_URL	:= https://raw.githubusercontent.com/mattconte/fastsound/main/src
CLAUDEMOD	?= $(patsubst %/xmplayer.h,%,$(wildcard ../claudemod/xmplayer.h))
ifneq ($(CLAUDEMOD),)
FONT5X7		?= $(firstword $(patsubst %/font5x7.h,%,$(wildcard $(CLAUDEMOD)/font5x7.h)) $(CLAUDEMOD)/../font5x7)
MUSIC_OBJS	:= $(B)/common/music.o $(B)/common/music_overlay.o \
		   $(patsubst $(CLAUDEMOD)/%.cpp,$(B)/claudemod/%.o,\
		   $(addprefix $(CLAUDEMOD)/,xmmodule.cpp modmodule.cpp \
		   s3mmodule.cpp xmplayer.cpp modoverlay.cpp))
MUSIC_OBJS	+= $(B)/fastsound/fastsound.o
LDLIBS		+= -lc++
else
MUSIC_OBJS	:= $(B)/common/music_stub.o
endif

COMMON_SRCS	:= sin1024.c sdl.c u2gl.c matrix.c resource.c vga.c xbr.c scrollmap.c \
		   glload.c
VISU_SRCS	:= avid.c visu.c acalc.c adata.c avistan.c adraw.c opengl.c vga.c

LIBCOMMON	:= $(B)/libsrcommon.a
LIBDIS		:= $(B)/libsrdis.a
LIBVISU		:= $(B)/libsrvisu.a
LIBS		:= $(LIBCOMMON) $(LIBDIS) $(MUSIC_OBJS)

# The parts: <program>_DIR, its sources there and its own libraries
alku_DIR	:= alku
alku_SRCS	:= main.c asm.c gl.c
beg_DIR		:= beg
beg_SRCS	:= main.c
coman_DIR	:= coman
coman_SRCS	:= main.c tables.c gl.c
cred_DIR	:= cred
cred_SRCS	:= main.c gl.c
ddstars_DIR	:= ddstars
ddstars_SRCS	:= main.c gl.c
dots_DIR	:= dots
dots_SRCS	:= main.c opengl.c vga.c
endlogo_DIR	:= end
endlogo_SRCS	:= main.c
endscrl_DIR	:= endscrl
endscrl_SRCS	:= main.c gl.c
mntscrl_DIR	:= forest
mntscrl_SRCS	:= main.c gl.c
glenz_DIR	:= glenz
glenz_SRCS	:= vec.c main.c zoomer.c math.c mathsin.c opengl.c vga.c
jplogo_DIR	:= jplogo
jplogo_SRCS	:= main.c sin1024.c gl.c
lens_DIR	:= lens
lens_SRCS	:= main.c opengl.c vga.c
pam_DIR		:= pam
pam_SRCS	:= main.c
panic_DIR	:= panic
panic_SRCS	:= main.c gl.c
plzcube_DIR	:= plzcube
plzcube_SRCS	:= main.c plzvga.c tables.c
plzpart_DIR	:= plzpart-gl
plzpart_SRCS	:= opengl.c main.c vga.c
koe_DIR		:= techno
koe_SRCS	:= koe.c koea.c koeb.c opengl.c circle.c troll.c vga.c
tun10_DIR	:= tunneli
tun10_SRCS	:= tun10.c ballgen2.c singen.c opengl.c vga.c
rayscrl_DIR	:= water
rayscrl_SRCS	:= main.c gl.c
u2a_DIR		:= visu/c
u2a_SRCS	:= u2a.c
u2a_LIBS	:= $(LIBVISU)
u2e_DIR		:= visu/c
u2e_SRCS	:= u2e.c
u2e_LIBS	:= $(LIBVISU)
cplay_DIR	:= visu/c
cplay_SRCS	:= cplay.c
cplay_LIBS	:= $(LIBVISU)

PROGRAMS	:= alku beg coman cred ddstars dots endlogo endscrl mntscrl \
		   glenz jplogo lens pam panic plzcube plzpart koe tun10 \
		   rayscrl u2a u2e cplay

all: second $(foreach p,$(PROGRAMS),$($(p)_DIR)/$(p) parts/srpart_$(p).so)

# A part: its program, and its module for second, a bundle of its objects
# and libraries running on second's shared code (-bundle_loader), so the
# parts' clashing globals (frame, pal, init_opengl...) are each in a module
# of their own, and loading one again gives a part its variables as they
# were at the start (as SrPortPart in common/Jamfile)
define PART
$(1)_OBJS := $$(addprefix $(B)/$$($(1)_DIR)/,$$($(1)_SRCS:.c=.o))

$$($(1)_DIR)/$(1): $$($(1)_OBJS) $$($(1)_LIBS) $$(LIBS) $(B)/music.mode
	$$(CC) $$(LDFLAGS) -o $$@ $$($(1)_OBJS) $$($(1)_LIBS) $$(LIBS) $$(LDLIBS)

parts/srpart_$(1).so: $$($(1)_OBJS) $$($(1)_LIBS) second
	@mkdir -p $$(@D)
	$$(CC) $$(LDFLAGS) -bundle -bundle_loader second -o $$@ $$($(1)_OBJS) \
		$$($(1)_LIBS) $$(SDL_LIBS) -framework OpenGL
endef

$(foreach p,$(PROGRAMS),$(eval $(call PART,$(p))))

VISU_OBJS	:= $(addprefix $(B)/visu/,$(VISU_SRCS:.c=.o))

# all of the shared code, for the parts' modules (which use some it doesn't)
second: $(B)/demo.o $(LIBS) $(B)/music.mode
	$(CC) $(LDFLAGS) -o $@ $(B)/demo.o -Wl,-force_load,$(LIBCOMMON) \
		-Wl,-force_load,$(LIBDIS) $(MUSIC_OBJS) $(LDLIBS)

$(LIBCOMMON): $(addprefix $(B)/common/,$(COMMON_SRCS:.c=.o))
$(LIBDIS): $(B)/dis/disc.o
$(LIBVISU): $(VISU_OBJS)

$(B)/%.a:
	rm -f $@
	$(AR) rcs $@ $^

$(B)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(WARNINGS) $(OPTS) $(CFLAGS) -c -o $@ $<

$(B)/common/music.o $(B)/common/music_overlay.o: $(B)/common/%.o: common/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) -I$(CLAUDEMOD) -I$(FONT5X7) -I$(FASTSOUND) \
		$(WARNINGS) $(OPTS) $(CFLAGS) -std=c++14 -c -o $@ $<

$(B)/common/music.o: | $(FASTSOUND)/fastsound.h

$(B)/fastsound/fastsound.o: $(FASTSOUND)/fastsound.c $(FASTSOUND)/fastsound.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(WARNINGS) $(OPTS) $(CFLAGS) -std=c99 -c -o $@ $<

$(B)/claudemod/%.o: $(CLAUDEMOD)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) -I$(FONT5X7) $(OPTS) $(CFLAGS) -w -std=c++14 -c -o $@ $<

# Relink when the music changes between the replayer and the stub
$(B)/music.mode: FORCE
	@mkdir -p $(@D)
	@echo "$(MUSIC_OBJS)" | cmp -s - $@ || echo "$(MUSIC_OBJS)" > $@

$(B)/common/resource.o: CPPFLAGS += -I$(STB_DIR)
$(B)/common/resource.o: | $(STB_DIR)/stb_image.h

$(B)/stb/stb_image.h:
	@mkdir -p $(@D)
	curl -fsSL -o $@.tmp $(STB_URL) && mv $@.tmp $@

$(B)/fastsound-src/fastsound.c $(B)/fastsound-src/fastsound.h:
	@mkdir -p $(@D)
	curl -fsSL -o $@.tmp $(FASTSOUND_URL)/$(@F) && mv $@.tmp $@

clean:
	rm -rf $(B) second parts $(foreach p,$(PROGRAMS),$($(p)_DIR)/$(p))

FORCE:
.PHONY: all clean FORCE

-include $(shell find $(B) -name '*.d' 2>/dev/null)
