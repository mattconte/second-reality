# Second Reality on macOS: make builds second, the whole demo (./second),
# and each part as a program of its own, installed in its directory and run
# from there (cd alku && ./alku).
#
# Needs the Xcode command line tools and SDL2: Homebrew's (brew install
# sdl2, found with sdl2-config) or SDL2.framework in /Library/Frameworks.
# stb_image.h is downloaded into build/ the first time, unless STB_DIR says
# where one is.
#
# The music plays through claudemod's replayer when it's there (CLAUDEMOD,
# a directory with xmplayer.h and its sources; its music overlay, O, draws
# with font5x7.h, the copy in claudemod or else one in FONT5X7, by default
# font5x7 beside claudemod). Without it, the demo runs silent:
# common/music_stub.c keeps the music's time so the parts still sync.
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
CLAUDEMOD	?= $(patsubst %/xmplayer.h,%,$(wildcard ../claudemod/xmplayer.h))
ifneq ($(CLAUDEMOD),)
FONT5X7		?= $(firstword $(patsubst %/font5x7.h,%,$(wildcard $(CLAUDEMOD)/font5x7.h)) $(CLAUDEMOD)/../font5x7)
MUSIC_OBJS	:= $(B)/common/music.o $(B)/common/music_overlay.o \
		   $(patsubst $(CLAUDEMOD)/%.cpp,$(B)/claudemod/%.o,\
		   $(addprefix $(CLAUDEMOD)/,xmmodule.cpp modmodule.cpp \
		   s3mmodule.cpp xmplayer.cpp))
LDLIBS		+= -lc++
else
MUSIC_OBJS	:= $(B)/common/music_stub.o
endif

COMMON_SRCS	:= sin1024.c sdl.c u2gl.c matrix.c resource.c vga.c xbr.c scrollmap.c
VISU_SRCS	:= avid.c visu.c acalc.c adata.c avistan.c adraw.c opengl.c

LIBCOMMON	:= $(B)/libsrcommon.a
LIBDIS		:= $(B)/libsrdis.a
LIBVISU		:= $(B)/libsrvisu.a
LIBS		:= $(LIBCOMMON) $(LIBDIS) $(MUSIC_OBJS)

# The parts: <program>_DIR, its sources there and the symbols other than
# main the demo needs from it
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
dots_SRCS	:= main.c opengl.c
endlogo_DIR	:= end
endlogo_SRCS	:= main.c
endscrl_DIR	:= endscrl
endscrl_SRCS	:= main.c gl.c
mntscrl_DIR	:= forest
mntscrl_SRCS	:= main.c gl.c
glenz_DIR	:= glenz
glenz_SRCS	:= vec.c main.c zoomer.c math.c mathsin.c opengl.c
jplogo_DIR	:= jplogo
jplogo_SRCS	:= main.c sin1024.c gl.c
lens_DIR	:= lens
lens_SRCS	:= main.c opengl.c
pam_DIR		:= pam
pam_SRCS	:= main.c
panic_DIR	:= panic
panic_SRCS	:= main.c gl.c
plzcube_DIR	:= plzcube
plzcube_SRCS	:= main.c plzvga.c tables.c
plzpart_DIR	:= plzpart-gl
plzpart_SRCS	:= opengl.c main.c
koe_DIR		:= techno
koe_SRCS	:= koe.c koea.c koeb.c opengl.c circle.c troll.c
tun10_DIR	:= tunneli
tun10_SRCS	:= tun10.c ballgen2.c singen.c opengl.c
rayscrl_DIR	:= water
rayscrl_SRCS	:= main.c gl.c
u2a_DIR		:= visu/c
u2a_SRCS	:= u2a.c
u2a_EXPORTS	:= _getmem _readfile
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

# second's parts, in demo order (srvisu, shared by u2a and u2e, is visu)
DEMO_PARTS	:= alku u2a pam beg glenz tun10 koe panic mntscrl lens \
		   plzpart plzcube dots rayscrl coman jplogo u2e ddstars \
		   endlogo cred endscrl visu

all: second $(foreach p,$(PROGRAMS),$($(p)_DIR)/$(p))

# Pre-link objects into $(B)/srpart_<name>.o for second, with the variables
# (__DATA's __data, __bss and __common) in sections of their own,
# __srd_/__srb_/__src_<name> (name up to 10 characters), which demo.c saves
# and restores so a part can run again
SRPART_FLAGS = -Wl,-rename_section,__DATA,__data,__DATA,__srd_$(1) \
	       -Wl,-rename_section,__DATA,__bss,__DATA,__srb_$(1) \
	       -Wl,-rename_section,__DATA,__common,__DATA,__src_$(1)

# A part: its program, and its objects pre-linked for second with everything
# private but main, renamed <program>_main, so the parts' clashing globals
# (frame, pal, init_opengl...) can share one executable
define PART
$(1)_OBJS := $$(addprefix $(B)/$$($(1)_DIR)/,$$($(1)_SRCS:.c=.o))

$$($(1)_DIR)/$(1): $$($(1)_OBJS) $$($(1)_LIBS) $$(LIBS) $(B)/music.mode
	$$(CC) $$(LDFLAGS) -o $$@ $$($(1)_OBJS) $$($(1)_LIBS) $$(LIBS) $$(LDLIBS)

$(B)/srpart_$(1).o: $$($(1)_OBJS)
	$$(CC) -r -nostdlib -o $$@ $$^ \
		-Wl,-alias,_main,_$(1)_main -Wl,-exported_symbol,_$(1)_main \
		$$(addprefix -Wl$$(comma)-exported_symbol$$(comma),$$($(1)_EXPORTS)) \
		$$(call SRPART_FLAGS,$(1))
endef

comma := ,
$(foreach p,$(PROGRAMS),$(eval $(call PART,$(p))))

VISU_OBJS	:= $(addprefix $(B)/visu/,$(VISU_SRCS:.c=.o))

$(B)/srpart_visu.o: $(VISU_OBJS)
	$(CC) -r -nostdlib -o $@ $^ $(call SRPART_FLAGS,visu)

second: $(B)/demo.o $(addprefix $(B)/srpart_,$(DEMO_PARTS:=.o)) $(LIBS) \
		$(B)/music.mode
	$(CC) $(LDFLAGS) -o $@ $(filter %.o %.a,$^) $(LDLIBS)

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
	$(CXX) $(CPPFLAGS) -I$(CLAUDEMOD) -I$(FONT5X7) $(WARNINGS) $(OPTS) \
		$(CFLAGS) -std=c++14 -c -o $@ $<

$(B)/claudemod/%.o: $(CLAUDEMOD)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(OPTS) $(CFLAGS) -w -std=c++14 -c -o $@ $<

# Relink when the music changes between the replayer and the stub
$(B)/music.mode: FORCE
	@mkdir -p $(@D)
	@echo "$(MUSIC_OBJS)" | cmp -s - $@ || echo "$(MUSIC_OBJS)" > $@

$(B)/common/resource.o: CPPFLAGS += -I$(STB_DIR)
$(B)/common/resource.o: | $(STB_DIR)/stb_image.h

$(B)/stb/stb_image.h:
	@mkdir -p $(@D)
	curl -fsSL -o $@.tmp $(STB_URL) && mv $@.tmp $@

clean:
	rm -rf $(B) second $(foreach p,$(PROGRAMS),$($(p)_DIR)/$(p))

FORCE:
.PHONY: all clean FORCE

-include $(shell find $(B) -name '*.d' 2>/dev/null)
