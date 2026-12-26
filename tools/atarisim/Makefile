# tools/atarisim: build asim against a cycle-exact libatari800. A800 is that
# tree: atari800 configured with --target=libatari800 and built with
# -DNEW_CYCLE_EXACT (the libatari800 target leaves it out, and without it
# ANTIC takes a line's stolen cycles in one block: a store's place on its line
# is not the machine's, and a late WSYNC never shows). `make lib` makes it in
# _cache from A800SRC, a plain libatari800 tree, which it leaves alone.
ROOT    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
A800    ?= $(ROOT)/_cache/atari800-ce
A800SRC ?= $(HOME)/Workspace/atari800-lib
CEFLAGS  = -O2 -g -DNEW_CYCLE_EXACT -DNETSIO -Wno-error
WRAP = -Wl,--wrap=POKEY_PutByte,--wrap=GTIA_PutByte,--wrap=ANTIC_PutByte

asim: asim.c $(A800)/src/libatari800.a
	gcc -O1 -DNEW_CYCLE_EXACT -I$(A800)/src -I$(A800)/src/libatari800 -o $@ $< $(WRAP) \
	  $(A800)/src/libatari800.a -lm -lpthread -lmp3lame -lz -lpng

lib $(A800)/src/libatari800.a:
	rm -rf $(A800) && mkdir -p $(dir $(A800)) && cp -a $(A800SRC) $(A800)
	cd $(A800) && autoreconf -fi && ./configure --target=libatari800 CFLAGS="$(CEFLAGS)"
	$(MAKE) -C $(A800) clean
	$(MAKE) -C $(A800) CFLAGS="$(CEFLAGS)"

.PHONY: lib

# Atari's own ROMs for the timing rigs (dlicheck.py), from MAME's sets: the
# 800's OS B as one 10K file, the 800XL's OS, the 5200's BIOS. Never committed.
MAMEROMS ?= $(HOME)/Workspace/mame/roms
ROMS     ?= $(ROOT)/_cache/roms
roms:
	mkdir -p $(ROMS)/x
	cd $(ROMS)/x && unzip -o -q $(MAMEROMS)/a800.zip co12399b.rom co12499b.rom co14599b.rom \
	  && unzip -o -q $(MAMEROMS)/a800xl.zip co61598b.rom && unzip -o -q $(MAMEROMS)/a5200.zip co19156.u8
	cd $(ROMS) && cat x/co12399b.rom x/co12499b.rom x/co14599b.rom > osb.rom \
	  && cp x/co61598b.rom xl.rom && cp x/co19156.u8 5200.rom && rm -rf x

# gorun, gorun52: a rig's script on FujiNet Go Atari 800's and Atari 5200's
# own cores (their desktops' trees, built: build/core/*.a). rig.sh GO=1.
GO800 ?= $(HOME)/Workspace/fujinet-go-atari800-desktop
GO52  ?= $(HOME)/Workspace/fujinet-go-atari5200-desktop
gorun: gorun.c
	gcc -O2 -g -std=gnu11 -I$(GO800)/core/include -c -o gorun.o $<
	c++ -O2 -o $@ gorun.o $(GO800)/build/core/liba800_session.a $(GO800)/build/core/liba800_host.a \
	  $(GO800)/build/core/libatari800_core.a -lz -lm -lSDL3 -ldl -lpthread
gorun52: gorun.c
	gcc -O2 -g -std=gnu11 -DGO52 -I$(GO52)/core/include -c -o gorun52.o $<
	c++ -O2 -o $@ gorun52.o $(GO52)/build/core/liba52_session.a $(GO52)/build/core/liba52_host.a \
	  $(GO52)/build/core/libatari800_core.a -lz $(GO52)/build/core/liba52_cart.a -lm -lSDL3 -ldl -lpthread

.PHONY: roms
