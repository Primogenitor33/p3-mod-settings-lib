// Draws shapes with soft sides, and text in the color and width it should have.
#pragma once
struct Vertex { float x, y, z, unused, u, v, near, unused_2, r, g, b, a, unused_3[4]; };
static_assert(sizeof(Vertex) == 64);
constexpr int TRIANGLE_STRIP = 4;                             // as the game's library counts them
alignas(16) static Vertex vertices[4];
static int vertex_count;
static float ink_r, ink_g, ink_b, ink_a, ink_z;
static void ink(u32 color, float z)
{
	draw_box(color, z, 0, 0, 0, 0);                           // nothing to see, but it prepares everything for what follows
	ink_r = color >> 24; ink_g = color >> 16 & 255; ink_b = color >> 8 & 255; ink_a = color & 255;
	ink_z = IRXME_VARIABLE(float, 0x00960088) - z;
}
static void vertex(float x, float y, float solid)
{
	Vertex &v = vertices[vertex_count++];
	v.x = x; v.y = y; v.z = ink_z; v.near = 1; v.r = ink_r; v.g = ink_g; v.b = ink_b; v.a = ink_a * solid;
}
extern "C" int draw_shapes(int kind, const Vertex *, int count);       // the game has its address in a variable
IRXME_THUNK_(draw_shapes, " lui $25, 0x0096\n lw $25, 0x00A0($25)\n");
static void strip(float x1, float y1, float a1, float x2, float y2, float a2, float x3, float y3, float a3, float x4, float y4, float a4)
{
	vertex(x1, y1, a1); vertex(x2, y2, a2); vertex(x3, y3, a3); vertex(x4, y4, a4);
	draw_shapes(TRIANGLE_STRIP, vertices, 4);
	vertex_count = 0;
}
// Flat above and below, with straight sides: from left and right at the top to left_end and right_end at the bottom. Slanted sides
// are soft, and with ABOVE and BELOW the top and the bottom.
enum { ABOVE = 64, BELOW = 128 };
static void shape(float left, float right, float left_end, float right_end, float top, float bottom, u32 color, float z, int soft)
{
	constexpr float EDGE = 0.4f;
	const float l = left == left_end ? 0 : EDGE, r = right == right_end ? 0 : EDGE;
	ink(color, z);
	if (soft & ABOVE) { strip(left + l, top - EDGE, 0, right - r, top - EDGE, 0, left + l, top + EDGE, 1, right - r, top + EDGE, 1); top += EDGE; }
	if (soft & BELOW) { bottom -= EDGE; strip(left_end + l, bottom, 1, right_end - r, bottom, 1, left_end + l, bottom + 2 * EDGE, 0, right_end - r, bottom + 2 * EDGE, 0); }
	strip(left + l, top, 1, right - r, top, 1, left_end + l, bottom, 1, right_end - r, bottom, 1);
	if (l) strip(left - l, top, 0, left + l, top, 1, left_end - l, bottom, 0, left_end + l, bottom, 1);
	if (r) strip(right - r, top, 1, right + r, top, 0, right_end - r, bottom, 1, right_end + r, bottom, 0);
}

// ---- text --------------------------------------------------------------------------------------
// It is the game's own, so a mod that changes its font changes this, too.
constexpr u32 FONT = 0x0095AD10;                              // the font of these texts: at 16 how wide its letters are
constexpr int SIZE = 28, WIDTH = 120, WHITE_TEXT = 8;         // 28 high and 28 * 120 / 128 wide. The color is mixed with the style's, so that is white
// How wide the game will draw it, with the distances it uses.
static int width(const char *s)
{
	const u32 table = IRXME_VARIABLE(u32, FONT + 16);
	int x = 0;
	for (; table && *s; s++) {
		const int c = u8(*s), letter = c == ' ' ? 503 : c - ' ';
		if (c < ' ' || c > '~') { x += SIZE / 2; continue; }       // a special one: about
		const signed char *w = reinterpret_cast<const signed char *>(table + 2 * letter);
		x += (w[1] - w[0] + (letter < 454 ? 2 : 3) + (c == '!' || c == '1' ? 4 : 0)) * SIZE / 32 * WIDTH / 128;
	}
	return x;
}
// The game can draw a text narrower, but then it doesn't make the empty space to the left of a letter smaller, and it rounds each
// distance down, so the letters stand unevenly. Here the game makes and draws the letters, and we say where they go.
struct Char {
	u16 code; u8 unused[2];
	int x, y, step;                                           // x and y in 1/16 and 1/8
	u32 color; u8 font, unused_2[3], wide, high, unused_3[14];
	Char *next;
};
struct Line { u32 unused; int x, y; u32 unused_2[2]; float z; u32 unused_3; Char *first; };
static_assert(sizeof(Char) == 44 && __builtin_offsetof(Char, wide) == 24 && __builtin_offsetof(Char, next) == 40);
static_assert(__builtin_offsetof(Line, z) == 20 && __builtin_offsetof(Line, first) == 28);
IRXME_FUNCTION(Line *, make_line, 0x003B0970, const char *text, int font, int style, int, int);
IRXME_FUNCTION(void, draw_line, 0x003B1360, Line *, int, int);
IRXME_FUNCTION(void, free_line, 0x003B0030, Line *);
// In points of its picture, which is 32 wide: where a letter begins, and how far it is to the next one.
struct Space { int from, step; };
static Space space(const Char &c, int last)
{
	const int special = c.code - 0x8080, letter = c.code == ' ' ? 503 : c.code < 128 ? c.code - ' ' : (special & 0xFF00) / 2 + (special & 0x7F);
	const signed char *w = reinterpret_cast<const signed char *>(IRXME_VARIABLE(u32, FONT + 16) + 2 * letter);
	if (letter < 0 || 2 * letter >= IRXME_VARIABLE(int, FONT + 8) || !w[1]) return { 0, 32 };
	const bool thin = c.code == '!' || c.code == '1', round = c.code == 'a' || c.code == 'e' || c.code == 'o' || c.code == 'u';
	const int closer = !round ? 0 : last == 'T' ? 3 : last == 'Y' ? 2 : 0;
	return { w[0] - (thin ? 2 : 0) + closer, w[1] - w[0] + (letter < 454 ? 2 : 3) + (thin ? 4 : 0) - closer };
}
static void narrow_text(int x, int y, u32 color, const char *s, int most, bool centered)
{
	volatile u16 &mode = IRXME_VARIABLE(u16, 0x007CD500);
	mode = (mode | 1) & ~2;                                   // as draw_text does it: each letter has its own width
	Line *const line = make_line(s, 1, WHITE_TEXT, 0, 0);
	mode = (mode & ~1) | 2;
	if (!line) return;
	int all = 0, last = 0;
	for (const Char *c = line->first; c; last = c->code, c = c->next) all += space(*c, last).step;
	int wide = all ? most * 32 / all : 0;
	if (wide > SIZE * WIDTH / 128) wide = SIZE * WIDTH / 128;
	if (wide < 1) wide = 1;
	line->x = 16 * x - (centered ? all * wide / 4 : 0);
	line->y = 8 * y;
	line->z = 1;
	int at = last = 0;
	for (Char *c = line->first; c; last = c->code, c = c->next) {
		const Space p = space(*c, last);
		c->x = (at - p.from) * wide / 2;
		c->step = 0;
		c->wide = wide;
		c->color = color;
		at += p.step;
	}
	draw_line(line, 1, 0);
	free_line(line);
}
// most: how wide it may be, 0 for no limit. Longer ones are drawn narrower.
static void text(int x, int y, u32 color, const char *s, int most = 0)
{
	if (!s) return;
	if (most && width(s) > most) narrow_text(x, y, color, s, most, false);
	else draw_text(x, y, 1, color, WHITE_TEXT, 1, s, 0, WIDTH);
}
static void middle(int x, int y, int most, u32 color, const char *s)
{
	const int w = width(s);
	if (w > most) narrow_text(x, y, color, s, most, true);
	else text(x - w / 2, y, color, s);
}
