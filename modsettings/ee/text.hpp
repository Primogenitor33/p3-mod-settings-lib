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
// most: how wide it may be, 0 for no limit. Longer ones are drawn narrower.
static void text(int x, int y, u32 color, const char *s, int most = 0)
{
	if (!s) return;
	const int wide = most ? width(s) : 0;
	draw_text(x, y, 1, color, WHITE_TEXT, 1, s, 0, wide > most ? WIDTH * most / wide : WIDTH);
}
static void middle(int x, int y, int most, u32 color, const char *s)
{
	const int w = width(s);
	text(x - (w > most ? most : w) / 2, y, color, s, most);
}
