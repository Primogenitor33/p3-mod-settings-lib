#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sysmem.h>
#include <ioman.h>
#include <irx.h>
#include <loadcore.h>
#include <p3toml.h>
#undef printf
#include <stdio.h>
#include <stdlib.h>

enum { FAIL_STOP, FAIL_ERROR };
#define FILES 4
static struct { char name[64], data[0x10000]; int size, used, locked; } files[FILES];
static struct { int file, at, flags; } slots[8];
static jmp_buf stop;
static char out[0x4000];
static int budget = -1, mode, live, alloc_left = -1;
struct irx_export_table _exp_p3toml;

static int spend(void)
{
	if (budget < 0) return 1;
	if (budget-- > 0) return 1;
	budget = 0;
	if (mode == FAIL_STOP) longjmp(stop, 1);
	return 0;
}

static int find(const char *name)
{
	int i;
	for (i = 0; i < FILES; i++) if (files[i].used && !strcmp(files[i].name, name)) return i;
	return -1;
}

int RegisterLibraryEntries(struct irx_export_table *table) { (void)table; return 0; }

void *AllocSysMemory(int where, int size, void *at)
{
	(void)where; (void)at;
	if (alloc_left == 0) return 0;
	if (alloc_left > 0) alloc_left--;
	live++;
	at = malloc(size);
	memset(at, 0xAA, size);
	return at;
}

int FreeSysMemory(void *at) { live--; free(at); return 0; }

int iop_open(const char *name, int flags)
{
	int fd, i = find(name);
	if (i >= 0 && (files[i].locked & flags & 3)) return -5;
	if (i < 0 && !(flags & O_CREAT)) return -5;
	if ((flags & (O_CREAT | O_TRUNC)) && !spend()) return -5;
	if (i < 0) {
		for (i = 0; files[i].used; i++) ;
		strcpy(files[i].name, name);
		files[i].used = 1; files[i].size = 0; files[i].locked = 0;
	}
	if (flags & O_TRUNC) files[i].size = 0;
	for (fd = 1; slots[fd].flags; fd++) ;
	slots[fd].file = i; slots[fd].at = 0; slots[fd].flags = flags;
	return fd;
}

int iop_close(int fd) { slots[fd].flags = 0; return 0; }

int iop_read(int fd, void *to, int size)
{
	int room = files[slots[fd].file].size - slots[fd].at;
	if (size > room) size = room;
	if (size > 700) size = 700;
	memcpy(to, files[slots[fd].file].data + slots[fd].at, size);
	slots[fd].at += size;
	return size;
}

int iop_write(int fd, void *from, int size)
{
	int i;
	for (i = 0; i < size && i < 900; i++) {
		if (!spend()) return i ? i : -5;
		files[slots[fd].file].data[slots[fd].at++] = ((char *)from)[i];
		files[slots[fd].file].size = slots[fd].at;
	}
	return i;
}

int iop_lseek(int fd, int at, int from) { return slots[fd].at = from == SEEK_END ? files[slots[fd].file].size + at : at; }

int iop_remove(const char *name)
{
	int i = find(name);
	if (i < 0 || !spend()) return -5;
	files[i].used = 0;
	return -19;
}

int iop_printf(const char *format, ...)
{
	va_list args;
	va_start(args, format);
	vsnprintf(out + strlen(out), sizeof(out) - strlen(out), format, args);
	va_end(args);
	return 0;
}

void FsClear(void) { memset(files, 0, sizeof(files)); memset(slots, 0, sizeof(slots)); live = 0; out[0] = 0; }
void FsPut(const char *name, const char *data, int size, int locked)
{
	int fd;
	budget = -1;
	fd = iop_open(name, O_WRONLY | O_CREAT | O_TRUNC);
	memcpy(files[slots[fd].file].data, data, size);
	files[slots[fd].file].size = size;
	files[slots[fd].file].locked = locked;
	iop_close(fd);
}
int FsGet(const char *name, char *data)
{
	int i = find(name);
	if (i < 0) return -1;
	memcpy(data, files[i].data, files[i].size);
	return files[i].size;
}
int FsState(int what) { int i, n = 0; if (what == 0) return live; if (what == 1) return budget; for (i = 0; i < 8; i++) n += slots[i].flags != 0; return n; }
const char *FsLog(void) { return out; }

int Save(const char *path, const char *key, int type, int value, int limit, int how, int memory)
{
	int result;
	budget = limit; mode = how; alloc_left = memory; out[0] = 0;
	if (setjmp(stop)) result = -1;
	else result = type == TOML_INT ? toml_save_int(path, key, value) : type == TOML_BOOL ? toml_save_bool(path, key, value) : toml_save_float(path, key, value);
	alloc_left = -1;
	if (result == -1) memset(slots, 0, sizeof(slots));
	return result;
}

int Open(const char *path, const char *key, int *value)
{
	P3Toml *doc;
	int type;
	budget = -1;
	doc = toml_open(path);
	if (!doc) return -1;
	type = toml_type(doc, key);
	*value = type == TOML_INT ? toml_int(doc, key, 0) : type == TOML_BOOL ? toml_bool(doc, key, 0) : type == TOML_FLOAT ? (int)toml_float(doc, key, 0) : 0;
	toml_free(doc);
	return type;
}
