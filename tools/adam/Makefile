# tools/adam -- adamrig, the Adam's rig. It links adamcore's library, built
# in ~/Workspace/adamcore (or ADAMCORE=).
ADAMCORE ?= $(HOME)/Workspace/adamcore

adamrig: adamrig.c $(ADAMCORE)/build/libadamcore.a
	$(CC) -O2 -Wall -Wextra -I$(ADAMCORE)/include -o $@ $< $(ADAMCORE)/build/libadamcore.a -lm -lpthread
