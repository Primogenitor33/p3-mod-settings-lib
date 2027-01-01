#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../p3toml/toml.hpp"

static void put_text(const char *text)
{
	for (; *text; text++) printf("%02x", (unsigned char)*text);
}

static void put_key(P3Toml *doc, int i)
{
	int index = 0, k, parent = doc->nodes[i].parent;
	if (parent > 0) { put_key(doc, parent); printf("."); }
	if (parent > 0 && doc->nodes[parent].type == NODE_ARRAY) {
		for (k = parent + 1; k < i; k++) index += doc->nodes[k].parent == parent;
		printf("%d", index);
	} else
		printf("%s", doc->nodes[i].name);
}

static void dump(const char *path)
{
	int size, i, bad;
	static char file[1 << 20];
	char *text;
	P3Toml doc;
	FILE *f = fopen(path, "rb");
	size = fread(file, 1, sizeof(file), f);
	fclose(f);
	text = static_cast<char *>(malloc(size + 1));
	memcpy(text, file, size);
	doc.max = toml_node_limit(text, size);
	doc.nodes = static_cast<TomlNode *>(malloc(doc.max * sizeof(TomlNode)));
	bad = toml_parse(&doc, text, size) < 0;
	if (bad) printf("ERROR %d %s\n", doc.line, doc.error);
	for (i = 1; !bad && i < doc.count; i++) {
		TomlNode *n = &doc.nodes[i];
		put_key(&doc, i);
		printf(" %d ", n->type);
		if (n->type == NODE_STRING) put_text(n->value.text);
		else printf("%d", n->value.number);
		printf("\n");
	}
	free(doc.nodes);
	free(text);
	printf("---\n");
}

int main(int argc, char **argv)
{
	int i;
	for (i = 1; i < argc; i++) dump(argv[i]);
	return 0;
}
