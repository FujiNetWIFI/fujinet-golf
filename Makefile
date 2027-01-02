# FujiNet Golf.
#
#   make server                    server/golfd and server/refview (Go)
#   make test                      the server's tests
#   make proto                     src/proto.h (and the assembly's copy) from the server's constants
#   make atari                     r2r/atari/golf.atr (48K Atari 400/800, XL/XE; cc65 in defoogi)
#   make atari TEST=1              r2r/atari-test/golf.atr: with the offline test scenes (tools/atarisim)
#   make atari LINK_STATS=1        r2r/atari-stats/golf.atr: the link's errors on the scorecard, and
#                                  whether the program runs at the screen's edge
#   make atari5200                 r2r/atari5200/golf.a52 (the FujiNet 5200 cartridge; flat 32K)
#   make apple2                    r2r/apple2/golf.po (Apple II: hi-res on any with 64K, double
#                                  hi-res on a 128K //e, //c or IIgs; cc65 in defoogi)
#   make apple2 TEST=1             r2r/apple2-test/golf.po: with the offline test scenes (tools/a2sim)
#   make fixture-apple2            src/apple2/test/*/fixture.h: its test scenes
#   make coco                      r2r/coco/golf.dsk (CoCo 1/2 with 64K and CoCo 3, one disk: the
#                                  launcher picks; CMOC and lwtools on the host)
#   make coco TEST=1               r2r/coco-test/golf.dsk: with the offline test scenes (tools/cocosim)
#   make fixture-coco              src/coco2/test and src/coco3/test: its test scenes
#   make msdos                     r2r/msdos/golf.img (an IBM PC: GOLF.EXE for CGA and any
#                                  PC with 128K, GOLFJR.EXE for the PCjr's and the Tandy
#                                  1000's 16 colours, GOLFVGA.EXE for VGA and MCGA; GSEL.COM
#                                  picks; Open Watcom in defoogi: tools/msdos/build.mk)
#   make msdos TEST=1              r2r/msdos-test/golf.img: with the offline test scenes
#                                  (tools/dossim)
#   make fixture-msdos             src/msdos/test/fixture.h: its test scenes
#   make intv                      r2r/intv/golf.rom (Intellivision, the FujiNet cartridge;
#                                  src/intv/Makefile: IntyBASIC and as1600, on this machine)
#   make intv TEST=1               r2r/intv-test/golf.rom: with the offline test scenes (tools/intvsim)
#   make fixture-intv              src/intv/test/fixture.bas: its test scenes, and what its screen
#                                  should hold of each
#   make atari2600                 r2r/atari2600/golf.bin and golf-pal.bin (the FujiNet 2600
#                                  cartridge, 32K: NTSC and PAL; tools/a26/build.sh:
#                                  Macroassembler AS in ~/asl, on this machine)
#   make atari2600-rig             build/a26-rig and build/a26-rig-pal: for the live rig
#                                  (tools/a26rig: its tap's address, the dev rooms listed)
#   make astrocade                 r2r/astrocade/golf.bin (Bally Astrocade, the FujiNet cartridge:
#                                  a banked image; src/astrocade/build.sh: zmac 1.3, on this machine)
#   make astrocade TEST=1          r2r/astrocade-test/golf.bin: with the offline test scenes
#                                  (tools/astrosim/refcheck.py holds them to the server's picture;
#                                  tools/astro/timing.sh: with every interrupt early and late)
#   make channelf                  r2r/channelf/golf.bin (Fairchild Channel F, the FujiNet cartridge:
#                                  a banked image; src/channelf/build.sh: Macroassembler AS in ~/asl,
#                                  on this machine)
#   make channelf-rig              build/channelf-rig: for the live rig (tools/chfrig: its server's
#                                  address, the rigs' hook)
#   make channelf TEST=1           r2r/channelf-test/golf.bin: with the rigs' hook (tools/chf/gates.sh
#                                  builds its own, and holds them to the server's picture)
#   make zxspectrum                r2r/zxspectrum/golf.tap (ZX Spectrum 48K, 128K, +2, +2A, +3, the
#                                  FujiNet card; z88dk in defoogi: tools/zx/build.mk)
#   make zxspectrum TEST=1         r2r/zxspectrum-test/golf.tap: with the offline test scenes
#                                  (tools/zxgo/refcheck.sh holds them to the server's screen)
#   make fixture-zx                src/zxspectrum/test/fixture.h: its test scene and drive; build/zx-scenes:
#                                  the scenes its rig feeds it, and what each should become
#   make sms                       r2r/sms/golf.sms (Sega Master System, the FujiNet cartridge)
#   make sms TEST=1                r2r/sms-test/golf.sms: with the offline test scenes (tools/smssim)
#   make osic1p                    r2r/osic1p/golf.65d (Ohio Scientific Challenger 1P with the
#                                  FujiNet card, 24x24 and 48x12: tools/osi/build.sh, cl65)
#   make osic1p TEST=1             r2r/osic1p-test/golf.65d: with the offline test scenes
#                                  (tools/osirig/refcheck.py)
#   make arcadia                   r2r/arcadia/golf.bin (Emerson Arcadia 2001, the FujiNet cartridge:
#                                  a banked image; src/arcadia/build.sh: Macroassembler AS in ~/asl,
#                                  on this machine)
#   make arcadia-rig               build/arcadia-rig: for the live rig (tools/arcrig: its tap's
#                                  address, the rigs' hook)
#   make o2                        r2r/o2/golf.bin (Magnavox Odyssey 2, Philips Videopac, the FujiNet
#                                  cartridge: a banked image; src/o2/build.sh: Macroassembler AS in
#                                  ~/asl, on this machine)
#   make o2-rig                    build/o2-rig: for the live rig (tools/o2rig: its server's address,
#                                  the dev rooms listed)
#   make pmd85                     r2r/pmd85/golf.rmm (Tesla PMD 85, a ROM module for FujiNet), .ptp and .bin
#                                  (src/pmd85/build.sh: 8080 assembly, z88dk on the PATH)
#   make pmd85 TEST=1              r2r/pmd85-test/golf.bin: the decoder with its rig's hook
#                                  (tools/pmd85/refcheck.py holds its screen to the server's)
#   make SERVER=host:9914 atari    the server used when the lobby gave none (remembered)
#   make fixture                   src/test/fixture.h: the test scenes' picture and shot
#   make editor-icons              the course editor's PNG icons from its icon.svg (rsvg-convert)
#   make editor-test               the course editor and viewer in a headless Firefox (tools/webrig.py)
#   make touch-test                the same by finger in a headless Brave, on five sizes of screen
#
# src/ is platform neutral; src/platform-specific/*.h is what each platform
# implements in src/<platform>/. The server draws every picture and every
# shot for each client's own screen (docs/PROTOCOL.md).

FUJINET_LIB = 5.1.0
SERVER ?=
PYTHON ?= python3
WEBSTATIC = server/internal/web/static
export FUJINET_LIB

.PHONY: h89-cpm h89-hdos h89-boot gen-h89 fixture-h89
.PHONY: astrocade studio2
.PHONY: channelf channelf-rig osic1p arcadia arcadia-rig o2 o2-rig
.PHONY: zxspectrum gen-zx fixture-zx
.PHONY: nes gen-nes scenes-nes
.PHONY: sms gen-sms scenes-sms
.PHONY: pmd85 gen-pmd85 scenes-pmd85
.PHONY: server test proto atari atari5200 apple2 adam coleco coco msdos intv atari2600 atari2600-rig gen gen-apple2 gen-coco gen-msdos fixture \
	fixture-apple2 fixture-coco fixture-msdos fixture-intv editor-test touch-test editor-icons FORCE

server:
	cd server && go build -o golfd ./cmd/golfd && go build -o refview ./cmd/refview

test:
	cd server && go vet ./... && go test ./...

proto:
	cd server && go run ./cmd/golfd -cheader > ../src/proto.h
	sed -n 's/^#define \([A-Z_0-9]*\) *\([0-9][0-9]*\)$$/\1 = \2/p' src/proto.h > src/atari/proto.inc
	sed -n 's/^#define \([A-Z_0-9]*\) *\([0-9][0-9]*\)$$/        defc    \1 = \2/p' src/proto.h > src/tms9918/proto.inc
	sed -n 's/^#define \([A-Z_0-9]*\) *\([0-9][0-9]*\)$$/\1 EQU \2/p' src/proto.h > src/msdos/proto.inc

gen: gen/config.h gen/atari/golfer.s

gen/config.h: FORCE
	@mkdir -p gen
	@[ -z "$(SERVER)" ] || echo "$(SERVER)" > gen/server
	@[ -f gen/server ] || echo "localhost:9914" > gen/server
	@printf '/* GENERATED by the Makefile. */\n#define DEFAULT_SERVER "%s"\n' "$$(cat gen/server)" > gen/config.h.new
	@cmp -s gen/config.h.new gen/config.h || cp gen/config.h.new gen/config.h

gen/atari/golfer.s: tools/atari/mkgolfer.py gfx/golfer.txt
	@mkdir -p gen/atari
	$(PYTHON) tools/atari/mkgolfer.py gfx/golfer.txt $@

# fujinet-lib (the appkeys) and picoboot: fetched once into _cache
_cache/fujinet-lib/$(FUJINET_LIB)-atari/fujinet-atari-$(FUJINET_LIB).lib:
	@mkdir -p _cache/fujinet-lib/$(FUJINET_LIB)-atari
	curl -L -o _cache/fujinet-lib/atari.zip https://github.com/FujiNetWIFI/fujinet-lib/releases/download/v$(FUJINET_LIB)/fujinet-lib-atari-$(FUJINET_LIB).zip
	cd _cache/fujinet-lib/$(FUJINET_LIB)-atari && unzip -o ../atari.zip

_cache/atari/picoboot.bin:
	@mkdir -p _cache/atari
	curl -L -o $@ https://github.com/FujiNetWIFI/assets/releases/download/picobin/picoboot.bin

# The Atari builds in the defoogi container (its cc65); the gen files are
# made here first.
atari: gen _cache/fujinet-lib/$(FUJINET_LIB)-atari/fujinet-atari-$(FUJINET_LIB).lib _cache/atari/picoboot.bin
	defoogi make -f tools/atari/build.mk FUJINET_LIB=$(FUJINET_LIB) $(if $(TEST),TEST=$(TEST)) $(if $(LINK_STATS),LINK_STATS=$(LINK_STATS)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")

# The Atari 5200: the Atari's client on the FujiNet 5200 cartridge. fujinet-lib
# is fujinet-lib-experimental's add-atari5200 branch (FNLIB_5200), built on
# the host (tools/atari5200/mkfnlib.sh: in defoogi $HOME is another).
FNLIB_5200 ?= $(HOME)/Workspace/fnlib-5200

_cache/fnlib-a52/fujinet-a52.lib: tools/atari5200/mkfnlib.sh
	tools/atari5200/mkfnlib.sh $(FNLIB_5200) _cache/fnlib-a52

atari5200: gen _cache/fnlib-a52/fujinet-a52.lib
	defoogi make -f tools/atari5200/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")

# The Apple II: three programs on one ProDOS disk (tools/apple2/build.mk),
# the third the IIgs's. Their tables are written from the server's own
# (server/internal/apple2, apple2gs), which the reference pictures are drawn
# with.
gen-apple2: gen/config.h gen/atari/golfer.s FORCE
	cd server && go run ./cmd/a2gen -o ../gen/apple2
	$(PYTHON) tools/apple2/mksfx.py src/atari/sound.c gen/apple2/sfx.s
	cd server && go run ./cmd/gsgen -o ../gen/apple2gs -course courses/sio-springs.json
	$(PYTHON) tools/apple2gs/mksnd.py music/title.txt gen/apple2gs/gssnd.s

_cache/fujinet-lib/$(FUJINET_LIB)-apple2/fujinet-apple2-$(FUJINET_LIB).lib:
	@mkdir -p _cache/fujinet-lib/$(FUJINET_LIB)-apple2
	curl -L -o _cache/fujinet-lib/apple2.zip https://github.com/FujiNetWIFI/fujinet-lib/releases/download/v$(FUJINET_LIB)/fujinet-lib-apple2-$(FUJINET_LIB).zip
	cd _cache/fujinet-lib/$(FUJINET_LIB)-apple2 && unzip -o ../apple2.zip

_cache/apple2/PRODOS8-2.4.3.po:
	@mkdir -p _cache/apple2
	curl -L -o $@ https://releases.prodos8.com/ProDOS_2_4_3.po

apple2: gen-apple2 _cache/fujinet-lib/$(FUJINET_LIB)-apple2/fujinet-apple2-$(FUJINET_LIB).lib _cache/apple2/PRODOS8-2.4.3.po
	defoogi make -f tools/apple2/build.mk FUJINET_LIB=$(FUJINET_LIB) $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")

# The Color Computer: two programs and a launcher on one disk
# (tools/coco/build.mk), built on the host with CMOC and lwtools. Its tables
# are written from the server's own (server/internal/coco), which the
# reference pictures are drawn with. fujinet-lib is its main branch at
# FNLIB_COCO (the appkeys, and DriveWire's calls for the link).
FNLIB_COCO ?= 8dd5d3cc8080d5451ada6d731e30b899304606ad

_cache/fujinet-lib/coco/fujinet-lib/r2r/coco/libfujinet.coco.a:
	@mkdir -p _cache/fujinet-lib/coco
	[ -d _cache/fujinet-lib/coco/fujinet-lib ] || git clone https://github.com/FujiNetWIFI/fujinet-lib.git _cache/fujinet-lib/coco/fujinet-lib
	git -C _cache/fujinet-lib/coco/fujinet-lib checkout -q $(FNLIB_COCO)
	env -u FUJINET_LIB MAKEFLAGS= $(MAKE) -C _cache/fujinet-lib/coco/fujinet-lib coco/r2r

gen-coco: gen/config.h FORCE
	cd server && go run ./cmd/cocogen -o ../gen/coco

coco: gen-coco _cache/fujinet-lib/coco/fujinet-lib/r2r/coco/libfujinet.coco.a
	$(MAKE) -f tools/coco/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(VIDEO_CARD),VIDEO_CARD=1) $(if $(TESTX),TESTX="$(TESTX)")

# its test scenes: each machine's own picture
fixture-coco:
	cd server && for m in coco2 coco3; do \
	  mkdir -p ../src/$$m/test; \
	  go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as $$m -fixture ../src/$$m/test/fixture.h -o ../build/fixture-$$m.png; \
	done

# The IBM PC: three programs on one disk (tools/msdos/build.mk: Open Watcom,
# the whole make in defoogi). fujinet-lib is its msdos release (small model).
MSDOS_FNLIB = _cache/fujinet-lib/$(FUJINET_LIB)-msdos

$(MSDOS_FNLIB)/fujinet-msdos-$(FUJINET_LIB).lib:
	@mkdir -p $(MSDOS_FNLIB)
	curl -sSL -o _cache/fujinet-lib/fujinet-lib-msdos-$(FUJINET_LIB).zip \
	    https://github.com/FujiNetWIFI/fujinet-lib/releases/download/v$(FUJINET_LIB)/fujinet-lib-msdos-$(FUJINET_LIB).zip
	cd $(MSDOS_FNLIB) && unzip -oq ../fujinet-lib-msdos-$(FUJINET_LIB).zip

# Its tables (the fills, the moving things' colours, the gauge's rows, the
# golfer, VGA's DAC and shading) are written from the server's own
# (server/internal/ibmpc), which the reference pictures are drawn with.
gen-msdos: gen/config.h FORCE
	cd server && go run ./cmd/pcgen -o ../gen/msdos

msdos: gen-msdos $(MSDOS_FNLIB)/fujinet-msdos-$(FUJINET_LIB).lib
	defoogi $(MAKE) -f tools/msdos/build.mk FUJINET_LIB=$(FUJINET_LIB) $(if $(TEST),TEST=$(TEST)) \
	    $(if $(XFLAGS),XFLAGS="$(XFLAGS)") $(if $(AFLAGS),AFLAGS="$(AFLAGS)")

# its test scenes (the three programs' picture is one shape, the preset
# vga's), and beside each what each program's screen should hold
# (fixture.h.N.cga, .jr, .vga: rows of screen bytes)
fixture-msdos:
	@mkdir -p src/msdos/test build
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as vga \
	    -fixture ../src/msdos/test/fixture.h -o ../build/fixture-msdos.png

# its test scenes: hi-res (and what its other fills make of them), double
# hi-res, and the IIgs's (a whole screen of memory each: tools/gsrig)
fixture-apple2:
	@mkdir -p src/apple2gs/test build
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as a2gs -fixture ../src/apple2gs/test/fixture.h -o ../build/fixture-a2gs.png
	cd server && for m in hgr:a2hgr dhgr:a2dhgr; do \
	  mkdir -p ../src/apple2/test/$${m%%:*}; \
	  go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as $${m##*:} -fixture ../src/apple2/test/$${m%%:*}/fixture.h -o ../build/fixture-$${m##*:}.png; \
	done

# the test scenes: a picture and a shot as the Atari is sent them
# The Coleco Adam: z88dk in the defoogi container unless it is installed
# here (tools/z80/z88dk). fujinet-lib is fujinet-lib-experimental built with
# zsdcc, on the host (tools/z80/fnlib_adam.sh: it exports a commit with git).
FNLIB_EXP ?= $(HOME)/Workspace/fujinet-lib-experimental
FNLIB_COMMIT ?= a29e57f
adam: gen/config.h gen/tms/art.asm gen/tms/snd.inc build/fnlib-adam/fujinet-adam.lib
	tools/z80/z88dk $(MAKE) -f tools/adam/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")

build/fnlib-adam/fujinet-adam.lib:
	tools/z80/fnlib_adam.sh $(FNLIB_EXP) $(FNLIB_COMMIT) build/fnlib-adam

# The Heathkit H89: z88dk in the defoogi container unless it is installed
# here (tools/z80/z88dk; tools/h89/build.mk). One program for CP/M and one
# for HDOS, each on a 100K disk; h89-boot is a bootable CP/M disk with it
# (needs fujinet-go-h89-desktop built: tools/h89/mkboot.sh). fujinet-lib is
# built with zsdcc from a commit of it (tools/z80/fnlib_h89.sh); the
# client's tables are the server's (server/cmd/h19gen).
FNLIB_H89 ?= $(HOME)/Workspace/fujinet-lib
FNLIB_H89_COMMIT ?= 9f2951b
H89_ARGS = $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)") $(if $(H89_RIG_KEYS),H89_RIG_KEYS=1) $(if $(H89_PROF),H89_PROF=1)
gen-h89: gen/config.h FORCE
	@mkdir -p gen/h89
	cd server && go run ./cmd/h19gen ../gen/h89/h19tab.h.new
	@cmp -s gen/h89/h19tab.h.new gen/h89/h19tab.h || cp gen/h89/h19tab.h.new gen/h89/h19tab.h
# its test scenes, and what its screen and its terminal's line should make of each
fixture-h89:
	@mkdir -p src/h89/test
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as h19 -fixture ../src/h89/test/fixture.h
h89-cpm: gen-h89 build/fnlib-h89/fujinet-h89.lib
	tools/z80/z88dk $(MAKE) -f tools/h89/build.mk OS=cpm $(H89_ARGS)
h89-hdos: gen-h89 build/fnlib-h89/fujinet-h89.lib
	tools/z80/z88dk $(MAKE) -f tools/h89/build.mk OS=hdos $(H89_ARGS)
h89-boot: h89-cpm
	tools/h89/mkboot.sh r2r/h89-cpm/golf.com r2r/h89-cpm/golf-boot.h8d
build/fnlib-h89/fujinet-h89.lib:
	tools/z80/fnlib_h89.sh $(FNLIB_H89) $(FNLIB_H89_COMMIT) build/fnlib-h89

# The ZX Spectrum with the FujiNet card: z88dk in the defoogi container unless
# it is installed here (tools/z80/z88dk; tools/zx/build.mk). fujinet-lib is
# built with zsdcc from a commit of it (tools/z80/fnlib_zx.sh); the client's
# tables are the server's (server/cmd/zxgen).
FNLIB_ZX ?= $(HOME)/Workspace/fujinet-lib
FNLIB_ZX_COMMIT ?= 9da0f05
zxspectrum: gen-zx build/fnlib-zx/fujinet-zxspectrum.lib
	tools/z80/z88dk $(MAKE) -f tools/zx/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(RIG),RIG=$(RIG)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")
gen-zx: gen/config.h FORCE
	cd server && go run ./cmd/zxgen -o ../gen/zxspectrum
fixture-zx:
	@mkdir -p src/zxspectrum/test
	cd server && go run ./cmd/zxgen -scenes ../build/zx-scenes -fixture ../src/zxspectrum/test/fixture.h
build/fnlib-zx/fujinet-zxspectrum.lib:
	tools/z80/fnlib_zx.sh $(FNLIB_ZX) $(FNLIB_ZX_COMMIT) build/fnlib-zx

# The NES (src/nes): MMC3, for the FujiNet NES cartridge (there is no board
# yet: it runs in FujiNet Go NES and MAME). The tables are from the server's
# model of the screen (server/internal/nes); fujinet-lib from an unmerged
# branch of fujinet-lib-experimental, add-nes, at a commit of a worktree.
# TEST=1: r2r/nes-test, with the test scenes and the rig's hook (scenes-nes
# writes what the rig holds it to: tools/nessim/scenecheck.py).
FNLIB_NES ?= $(HOME)/Workspace/fnlib-nes
nes: gen-nes build/fnlib-nes/fujinet-nes.lib $(if $(TEST),scenes-nes)
	defoogi $(MAKE) -f tools/nes/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)") $(if $(XAFLAGS),XAFLAGS="$(XAFLAGS)")
gen-nes: gen/config.h FORCE
	cd server && go run ./cmd/nesgen -o ../gen/nes
	$(PYTHON) tools/nes/mksnd.py gen/nes/snddata.s
scenes-nes:
	cd server && go run ./cmd/nesgen -scenes ../build/nes-scenes -fixture ../build/nes-fix/fixture.h
build/fnlib-nes/fujinet-nes.lib: tools/nes/mkfnlib.sh
	tools/nes/mkfnlib.sh $(FNLIB_NES) build/fnlib-nes

# The Atari 7800 (src/atari7800), for the FujiNet 7800 cartridge: cc65, a
# 128K SuperGame with the cartridge's RAM (tools/atari7800/build.mk). The
# tables are from the server's model of the screen (server/internal/a78);
# fujinet-lib is fujinet-lib-experimental's add-atari7800 branch, in a
# worktree. TEST=1: r2r/atari7800-test, with the test scenes and the rig's
# hook (tools/a78sim).
FNLIB_7800 ?= $(HOME)/Workspace/fnlib-7800
atari7800: gen-a78 build/fnlib-a78/fujinet-a78.lib $(if $(TEST),scenes-a78)
	defoogi $(MAKE) -f tools/atari7800/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)") $(if $(XAFLAGS),XAFLAGS="$(XAFLAGS)")
gen-a78: gen/config.h FORCE
	@mkdir -p gen/atari7800
	cd server && go run ./cmd/a78gen -o ../gen/atari7800
	$(PYTHON) tools/atari7800/mksnd.py gen/atari7800/title.s t_title=music/title.txt
scenes-a78:
	@mkdir -p build/a78-fix
	cd server && go run ./cmd/a78gen -scenes ../build/a78-scenes -fixture ../build/a78-fix/fixture.h
build/fnlib-a78/fujinet-a78.lib: tools/atari7800/mkfnlib.sh
	tools/atari7800/mkfnlib.sh $(FNLIB_7800) build/fnlib-a78

# The Sega Master System (src/sms), for the FujiNet SMS cartridge (there is
# no board yet: it runs in FujiNet Go SMS and MAME): z88dk, as the Spectrum's.
# The tables are from the server's model of the screen (server/internal/sms);
# fujinet-lib from an unmerged branch of fujinet-lib-experimental, add-sms,
# in a worktree. TEST=1: r2r/sms-test, with the test scenes and the rig's
# hook (scenes-sms writes what the rig holds it to: tools/smssim/scenecheck.py).
FNLIB_SMS ?= $(HOME)/Workspace/fnlib-sms
sms: gen-sms build/fnlib-sms/fujinet-sms.lib $(if $(TEST),scenes-sms)
	tools/z80/z88dk $(MAKE) -j16 -f tools/sms/build.mk $(if $(TEST),TEST=$(TEST)) $(if $(XFLAGS),XFLAGS="$(XFLAGS)")
gen-sms: gen/config.h gen/tms/snd.inc FORCE
	@mkdir -p gen/sms
	cd server && go run ./cmd/smsgen -o ../gen/sms
scenes-sms:
	@mkdir -p build/sms-fix
	cd server && go run ./cmd/smsgen -scenes ../build/sms-scenes -fixture ../build/sms-fix/fixture.h
build/fnlib-sms/fujinet-sms.lib: tools/z80/fnlib_sms.sh
	tools/z80/fnlib_sms.sh $(FNLIB_SMS) build/fnlib-sms

# The Tesla PMD 85 (src/pmd85): 8080 assembly for z88dk. Its tables, and the
# test scenes and what each should become, are from the server's model of its
# screen (server/internal/pmd85).
FNLIB_PMD85 = 5.1.1
pmd85: gen-pmd85 $(if $(TEST),scenes-pmd85,_cache/fujinet-lib/$(FNLIB_PMD85)-pmd85/fujinet-pmd85-$(FNLIB_PMD85).lib)
	$(if $(TEST),TEST=$(TEST)) $(if $(SERVER),SERVER=$(SERVER)) FNLIB_VER=$(FNLIB_PMD85) src/pmd85/build.sh
_cache/fujinet-lib/$(FNLIB_PMD85)-pmd85/fujinet-pmd85-$(FNLIB_PMD85).lib:
	@mkdir -p $(@D)
	curl -L -o _cache/fujinet-lib/pmd85.zip https://github.com/FujiNetWIFI/fujinet-lib/releases/download/v$(FNLIB_PMD85)/fujinet-lib-pmd85-$(FNLIB_PMD85).zip
	cd $(@D) && unzip -o ../pmd85.zip
gen-pmd85:
	cd server && go run ./cmd/pmd85gen -o ../gen/pmd85
	python3 tools/pmd85/mksnd.py gen/pmd85/snd.inc
scenes-pmd85:
	cd server && go run ./cmd/pmd85gen -scenes ../build/pmd85-scenes

# The stock ColecoVision on the FujiNet cartridge: all Z80 assembler
# (tools/coleco/build.sh: z88dk's z80asm).
coleco:
	$(if $(TEST),TEST=$(TEST)) $(if $(SERVER),SERVER=$(SERVER)) tools/coleco/build.sh

# the TMS9918A machines' font and sprites
gen/tms/art.asm: tools/tms/mkart.py gfx/tms/font8.bin gfx/golfer.txt
	@mkdir -p gen/tms
	$(PYTHON) tools/tms/mkart.py gfx/tms/font8.bin gfx/golfer.txt $@

# ...and their sounds: the Atari's cues, for the SN76489A
gen/tms/snd.inc: tools/tms/mksnd.py src/atari/sound.c
	@mkdir -p gen/tms
	$(PYTHON) tools/tms/mksnd.py src/atari/sound.c $@

# The Intellivision is not the shared C: IntyBASIC and CP1610 assembly
# (src/intv/Makefile; its tables from server/internal/intv, as the Apple
# II's). A TEST=1 build goes beside the release, in r2r/intv-test.
intv:
	$(MAKE) -C src/intv $(if $(SERVER),SERVER=$(SERVER)) \
	    $(if $(TEST),TEST=1 B=$(CURDIR)/build/intv-test GEN=$(CURDIR)/gen/intv-test R2R=$(CURDIR)/r2r/intv-test)

# The Atari 2600 is all 6502 assembler for the FujiNet cartridge's banks
# (tools/a26/build.sh; its tables from server/internal/vcs: cmd/vcsgen).
atari2600:
	@mkdir -p r2r/atari2600
	OUT=build/a26 $(if $(SERVER),DEFSRV=$(SERVER)) tools/a26/build.sh
	PAL=1 OUT=build/a26-pal $(if $(SERVER),DEFSRV=$(SERVER)) tools/a26/build.sh
	cp build/a26/golf.bin r2r/atari2600/golf.bin
	cp build/a26-pal/golf.bin r2r/atari2600/golf-pal.bin

atari2600-rig:
	OUT=build/a26-rig DEFSRV=127.0.0.1:9916 DEVROOMS=1 tools/a26/build.sh
	PAL=1 OUT=build/a26-rig-pal DEFSRV=127.0.0.1:9916 DEVROOMS=1 tools/a26/build.sh
# The Bally Astrocade: Z80 assembly for zmac, a banked image for the
# FujiNet cartridge (src/astrocade/build.sh). Its tables, its test scenes
# and what each should look like are written at each build from the
# server's own model of its screen (server/cmd/astrogen, internal/astro).
astrocade: gen/config.h
	$(if $(TEST),TEST=$(TEST)) $(if $(SERVER),SERVER=$(SERVER)) src/astrocade/build.sh

# The Fairchild Channel F: F8 assembly for Macroassembler AS, a banked
# image for the FujiNet cartridge (src/channelf/build.sh). Its tables are
# written at each build from the server's own model of its screen
# (server/cmd/chfgen, internal/chf).
channelf: gen/config.h
	$(if $(TEST),TEST=$(TEST)) $(if $(SERVER),SERVER=$(SERVER)) src/channelf/build.sh

channelf-rig:
	TEST=1 SERVER=127.0.0.1:9914 OUT=build/channelf-rig/obj R2R=build/channelf-rig src/channelf/build.sh

# The Emerson Arcadia 2001: 2650 assembly for Macroassembler AS, a banked
# image for the FujiNet cartridge (src/arcadia/build.sh). Its tables are
# written at each build from the server's own model of its screen
# (server/cmd/arcgen, internal/arcadia).
arcadia: gen/config.h
	$(if $(SERVER),DEFSRV=$(SERVER)) src/arcadia/build.sh

arcadia-rig:
	TEST=1 DEFSRV=127.0.0.1:9916 OUT=build/arcadia-rig/obj R2R=build/arcadia-rig src/arcadia/build.sh

# The Odyssey 2: 8048 assembly for Macroassembler AS, a banked image for the
# FujiNet cartridge (src/o2/build.sh). Its tables are written at each build
# from the server's own model of its screen (server/cmd/o2gen, internal/o2).
o2: gen/config.h
	$(if $(SERVER),HOST=$(firstword $(subst :, ,$(SERVER))) PORT=$(lastword $(subst :, ,$(SERVER)))) src/o2/build.sh

o2-rig:
	RIG=1 HOST=127.0.0.1 PORT=9914 OUT=$(CURDIR)/build/o2-rig R2R=$(CURDIR)/build/o2-rig src/o2/build.sh

# The RCA Studio II: 1802 assembler for the FujiNet cartridge, an ST2 image
# (src/studio2/build.sh; its tables from server/internal/studio2, as the
# Astrocade's: cmd/s2gen).
studio2:
	$(if $(TEST),TEST=$(TEST) OUT=build/studio2-fit R2R=build/studio2-fit) \
	    $(if $(SERVER),SERVER=$(SERVER)) src/studio2/build.sh

# The Ohio Scientific Challenger 1P: cc65 and 6502, both screen layouts on
# one disk (tools/osi/build.sh; its tables from server/internal/osi, as the
# Studio II's: cmd/osigen).
osic1p:
	$(if $(TEST),TEST=$(TEST)) $(if $(SERVER),SERVER=$(SERVER)) tools/osi/build.sh

fixture-intv:
	@mkdir -p src/intv/test
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as intv -fixture ../src/intv/test/fixture.bas

fixture:
	@mkdir -p src/test
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as atari -fixture ../src/test/fixture.h -o ../build/fixture.png
	@mkdir -p src/test/tms
	cd server && go run ./cmd/refview -course courses/sio-springs.json -hole 2 -as tms -fixture ../src/test/tms/fixture.h -o ../build/fixture-tms.png

editor-icons:
	cd $(WEBSTATIC) && for s in 192 512; do rsvg-convert -w $$s -h $$s icon.svg -o icon-$$s.png || exit 1; done
	cd $(WEBSTATIC) && sed 's/ rx="96"//' icon.svg | rsvg-convert -w 180 -h 180 -o icon-apple.png
	cd $(WEBSTATIC) && sed -e 's/ rx="96"//' -e 's/id="art"/& transform="translate(51.2 51.2) scale(.8)"/' icon.svg | rsvg-convert -w 512 -h 512 -o icon-maskable.png

# each script has a server and a library of its own, so they run at once
editor-test: server
	@mkdir -p build/editor-test/shots; cd build/editor-test; \
	one() { rm -rf data-$$1; mkdir data-$$1; \
	  ../../server/golfd -stream "" -web 127.0.0.1:$$2 -data ./data-$$1 > golfd-$$1.log 2>&1 & pid=$$!; sleep 1; \
	  COARSE=$$4 $(PYTHON) ../../tools/webrig.py http://127.0.0.1:$$2/$$3 ../../tools/webtests/$$1.py shots; r=$$?; \
	  kill $$pid; rm -rf data-$$1; return $$r; }; \
	one smoke 19915 "" "" & a=$$!; one viewer 19916 view.html "" & b=$$!; one touch 19917 "" 1 & c=$$!; \
	bad=0; for p in $$a $$b $$c; do wait $$p || bad=1; done; exit $$bad

touch-test: server
	@rm -rf build/touch-test/data; mkdir -p build/touch-test/data; \
	server/golfd -stream "" -web 127.0.0.1:19918 -data build/touch-test/data > build/touch-test/golfd.log 2>&1 & pid=$$!; sleep 1; \
	timeout 90 node tools/webtests/brave.mjs http://127.0.0.1:19918/ build/touch-test/shots $(or $(BROWSER),brave); r=$$?; \
	kill $$pid; rm -rf build/touch-test/data; exit $$r
