# tools/tmssim -- tmsrun, the harness for the TMS9918A machines (the Coleco
# Adam, the ColecoVision). It links adamcore's library:
#   git clone ... ~/Workspace/adamcore && cmake -S . -B build && cmake --build build
# and, for the ColecoVision live (cvnet), compiles in the FujiNet cartridge's
# own mailbox sources from a fujinet-firmware checkout (read, never changed).
ADAMCORE ?= $(HOME)/Workspace/adamcore
FW ?= $(HOME)/Workspace/fujinet-firmware
PICO = $(FW)/pico
CART = $(PICO)/common/src/fujimail.c $(PICO)/common/src/fujibus.c $(PICO)/common/src/fuji_cfg.c \
       $(PICO)/common/emu/fujitcp.c $(PICO)/coleco/firmware/src/colmap.c
CARTINC = -I$(PICO)/common/include -I$(PICO)/common/emu -I$(PICO)/coleco/firmware/include

tmsrun: tmsrun.c cvcart.c $(CART) $(ADAMCORE)/build/libadamcore.a
	$(CC) -O2 -Wall -Wextra -I$(ADAMCORE)/include $(CARTINC) -o $@ tmsrun.c cvcart.c $(CART) \
	    $(ADAMCORE)/build/libadamcore.a -lm -lpthread
