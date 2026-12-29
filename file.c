#include <sysmem.h>
#include <ioman.h>
#include <stdio.h>
#include "file.h"

#define MAX_PATH 128

enum { WRITTEN, NOT_OPENED, HALF_WRITTEN };

static const char mark[] = "\n# p3toml: this copy is complete\n";
#define MARK_LEN ((int)sizeof(mark) - 1)

const char *file_problem(int code)
{
	switch (code) {
	case FILE_NOT_FOUND: return "file not found";
	case FILE_TOO_LARGE: return "file is larger than 32 KB";
	case FILE_NO_MEMORY: return "not enough IOP memory";
	}
	return "cannot read the file";
}

static int read_all(int fd, int limit, int extra, char **text)
{
	int size = lseek(fd, 0, SEEK_END), got, part;
	if (size < 0 || lseek(fd, 0, SEEK_SET) < 0) return FILE_UNREADABLE;
	if (size > limit) return FILE_TOO_LARGE;
	*text = AllocSysMemory(ALLOC_LAST, size + extra + 1, 0);
	if (!*text) return FILE_NO_MEMORY;
	for (got = 0; got < size; got += part) {
		part = read(fd, *text + got, size - got);
		if (part <= 0) break;
	}
	if (got == size) return size;
	FreeSysMemory(*text);
	return FILE_UNREADABLE;
}

static int read_limited(const char *path, int limit, int extra, char **text)
{
	int size, fd = open(path, O_RDONLY);
	if (fd < 0) return FILE_NOT_FOUND;
	size = read_all(fd, limit, extra, text);
	close(fd);
	return size;
}

int file_read(const char *path, int extra, char **text)
{
	return read_limited(path, MAX_FILE, extra, text);
}

static int write_all(const char *path, const char *text, int size)
{
	int done, part, fd = open(path, O_WRONLY | O_CREAT | O_TRUNC);
	if (fd < 0) return NOT_OPENED;
	for (done = 0; done < size; done += part) {
		part = write(fd, (void *)(text + done), size - done);
		if (part <= 0) break;
	}
	close(fd);
	return done < size ? HALF_WRITTEN : WRITTEN;
}

static int copy_path(char *out, const char *path)
{
	static const char ending[] = ".new";
	int len, i;
	for (len = 0; path[len]; len++) {
		if (len + (int)sizeof(ending) >= MAX_PATH) return -1;
		out[len] = path[len];
	}
	for (i = 0; i < (int)sizeof(ending); i++) out[len + i] = ending[i];
	return 0;
}

static void discard(const char *path)
{
	int fd = open(path, O_WRONLY | O_TRUNC);
	if (fd < 0) return;
	close(fd);
	remove(path);
}

static int is_complete(const char *text, int size)
{
	int i;
	if (size < MARK_LEN) return 0;
	for (i = 0; i < MARK_LEN; i++)
		if (text[size - MARK_LEN + i] != mark[i]) return 0;
	return 1;
}

void file_finish(const char *path)
{
	char copy[MAX_PATH], *text;
	int size, result = WRITTEN;
	if (copy_path(copy, path) < 0) return;
	size = read_limited(copy, MAX_FILE + MARK_LEN, 0, &text);
	if (size < 0) return;
	if (is_complete(text, size)) {
		result = write_all(path, text, size - MARK_LEN);
		printf("[p3toml] %s: %s\n", path, result ? "cannot finish the last save" : "finished the last save, which was interrupted");
	}
	FreeSysMemory(text);
	if (result == WRITTEN) discard(copy);
}

int file_replace(const char *path, char *text, int size)
{
	char copy[MAX_PATH];
	int i, result;
	if (copy_path(copy, path) < 0) return -1;
	for (i = 0; i < MARK_LEN; i++) text[size + i] = mark[i];
	if (write_all(copy, text, size + MARK_LEN) != WRITTEN) {
		discard(copy);
		return -1;
	}
	result = write_all(path, text, size);
	if (result != HALF_WRITTEN) discard(copy);
	return result == WRITTEN ? 0 : -1;
}
