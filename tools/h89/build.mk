# tools/h89/build.mk -- FujiNet Golf for the Heathkit H89 (z88dk: zcc with
# zsdcc, z80asm). From the top: make h89-cpm, h89-hdos or h89-boot, which run
# this in the defoogi container unless z88dk is installed (tools/z80/z88dk).
#
#   make -f tools/h89/build.mk OS=cpm     r2r/h89-cpm/golf.h8d  (CP/M 2.2.04: GOLF.COM)
#   make -f tools/h89/build.mk OS=hdos    r2r/h89-hdos/golf.h8d (HDOS 2.0: GOLF.ABS)
#   ... TEST=1                            r2r/h89-OS-test: with the offline test scenes
#   ... XFLAGS=-D...                      more flags
#
# One program. The screen is the H19 terminal's own characters (src/h89/h19.c,
# scr.c, view.c); the link to the server is the H89-ESP32 card's 82C55,
# FujiBus by hand (fbport.c, nstrans.c, nsfast.asm); fujinet-lib
# (build/fnlib-h89, tools/z80/fnlib_h89.sh) opens, closes and reads the
# appkeys. The variables and a stack must end under D806H (CP/M, a 62K
# system) and D090H (HDOS with FN: loaded): tools/h89/h89check.py says how
# close.
#   HDOS: the program at H89_HDOS_ORG, its stack under it from 2280H, the
#   variables after the image, out of the file (src/h89/tpa.asm).
# H89_RIG_KEYS=1: ` is ESC (for the rig). H89_PROF=1: the clock interrupt
# keeps the PCs it interrupted (h89sim pcprof).
# -SO2: z88dk's -SO3 peephole rules miscompile (FujiBarrage, 2026-11-23).

OS ?= cpm
ZCC := zcc
ifeq ($(TEST),1)
  B := build/h89-$(OS)-test
  R := r2r/h89-$(OS)-test
  TESTFLAGS := -DTEST_SCENES -DNO_APPKEYS
else
  B := build/h89-$(OS)
  R := r2r/h89-$(OS)
endif
FNLIB := build/fnlib-h89
NAME := golf

ZOPT ?= -SO2
COMMON := -compiler=sdcc $(ZOPT) -DUSING_FUJINET_LIB=1 -D__H89__ $(TESTFLAGS)
INC := -Isrc -Isrc/platform-specific -Isrc/h89/test -Igen -Igen/h89 -Isrc/h89 -I$(FNLIB)/include
ifeq ($(H89_RIG_KEYS),1)
  COMMON += -DH89_RIG_KEYS
endif
COMMON += $(XFLAGS)
ASX := $(if $(filter 1,$(H89_PROF)),-Ca-DH89_PROF=1)
LDCOMMON := -compiler=sdcc -m -create-app -pragma-define:CRT_ENABLE_STDIO=0 \
	-pragma-define:CLIB_FOPEN_MAX=0 -pragma-define:CLIB_OPEN_MAX=0 -pragma-define:CRT_ENABLE_COMMANDLINE=0
ifeq ($(OS),cpm)
  TARGET := +cpm
  LDFLAGS := $(TARGET) $(LDCOMMON) -pragma-define:CRT_INITIALIZE_BSS=1 -pragma-define:noprotectmsdos=1
  EXT := com
  TOP := 0xD806
else
  TARGET := +hdos -startup=3 -Cz--abs -pragma-define:CLIB_DISABLE_FGETS_CURSOR=1
  H89_HDOS_ORG := 0x2480
  LDFLAGS := $(TARGET) $(LDCOMMON) -pragma-define:CRT_ORG_CODE=$(H89_HDOS_ORG) \
	-pragma-define:REGISTER_SP=$(shell printf '0x%X' $$(($(H89_HDOS_ORG) - 2))) \
	-pragma-define:CLIB_EXIT_STACK_SIZE=0 -pragma-define:CRT_INITIALIZE_BSS=0 -pragma-define:CRT_TRIM_BSS=1
  ASX += -Ca-DH89_HDOS
  EXT := abs
  TOP := 0xD090
endif
CFLAGS := $(TARGET) $(COMMON) $(INC)

SRC := src/main.c src/menus.c src/appkey.c src/net.c src/cat.c src/play.c src/room.c src/test.c \
	src/h89/plat.c src/h89/input.c src/h89/nstrans.c src/h89/fbport.c src/h89/scr.c \
	src/h89/sound.c src/h89/h19.c src/h89/view.c src/h89/tour.c \
	src/h89/h89io.asm src/h89/nsfast.asm src/h89/tpa.asm src/h89/h19row.asm src/h89/h19feed.asm
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/h89/*.h src/h89/test/*.h) gen/config.h gen/h89/h19tab.h
FLAGS := $(B)/flags
.DEFAULT_GOAL := all

all: $(R)/$(NAME).h8d

# the flags, kept: when they change (XFLAGS), everything builds again
$(FLAGS): FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS) $(ASX)' | cmp -s - $@ || echo '$(CFLAGS) $(ASX)' > $@

$(B)/%.o: %.c $(HDRS) $(FLAGS)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(FLAGS) $(wildcard src/h89/*.inc)
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) $(ASX) -Ca-Isrc/h89 -Ca-Isrc -c -o $@ $<

# the link: the image (and its map) come out at $(R)/$(NAME).$(EXT)
$(R)/$(NAME).$(EXT): $(OBJ) $(FNLIB)/fujinet-h89.lib tools/h89/h89check.py
	@mkdir -p $(R)
	$(ZCC) $(LDFLAGS) -o $(R)/$(NAME).bin $(OBJ) -L$(FNLIB) -lfujinet-h89
	@for e in COM ABS; do test -f $(R)/GOLF.$$e && mv -f $(R)/GOLF.$$e $(R)/$(NAME).`echo $$e | tr A-Z a-z`; done; true
	@test -f $@ || { echo "build.mk: no $@ from appmake"; exit 1; }
	python3 tools/h89/h89check.py $(R)/$(NAME) --os $(OS) --top $(TOP)

# the disk: a 100K H17 image with the program on it (appmake's directory
# entries put right: tools/h89/cpm-dir-fixup.py, hdos-dir-fixup.py)
ifeq ($(OS),cpm)
$(R)/$(NAME).h8d: $(R)/$(NAME).com tools/h89/cpm-dir-fixup.py
	@mkdir -p $(B)/disk
	cp $(R)/$(NAME).com $(B)/disk/GOLF.COM
	cd $(B)/disk && rm -f disk && z88dk-appmake +cpmdisk -f hz89 --container raw --no-com-file -b GOLF.COM -o disk
	python3 -I tools/h89/cpm-dir-fixup.py $(B)/disk/disk
	mv $(B)/disk/disk $@
else
$(R)/$(NAME).h8d: $(R)/$(NAME).abs tools/h89/hdos-dir-fixup.py
	@mkdir -p $(B)/disk
	cp $(R)/$(NAME).abs $(B)/disk/disk.bin
	cd $(B)/disk && rm -f disk.h8d && z88dk-appmake +hdos --dumb -b disk.bin -o GOLF.ABS
	python3 -I tools/h89/hdos-dir-fixup.py $(B)/disk/disk.h8d GOLF.ABS $(B)/disk/disk.bin
	mv $(B)/disk/disk.h8d $@
endif

.PHONY: all FORCE
FORCE:
