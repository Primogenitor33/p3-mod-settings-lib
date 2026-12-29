NAME      := p3toml
OBJS      := exports.o main.o toml.o
P3IRX_SDK ?= ../p3irx-sdk
IOP_INCS  += -Iinclude
include $(P3IRX_SDK)/mk/plugin.mk

obj/main.o obj/toml.o: toml.h include/p3toml.h
