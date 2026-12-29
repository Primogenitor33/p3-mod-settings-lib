#ifndef TOML_H
#define TOML_H
#include <p3toml.h>

enum { NODE_TABLE, NODE_ARRAY, NODE_STRING, NODE_INT, NODE_BOOL, NODE_FLOAT };
enum { NODE_DEFINED = 1, NODE_DOTTED = 2, NODE_USED = 4 };

typedef struct TomlNode {
	char *name;
	union { int number; const char *text; } value;
	short parent;
	unsigned short name_len;
	unsigned short line;
	u8 type;
	u8 flags;
	unsigned short from;
	unsigned short to;
} TomlNode;

struct P3Toml {
	const char *path;
	const char *error;
	char *text;
	char *pos;
	char *end;
	int line;
	int count;
	int max;
	TomlNode *nodes;
};

int toml_node_limit(const char *text, int size);
int toml_parse(P3Toml *doc, char *text, int size);
int toml_find(P3Toml *doc, const char *key);
int toml_child(P3Toml *doc, int parent, const char *name, int len);
int toml_format_int(char *out, int value);
int toml_format_float(char *out, u32 bits);
#endif
