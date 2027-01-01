#include "iop.hpp"
#include "file.hpp"

extern irx_export_table p3toml_exports;

static P3Toml *report(const char *path, const char *problem)
{
	printf("[p3toml] %s: %s, using defaults\n", path, problem);
	return nullptr;
}

void toml_free(P3Toml *doc)
{
	if (!doc) return;
	FreeSysMemory(doc->text);
	FreeSysMemory(doc);
}

P3Toml *toml_load(const char *path, char *text, int size)
{
	const int room = toml_node_limit(text, size);
	auto *doc = static_cast<P3Toml *>(AllocSysMemory(ALLOC_LAST, sizeof(P3Toml) + room * sizeof(TomlNode), nullptr));
	if (!doc) {
		FreeSysMemory(text);
		return nullptr;
	}
	doc->path = path;
	doc->max = room;
	doc->nodes = reinterpret_cast<TomlNode *>(doc + 1);
	toml_parse(doc, text, size);
	return doc;
}

P3Toml *toml_open(const char *path)
{
	char *text;
	file_finish(path);
	const int size = file_read(path, 0, &text);
	if (size < 0) return report(path, file_problem(size));
	P3Toml *doc = toml_load(path, text, size);
	if (!doc) return report(path, file_problem(FILE_NO_MEMORY));
	if (!doc->error) return doc;
	printf("[p3toml] %s line %d: %s, using defaults\n", path, doc->line, doc->error);
	toml_free(doc);
	return nullptr;
}

void toml_close(P3Toml *doc)
{
	if (!doc) return;
	for (int i = 1; i < doc->count; i++) {
		const TomlNode &node = doc->nodes[i];
		if (node.type != NODE_TABLE && node.name_len && !(node.flags & NODE_USED))
			printf("[p3toml] %s line %d: %s is not a known setting\n", doc->path, node.line, node.name);
	}
	toml_free(doc);
}

static const TomlNode *get(P3Toml *doc, const char *key, int type, const char *wanted)
{
	const int i = doc ? toml_find(doc, key) : -1;
	if (i < 0) return nullptr;
	TomlNode &node = doc->nodes[i];
	node.flags |= NODE_USED;
	if (node.parent > 0 && doc->nodes[node.parent].type == NODE_ARRAY) doc->nodes[node.parent].flags |= NODE_USED;
	if (node.type == type) return &node;
	printf("[p3toml] %s line %d: %s must be %s, using the default\n", doc->path, node.line, key, wanted);
	return nullptr;
}

int toml_has(P3Toml *doc, const char *key)
{
	return doc && toml_find(doc, key) >= 0;
}

int toml_type(P3Toml *doc, const char *key)
{
	const int i = doc ? toml_find(doc, key) : -1;
	return i < 0 ? TOML_NONE : doc->nodes[i].type + 1;
}

int toml_count(P3Toml *doc, const char *key)
{
	const TomlNode *node = get(doc, key, NODE_ARRAY, "a list");
	return node ? node->value.number : -1;
}

int toml_int(P3Toml *doc, const char *key, int fallback)
{
	const TomlNode *node = get(doc, key, NODE_INT, "a whole number");
	return node ? node->value.number : fallback;
}

int toml_bool(P3Toml *doc, const char *key, int fallback)
{
	const TomlNode *node = get(doc, key, NODE_BOOL, "true or false");
	return node ? node->value.number : fallback;
}

u32 toml_float(P3Toml *doc, const char *key, u32 fallback_bits)
{
	const TomlNode *node = get(doc, key, NODE_FLOAT, "a number with a decimal point");
	return node ? static_cast<u32>(node->value.number) : fallback_bits;
}

const char *toml_str(P3Toml *doc, const char *key, const char *fallback)
{
	const TomlNode *node = get(doc, key, NODE_STRING, "text in quotes");
	return node ? node->value.text : fallback;
}

IRXME_PLUGIN("p3toml", 1, 0)
{
	if (RegisterLibraryEntries(&p3toml_exports)) {
		printf("[p3toml] already loaded\n");
		return MODULE_NO_RESIDENT_END;
	}
	printf("[p3toml] ready\n");
	return MODULE_RESIDENT_END;
}
