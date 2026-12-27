# build.mk -- FujiNet Golf for the Atari 5200 (cc65, in the defoogi
# container: the top-level Makefile's `make atari5200` runs it, after the
# host has built fujinet-lib for the 5200). The Atari's client (src/atari)
# assembled for the 5200 with its own start, input and link
# (src/atari5200): one flat 32K cartridge image.
#
#   ... TEST=1    with the offline test scenes (src/test.c)

B      := build/a52
R      := r2r/atari5200
FNLIB  := _cache/fnlib-a52

CFLAGS := -t atari5200 -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/atari -I src/test -I gen -I $(FNLIB)/include
AFLAGS := -t atari5200 -I src/atari
NST := src/atari5200/nstrans.c
ifeq ($(TEST),1)
  # (the fixture takes the room the link's code had: 32K is all there is)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS -DTEST_NO_NET -DTEST_DLI
  TMIX := src/atari/tmix.s
  B := build/a52-test
  R := r2r/atari5200-test
  NST :=
endif
CFLAGS += $(XFLAGS)

HDR := $(wildcard src/*.h src/platform-specific/*.h src/atari/*.h src/atari/*.inc src/test/*.h) gen/config.h

SRC_C := src/main.c src/menus.c src/net.c src/cat.c src/appkey.c src/room.c src/play.c src/test.c \
	src/atari/scr.c src/atari/plat.c src/atari/sound.c src/atari/view.c \
	src/atari5200/input.c $(NST)
SRC_S := src/atari5200/crt0.s src/atari/dsp.s src/atari/view.s src/atari/snd.s gen/atari/golfer.s $(TMIX)
OBJ   := $(patsubst %,$(B)/%.o,$(SRC_C) $(SRC_S))

all: $(R)/golf.a52

$(B)/%.c.o: %.c $(HDR) tools/atari5200/build.mk
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) $(if $(filter src/main.c,$<),--rodata-name CODE) -c -o $@ $<

$(B)/%.s.o: %.s $(wildcard src/atari/*.inc)
	@mkdir -p $(dir $@)
	cl65 $(AFLAGS) -c -o $@ $<

$(R)/golf.a52: $(OBJ) src/atari5200/golf-a52.cfg $(FNLIB)/fujinet-a52.lib
	@mkdir -p $(R)
	cl65 -t atari5200 -C src/atari5200/golf-a52.cfg -vm -m $(B)/golf.map -o $@ $(OBJ) $(FNLIB)/fujinet-a52.lib
	@grep -A40 '^Segment list' $(B)/golf.map | grep -E 'CODE|RODATA|BSS|DATA|HIGH|PMGFREE' | awk '{printf "  %-10s %s-%s %s\n", $$1, $$2, $$3, $$4}'

.PHONY: all
