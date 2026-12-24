# build.mk -- FujiNet Golf for MS-DOS (make msdos): three programs and the
# disk they go on, with Open Watcom (small model, 8086 instructions). The
# whole make runs in the defoogi container (the Makefile): wcc, wasm,
# wlink, python3 and mtools are all there.
#
#   GOLF.EXE      CGA's mode 4: four colours; any PC (src/msdos/cga); the
#                 speaker
#   GOLFJR.EXE    the PCjr's and the Tandy 1000's mode 9: sixteen colours
#                 (src/msdos/jr, -DDOS_JR); their SN76496
#   GOLFVGA.EXE   VGA's and MCGA's mode 13h (src/msdos/vga, -DDOS_VGA); the
#                 speaker
#   GSEL.COM      AUTOEXEC.BAT's: types the one for the machine
#                 (tools/dos/gsel.asm)
#   -> r2r/msdos/golf.img, a 360K disk with no DOS on it
#
# Knobs: TEST=1 (the offline test scenes, src/test.c with
# src/msdos/test/fixture.h: build/msdos-test, r2r/msdos-test), STATS=1 (the
# speed rig's: build/msdos-stats, with TEST=1 build/msdos-stats-test),
# XFLAGS (all three programs' C), AFLAGS (their assembly). Flags are
# stamped: a change rebuilds.

FUJINET_LIB ?= 5.1.0
FNLIB := _cache/fujinet-lib/$(FUJINET_LIB)-msdos
B := build/msdos
OUT := r2r/msdos
PYTHON ?= python3

WCC := wcc
WASM := wasm
WLINK := wlink

# (-fr: no .err file beside each warning)
CBASE := -zq -ms -os -s -zp1 -0 -bt=dos -w3 -fr -D__MSDOS__ \
	-i=src -i=src/platform-specific -i=gen -i=gen/msdos -i=src/msdos -i=$(FNLIB)
ABASE := -zq -0 -i=src/msdos

ifeq ($(TEST),1)
  CBASE += -DTEST_SCENES -DNO_APPKEYS -i=src/msdos/test
  B := build/msdos-test
  OUT := r2r/msdos-test
endif
# STATS=1: the speed rig's programs (tools/dosrig/86box.sh), in folders of
# their own: src/msdos/stats.c in src/test.c's place. With TEST=1 they play
# the fixture by themselves and write what it cost to A:\LAG.TXT (and
# PROF.BIN, SCREEN.BIN); without it they play live, by themselves, and
# write A:\STATS.TXT every 10 seconds.
ifeq ($(STATS),1)
  CBASE += -DSTATS
  ABASE += -dSTATS
  ifeq ($(TEST),1)
    B := build/msdos-stats-test
    OUT := r2r/msdos-stats-test
  else
    B := build/msdos-stats
    OUT := r2r/msdos-stats
  endif
endif
CBASE += $(XFLAGS)
ABASE += $(AFLAGS)

HDRS := $(wildcard src/*.h src/platform-specific/*.h src/msdos/*.h src/msdos/cga/*.h \
	src/msdos/jr/*.h src/msdos/vga/*.h src/msdos/test/*.h) gen/config.h gen/msdos/pctab.h

# every program's; then its screen's own (video.c, text.c, scra.asm; the
# picture's vw.c, vwa.asm and the server's tables for it, gen/msdos/<screen>/
# pctab.c: `make gen-msdos`, server/cmd/pcgen) and its sound's: the speaker's, the timer ticking SND_SUB = 4 times a jiffy (a
# noise is a new divisor each tick), or the SN76496's (one tick a jiffy)
SRC := src/main.c src/menus.c src/appkey.c src/net.c src/cat.c src/room.c src/play.c src/test.c \
	src/msdos/plat.c src/msdos/input.c src/msdos/nstrans.c src/msdos/fbnet.c src/msdos/fbport.c \
	src/msdos/lobby.c src/msdos/scr.c src/msdos/view.c gen/msdos/font.c \
	src/msdos/uartisr.asm src/msdos/fbasm.asm src/msdos/timer.asm src/msdos/same.asm
ifeq ($(STATS),1)
  SRC := $(filter-out src/test.c,$(SRC)) src/msdos/stats.c
endif
SPK := src/msdos/spk.c gen/msdos/sfx_spk.c
SN := src/msdos/jr/sn.c gen/msdos/sfx_sn.c

.PHONY: all FORCE
all: $(OUT)/golf.img

gen/msdos/font.c: tools/msdos/mkfont.py server/internal/ibmpc/namco.bin
	@mkdir -p $(dir $@)
	$(PYTHON) tools/msdos/mkfont.py server/internal/ibmpc/namco.bin $@

# the cues, from the Atari's (tools/msdos/mksfx.py)
gen/msdos/sfx_spk.c: tools/msdos/mksfx.py src/atari/sound.c
	@mkdir -p $(dir $@)
	$(PYTHON) tools/msdos/mksfx.py spk src/atari/sound.c $@

gen/msdos/sfx_sn.c: tools/msdos/mksfx.py src/atari/sound.c
	@mkdir -p $(dir $@)
	$(PYTHON) tools/msdos/mksfx.py sn src/atari/sound.c $@

# $(1) the screen (cga, jr, vga), $(2) the program's name, $(3) its defines,
# $(4) its sound's sources
define PROG
$(1)_DIR := $(B)/$(1)
$(1)_SRC := $(SRC) $(4) src/msdos/$(1)/video.c src/msdos/$(1)/text.c src/msdos/$(1)/scra.asm \
	src/msdos/$(1)/vw.c src/msdos/$(1)/vwa.asm gen/msdos/$(1)/pctab.c
$(1)_OBJ := $$(patsubst %,$$($(1)_DIR)/%.o,$$($(1)_SRC))
$(1)_CF := $(CBASE) -i=src/msdos/$(1) $(addprefix -D,$(3))
$(1)_AF := $(ABASE) $(addprefix -d,$(3))

$$($(1)_DIR)/flags: FORCE
	@mkdir -p $$(dir $$@)
	@echo '$$($(1)_CF) | $$($(1)_AF)' | cmp -s - $$@ || \
	    echo '$$($(1)_CF) | $$($(1)_AF)' > $$@

$$($(1)_DIR)/%.c.o: %.c $$($(1)_DIR)/flags $(HDRS)
	@mkdir -p $$(dir $$@)
	$(WCC) $$($(1)_CF) -fo=$$@ $$<

$$($(1)_DIR)/%.asm.o: %.asm $$($(1)_DIR)/flags
	@mkdir -p $$(dir $$@)
	$(WASM) $$($(1)_AF) -fo=$$@ $$<

$(B)/$(2).exe: $$($(1)_OBJ)
	$(WLINK) option quiet system dos option map=$(B)/$(2).map option stack=4096 \
	    disable 1014 name $$@ file {$$^} libpath $(FNLIB) library fujinet-msdos-$(FUJINET_LIB).lib
endef

$(eval $(call PROG,cga,golf,SND_SUB=4,$(SPK)))
$(eval $(call PROG,jr,golfjr,DOS_JR SND_SUB=1,$(SN)))
$(eval $(call PROG,vga,golfvga,DOS_VGA SND_SUB=4,$(SPK)))

EXES := $(B)/golf.exe $(B)/golfjr.exe $(B)/golfvga.exe

$(B)/gsel.com: tools/dos/gsel.asm
	@mkdir -p $(B)
	$(WASM) -zq -fo=$(B)/gsel.o $<
	$(WLINK) option quiet format dos com name $@ file $(B)/gsel.o

# (mformat -C makes the image anew each time)
$(OUT)/golf.img: $(EXES) $(B)/gsel.com FORCE
	@mkdir -p $(OUT)
	printf '@ECHO OFF\r\nGSEL\r\n' > $(B)/autoexec.bat
	mformat -C -f 360 -v GOLF -i $@.new ::
	mcopy -i $@.new $(B)/golf.exe ::GOLF.EXE
	mcopy -i $@.new $(B)/golfjr.exe ::GOLFJR.EXE
	mcopy -i $@.new $(B)/golfvga.exe ::GOLFVGA.EXE
	mcopy -i $@.new $(B)/gsel.com ::GSEL.COM
	mcopy -i $@.new $(B)/autoexec.bat ::AUTOEXEC.BAT
	mv $@.new $@
	@$(PYTHON) tools/msdos/memcheck.py $(B)
