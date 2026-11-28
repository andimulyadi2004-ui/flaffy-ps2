STEP ?= 4
GSKIT ?= $(PS2DEV)/gsKit
EE_BIN = flaffy.elf
EE_OBJS = src/main.o src/audsrv_irx.o src/freesd_irx.o
EE_INCS += -Isrc -I$(GSKIT)/include -DSTEP=$(STEP)
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS = -lgskit -ldmakit -lpad -laudsrv -lm
all: $(EE_BIN)
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
