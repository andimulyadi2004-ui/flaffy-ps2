EE_BIN = flaffy.elf
EE_OBJS = src/main.o
EE_INCS += -Isrc
EE_LIBS = -lgskit -ldmakit -lpad
all: $(EE_BIN)
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
