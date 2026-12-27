# tools/zx/build.mk -- FujiNet Golf for the ZX Spectrum with the FujiNet card:
# one tape for the 48K, 128K, +2, +2A and +3 (z88dk: zcc +zx with zsdcc,
# z80asm). From the top: make zxspectrum, which runs this in the defoogi
# container unless z88dk is installed (tools/z80/z88dk).
#
#   make -f tools/zx/build.mk               r2r/zxspectrum/golf.tap
#   ... TEST=1                              r2r/zxspectrum-test: with the offline test scenes
#   ... RIG=1                               r2r/zxspectrum-rig: the stack painted (tools/zxgo)
#   ... XFLAGS=-D...                        more flags
#
# One program, 6000h up: the shared client (src/*.c) on src/zxspectrum (the
# card's mailbox, the keys, the picture, the words, the sound). The ROM is
# never called: the card's window covers it (card.asm). The memory:
#
#   4000h  the screen; 5B00h a row of cells being decoded (view.asm); 5D00h
#          the link's buffers (nsta.asm)
#   6000h  the program, then its variables, up to
#   E800h  the clean picture; F900h its colours (zxtab.h)
#   FB20h  the stack, down from FDFDh; FDFDh the interrupt's JP, FE00h its table
#
# What is timed (the decoder, the things, the words, the keys) is assembler,
# and linked last: over 8000h, where the ULA does not take turns with it.
# fujinet-lib is upstream's zxspectrum target built with zsdcc
# (tools/z80/fnlib_zx.sh), made by the top Makefile first.

ZCC := zcc
SFX := $(if $(filter 1,$(TEST)),-test)$(if $(filter 1,$(RIG)),-rig)
B := build/zxspectrum$(SFX)
R := r2r/zxspectrum$(SFX)
G := gen/zxspectrum
FNLIB := build/fnlib-zx
ORG := 0x6000
TOP := 0xE800
STACK := 0xFDFD
STACK_LOW := 0xFB20

TARGET := +zx
CFLAGS := $(TARGET) -compiler=sdcc -SO2 -DUSING_FUJINET_LIB=1 \
	-Isrc -Isrc/platform-specific -Isrc/zxspectrum/test -Igen -I$(G) -Isrc/zxspectrum \
	-I$(FNLIB)/include $(if $(filter 1,$(TEST)),-DTEST_SCENES -DNO_APPKEYS) \
	$(if $(filter 1,$(TEST) $(RIG)),-DZX_RIG -DZX_STACK_LOW=$(STACK_LOW)) $(XFLAGS)
LDFLAGS := $(TARGET) -compiler=sdcc -m \
	-pragma-define:CRT_ORG_CODE=$(ORG) -pragma-define:REGISTER_SP=$(STACK) \
	-pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_FOPEN_MAX=0 \
	-pragma-define:CLIB_OPEN_MAX=0 -pragma-define:CRT_ENABLE_EIDI=1 \
	-pragma-define:CRT_INITIALIZE_BSS=1 -pragma-redirect:fputc_cons=l_ret
.DEFAULT_GOAL := all
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/zxspectrum/*.h src/zxspectrum/test/*.h) \
	gen/config.h $(G)/zxtab.h
INCS := $(G)/zxtab.inc src/tms9918/proto.inc

# (a TEST=1 build's appkeys are ztest.c's stubs: with appkey.c it does not fit)
SRC := src/main.c src/menus.c $(if $(filter 1,$(TEST)),,src/appkey.c) src/net.c src/cat.c src/play.c src/room.c src/test.c \
	$(if $(filter 1,$(TEST)),src/zxspectrum/ztest.c) \
	src/zxspectrum/plat.c src/zxspectrum/input.c src/zxspectrum/nstrans.c src/zxspectrum/zxview.c \
	src/zxspectrum/card.asm src/zxspectrum/nsta.asm src/zxspectrum/isr.asm src/zxspectrum/keys.asm \
	src/zxspectrum/sound.asm src/zxspectrum/text.asm src/zxspectrum/view.asm src/zxspectrum/thing.asm \
	$(G)/zxtab.asm
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))

# the flags, kept: when they change (XFLAGS), everything builds again
$(B)/flags: FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS)' | cmp -s - $@ || echo '$(CFLAGS)' > $@

$(B)/%.o: %.c $(HDRS) $(B)/flags
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(INCS) $(B)/flags
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -Ca-I$(G) -Ca-Isrc/tms9918 -c -o $@ $<

$(B)/src/zxspectrum/sound.o: $(G)/snd.inc
$(G)/snd.inc: tools/zx/mksnd.py tools/intv/mus.py music/title.txt
	python3 tools/zx/mksnd.py $@

$(B)/golf.bin: $(OBJ) $(FNLIB)/fujinet-zxspectrum.lib tools/zx/build.mk
	$(ZCC) $(LDFLAGS) -o $@ $(OBJ) -L$(FNLIB) -lfujinet-zxspectrum

all: $(R)/golf.tap

$(R)/golf.tap: $(B)/golf.bin tools/zx/mktap.py
	@mkdir -p $(R)
	python3 tools/zx/mktap.py $(B)/golf.bin $(B)/golf.map $@ --start $(ORG) --top $(TOP)
	cp $(B)/golf.map $(R)/golf.map

.PHONY: all FORCE
FORCE:
