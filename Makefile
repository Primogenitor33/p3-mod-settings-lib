NAME      := p3toml
OBJS      := exports.o main.o file.o save.o toml.o
P3IRX_SDK ?= ../p3irx-sdk
IOP_INCS  += -Iinclude
include $(P3IRX_SDK)/mk/plugin.mk

obj/main.o obj/file.o obj/save.o obj/toml.o: toml.h file.h include/p3toml.h
