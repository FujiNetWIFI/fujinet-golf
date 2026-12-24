# tools/adam/build.mk -- FujiNet Golf for the Coleco Adam (z88dk: zcc with
# zsdcc, z80asm). From the top: make adam, which runs this in the defoogi
# container unless z88dk is installed (tools/z80/z88dk).
#
#   make -f tools/adam/build.mk             r2r/adam/golf.ddp and golf.dsk
#   ... TEST=1                              r2r/adam-test: with the offline test scenes
#   ... XFLAGS=-D...                        more flags
#
# One program: z88dk's bootstrap in block 0 loads it to 0000h. The shared
# client (src/*.c) on src/adam (EOS, AdamNet, the keyboard) and src/tms9918
# and src/sn76489 (the picture, the words, the sprites, the sound: Z80
# assembler the ColecoVision's client uses too).
#
# fujinet-lib (the appkeys, the socket's open and close) is
# fujinet-lib-experimental built with zsdcc (tools/z80/fnlib_adam.sh: the
# released Adam library is sccz80's, whose arguments come in the other
# order), made by the top Makefile first. -SO2: z88dk's -SO3 peephole
# rules miscompile (FujiBarrage, 2026-11-23).

ZCC := zcc
ifeq ($(TEST),1)
  B := build/adam-test
  R := r2r/adam-test
  TESTFLAGS := -DTEST_SCENES -DNO_APPKEYS
else
  B := build/adam
  R := r2r/adam
endif
FNLIB := build/fnlib-adam

TARGET := +coleco -subtype=adam
CFLAGS := $(TARGET) -compiler=sdcc -SO2 -DUSING_FUJINET_LIB=1 -DTMS9918 -DPLAT_IS_ADAM \
	-Isrc -Isrc/platform-specific -Isrc/test/tms -Igen -Isrc/adam -Isrc/tms9918 \
	-I$(FNLIB)/include $(TESTFLAGS) $(XFLAGS)
# the NMI is ours (src/tms9918/tms.asm); z88dk's screen set-up, console and stdio left out
LDFLAGS := $(TARGET) -compiler=sdcc -m -create-app \
	-pragma-define:CRT_ENABLE_NMI=2 -pragma-define:CRT_INITIALIZE_BSS=1 \
	-pragma-define:CRT_ENABLE_STDIO=0 -pragma-define:CLIB_DEFAULT_SCREEN_MODE=-1 \
	-pragma-define:CLIB_EXIT_SCREEN_MODE=-1 -pragma-redirect:fputc_cons=l_ret
.DEFAULT_GOAL := all
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/adam/*.h src/tms9918/*.h src/test/tms/*.h) gen/config.h
INCS := $(wildcard src/tms9918/*.inc)

SRC := src/main.c src/menus.c src/appkey.c src/net.c src/cat.c src/play.c src/room.c src/test.c \
	src/adam/plat.c src/adam/input.c src/adam/nstrans.c src/adam/eoscall.asm \
	src/tms9918/tmsc.c src/tms9918/cglue.asm src/tms9918/tms.asm src/tms9918/ttext.asm \
	src/tms9918/tview.asm src/tms9918/tspr.asm src/tms9918/tbar.asm gen/tms/art.asm \
	src/sn76489/snd.asm src/sn76489/sndc.c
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
	$(ZCC) $(CFLAGS) -Ca-Isrc/tms9918 -Ca-Igen/tms -c -o $@ $<

$(B)/golf.ddp: $(OBJ) $(FNLIB)/fujinet-adam.lib
	$(ZCC) $(LDFLAGS) -o $(B)/golf.bin $(OBJ) -L$(FNLIB) -lfujinet-adam
	rm -f $(B)/golf_BOOTSTRAP.bin
	@test -f $@ || { echo "build.mk: no $@ from appmake"; exit 1; }

all: $(R)/golf.ddp

$(R)/golf.ddp: $(B)/golf.ddp tools/adam/mkimage.py
	@mkdir -p $(R)
	python3 tools/adam/mkimage.py $(B) $(R)

.PHONY: all FORCE
FORCE:
