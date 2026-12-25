# tools/sms/build.mk -- FujiNet Golf for the Sega Master System's FujiNet
# cartridge (z88dk: zcc +sms with zsdcc, z80asm). From the top: make sms,
# which runs this in the defoogi container unless z88dk is installed
# (tools/z80/z88dk).
#
#   make -f tools/sms/build.mk              r2r/sms/golf.sms
#   ... TEST=1                              r2r/sms-test: with the offline test scenes
#   ... XFLAGS=-D...                        more flags
#
# One program, the shared client (src/*.c) on src/sms, in a Sega-mapper
# image (src/sms/map.asm has the memory, tools/sms/mkrom.py makes it).
# -SO2, not -SO3: z88dk's -SO3 peephole rules miscompile.

ZCC := zcc
SFX := $(if $(filter 1,$(TEST)),-test)
B := build/sms$(SFX)
R := r2r/sms$(SFX)
G := gen/sms
FNLIB := build/fnlib-sms

TARGET := +sms
CFLAGS := $(TARGET) -compiler=sdcc -SO2 -DUSING_FUJINET_LIB=1 -D__SMS__ \
	-Isrc -Isrc/platform-specific -Ibuild/sms-fix -Igen -I$(G) -Isrc/sms \
	-I$(FNLIB)/include $(if $(filter 1,$(TEST)),-DTEST_SCENES -DNO_APPKEYS) $(XFLAGS)
ASFLAGS := -Ca-I$(G) -Ca-Igen/tms -Ca-Isrc/tms9918 -Ca-DSN_SEGA
LDFLAGS := $(TARGET) -compiler=sdcc -m -create-app \
	-pragma-define:CRT_INITIALIZE_BSS=1 -pragma-define:CRT_ENABLE_STDIO=0 \
	-pragma-define:CLIB_FOPEN_MAX=0 -pragma-redirect:fputc_cons=l_ret
.DEFAULT_GOAL := all
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/sms/*.h) gen/config.h \
	$(if $(filter 1,$(TEST)),build/sms-fix/fixture.h)
INCS := $(G)/smstab.inc src/tms9918/proto.inc gen/tms/snd.inc

SRC := src/main.c src/menus.c src/appkey.c src/net.c src/cat.c src/play.c src/room.c src/test.c \
	$(if $(filter 1,$(TEST)),src/sms/smstest.c) \
	src/sms/plat.c src/sms/input.c src/sms/nstrans.c src/sms/scr.c src/sms/smsview.c \
	src/sms/map.asm src/sms/smsint.asm src/sms/vdp.asm src/sms/view.asm src/sms/spr.asm \
	src/sms/text.asm src/sms/mus.asm src/sn76489/snd.asm $(G)/smstab.asm
MUSIC := $(G)/tune.bin
OBJ := $(patsubst %,$(B)/%.o,$(basename $(SRC)))

# the flags, kept: when they change (XFLAGS), everything builds again
$(B)/flags: FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS) $(ASFLAGS)' | cmp -s - $@ || echo '$(CFLAGS) $(ASFLAGS)' > $@

$(B)/%.o: %.c $(HDRS) $(B)/flags
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: %.asm $(INCS) $(B)/flags
	@mkdir -p $(dir $@)
	$(ZCC) $(CFLAGS) $(ASFLAGS) -c -o $@ $<

$(MUSIC): tools/sms/mktune.py tools/intv/mus.py music/title.txt
	python3 tools/sms/mktune.py $@

$(B)/golf.sms: $(OBJ) $(FNLIB)/fujinet-sms.lib tools/sms/build.mk
	$(ZCC) $(LDFLAGS) -o $(B)/golf $(OBJ) -L$(FNLIB) -lfujinet-sms

all: $(R)/golf.sms

$(R)/golf.sms: $(B)/golf.sms tools/sms/mkrom.py $(MUSIC)
	@mkdir -p $(R)
	python3 tools/sms/mkrom.py $(B) $@ $(MUSIC)
	cp $(B)/golf.map $(R)/golf.map

.PHONY: all FORCE
FORCE:
