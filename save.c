#include <sysmem.h>
#include <ioman.h>
#include <stdio.h>
#include "file.h"

#define MAX_KEY 100
#define MAX_CHANGE 512
#define ROOM (2 * MAX_CHANGE)

typedef struct Change {
	const char *newline;
	const char *problem;
	char *out;
	int from;
	int to;
	int len;
} Change;

static int refuse(const char *path, const char *key, const char *problem)
{
	printf("[p3toml] %s: %s was not saved, %s\n", path, key, problem);
	return 0;
}

static int give_up(Change *change, const char *problem)
{
	change->problem = problem;
	return -1;
}

static void put(Change *change, const char *text, int len)
{
	int i;
	for (i = 0; len < 0 ? text[i] : i < len; i++) change->out[change->len++] = text[i];
}

static int segment(const char *key)
{
	int len;
	for (len = 0; key[len] && key[len] != '.'; len++) ;
	return len;
}

static int put_name(Change *change, const char *name, int len)
{
	int i, c, bare = 1;
	if (!len) return give_up(change, "a name in it is empty");
	for (i = 0; i < len; i++) {
		c = (u8)name[i];
		if (c < ' ' || c == 127 || c == '"' || c == '\\') return give_up(change, "a name in it has a character that is not supported");
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) bare = 0;
	}
	if (!bare) put(change, "\"", 1);
	put(change, name, len);
	if (!bare) put(change, "\"", 1);
	return 0;
}

static int put_key(Change *change, const char *key, int len)
{
	int part, at = 0;
	for (;;) {
		part = segment(key + at);
		if (put_name(change, key + at, part) < 0) return -1;
		at += part;
		if (at >= len) return 0;
		put(change, key + at++, 1);
	}
}

static int add_setting(P3Toml *doc, const char *raw, int size, const char *key, const char *value, Change *change)
{
	int len, at = 0, child, node = 0, home = 0, home_at = 0, missing = 0, total;
	for (total = 0; key[total]; total++) ;
	for (;; at += len + 1) {
		len = segment(key + at);
		if (key[at + len] != '.') break;
		if (missing) continue;
		child = toml_child(doc, node, key + at, len);
		if (child < 0) { missing = 1; continue; }
		if (doc->nodes[child].type != NODE_TABLE) return give_up(change, "there is no table to hold it");
		node = child;
		if (doc->nodes[node].flags & NODE_DEFINED) { home = node; home_at = at + len + 1; }
	}
	if (missing || (node != home && !(doc->nodes[node].flags & NODE_DOTTED))) {
		change->from = change->to = size;
		if (size && raw[size - 1] != '\n') put(change, change->newline, -1);
		if (size) put(change, change->newline, -1);
		put(change, "[", 1);
		if (put_key(change, key, at - 1) < 0) return -1;
		put(change, "]", 1);
		put(change, change->newline, -1);
		home_at = at;
	} else {
		change->from = change->to = doc->nodes[home].to;
		if (change->from && raw[change->from - 1] != '\n') put(change, change->newline, -1);
	}
	if (put_key(change, key + home_at, total - home_at) < 0) return -1;
	put(change, " = ", 3);
	put(change, value, -1);
	put(change, change->newline, -1);
	if (change->from < size && raw[change->from] == '[') put(change, change->newline, -1);
	return 0;
}

static int plan(P3Toml *doc, const char *raw, int size, const char *key, int type, const char *value, Change *change)
{
	int i, node = toml_find(doc, key);
	change->newline = "\n";
	change->len = 0;
	for (i = 1; i < size && raw[i - 1] != '\n'; i++)
		if (raw[i] == '\n' && raw[i - 1] == '\r') change->newline = "\r\n";
	if (node < 0) return add_setting(doc, raw, size, key, value, change);
	if (doc->nodes[node].type != type) return give_up(change, "it holds another kind of value");
	change->from = doc->nodes[node].from;
	change->to = doc->nodes[node].to;
	put(change, value, -1);
	return 0;
}

static P3Toml *load_copy(const char *path, const char *raw, int size)
{
	char *text = AllocSysMemory(ALLOC_LAST, size + 1, 0);
	int i;
	if (!text) return 0;
	for (i = 0; i < size; i++) text[i] = raw[i];
	return toml_load(path, text, size);
}

static int splice(char *raw, int size, const Change *change)
{
	int i, grow = change->len - (change->to - change->from);
	if (grow > 0) for (i = size - 1; i >= change->to; i--) raw[i + grow] = raw[i];
	else for (i = change->to; i < size; i++) raw[i + grow] = raw[i];
	for (i = 0; i < change->len; i++) raw[change->from + i] = change->out[i];
	return size + grow;
}

static const char *edit(const char *path, char *raw, int size, const char *key, int type, const char *value)
{
	Change change;
	P3Toml *doc = load_copy(path, raw, size);
	int node;
	if (!doc) return file_problem(FILE_NO_MEMORY);
	change.problem = 0;
	change.out = raw + size + MAX_CHANGE;
	if (doc->error) {
		printf("[p3toml] %s line %d: %s\n", path, doc->line, doc->error);
		change.problem = "the file has a mistake";
	} else
		plan(doc, raw, size, key, type, value, &change);
	toml_free(doc);
	if (change.problem) return change.problem;
	size = splice(raw, size, &change);
	if (size > MAX_FILE) return file_problem(FILE_TOO_LARGE);
	doc = load_copy(path, raw, size);
	if (!doc) return file_problem(FILE_NO_MEMORY);
	node = doc->error ? -1 : toml_find(doc, key);
	if (node < 0 || doc->nodes[node].type != type) change.problem = "the file would not be readable";
	toml_free(doc);
	if (change.problem) return change.problem;
	return file_replace(path, raw, size) < 0 ? "cannot write the file" : 0;
}

static int save(const char *path, const char *key, int type, const char *value)
{
	const char *problem;
	char *raw;
	int size, len;
	for (len = 0; key[len]; len++)
		if (len >= MAX_KEY) return refuse(path, key, "its name is longer than 100 characters");
	file_finish(path);
	size = file_read(path, ROOM, &raw);
	if (size == FILE_NOT_FOUND) {
		len = open(path, O_WRONLY);
		if (len >= 0) {
			close(len);
			return refuse(path, key, file_problem(FILE_UNREADABLE));
		}
		size = 0;
		raw = AllocSysMemory(ALLOC_LAST, ROOM, 0);
		if (!raw) size = FILE_NO_MEMORY;
	}
	if (size < 0) return refuse(path, key, file_problem(size));
	problem = edit(path, raw, size, key, type, value);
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
