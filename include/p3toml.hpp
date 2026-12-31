#pragma once
#include <types.h>

struct P3Toml;
enum { TOML_NONE, TOML_TABLE, TOML_LIST, TOML_TEXT, TOML_INT, TOML_BOOL, TOML_FLOAT };

extern "C" {
P3Toml *toml_open(const char *path);
void toml_close(P3Toml *doc);
int toml_has(P3Toml *doc, const char *key);
int toml_count(P3Toml *doc, const char *key);
int toml_int(P3Toml *doc, const char *key, int fallback);
int toml_bool(P3Toml *doc, const char *key, int fallback);
u32 toml_float(P3Toml *doc, const char *key, u32 fallback_bits);
const char *toml_str(P3Toml *doc, const char *key, const char *fallback);
int toml_type(P3Toml *doc, const char *key);
void toml_free(P3Toml *doc);
int toml_save_int(const char *path, const char *key, int value);
int toml_save_bool(const char *path, const char *key, int value);
int toml_save_float(const char *path, const char *key, u32 bits);
}

#ifndef P3TOML_NO_IMPORTS
#define P3TOML_IMPORT(name, number) " .globl " #name "\n" #name ": .word 0x03e00008, 0x24000000 | " #number "\n"
asm(".pushsection .text.p3toml_imports, \"axG\", @progbits, p3toml_imports, comdat\n"
    " .word 0x41e00000, 0\n .byte 1, 1, 0, 0\n .ascii \"p3toml\\0\\0\"\n"
    P3TOML_IMPORT(toml_open, 4) P3TOML_IMPORT(toml_close, 5) P3TOML_IMPORT(toml_has, 6) P3TOML_IMPORT(toml_count, 7)
    P3TOML_IMPORT(toml_int, 8) P3TOML_IMPORT(toml_bool, 9) P3TOML_IMPORT(toml_float, 10) P3TOML_IMPORT(toml_str, 11)
    P3TOML_IMPORT(toml_type, 12) P3TOML_IMPORT(toml_free, 13)
    P3TOML_IMPORT(toml_save_int, 14) P3TOML_IMPORT(toml_save_bool, 15) P3TOML_IMPORT(toml_save_float, 16)
    " .word 0, 0\n .popsection\n");
#endif
