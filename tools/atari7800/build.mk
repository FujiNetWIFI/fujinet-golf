# build.mk -- FujiNet Golf for the Atari 7800 (cc65, in the defoogi container:
# the top-level Makefile's `make atari7800` runs it, after the host has built
# fujinet-lib for the 7800 and written the server's tables). The image is a
# 128K SuperGame with the cart's RAM (src/atari7800/golf-a78.cfg), checked
# and given its header by tools/atari7800/mkrom.py. The core is in the fixed
# bank and in REPL (the part of the window every bank has), the overlays in
# the rest of the window -- the hole (src/play.c), the waiting room and the
# card (src/room.c), the menus and the appkeys (src/menus.c, src/appkey.c),
# the test scenes (src/test.c) -- reached through the wrappers tools/
# atari7800/far.txt lists. The sound is the Atari's (src/atari/snd.s).
#
#   ... TEST=1    with the offline test scenes (tools/a78sim)

FNLIB  := build/fnlib-a78
FAR    := tools/atari7800/far.txt
CFG    := src/atari7800/golf-a78.cfg
ifeq ($(TEST),1)
  B := build/a78-test
  R := r2r/atari7800-test
else
  B := build/a78
  R := r2r/atari7800
endif

CFLAGS := -t atari7800 -g -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/atari7800 -I gen -I gen/atari7800 -I build/a78-fix -I $(FNLIB)/include
AFLAGS := -t atari7800 -g -I src/atari7800 -I src/atari -I gen/atari7800 $(XAFLAGS)
ifeq ($(TEST),1)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS
endif
CFLAGS += $(XFLAGS)

HDR := $(wildcard src/*.h src/platform-specific/*.h src/atari7800/*.h) gen/config.h
INC := $(wildcard gen/atari7800/*.inc src/atari7800/*.inc) src/atari/hw.inc

defs = $(shell python3 tools/nes/mkfar.py $(FAR) --defs $(1))

REPL_C := src/net.c src/main.c src/cat.c src/atari7800/scr.c src/atari7800/input.c
CORE_C := src/atari7800/view.c src/atari7800/nstrans.c src/atari7800/plat.c src/atari/sound.c
CORE_S := src/atari7800/crt0.s src/atari7800/bank.s src/atari7800/maria.s src/atari7800/view.s \
	src/atari7800/spr.s src/atari/snd.s gen/atari7800/far.s gen/atari7800/a78tab.s gen/atari7800/title.s
obj = $(patsubst %,$(B)/%.o,$(1))
CORE_O := $(call obj,$(REPL_C) $(CORE_C) $(CORE_S))
PLAY_O := $(call obj,src/play.c)
ROOM_O := $(call obj,src/room.c)
MENU_O := $(call obj,src/menus.c src/appkey.c)
BOOT_O := $(call obj,src/test.c $(if $(TEST),src/atari7800/a78test.c))
OBJ    := $(CORE_O) $(PLAY_O) $(ROOM_O) $(MENU_O) $(BOOT_O)
MAP    := $(B)/golf.map

all: $(R)/golf.a78

# (flags in a stamp, rewritten when they change, or this file does)
$(B)/flags.stamp: FORCE
	@mkdir -p $(B)
	@echo '$(CFLAGS) $(AFLAGS)' > $(B)/flags.new
	@md5sum tools/atari7800/build.mk >> $(B)/flags.new
	@cmp -s $(B)/flags.new $@ || cp $(B)/flags.new $@
FORCE:

DEPS = $(HDR) $(B)/flags.stamp $(FAR)
CC = @mkdir -p $(dir $@); cl65 $(CFLAGS)

$(B)/%.s.o: %.s $(INC) $(B)/flags.stamp
	@mkdir -p $(dir $@)
	ca65 $(AFLAGS) -o $@ $<
# (the cartridge's 4K beside the picture is not enough for the variables:
# some have the console's RAM, golf-a78.cfg)
$(call obj,src/atari7800/view.c src/cat.c src/atari7800/input.c): CFLAGS += --bss-name CONSBSS
$(call obj,src/menus.c): CFLAGS += --bss-name BSS2
$(BOOT_O): CFLAGS += --bss-name TESTBSS
$(call obj,$(CORE_C)): $(B)/%.c.o: %.c $(DEPS)
	$(CC) -c -o $@ $<
$(call obj,$(REPL_C)): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name REPLCODE --rodata-name REPLRO -c -o $@ $<
$(PLAY_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name PLAYCODE --rodata-name PLAYRO $(call defs,0) -c -o $@ $<
$(ROOM_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name ROOMCODE --rodata-name ROOMRO $(call defs,1) -c -o $@ $<
$(MENU_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name MENUCODE --rodata-name MENURO $(call defs,2) -c -o $@ $<
$(BOOT_O): $(B)/%.c.o: %.c $(DEPS)
	$(CC) --code-name BOOTCODE --rodata-name BOOTRO $(call defs,3) -c -o $@ $<

gen/atari7800/far.s: $(FAR) tools/nes/mkfar.py
	python3 tools/nes/mkfar.py $(FAR) $@

$(R)/golf.a78: $(OBJ) $(CFG) tools/atari7800/mkrom.py tools/nes/farcheck.py $(FNLIB)/fujinet-a78.lib
	python3 tools/nes/farcheck.py play $(PLAY_O) -- room $(ROOM_O) -- menu $(MENU_O) -- \
	  boot $(BOOT_O) -- core $(CORE_O)
	@mkdir -p $(R)
	cl65 -t atari7800 -C $(CFG) -vm -m $(MAP) -Wl --dbgfile,$(B)/golf.dbg -o $(B)/golf.bin $(OBJ) $(FNLIB)/fujinet-a78.lib atari7800.lib
	python3 tools/atari7800/mkrom.py $(MAP) $(B)/golf.bin $@

.PHONY: all FORCE
