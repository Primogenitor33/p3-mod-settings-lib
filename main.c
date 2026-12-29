#include <loadcore.h>
#include <sysmem.h>
#include <ioman.h>
#include <stdio.h>
#include "toml.h"

IRX_ID("p3toml", 1, 0);
extern struct irx_export_table _exp_p3toml;

#define MAX_FILE 0x8000

static P3Toml *report(const char *path, const char *problem)
{
	printf("[p3toml] %s: %s, using defaults\n", path, problem);
	return 0;
}

static P3Toml *read_file(const char *path, int fd)
{
	int size = lseek(fd, 0, SEEK_END), room, got;
	char *text;
	P3Toml *doc;
	if (size < 0 || lseek(fd, 0, SEEK_SET) < 0) return report(path, "cannot read the file");
	if (size > MAX_FILE) return report(path, "file is larger than 32 KB");
	text = AllocSysMemory(ALLOC_LAST, size + 1, 0);
	if (!text) return report(path, "not enough IOP memory");
	for (got = 0; got < size; got += room) {
		room = read(fd, text + got, size - got);
		if (room <= 0) break;
	}
	if (got < size) {
		FreeSysMemory(text);
		return report(path, "cannot read the file");
	}
	room = toml_node_limit(text, size);
	doc = AllocSysMemory(ALLOC_LAST, sizeof(P3Toml) + room * sizeof(TomlNode), 0);
	if (!doc) {
		FreeSysMemory(text);
		return report(path, "not enough IOP memory");
	}
	doc->path = path;
	doc->text = text;
	doc->max = room;
	doc->nodes = (TomlNode *)(doc + 1);
	if (toml_parse(doc, text, size) >= 0) return doc;
	printf("[p3toml] %s line %d: %s, using defaults\n", path, doc->line, doc->error);
	FreeSysMemory(text);
	FreeSysMemory(doc);
	return 0;
}

P3Toml *toml_open(const char *path)
{
	P3Toml *doc;
	int fd = open(path, O_RDONLY);
	if (fd < 0) return report(path, "file not found");
	doc = read_file(path, fd);
	close(fd);
	return doc;
}

void toml_close(P3Toml *doc)
{
	TomlNode *node;
	int i;
	if (!doc) return;
	for (i = 1; i < doc->count; i++) {
		node = &doc->nodes[i];
		if (node->type != NODE_TABLE && node->name_len && !(node->flags & NODE_USED))
			printf("[p3toml] %s line %d: %s is not a known setting\n", doc->path, node->line, node->name);
	}
	FreeSysMemory(doc->text);
	FreeSysMemory(doc);
}

static TomlNode *get(P3Toml *doc, const char *key, int type, const char *wanted)
{
	TomlNode *node;
	int i = doc ? toml_find(doc, key) : -1;
	if (i < 0) return 0;
	node = &doc->nodes[i];
	node->flags |= NODE_USED;
	if (node->parent > 0 && doc->nodes[node->parent].type == NODE_ARRAY) doc->nodes[node->parent].flags |= NODE_USED;
	if (node->type == type) return node;
	printf("[p3toml] %s line %d: %s must be %s, using the default\n", doc->path, node->line, key, wanted);
	return 0;
}

int toml_has(P3Toml *doc, const char *key)
{
	return doc && toml_find(doc, key) >= 0;
}

int toml_count(P3Toml *doc, const char *key)
{
	TomlNode *node = get(doc, key, NODE_ARRAY, "a list");
	return node ? node->value.number : -1;
}

int toml_int(P3Toml *doc, const char *key, int fallback)
{
	TomlNode *node = get(doc, key, NODE_INT, "a whole number");
	return node ? node->value.number : fallback;
}

int toml_bool(P3Toml *doc, const char *key, int fallback)
{
	TomlNode *node = get(doc, key, NODE_BOOL, "true or false");
	return node ? node->value.number : fallback;
}

u32 toml_float(P3Toml *doc, const char *key, u32 fallback_bits)
{
	TomlNode *node = get(doc, key, NODE_FLOAT, "a number with a decimal point");
	return node ? (u32)node->value.number : fallback_bits;
}

const char *toml_str(P3Toml *doc, const char *key, const char *fallback)
{
	TomlNode *node = get(doc, key, NODE_STRING, "text in quotes");
	return node ? node->value.text : fallback;
}

int _start(int argc, char *argv[])
{
	(void)argc; (void)argv;
	if (RegisterLibraryEntries(&_exp_p3toml)) {
		printf("[p3toml] already loaded\n");
		return MODULE_NO_RESIDENT_END;
	}
	printf("[p3toml] ready\n");
	return MODULE_RESIDENT_END;
}
