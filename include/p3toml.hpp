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
#include <loadcore.h>

inline void **toml_library(const char *path = nullptr)
{
	static iop_library_t wanted = { nullptr, nullptr, 0x101, 0, "p3toml\0" };
	static void **functions;
	static bool is_told;
	if (!functions) functions = static_cast<void **>(QueryLibraryEntryTable(&wanted));
	if (!functions && path && !is_told) {
		printf("[p3toml] %s: p3toml.irx is not loaded, using defaults\n", path);
		is_told = true;
	}
	return functions;
}

#define P3TOML_CALL(name, number, path, otherwise, ...) { void **functions = toml_library(path); return functions ? reinterpret_cast<decltype(&name)>(functions[number])(__VA_ARGS__) : otherwise; }
extern "C" {
inline P3Toml *toml_open(const char *path) P3TOML_CALL(toml_open, 4, path, nullptr, path)
inline void toml_close(P3Toml *doc) P3TOML_CALL(toml_close, 5, nullptr, void(), doc)
inline int toml_has(P3Toml *doc, const char *key) P3TOML_CALL(toml_has, 6, nullptr, 0, doc, key)
inline int toml_count(P3Toml *doc, const char *key) P3TOML_CALL(toml_count, 7, nullptr, -1, doc, key)
inline int toml_int(P3Toml *doc, const char *key, int fallback) P3TOML_CALL(toml_int, 8, nullptr, fallback, doc, key, fallback)
inline int toml_bool(P3Toml *doc, const char *key, int fallback) P3TOML_CALL(toml_bool, 9, nullptr, fallback, doc, key, fallback)
inline u32 toml_float(P3Toml *doc, const char *key, u32 fallback_bits) P3TOML_CALL(toml_float, 10, nullptr, fallback_bits, doc, key, fallback_bits)
inline const char *toml_str(P3Toml *doc, const char *key, const char *fallback) P3TOML_CALL(toml_str, 11, nullptr, fallback, doc, key, fallback)
inline int toml_type(P3Toml *doc, const char *key) P3TOML_CALL(toml_type, 12, nullptr, TOML_NONE, doc, key)
inline void toml_free(P3Toml *doc) P3TOML_CALL(toml_free, 13, nullptr, void(), doc)
inline int toml_save_int(const char *path, const char *key, int value) P3TOML_CALL(toml_save_int, 14, path, 0, path, key, value)
inline int toml_save_bool(const char *path, const char *key, int value) P3TOML_CALL(toml_save_bool, 15, path, 0, path, key, value)
inline int toml_save_float(const char *path, const char *key, u32 bits) P3TOML_CALL(toml_save_float, 16, path, 0, path, key, bits)
}
#undef P3TOML_CALL
#endif
