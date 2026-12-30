NAME      := tomlexample
IRXME_SDK ?= ../../ps2-irx-me
P3TOML    ?= ..
IOP_INCS  += -I$(P3TOML)/include
include $(IRXME_SDK)/mk/plugin.mk

all: tomlexample.irx
tomlexample.irx: $(IOP_BIN)
	cp $< $@
