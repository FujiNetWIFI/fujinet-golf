# tools/tmssim -- tmsrun, the offline harness for the TMS9918A machines (the
# Coleco Adam, the ColecoVision). It links adamcore's library:
#   git clone ... ~/Workspace/adamcore && cmake -S . -B build && cmake --build build
ADAMCORE ?= $(HOME)/Workspace/adamcore

tmsrun: tmsrun.c $(ADAMCORE)/build/libadamcore.a
	$(CC) -O2 -Wall -Wextra -I$(ADAMCORE)/include -o $@ tmsrun.c $(ADAMCORE)/build/libadamcore.a -lm -lpthread
