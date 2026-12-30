NAME      := p3toml
OBJS      := exports.o main.o file.o save.o toml.o
ANY_GAME  := 1
IRXME_SDK ?= ../ps2-irx-me
IOP_INCS  += -Iinclude
include $(IRXME_SDK)/mk/plugin.mk

$(IOP_OBJS): toml.h file.h include/p3toml.h
all: p3toml.irx
p3toml.irx: $(IOP_BIN)
	cp $< $@
