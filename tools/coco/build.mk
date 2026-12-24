# tools/coco/build.mk -- FujiNet Golf for the CoCo 1/2 and the CoCo 3, both
# on one disk (CMOC, lwtools, toolshed's decb; on the host, not in defoogi).
# From the top: make coco.
#
#   make -f tools/coco/build.mk             r2r/coco/golf.dsk
#   ... TEST=1                              r2r/coco-test/golf.dsk: with the offline test scenes
#                                           (and no waiting room or scorecard: no room for both)
#   ... VIDEO_CARD=1                        a test card on the screen, and a halt
#
# Each machine's program is a low core (the CoCo 1/2's at $2800, the CoCo
# 3's at $1F00) and the files src/coco/bank.c loads after it: <name>H.BIN
# (the high core at $8000; on the CoCo 1/2 the tables at $E000 too) and on
# the CoCo 3 <name>A.BIN (its table block). CMOC has no section pragma: a
# module goes high (GF_SECT=hi) or beside the tables (GF_SECT=art) through
# tools/coco/lwasm-sect, and tools/coco/lwlink-co.py links with
# src/coco/golf{2,3}.link, checks the regions and splits the result.
# GOLF.BIN (src/coco/launch.asm) picks the program: GOLF3 on a CoCo 3, else
# GOLF2. The lobby types RUNM"GOLF" (the disk's name) and never runs
# AUTOEXEC.BAS; AUTOEXEC.BAS LOADMs it too.

DECB ?= $(firstword $(wildcard $(HOME)/Workspace/toolshed/build/unix/decb/decb) decb)
CMOC ?= cmoc
LIB := _cache/fujinet-lib/coco/fujinet-lib
LIBA := $(LIB)/r2r/coco/libfujinet.coco.a
SUF := $(if $(TEST),-test)
B := build/coco$(SUF)
R := r2r/coco$(SUF)
TOOLS := $(CURDIR)/tools/coco

CFLAGS := -O1 -funsigned-char -fomit-frame-pointer -Wno-const -Wgives-byte \
	--lwasm=$(TOOLS)/lwasm-sect -DUSING_FUJINET_LIB=1 \
	-Isrc/coco/include -Isrc -Isrc/platform-specific -Igen -Igen/coco -Isrc/coco -I$(LIB)/include
ifeq ($(TEST),1)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS $(TESTX)
endif
ifeq ($(VIDEO_CARD),1)
  CFLAGS += -DVIDEO_CARD
endif
LDFLAGS := --lwlink=$(TOOLS)/lwlink-co.py --initial-s=8000
.DEFAULT_GOAL := all
HDRS := $(wildcard src/*.h src/platform-specific/*.h src/coco/*.h src/coco2/*.h src/coco3/*.h \
	src/coco2/test/*.h src/coco3/test/*.h src/coco/include/*.h) gen/config.h gen/coco/cocotab.h

SHARED := src/main.c src/menus.c src/appkey.c src/net.c src/cat.c src/play.c src/room.c src/test.c
ifeq ($(TEST),1)
  # (the fixture's scenes take the waiting room's and the scorecard's place:
  # an offline scene shows neither)
  SHARED := $(subst src/room.c,src/coco/norooms.c,$(SHARED))
endif
COMMON := src/coco/bank.c src/coco/plat.c src/coco/input.c src/coco/nstrans.c src/coco/nsta.asm \
	src/coco/hibss.asm src/coco/fixed.asm src/coco/sound.c src/coco/scr.c src/coco/view.c

PROGS := golf2 golf3
golf2_SRC := $(SHARED) $(COMMON) src/coco2/video.c src/coco2/draw2.asm src/coco2/bufs2.asm src/coco2/snd2a.asm gen/coco/tab2.asm gen/coco/sfx2.asm
golf3_SRC := $(SHARED) $(COMMON) src/coco3/video.c src/coco3/draw3.asm src/coco3/bufs3.asm src/coco3/snd3a.asm gen/coco/tab3.asm gen/coco/sfx3.asm
golf2_FLAGS := -Isrc/coco2 -Isrc/coco2/test
golf3_FLAGS := -DCOCO3 -Isrc/coco3 -Isrc/coco3/test
golf2_LINK := coco2
golf3_LINK := coco3

# a program: its objects (build/coco/<prog>/<source>.o), its link; its
# flags in build/coco/<prog>.flags, rewritten when they change, so its
# objects build again
define PROG_template
$(1)_OBJ := $$(patsubst %,$(B)/$(1)/%.o,$$(basename $$($(1)_SRC)))
$(B)/$(1).flags: FORCE
	@mkdir -p $(B)
	@echo '$$(CFLAGS) $$($(1)_FLAGS)' | cmp -s - $$@ || echo '$$(CFLAGS) $$($(1)_FLAGS)' > $$@
$(B)/$(1)/%.o: %.c $(HDRS) $(B)/$(1).flags | $(LIBA)
	@mkdir -p $$(dir $$@)
	$(CMOC) -c $$(CFLAGS) $$($(1)_FLAGS) -o $$@ $$<
$(B)/$(1)/%.o: %.asm $(B)/$(1).flags
	@mkdir -p $$(dir $$@)
	$(CMOC) -c $$(CFLAGS) $$($(1)_FLAGS) -o $$@ $$<
$(R)/$(1).bin: $$($(1)_OBJ) $(LIBA) src/coco/golf2.link src/coco/golf3.link tools/coco/lwlink-co.py
	@mkdir -p $$(dir $$@)
	CO_LINK=$$($(1)_LINK) CO_MAP=$(B)/$(1).map $(CMOC) -o $$@ $$(LDFLAGS) $$($(1)_OBJ) -L$(LIB)/r2r/coco -lfujinet.coco
endef
$(foreach p,$(PROGS),$(eval $(call PROG_template,$(p))))

# where the modules go: the low core holds what bank_init needs (it loads
# the rest) and all the C's variables
$(foreach p,$(PROGS),$(B)/$(p)/src/play.o $(B)/$(p)/src/room.o $(B)/$(p)/src/menus.o): export GF_SECT = hi
$(foreach p,$(PROGS),$(B)/$(p)/src/coco/sound.o): export GF_SECT = hi
# (the picture: beside the tables it draws from. Nothing there calls the
# bus: FujiDOS on a 512K CoCo 3 leaves another block in that slot)
$(foreach p,$(PROGS),$(B)/$(p)/src/coco/view.o): export GF_SECT = art
# (the CoCo 1/2's low core is the tight one, with a TEST build's scenes in it)
$(B)/golf2/src/cat.o: export GF_SECT = art
$(B)/golf2/src/coco2/video.o: export GF_SECT = hi
# (...and the CoCo 3's, with its bigger scenes)
$(B)/golf3/src/coco/input.o: export GF_SECT = hi
ifeq ($(TEST),1)
# (a TEST build: the scenes are test.c's own data. The CoCo 1/2's go where
# the rooms were; the CoCo 3's are too big for that, and stay low with the
# words' code moved up instead)
$(B)/golf2/src/test.o: export GF_SECT = hi
$(B)/golf3/src/coco/scr.o: export GF_SECT = hi
endif

# the sounds: the Atari's, in each machine's measure
gen/coco/sfx2.asm: tools/coco/mksfx.py tools/apple2/mksfx.py src/atari/sound.c
	python3 tools/coco/mksfx.py src/atari/sound.c coco2 $@
gen/coco/sfx3.asm: tools/coco/mksfx.py tools/apple2/mksfx.py src/atari/sound.c
	python3 tools/coco/mksfx.py src/atari/sound.c coco3 $@
$(foreach p,$(PROGS),$(B)/$(p)/src/coco2/snd2a.o $(B)/$(p)/src/coco3/snd3a.o): src/coco/dp.inc

BINS := $(R)/golf2.bin $(R)/golf2h.bin $(R)/golf3.bin $(R)/golf3h.bin $(R)/golf3a.bin
$(R)/golf2h.bin: $(R)/golf2.bin
$(R)/golf3h.bin $(R)/golf3a.bin: $(R)/golf3.bin

# the launcher (no C: its own DECB binary at $1000)
$(B)/launch.bin: src/coco/launch.asm src/coco/chainld.asm
	@mkdir -p $(B)
	lwasm --decb -o $@ --list=$(B)/launch.lst $<

all: $(R)/golf.dsk

$(R)/golf.dsk: $(BINS) $(B)/launch.bin
	rm -f $@
	$(DECB) dskini $@
	printf '10 LOADM"GOLF":EXEC\n' > $(B)/autoexec.bas
	$(DECB) copy -0 -a -l -r $(B)/autoexec.bas $@,AUTOEXEC.BAS
	$(DECB) copy -b -2 -r $(B)/launch.bin $@,GOLF.BIN
	$(DECB) copy -b -2 -r $(R)/golf2.bin $@,GOLF2.BIN
	$(DECB) copy -b -2 -r $(R)/golf2h.bin $@,GOLF2H.BIN
	$(DECB) copy -b -2 -r $(R)/golf3.bin $@,GOLF3.BIN
	$(DECB) copy -b -2 -r $(R)/golf3h.bin $@,GOLF3H.BIN
	$(DECB) copy -b -2 -r $(R)/golf3a.bin $@,GOLF3A.BIN
	@echo "$@: $$(($$(stat -c %s $(BINS) | paste -sd+))) bytes of programs (a disk holds 156K)"

.PHONY: all

FORCE:
.PHONY: FORCE
