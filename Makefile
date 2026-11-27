GSKIT ?= $(PS2DEV)/gsKit
EE_BIN = flaffy.elf
EE_OBJS = src/main.o
EE_INCS += -Isrc -I$(GSKIT)/include
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS = -lgskit -ldmakit -lpad
all: $(EE_BIN)
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
