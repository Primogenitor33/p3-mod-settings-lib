#include "toml.hpp"

constexpr int MAX_NODES = 0x7fff;
constexpr int MAX_LINES = 0xffff;

static int fail(P3Toml *doc, const char *error)
{
	if (!doc->error) doc->error = error;
	return -1;
}

static int is_digit(int c) { return c >= '0' && c <= '9'; }

static int is_bare(int c)
{
	return is_digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-';
}

static int is_control(int c) { return (c >= 0 && c < ' ' && c != '\t') || c == 127; }

static int digit_value(int c)
{
	if (is_digit(c)) return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return 99;
}

static void skip_blank(P3Toml *doc)
{
	while (*doc->pos == ' ' || *doc->pos == '\t') doc->pos++;
}

static void skip_comment(P3Toml *doc)
{
	if (*doc->pos != '#') return;
	while (!is_control(*(unsigned char *)doc->pos)) doc->pos++;
}

static int skip_newline(P3Toml *doc)
{
	if (doc->pos[0] == '\r' && doc->pos[1] == '\n') doc->pos++;
	if (*doc->pos != '\n') return 0;
	doc->pos++;
	doc->line++;
	return 1;
}

static int end_of_line(P3Toml *doc)
{
	skip_blank(doc);
	skip_comment(doc);
	if (doc->pos == doc->end || skip_newline(doc)) return 0;
	return fail(doc, "unexpected text after the value");
}

static int same_name(const TomlNode *node, const char *name, int len)
{
	int i;
	if (node->name_len != len) return 0;
	for (i = 0; i < len; i++)
		if (node->name[i] != name[i]) return 0;
	return 1;
}

int toml_child(P3Toml *doc, int parent, const char *name, int len)
{
	int i, index = 0;
	if (doc->nodes[parent].type == NODE_ARRAY) {
		if (!len || len > 5) return -1;
		for (i = 0; i < len; i++) {
			if (!is_digit(name[i])) return -1;
			index = index * 10 + name[i] - '0';
		}
		for (i = parent + 1; i < doc->count; i++)
			if (doc->nodes[i].parent == parent && !index--) return i;
		return -1;
	}
	for (i = 1; i < doc->count; i++)
		if (doc->nodes[i].parent == parent && same_name(&doc->nodes[i], name, len)) return i;
	return -1;
}

static int add_node(P3Toml *doc, int parent, char *name, int len, int type, int flags)
{
	TomlNode *node;
	if (doc->count >= doc->max) return fail(doc, "too many settings");
	node = &doc->nodes[doc->count];
	node->name = name;
	node->name_len = len;
	node->from = node->to = 0;
	node->value.number = 0;
	node->parent = parent;
	node->line = doc->line;
	node->type = type;
	node->flags = flags;
	return doc->count++;
}

static int parse_name(P3Toml *doc, char **name)
{
	int len, quote = *doc->pos;
	if (quote != '"' && quote != '\'') {
		*name = doc->pos;
		while (is_bare(*doc->pos)) doc->pos++;
		len = doc->pos - *name;
		return len ? len : fail(doc, "expected a name");
	}
	*name = ++doc->pos;
	while (*doc->pos != quote) {
		if (is_control(*(unsigned char *)doc->pos)) return fail(doc, "quoted name is not closed");
		if (*doc->pos == '.' || *doc->pos == '\\') return fail(doc, "quoted names with a dot or a backslash are not supported");
		doc->pos++;
	}
	len = doc->pos++ - *name;
	return len ? len : fail(doc, "empty names are not supported");
}

static int next_name(P3Toml *doc)
{
	skip_blank(doc);
	if (*doc->pos != '.') return 0;
	doc->pos++;
	skip_blank(doc);
	return 1;
}

static int parse_header(P3Toml *doc)
{
	int len, node, more, table = 0;
	char *name;
	doc->pos++;
	if (*doc->pos == '[') return fail(doc, "arrays of tables are not supported");
	skip_blank(doc);
	do {
		len = parse_name(doc, &name);
		if (len < 0) return -1;
		more = next_name(doc);
		node = toml_child(doc, table, name, len);
		if (node < 0) {
			node = add_node(doc, table, name, len, NODE_TABLE, more ? 0 : NODE_DEFINED);
			if (node < 0) return -1;
		} else if (doc->nodes[node].type != NODE_TABLE)
			return fail(doc, "this name already holds a value");
		else if (!more) {
			if (doc->nodes[node].flags & (NODE_DEFINED | NODE_DOTTED)) return fail(doc, "this table is already defined");
			doc->nodes[node].flags |= NODE_DEFINED;
		}
		table = node;
	} while (more);
	if (*doc->pos != ']') return fail(doc, "expected ] after the table name");
	doc->pos++;
	return end_of_line(doc) < 0 ? -1 : table;
}

static int put_utf8(char *out, u32 code)
{
	if (code < 0x80) { out[0] = code; return 1; }
	if (code < 0x800) { out[0] = 0xc0 | code >> 6; out[1] = 0x80 | (code & 63); return 2; }
	if (code < 0x10000) { out[0] = 0xe0 | code >> 12; out[1] = 0x80 | (code >> 6 & 63); out[2] = 0x80 | (code & 63); return 3; }
	out[0] = 0xf0 | code >> 18; out[1] = 0x80 | (code >> 12 & 63); out[2] = 0x80 | (code >> 6 & 63); out[3] = 0x80 | (code & 63);
	return 4;
}

static int parse_escape(P3Toml *doc, char *out)
{
	static const char from[] = "btnfr\"\\", to[] = "\b\t\n\f\r\"\\";
	int i, digits, c = *doc->pos++;
	u32 code = 0;
	for (i = 0; from[i]; i++)
		if (from[i] == c) { *out = to[i]; return 1; }
	if (c != 'u' && c != 'U') return fail(doc, "unknown escape in a string");
	for (digits = c == 'u' ? 4 : 8; digits; digits--, doc->pos++) {
		i = digit_value(*doc->pos);
		if (i > 15) return fail(doc, "bad \\u escape in a string");
		code = code << 4 | i;
	}
	if (!code) return fail(doc, "strings cannot hold a zero byte");
	if (code > 0x10ffff || (code >= 0xd800 && code < 0xe000)) return fail(doc, "bad \\u escape in a string");
	return put_utf8(out, code);
}

static int parse_string(P3Toml *doc, int node)
{
	int len, quote = *doc->pos++;
	char *out = doc->pos;
	if (doc->pos[0] == quote && doc->pos[1] == quote) return fail(doc, "multi-line strings are not supported");
	doc->nodes[node].type = NODE_STRING;
	doc->nodes[node].value.text = out;
	while (*doc->pos != quote) {
		if (is_control(*(unsigned char *)doc->pos)) return fail(doc, "string is not closed");
		if (*doc->pos == '\\' && quote == '"') {
			doc->pos++;
			len = parse_escape(doc, out);
			if (len < 0) return -1;
			out += len;
		} else
			*out++ = *doc->pos++;
	}
	doc->pos++;
	*out = 0;
	return 0;
}

static int ends_value(int c)
{
	return !c || c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',' || c == ']' || c == '#';
}

static int read_digits(P3Toml *doc, int base, u32 *value)
{
	int count = 0, digit;
	u32 limit = 0xffffffff / base;
	*value = 0;
	for (;;) {
		digit = digit_value(*doc->pos);
		if (digit >= base) return fail(doc, count ? "bad digit in a number" : "expected a value");
		if (*value > limit || *value * base > 0xffffffff - digit) return fail(doc, "number does not fit in 32 bits");
		*value = *value * base + digit;
		count++;
		doc->pos++;
		if (*doc->pos == '_') doc->pos++;
		else if (ends_value(*doc->pos)) return count;
	}
}

static u32 scale_float(u32 mantissa, int power, int negative)
{
	int exponent = 31;
	u32 sign = negative ? 0x80000000 : 0;
	if (!mantissa) return sign;
	for (; !(mantissa & 0x80000000); exponent--) mantissa <<= 1;
	for (; power > 0; power--) {
		mantissa = ((unsigned long long)mantissa * 0xa0000000u) >> 32;
		exponent += 4;
		if (!(mantissa & 0x80000000)) { mantissa <<= 1; exponent--; }
		if (exponent > 200) return sign | 0x7f800000;
	}
	for (; power < 0; power++) {
		mantissa = ((unsigned long long)mantissa * 0xcccccccdu) >> 32;
		exponent -= 3;
		if (!(mantissa & 0x80000000)) { mantissa <<= 1; exponent--; }
		if (exponent < -200) return sign;
	}
	mantissa = (mantissa >> 8) + (mantissa >> 7 & 1);
	if (mantissa >> 24) { mantissa >>= 1; exponent++; }
	if (exponent > 127) return sign | 0x7f800000;
	if (exponent < -126) return sign;
	return sign | (u32)(exponent + 127) << 23 | (mantissa & 0x7fffff);
}

static int whole_digits(char *out, u32 value)
{
	char digits[10];
	int count = 0, i;
	do digits[count++] = '0' + value % 10; while (value /= 10);
	for (i = 0; i < count; i++) out[i] = digits[count - 1 - i];
	return count;
}

int toml_format_int(char *out, int value)
{
	int len = 0;
	if (value < 0) out[len++] = '-';
	len += whole_digits(out + len, value < 0 ? -(u32)value : (u32)value);
	out[len] = 0;
	return len;
}

static u32 shortest_digits(u32 bits, int *power)
{
	static const int nudges[] = { 0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6 };
	u32 mantissa = (bits << 8) | 0x80000000, value, unit;
	int exponent = (int)(bits >> 23 & 255) - 127, i;
	*power = 0;
	while (exponent > 29) {
		mantissa = ((unsigned long long)mantissa * 0xcccccccdu) >> 32;
		exponent -= 3;
		if (!(mantissa & 0x80000000)) { mantissa <<= 1; exponent--; }
		++*power;
	}
	while (exponent < 26) {
		mantissa = ((unsigned long long)mantissa * 0xa0000000u) >> 32;
		exponent += 4;
		if (!(mantissa & 0x80000000)) { mantissa <<= 1; exponent--; }
		--*power;
	}
	mantissa = (mantissa >> (31 - exponent)) + (mantissa >> (30 - exponent) & 1);
	for (unit = 1000000000; unit > 1; unit /= 10) {
		value = (mantissa + unit / 2) / unit;
		for (i = 0; i < 3 && value; i++)
			if (scale_float((value + nudges[i]) * unit, *power, 0) == (bits & 0x7fffffff)) return (value + nudges[i]) * unit;
	}
	for (i = 0; i < (int)(sizeof(nudges) / sizeof(nudges[0])); i++)
		if (scale_float(mantissa + nudges[i], *power, 0) == (bits & 0x7fffffff)) return mantissa + nudges[i];
	return 0;
}

int toml_format_float(char *out, u32 bits)
{
	char digits[10];
	int power, count, point, i, len = 0;
	u32 value;
	if ((bits & 0x7f800000) == 0x7f800000) return -1;
	if (bits >> 31) out[len++] = '-';
	if (!(bits & 0x7f800000)) {
		out[len] = '0'; out[len + 1] = '.'; out[len + 2] = '0'; out[len + 3] = 0;
		return len + 3;
	}
	value = shortest_digits(bits, &power);
	if (!value) return -1;
	for (; value % 10 == 0; value /= 10) power++;
	count = whole_digits(digits, value);
	point = count + power;
	if (point > 9 || point < -3) {
		out[len++] = digits[0];
		out[len++] = '.';
		if (count == 1) out[len++] = '0';
		for (i = 1; i < count; i++) out[len++] = digits[i];
		out[len++] = 'e';
		return len + toml_format_int(out + len, point - 1);
	}
	if (point <= 0) {
		out[len++] = '0';
		out[len++] = '.';
		for (i = point; i < 0; i++) out[len++] = '0';
	}
	for (i = 0; i < count; i++) {
		if (i == point && i) out[len++] = '.';
		out[len++] = digits[i];
	}
	for (; i < point; i++) out[len++] = '0';
	if (count <= point) { out[len++] = '.'; out[len++] = '0'; }
	out[len] = 0;
	return len;
}

static int float_digits(P3Toml *doc, u32 *mantissa, int *dropped)
{
	int count = 0;
	*dropped = 0;
	for (;;) {
		if (!is_digit(*doc->pos)) return fail(doc, "bad digit in a number");
		if (*mantissa < 100000000) *mantissa = *mantissa * 10 + *doc->pos - '0';
		else ++*dropped;
		count++;
		doc->pos++;
		if (*doc->pos == '_') doc->pos++;
		else if (!is_digit(*doc->pos)) return count;
	}
}

static int parse_float(P3Toml *doc, int node, int negative)
{
	u32 mantissa = 0, bits;
	int count, dropped, power, shift = 0, minus = 0;
	if (float_digits(doc, &mantissa, &power) < 0) return -1;
	if (*doc->pos == '.') {
		doc->pos++;
		count = float_digits(doc, &mantissa, &dropped);
		if (count < 0) return -1;
		power += dropped - count;
	}
	if (*doc->pos == 'e' || *doc->pos == 'E') {
		doc->pos++;
		if (*doc->pos == '+' || *doc->pos == '-') minus = *doc->pos++ == '-';
		for (;;) {
			if (!is_digit(*doc->pos)) return fail(doc, "bad exponent in a number");
			if (shift < 10000) shift = shift * 10 + *doc->pos - '0';
			doc->pos++;
			if (*doc->pos == '_') doc->pos++;
			else if (!is_digit(*doc->pos)) break;
		}
	}
	if (!ends_value(*doc->pos)) return fail(doc, "bad digit in a number");
	bits = scale_float(mantissa, power + (minus ? -shift : shift), negative);
	if ((bits & 0x7fffffff) == 0x7f800000) return fail(doc, "number is too large");
	doc->nodes[node].type = NODE_FLOAT;
	doc->nodes[node].value.number = bits;
	return 0;
}

static int parse_number(P3Toml *doc, int node)
{
	char *look;
	int base = 10, is_float = 0, negative = *doc->pos == '-', sign = negative || *doc->pos == '+';
	u32 value;
	if (sign) doc->pos++;
	if ((doc->pos[0] == 'i' && doc->pos[1] == 'n' && doc->pos[2] == 'f') || (doc->pos[0] == 'n' && doc->pos[1] == 'a' && doc->pos[2] == 'n')) return fail(doc, "inf and nan are not supported");
	if (!is_digit(*doc->pos)) return fail(doc, "expected a value");
	if (*doc->pos == '0' && doc->pos[1] == 'x') base = 16;
	if (*doc->pos == '0' && doc->pos[1] == 'o') base = 8;
	if (*doc->pos == '0' && doc->pos[1] == 'b') base = 2;
	if (base != 10) {
		if (sign) return fail(doc, "only plain numbers can have a sign");
		doc->pos += 2;
		if (read_digits(doc, base, &value) < 0) return -1;
	} else {
		for (look = doc->pos; !ends_value(*look); look++) {
			if (*look == ':' || (*look == '-' && is_digit(look[-1]))) return fail(doc, "dates and times are not supported");
			if (*look == '.' || *look == 'e' || *look == 'E') is_float = 1;
		}
		if (*doc->pos == '0' && (is_digit(doc->pos[1]) || doc->pos[1] == '_')) return fail(doc, "numbers cannot start with a zero");
		if (is_float) return parse_float(doc, node, negative);
		if (read_digits(doc, 10, &value) < 0) return -1;
		if (value > 0x7fffffffu + negative) return fail(doc, "number does not fit in 32 bits");
		if (negative) value = -value;
	}
	doc->nodes[node].type = NODE_INT;
	doc->nodes[node].value.number = value;
	return 0;
}

static int parse_word(P3Toml *doc, int node, const char *word, int value)
{
	while (*word)
		if (*doc->pos++ != *word++) return fail(doc, "expected a value");
	if (!ends_value(*doc->pos)) return fail(doc, "expected a value");
	doc->nodes[node].type = NODE_BOOL;
	doc->nodes[node].value.number = value;
	return 0;
}

static int parse_value(P3Toml *doc, int node)
{
	switch (*doc->pos) {
	case '"':
	case '\'': return parse_string(doc, node);
	case 't': return parse_word(doc, node, "true", 1);
	case 'f': return parse_word(doc, node, "false", 0);
	case '{': return fail(doc, "inline tables are not supported");
	case '[': return fail(doc, "arrays inside arrays are not supported");
	}
	return parse_number(doc, node);
}

static int parse_scalar(P3Toml *doc, int node)
{
	int from = doc->pos - doc->text;
	if (parse_value(doc, node) < 0) return -1;
	doc->nodes[node].from = from;
	doc->nodes[node].to = doc->pos - doc->text;
	return 0;
}

static int skip_lines(P3Toml *doc)
{
	do {
		skip_blank(doc);
		skip_comment(doc);
	} while (skip_newline(doc));
	return *doc->pos;
}

static int parse_array(P3Toml *doc, int node)
{
	int item, size = 0;
	doc->pos++;
	doc->nodes[node].type = NODE_ARRAY;
	while (skip_lines(doc) != ']') {
		if (doc->pos == doc->end) return fail(doc, "array is not closed");
		item = add_node(doc, node, doc->end, 0, NODE_INT, 0);
		if (item < 0 || parse_scalar(doc, item) < 0) return -1;
		size++;
		if (skip_lines(doc) == ',') doc->pos++;
		else if (*doc->pos != ']') return fail(doc, "expected , or ] in the array");
	}
	doc->pos++;
	doc->nodes[node].value.number = size;
	return 0;
}

static int parse_setting(P3Toml *doc, int table)
{
	int len, node, more;
	char *name;
	do {
		len = parse_name(doc, &name);
		if (len < 0) return -1;
		more = next_name(doc);
		node = toml_child(doc, table, name, len);
		if (more && node >= 0) {
			if (doc->nodes[node].type != NODE_TABLE) return fail(doc, "this name already holds a value");
			if (doc->nodes[node].flags & NODE_DEFINED) return fail(doc, "this table is already defined");
			doc->nodes[node].flags |= NODE_DOTTED;
		} else if (node >= 0)
			return fail(doc, "this name is already set");
		else {
			node = add_node(doc, table, name, len, NODE_TABLE, NODE_DOTTED);
			if (node < 0) return -1;
		}
		table = node;
	} while (more);
	if (*doc->pos != '=') return fail(doc, "expected = after the name");
	doc->pos++;
	skip_blank(doc);
	doc->nodes[node].flags = 0;
	if ((*doc->pos == '[' ? parse_array(doc, node) : parse_scalar(doc, node)) < 0) return -1;
	return end_of_line(doc);
}

int toml_node_limit(const char *text, int size)
{
	int count = 1;
	for (; size > 0; size--, text++)
		if (*text == '=' || *text == '.' || *text == ',' || *text == '[') count++;
	return count > MAX_NODES ? MAX_NODES : count;
}

int toml_parse(P3Toml *doc, char *text, int size)
{
	int i, table = 0;
	doc->text = text;
	doc->pos = text;
	doc->end = text + size;
	*doc->end = 0;
	doc->line = 1;
	doc->count = 0;
	doc->error = 0;
	add_node(doc, -1, doc->end, 0, NODE_TABLE, NODE_DEFINED);
	if (size >= 3 && (u8)text[0] == 0xef && (u8)text[1] == 0xbb && (u8)text[2] == 0xbf) doc->pos += 3;
	while (skip_lines(doc) || doc->pos != doc->end) {
		if (doc->line > MAX_LINES) return fail(doc, "file is too long");
		if (*doc->pos == '[') {
			if (doc->count == 1) doc->nodes[0].to = doc->pos - text;
			table = parse_header(doc);
			if (table < 0) return -1;
		} else if (parse_setting(doc, table) < 0)
			return -1;
		doc->nodes[table].to = doc->pos - text;
	}
	if (doc->count == 1) doc->nodes[0].to = size;
	for (i = 1; i < doc->count; i++) doc->nodes[i].name[doc->nodes[i].name_len] = 0;
	return 0;
}

int toml_find(P3Toml *doc, const char *key)
{
	int len, node = 0;
	for (;;) {
		if (doc->nodes[node].type != NODE_TABLE && doc->nodes[node].type != NODE_ARRAY) return -1;
		for (len = 0; key[len] && key[len] != '.'; len++) ;
		node = toml_child(doc, node, key, len);
		if (node < 0 || !key[len]) return node;
		key += len + 1;
	}
}
