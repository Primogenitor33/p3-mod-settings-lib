#pragma once
#include <types.h>
#define ALLOC_LAST 1
extern "C" {
void *AllocSysMemory(int mode, int size, void *at);
int FreeSysMemory(void *at);
}
