#include "iop.hpp"
#include "file.hpp"

constexpr int MAX_KEY = 100;
constexpr int MAX_CHANGE = 512;
constexpr int ROOM = 2 * MAX_CHANGE;

struct Change {
	const char *newline;
	const char *problem;
	char *out;
	int from;
	int to;
	int len;

	void put(const char *text) { while (*text) out[len++] = *text++; }
	void put(const char *text, int count) { for (int i = 0; i < count; i++) out[len++] = text[i]; }
	bool give_up(const char *why) { problem = why; return false; }
};

static int refuse(const char *path, const char *key, const char *problem)
{
	printf("[p3toml] %s: %s was not saved, %s\n", path, key, problem);
	return 0;
}

static int segment(const char *key)
{
	int len = 0;
	while (key[len] && key[len] != '.') len++;
	return len;
}

static bool put_name(Change &change, const char *name, int len)
{
	bool bare = true;
	if (!len) return change.give_up("a name in it is empty");
	for (int i = 0; i < len; i++) {
		const int c = static_cast<u8>(name[i]);
		if (c < ' ' || c == 127 || c == '"' || c == '\\') return change.give_up("a name in it has a character that is not supported");
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) bare = false;
	}
	if (!bare) change.put("\"");
	change.put(name, len);
	if (!bare) change.put("\"");
	return true;
}

static bool put_key(Change &change, const char *key, int len)
{
	for (int at = 0; ; at++) {
		const int part = segment(key + at);
		if (!put_name(change, key + at, part)) return false;
		at += part;
		if (at >= len) return true;
		change.put(key + at, 1);
	}
}

static bool add_setting(P3Toml *doc, const char *raw, int size, const char *key, const char *value, Change &change)
{
	int len, at, node = 0, home = 0, home_at = 0, total = 0;
	bool missing = false;
	while (key[total]) total++;
	for (at = 0; ; at += len + 1) {
		len = segment(key + at);
		if (key[at + len] != '.') break;
		if (missing) continue;
		const int child = toml_child(doc, node, key + at, len);
		if (child < 0) { missing = true; continue; }
		if (doc->nodes[child].type != NODE_TABLE) return change.give_up("there is no table to hold it");
		node = child;
		if (doc->nodes[node].flags & NODE_DEFINED) { home = node; home_at = at + len + 1; }
	}
	if (missing || (node != home && !(doc->nodes[node].flags & NODE_DOTTED))) {
		change.from = change.to = size;
		if (size && raw[size - 1] != '\n') change.put(change.newline);
		if (size) change.put(change.newline);
		change.put("[");
		if (!put_key(change, key, at - 1)) return false;
		change.put("]");
		change.put(change.newline);
		home_at = at;
	} else {
		change.from = change.to = doc->nodes[home].to;
		if (change.from && raw[change.from - 1] != '\n') change.put(change.newline);
	}
	if (!put_key(change, key + home_at, total - home_at)) return false;
	change.put(" = ");
	change.put(value);
	change.put(change.newline);
	if (change.from < size && raw[change.from] == '[') change.put(change.newline);
	return true;
}

static bool plan(P3Toml *doc, const char *raw, int size, const char *key, int type, const char *value, Change &change)
{
	const int node = toml_find(doc, key);
	change.newline = "\n";
	change.len = 0;
	for (int i = 1; i < size && raw[i - 1] != '\n'; i++)
		if (raw[i] == '\n' && raw[i - 1] == '\r') change.newline = "\r\n";
	if (node < 0) return add_setting(doc, raw, size, key, value, change);
	if (doc->nodes[node].type != type) return change.give_up("it holds another kind of value");
	change.from = doc->nodes[node].from;
	change.to = doc->nodes[node].to;
	change.put(value);
	return true;
}

static P3Toml *load_copy(const char *path, const char *raw, int size)
{
	auto *text = static_cast<char *>(AllocSysMemory(ALLOC_LAST, size + 1, nullptr));
	if (!text) return nullptr;
	for (int i = 0; i < size; i++) text[i] = raw[i];
	return toml_load(path, text, size);
}

static int splice(char *raw, int size, const Change &change)
{
	const int grow = change.len - (change.to - change.from);
	if (grow > 0) for (int i = size - 1; i >= change.to; i--) raw[i + grow] = raw[i];
	else for (int i = change.to; i < size; i++) raw[i + grow] = raw[i];
	for (int i = 0; i < change.len; i++) raw[change.from + i] = change.out[i];
	return size + grow;
}

static const char *edit(const char *path, char *raw, int size, const char *key, int type, const char *value)
{
	P3Toml *doc = load_copy(path, raw, size);
	if (!doc) return file_problem(FILE_NO_MEMORY);
	Change change;
	change.problem = nullptr;
	change.out = raw + size + MAX_CHANGE;
	if (doc->error) {
		printf("[p3toml] %s line %d: %s\n", path, doc->line, doc->error);
		change.problem = "the file has a mistake";
	} else
		plan(doc, raw, size, key, type, value, change);
	toml_free(doc);
	if (change.problem) return change.problem;
	size = splice(raw, size, change);
	if (size > MAX_FILE) return file_problem(FILE_TOO_LARGE);
	doc = load_copy(path, raw, size);
	if (!doc) return file_problem(FILE_NO_MEMORY);
	const int node = doc->error ? -1 : toml_find(doc, key);
	if (node < 0 || doc->nodes[node].type != type) change.problem = "the file would not be readable";
	toml_free(doc);
	if (change.problem) return change.problem;
	return file_replace(path, raw, size) ? nullptr : "cannot write the file";
}

static int save(const char *path, const char *key, int type, const char *value)
{
	char *raw;
	for (int len = 0; key[len]; len++)
		if (len >= MAX_KEY) return refuse(path, key, "its name is longer than 100 characters");
	file_finish(path);
	int size = file_read(path, ROOM, &raw);
	if (size == FILE_NOT_FOUND) {
		const int fd = open(path, O_WRONLY);
		if (fd >= 0) {
			close(fd);
			return refuse(path, key, file_problem(FILE_UNREADABLE));
		}
		raw = static_cast<char *>(AllocSysMemory(ALLOC_LAST, ROOM, nullptr));
		size = raw ? 0 : FILE_NO_MEMORY;
	}
	if (size < 0) return refuse(path, key, file_problem(size));
	const char *problem = edit(path, raw, size, key, type, value);
	FreeSysMemory(raw);
	return problem ? refuse(path, key, problem) : 1;
}

int toml_save_int(const char *path, const char *key, int value)
{
	char text[24];
	toml_format_int(text, value);
	return save(path, key, NODE_INT, text);
}

int toml_save_bool(const char *path, const char *key, int value)
{
	return save(path, key, NODE_BOOL, value ? "true" : "false");
}

int toml_save_float(const char *path, const char *key, u32 bits)
{
	char text[24];
	if (toml_format_float(text, bits) < 0) return refuse(path, key, "the number is not supported");
	return save(path, key, NODE_FLOAT, text);
}
