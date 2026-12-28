# build.mk -- FujiNet Golf for the Apple II (cc65, in the defoogi container:
# the top-level Makefile's `make apple2` runs it). One ProDOS disk, three
# programs: from one source GOLFH draws in hi-res (any Apple II with 64K)
# and GOLFD (-DDHGR) in double hi-res (a 128K //e, a //c, a IIgs); GOLFG
# (src/apple2gs, -DAPPLE2GS) in the IIgs's Super Hi-Res. GOLF.SYSTEM
# (tools/a2loader) picks one. Memory: src/apple2/golf.cfg, src/apple2gs/
# golf.cfg.
#
#   ... TEST=1    with the offline test scenes (src/test.c, tools/a2sim)

T      := $(if $(filter 1,$(TEST)),-test,)
B      := build/apple2$(T)
R      := r2r/apple2$(T)
FNLIB  := _cache/fujinet-lib/$(FUJINET_LIB)-apple2
PRODOS := _cache/apple2/PRODOS8-2.4.3.po

CFLAGS := -t apple2 -Os -Cl -O --cpu 6502 -DUSING_FUJINET_LIB=1 \
	-I src -I src/platform-specific -I src/apple2 -I gen -I gen/apple2 -I $(FNLIB)
AFLAGS := -t apple2 --cpu 6502 -I src/apple2
# (a test build has no room for the link beside its scenes: net.c's stand-in)
ifeq ($(TEST),1)
  CFLAGS += -DTEST_SCENES -DNO_APPKEYS -DTEST_NO_NET
endif
CFLAGS += $(XFLAGS)

HDR := $(wildcard src/*.h src/platform-specific/*.h src/apple2/*.h gen/apple2/*.h) gen/config.h

SRC_C := src/main.c src/menus.c src/net.c src/cat.c src/appkey.c src/room.c src/play.c src/test.c \
	src/apple2/scr.c src/apple2/plat.c src/apple2/input.c src/apple2/sound.c src/apple2/view.c \
	$(if $(filter 1,$(TEST)),,src/apple2/nstrans.c)
SRC_S := src/apple2/lowlevel.s src/apple2/vw.s src/apple2/txt.s src/apple2/snd.s src/apple2/chain.s \
	gen/atari/golfer.s gen/apple2/sfx.s

# MAIN ($4000-$BDFF) can't hold it all: these go below the picture's page,
# and these (with vw.s) in the language card
LOW_C := src/main.c src/apple2/nstrans.c src/apple2/plat.c src/appkey.c
LC_C  := src/apple2/input.c src/apple2/scr.c

all: $(R)/golf.po

# ---- a program: MODE is hgr or dhgr ----
define program
OBJ_$(1) := $$(patsubst %,$(B)/$(1)/%.o,$(SRC_C) $(SRC_S) gen/apple2/$(1)-tab.s)

$(B)/$(1)/%.c.o: %.c $(HDR) tools/apple2/build.mk $$(wildcard src/apple2/test/$(1)/fixture.h)
	@mkdir -p $$(dir $$@)
	cl65 $(CFLAGS) $(2) -I src/apple2/test/$(1) $$(if $$(filter $$<,$(LOW_C)),--code-name LOWCODE --rodata-name LOWDATA) $$(if $$(filter $$<,$(LC_C)),--code-name LC) -c -o $$@ $$<

$(B)/$(1)/%.s.o: %.s
	@mkdir -p $$(dir $$@)
	cl65 $(AFLAGS) $(3) -c -o $$@ $$<

$(B)/$(1)/golf.bin: $$(OBJ_$(1)) src/apple2/golf.cfg
	cl65 -t apple2 -C src/apple2/golf.cfg -vm -m $(B)/golf-$(1).map -o $$@ $$(OBJ_$(1)) \
	  --lib-path $(FNLIB) fujinet-apple2-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/golf-$(1).map | grep -E '^(LOWCODE|LOWDATA|DATA|HIGH|BSS2|MIDBSS|FIXTURE|CODE|RODATA|ONCE|LC|BSS) ' | awk '{printf "  %-5s %-8s %s-%s %s\n", "$(1)", $$$$1, $$$$2, $$$$3, $$$$4}'
endef
$(eval $(call program,hgr,,))
$(eval $(call program,dhgr,-DDHGR,--asm-define DHGR=1))

# ---- the IIgs's: its own picture, screens, clock and sound ----
GS_C := src/main.c src/menus.c src/net.c src/cat.c src/appkey.c src/room.c src/play.c src/test.c \
	src/apple2/input.c src/apple2gs/view.c src/apple2gs/scr.c src/apple2gs/plat.c src/apple2gs/title.c \
	$(if $(filter 1,$(TEST)),src/apple2gs/gstest.c,src/apple2/nstrans.c)
GS_S := src/apple2gs/engine.s src/apple2gs/gslow.s src/apple2gs/snd.s src/apple2/chain.s \
	gen/apple2gs/gs1.s gen/apple2gs/gs0.s gen/apple2gs/gssnd.s
GS_LOW := src/main.c src/apple2/nstrans.c src/apple2gs/plat.c src/appkey.c
ifeq ($(TEST),1)                        # (its fixture needs the room)
GS_LOW += src/cat.c src/apple2gs/gstest.c
endif
GS_LC  := src/apple2/input.c src/apple2gs/scr.c src/apple2gs/title.c
# (what these keep: in the old hi-res page, BSSG)
GS_PAGE := src/net.c
OBJ_GS := $(patsubst %,$(B)/gs/%.o,$(GS_C) $(GS_S))
GS_INC := -I src/apple2gs -I gen/apple2gs

$(B)/gs/%.c.o: %.c $(HDR) $(wildcard src/apple2gs/*.h gen/apple2gs/*.h src/apple2gs/test/fixture.h)
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) -DAPPLE2GS $(GS_INC) -I src/apple2gs/test $(if $(filter $<,$(GS_LOW)),--code-name LOWCODE --rodata-name LOWDATA) $(if $(filter $<,$(GS_LC)),--code-name LC) $(if $(filter $<,$(GS_PAGE)),--bss-name BSSG) -c -o $@ $<

$(B)/gs/%.s.o: %.s src/apple2gs/gs.inc gen/apple2gs/gstab.inc
	@mkdir -p $(dir $@)
	ca65 -t apple2 $(GS_INC) -I src/atari -o $@ $<

$(B)/gs/golf.bin: $(OBJ_GS) src/apple2gs/golf.cfg
	cl65 -t apple2 -C src/apple2gs/golf.cfg -vm -m $(B)/golf-gs.map -o $@ $(OBJ_GS) \
	  --lib-path $(FNLIB) fujinet-apple2-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/golf-gs.map | grep -E '^(B1CODE|B1DATA|BSSG|LOWCODE|LOWDATA|DATA|BSS2|FIXTURE|CODE|RODATA|ONCE|LC|BSS) ' | awk '{printf "  %-5s %-8s %s-%s %s\n", "gs", $$1, $$2, $$3, $$4}'

# ---- the loader and the disk ----
$(B)/loader.bin: tools/a2loader/loader.s tools/a2loader/loader.cfg
	@mkdir -p $(B)
	ca65 -o $(B)/loader.o tools/a2loader/loader.s
	ld65 -C tools/a2loader/loader.cfg -o $@ $(B)/loader.o

# the picture the IIgs's Finder shows for GOLF.SYSTEM
$(B)/golf.icn: gfx/finder-icon.txt tools/apple2gs/mkicon.py
	@mkdir -p $(B)
	python3 tools/apple2gs/mkicon.py gfx/finder-icon.txt $@

# ProDOS boots the first .SYSTEM file on the disk. (A program's address is
# only told: the loader knows it.)
$(R)/golf.po: $(B)/hgr/golf.bin $(B)/dhgr/golf.bin $(B)/gs/golf.bin $(B)/loader.bin $(B)/golf.icn $(PRODOS)
	@mkdir -p $(R)
	@rm -f $@
	acx create -d $@ --format $(PRODOS) --prodos --size=140kb --name=GOLF
	ac -d $@ BASIC.SYSTEM
	ac -p $@ GOLF.SYSTEM SYS 0x2000 < $(B)/loader.bin
	ac -p $@ GOLFH BIN 0x0803 < $(B)/hgr/golf.bin
	ac -p $@ GOLFD BIN 0x0803 < $(B)/dhgr/golf.bin
	ac -p $@ GOLFG BIN 0x0803 < $(B)/gs/golf.bin
	ac -p $@ ICONS/GOLF.ICONS ICN 0x0000 < $(B)/golf.icn
	@ac -l $@ | tail -10
	@for f in $(B)/loader.bin:GOLF.SYSTEM $(B)/hgr/golf.bin:GOLFH $(B)/dhgr/golf.bin:GOLFD \
	  $(B)/gs/golf.bin:GOLFG $(B)/golf.icn:ICONS/GOLF.ICONS; do \
	  ac -g $@ $${f#*:} | cmp - $${f%%:*} || { echo "$@: $${f#*:} is not whole (the disk is full?)"; rm -f $@; exit 1; }; done

.PHONY: all
