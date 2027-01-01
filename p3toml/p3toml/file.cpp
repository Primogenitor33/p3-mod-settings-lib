#include "iop.hpp"
#include "file.hpp"

enum { WRITTEN, NOT_OPENED, HALF_WRITTEN };

constexpr int MAX_PATH = 128;
constexpr char MARK[] = "\n# p3toml: this copy is complete\n";
constexpr int MARK_LEN = sizeof(MARK) - 1;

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
	const int size = lseek(fd, 0, SEEK_END);
	if (size < 0 || lseek(fd, 0, SEEK_SET) < 0) return FILE_UNREADABLE;
	if (size > limit) return FILE_TOO_LARGE;
	*text = static_cast<char *>(AllocSysMemory(ALLOC_LAST, size + extra + 1, nullptr));
	if (!*text) return FILE_NO_MEMORY;
	int got = 0;
	while (got < size) {
		const int part = read(fd, *text + got, size - got);
		if (part <= 0) break;
		got += part;
	}
	if (got == size) return size;
	FreeSysMemory(*text);
	return FILE_UNREADABLE;
}

static int read_limited(const char *path, int limit, int extra, char **text)
{
	const int fd = open(path, O_RDONLY);
	if (fd < 0) return FILE_NOT_FOUND;
	const int size = read_all(fd, limit, extra, text);
	close(fd);
	return size;
}

int file_read(const char *path, int extra, char **text)
{
	return read_limited(path, MAX_FILE, extra, text);
}

static int write_all(const char *path, const char *text, int size)
{
	const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC);
	if (fd < 0) return NOT_OPENED;
	int done = 0;
	while (done < size) {
		const int part = write(fd, const_cast<char *>(text + done), size - done);
		if (part <= 0) break;
		done += part;
	}
	close(fd);
	return done < size ? HALF_WRITTEN : WRITTEN;
}

static bool copy_path(char (&out)[MAX_PATH], const char *path)
{
	static constexpr char ending[] = ".new";
	int len;
	for (len = 0; path[len]; len++) {
		if (len + static_cast<int>(sizeof(ending)) >= MAX_PATH) return false;
		out[len] = path[len];
	}
	for (char c : ending) out[len++] = c;
	return true;
}

static void discard(const char *path)
{
	const int fd = open(path, O_WRONLY | O_TRUNC);
	if (fd < 0) return;
	close(fd);
	remove(path);
}

static bool is_complete(const char *text, int size)
{
	if (size < MARK_LEN) return false;
	for (int i = 0; i < MARK_LEN; i++)
		if (text[size - MARK_LEN + i] != MARK[i]) return false;
	return true;
}

void file_finish(const char *path)
{
	char copy[MAX_PATH], *text;
	int result = WRITTEN;
	if (!copy_path(copy, path)) return;
	const int size = read_limited(copy, MAX_FILE + MARK_LEN, 0, &text);
	if (size < 0) return;
	if (is_complete(text, size)) {
		result = write_all(path, text, size - MARK_LEN);
		printf("[p3toml] %s: %s\n", path, result ? "cannot finish the last save" : "finished the last save, which was interrupted");
	}
	FreeSysMemory(text);
	if (result == WRITTEN) discard(copy);
}

bool file_replace(const char *path, char *text, int size)
{
	char copy[MAX_PATH];
	if (!copy_path(copy, path)) return false;
	for (int i = 0; i < MARK_LEN; i++) text[size + i] = MARK[i];
	if (write_all(copy, text, size + MARK_LEN) != WRITTEN) {
		discard(copy);
		return false;
	}
	const int result = write_all(path, text, size);
	if (result != HALF_WRITTEN) discard(copy);
	return result == WRITTEN;
}
