# build.mk -- FujiNet Golf for the Atari 400/800/XL/XE (cc65, in the defoogi
# container: the top-level Makefile's `make atari` runs it). One program,
# GOLF.COM, on a disk picoboot starts; fujinet-lib is there for the appkeys.
#
#   ... TEST=1    with the offline test scenes (src/test.c, tools/atarisim)
#   ... LINK_STATS=1  r2r/atari-stats: the game, with the link's errors on the
#                 scorecard and signs of life at the screen's edge (dsp.s: marks)

B      := build/atari
R      := r2r/atari
FNLIB  := _cache/fujinet-lib/$(FUJINET_LIB)-atari

CFLAGS := -t atari -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/atari -I src/test -I gen -I $(FNLIB)
AFLAGS := -t atari -I src/atari
ifeq ($(TEST),1)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS -DTEST_DLI -DTEST_NO_NET
  TMIX := src/atari/tmix.s
  B := build/atari-test
  R := r2r/atari-test
endif
ifeq ($(LINK_STATS),1)
  CFLAGS += -DLINK_STATS
  AFLAGS += --asm-define LINK_STATS
  B := build/atari-stats
  R := r2r/atari-stats
endif
CFLAGS += $(XFLAGS)

HDR := $(wildcard src/*.h src/platform-specific/*.h src/atari/*.h src/atari/*.inc src/test/*.h) gen/config.h

SRC_C := src/main.c src/menus.c src/net.c src/cat.c src/appkey.c src/room.c src/play.c src/test.c \
	src/atari/scr.c src/atari/plat.c src/atari/input.c src/atari/nsatari.c src/atari/sound.c src/atari/view.c
SRC_S := src/atari/start.s src/atari/dsp.s src/atari/view.s src/atari/nstream.s src/atari/snd.s gen/atari/golfer.s $(TMIX)
ifeq ($(TEST),1)                       # (no link: the scenes take its room)
  SRC_C := $(filter-out src/atari/nsatari.c,$(SRC_C))
endif
OBJ   := $(patsubst %,$(B)/%.o,$(SRC_C) $(SRC_S))

all: $(R)/golf.atr

$(B)/%.c.o: %.c $(HDR) tools/atari/build.mk
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) -c -o $@ $<

$(B)/%.s.o: %.s $(wildcard src/atari/*.inc)
	@mkdir -p $(dir $@)
	cl65 $(AFLAGS) -c -o $@ $<

$(B)/golf.com: $(OBJ) src/atari/golf.cfg
	cl65 -t atari -C src/atari/golf.cfg -vm -m $(B)/golf.map -o $@ $(OBJ) \
	  --lib-path $(FNLIB) fujinet-atari-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/golf.map | grep -E 'CODE|RODATA|BSS|DATA|HIGH|PMGFREE|MIDBSS' | awk '{printf "  %-10s %s-%s %s\n", $$1, $$2, $$3, $$4}'

$(R)/golf.atr: $(B)/golf.com _cache/atari/picoboot.bin
	@mkdir -p $(R) $(B)/disk
	@rm -f $@ $(B)/disk/*
	cp $(B)/golf.com $(B)/disk/GOLF.COM
	dir2atr -S -m -B _cache/atari/picoboot.bin $@ $(B)/disk

.PHONY: all
