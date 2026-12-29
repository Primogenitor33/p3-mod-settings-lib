#ifndef P3TOML_H
#define P3TOML_H
#include <types.h>
#include <irx.h>

typedef struct P3Toml P3Toml;

P3Toml *toml_open(const char *path);
void toml_close(P3Toml *doc);
int toml_has(P3Toml *doc, const char *key);
int toml_count(P3Toml *doc, const char *key);
int toml_int(P3Toml *doc, const char *key, int fallback);
int toml_bool(P3Toml *doc, const char *key, int fallback);
u32 toml_float(P3Toml *doc, const char *key, u32 fallback_bits);
const char *toml_str(P3Toml *doc, const char *key, const char *fallback);

enum { TOML_NONE, TOML_TABLE, TOML_LIST, TOML_TEXT, TOML_INT, TOML_BOOL, TOML_FLOAT };
int toml_type(P3Toml *doc, const char *key);
void toml_free(P3Toml *doc);
int toml_save_int(const char *path, const char *key, int value);
int toml_save_bool(const char *path, const char *key, int value);
int toml_save_float(const char *path, const char *key, u32 bits);

#define p3toml_IMPORTS_start DECLARE_IMPORT_TABLE(p3toml, 1, 1)
#define p3toml_IMPORTS_end END_IMPORT_TABLE
#define I_toml_open  DECLARE_IMPORT(4, toml_open)
#define I_toml_close DECLARE_IMPORT(5, toml_close)
#define I_toml_has   DECLARE_IMPORT(6, toml_has)
#define I_toml_count DECLARE_IMPORT(7, toml_count)
#define I_toml_int   DECLARE_IMPORT(8, toml_int)
#define I_toml_bool  DECLARE_IMPORT(9, toml_bool)
#define I_toml_float DECLARE_IMPORT(10, toml_float)
#define I_toml_str   DECLARE_IMPORT(11, toml_str)
#define I_toml_type  DECLARE_IMPORT(12, toml_type)
#define I_toml_free  DECLARE_IMPORT(13, toml_free)
#define I_toml_save_int   DECLARE_IMPORT(14, toml_save_int)
#define I_toml_save_bool  DECLARE_IMPORT(15, toml_save_bool)
#define I_toml_save_float DECLARE_IMPORT(16, toml_save_float)
#endif
