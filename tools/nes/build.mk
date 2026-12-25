# build.mk -- FujiNet Golf for the NES (cc65, in the defoogi container: the
# top-level Makefile's `make nes` runs it, after the host has built
# fujinet-lib for the NES and written the server's tables). The image is
# MMC3 (mapper 4), 256K PRG, 32K CHR-RAM, 8K WRAM (src/nes/golf-nes.cfg;
# the header is src/nes/crt0.s's), checked by tools/nes/checkrom.py. The
# core is in the fixed banks and R7's, the overlays in R6 -- the hole
# (src/play.c), the waiting room and the card (src/room.c), the menus and
# the appkeys (src/menus.c, src/appkey.c), the test scenes (src/test.c) --
# reached through the wrappers tools/nes/far.txt lists.
#
#   ... TEST=1    with the offline test scenes (tools/nessim)

FNLIB  := build/fnlib-nes
FAR    := tools/nes/far.txt
CFG    := src/nes/golf-nes.cfg
ifeq ($(TEST),1)
  B := build/nes-test
  R := r2r/nes-test
else
  B := build/nes
  R := r2r/nes
endif

CFLAGS := -t nes -g -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/nes -I gen -I gen/nes -I build/nes-fix -I $(FNLIB)/include
AFLAGS := -t nes -g -I src/nes -I gen/nes $(XAFLAGS)
ifeq ($(TEST),1)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS
endif
CFLAGS += $(XFLAGS)

HDR := $(wildcard src/*.h src/platform-specific/*.h src/nes/*.h) gen/config.h
INC := $(wildcard gen/nes/*.inc)

defs = $(shell python3 tools/nes/mkfar.py $(FAR) --defs $(1))

R7_C   := src/net.c src/main.c src/cat.c src/nes/scr.c
CORE_C := src/nes/view.c src/nes/nstrans.c src/nes/plat.c src/nes/input.c
CORE_S := src/nes/crt0.s src/nes/bank.s src/nes/view.s src/nes/spr.s src/nes/snd.s \
	gen/nes/far.s gen/nes/nestab.s
SND_S  := gen/nes/snddata.s
obj = $(patsubst %,$(B)/%.o,$(1))
CORE_O := $(call obj,$(R7_C) $(CORE_C) $(CORE_S))
PLAY_O := $(call obj,src/play.c)
ROOM_O := $(call obj,src/room.c)
MENU_O := $(call obj,src/menus.c src/appkey.c)
BOOT_O := $(call obj,src/test.c $(if $(TEST),src/nes/nestest.c))
SND_O  := $(call obj,$(SND_S))
OBJ    := $(CORE_O) $(PLAY_O) $(ROOM_O) $(MENU_O) $(BOOT_O) $(SND_O)
MAP    := $(B)/golf.map

all: $(R)/golf.nes

# (flags in a stamp, rewritten when they change, or this file does)
$(B)/flags.stamp: FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS) $(AFLAGS)' > $(B)/flags.new
	@md5sum tools/nes/build.mk >> $(B)/flags.new
	@cmp -s $(B)/flags.new $@ || cp $(B)/flags.new $@
FORCE:

DEPS = $(HDR) $(B)/flags.stamp $(FAR)
CC = @mkdir -p $(dir $@); cl65 $(CFLAGS)

$(B)/%.s.o: %.s $(INC) $(B)/flags.stamp
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS) -o $@ $<
$(call obj,$(CORE_C)): $(B)/%.c.o: %.c $(DEPS)
	$(CC) -c -o $@ $<
$(call obj,$(R7_C)): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name CODE2 --rodata-name CODE2 -c -o $@ $<
$(PLAY_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name PLAYCODE --rodata-name PLAYRO $(call defs,2) -c -o $@ $<
$(ROOM_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name ROOMCODE --rodata-name ROOMRO $(call defs,3) -c -o $@ $<
$(MENU_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name MENUCODE --rodata-name MENURO $(call defs,4) -c -o $@ $<
$(BOOT_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name BOOTCODE --rodata-name BOOTRO $(call defs,5) -c -o $@ $<

gen/nes/far.s: $(FAR) tools/nes/mkfar.py
	python3 tools/nes/mkfar.py $(FAR) $@

$(R)/golf.nes: $(OBJ) $(CFG) tools/nes/checkrom.py tools/nes/farcheck.py $(FNLIB)/fujinet-nes.lib
	python3 tools/nes/farcheck.py play $(PLAY_O) -- room $(ROOM_O) -- menu $(MENU_O) -- \
	  boot $(BOOT_O) -- sound $(SND_O) -- core $(CORE_O)
	@mkdir -p $(R)
	cl65 -t nes -C $(CFG) -vm -m $(MAP) -Wl --dbgfile,$(B)/golf.dbg -o $@ $(OBJ) $(FNLIB)/fujinet-nes.lib nes.lib
	python3 tools/nes/checkrom.py $(CFG) $(MAP) $@

.PHONY: all FORCE
