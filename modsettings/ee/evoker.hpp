// The folder's icon in the console's Browser: an Evoker, put together from flat shapes seen from the side.
#pragma once
struct Shape { signed char half; u8 shade, points; signed char at[6][2]; };    // half: half its width. Points: right is the muzzle, up is up
static const Shape evoker[] = {
	{ 6, 124, 6, { { -34, 8 }, { 38, 8 }, { 38, 19 }, { 35, 22 }, { -32, 22 }, { -34, 20 } } },       // slide, first: it has the writing
	{ 5, 104, 5, { { -30, 1 }, { 20, 1 }, { 36, 4 }, { 36, 8 }, { -30, 8 } } },                       // frame
	{ 3, 48, 4, { { 38, 12 }, { 41, 12 }, { 41, 18 }, { 38, 18 } } },                                 // muzzle
	{ 5, 104, 4, { { -36, -30 }, { -17, -30 }, { -11, 1 }, { -30, 1 } } },                            // grip
	{ 6, 44, 4, { { -33, -27 }, { -19, -27 }, { -14, -2 }, { -28, -2 } } },                           // its panels
	{ 6, 112, 4, { { -38, -33 }, { -16, -33 }, { -16, -30 }, { -37, -30 } } },                        // magazine
	{ 2, 104, 4, { { -13, -14 }, { 8, -14 }, { 8, -11 }, { -13, -11 } } },                            // trigger guard
	{ 2, 104, 4, { { 8, -14 }, { 11, -11 }, { 13, 1 }, { 10, 1 } } },
	{ 1, 64, 4, { { -4, -8 }, { -2, -8 }, { 1, 1 }, { -3, 1 } } },                                    // trigger
	{ 2, 72, 4, { { -34, 13 }, { -34, 19 }, { -40, 23 }, { -39, 18 } } },                             // hammer
	{ 3, 104, 4, { { -30, 3 }, { -30, 8 }, { -36, 9 }, { -38, 6 } } },                                // tail
	{ 1, 64, 4, { { 31, 22 }, { 35, 22 }, { 35, 25 }, { 33, 25 } } },                                 // sights
	{ 3, 64, 4, { { -31, 22 }, { -27, 22 }, { -28, 25 }, { -31, 25 } } },
};
constexpr int SIDE = 128, BAND = 24;                         // the texture: two bands for the sides of the slide, the rest is plain
SMALL static u16 texel(int x, int y)
{
	static const u8 S[] = { 0x1F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E }, E[] = { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F };
	constexpr u16 PLAIN = 0xFFFF, LINE = 0x8000 | 9 << 10 | 8 << 5 | 8;
	if (y >= 2 * BAND) return PLAIN;
	const bool other = y >= BAND;                               // that side is seen from behind: turn the writing round
	y %= BAND;
	if (x >= 6 && x < 30 && y >= 4 && y < 20 && x % 6 < 2) return LINE;     // grooves
	int in = (other ? 159 - x : x) - 48;                        // the writing: 4 letters with dots, 16 wide each, twice the size
	if (in < 0 || in >= 64 || y < 5 || y >= 19) return PLAIN;
	const int which = in / 16, column = in % 16 / 2, row = (y - 5) / 2;
	if (column < 5) return (which == 1 || which == 2 ? E : S)[row] >> (4 - column) & 1 ? LINE : PLAIN;
	return column == 6 && row == 6 ? LINE : PLAIN;
}
struct Corner { int x, y, z; };
SMALL static void vertex(CardFile &f, Corner c, float nx, float ny, float nz, int shade, int band)
{
	constexpr int SIZE = 290;                                   // 4096 is one unit of the Browser. Down is positive there
	f.half(c.x * SIZE); f.half(-c.y * SIZE - 11000); f.half(c.z * SIZE); f.half(1024);
	f.half((int)(nx * 4096)); f.half((int)(-ny * 4096)); f.half((int)(nz * 4096)); f.half(0);
	f.half(band < 0 ? 2048 : (c.x + 34) * 4095 / 72);
	f.half(band < 0 ? 3000 : (band * BAND + (22 - c.y) * BAND / 14) * 32);
	f.byte(shade); f.byte(shade); f.byte(shade + shade / 16); f.byte(128);
}
// The Browser leaves out what faces away, so the corners go round the same way everywhere, seen from outside.
SMALL static void triangle(CardFile &f, const Corner *c, float nx, float ny, float nz, int shade, int band)
{
	const int ax = c[1].x - c[0].x, ay = c[1].y - c[0].y, az = c[1].z - c[0].z, bx = c[2].x - c[0].x, by = c[2].y - c[0].y, bz = c[2].z - c[0].z;
	const bool turn = (ay * bz - az * by) * nx + (az * bx - ax * bz) * ny + (ax * by - ay * bx) * nz > 0;
	for (int i = 0; i < 3; i++) vertex(f, c[i && turn ? 3 - i : i], nx, ny, nz, shade, band);
}
static bool make_evoker(const char *name)
{
	CardFile f;
	f.begin(name);
	int triangles = 0;
	for (auto &s : evoker) triangles += 4 * s.points - 4;
	f.word(0x00010000); f.word(1); f.word(0x0F); f.real(1); f.word(triangles * 3);     // one shape, a packed texture
	for (auto &s : evoker) {
		const bool slide = &s == evoker;
		for (int side = 1; side >= -1; side -= 2)
			for (int i = 1; i < s.points - 1; i++) {
				const int z = s.half * side;
				const Corner c[] = { { s.at[0][0], s.at[0][1], z }, { s.at[i][0], s.at[i][1], z }, { s.at[i + 1][0], s.at[i + 1][1], z } };
				triangle(f, c, 0, 0, side, s.shade, slide ? side > 0 : -1);
			}
		for (int i = 0; i < s.points; i++) {
			const signed char *a = s.at[i], *b = s.at[(i + 1) % s.points];
			const int x = b[0] - a[0], y = b[1] - a[1];
			float mid_x = 0, mid_y = 0;
			for (int k = 0; k < s.points; k++) { mid_x += s.at[k][0]; mid_y += s.at[k][1]; }
			float nx = y, ny = -x;
			if (nx * (a[0] - mid_x / s.points) + ny * (a[1] - mid_y / s.points) < 0) { nx = -nx; ny = -ny; }    // away from the middle
			float length;
			asm("sqrt.s %0, %1" : "=f"(length) : "f"(nx * nx + ny * ny));
			nx /= length; ny /= length;
			const Corner c[] = { { a[0], a[1], s.half }, { b[0], b[1], s.half }, { b[0], b[1], -s.half }, { a[0], a[1], s.half }, { b[0], b[1], -s.half }, { a[0], a[1], -s.half } };
			triangle(f, c, nx, ny, 0, s.shade, -1);
			triangle(f, c + 3, nx, ny, 0, s.shade, -1);
		}
	}
	f.word(1); f.word(1); f.real(1); f.word(0); f.word(1);      // no movement
	f.word(0); f.word(1); f.real(1); f.real(1);
	for (int writing = 0; writing < 2; writing++) {              // runs of the same color: first how many bytes, then the bytes
		u32 bytes = 0;
		for (int i = 0; i < SIDE * SIDE; ) {
			const u16 color = texel(i % SIDE, i / SIDE);
			int n = 1;
			while (i + n < SIDE * SIDE && texel((i + n) % SIDE, (i + n) / SIDE) == color) n++;
			if (writing) { f.half(n); f.half(color); }
			bytes += 4; i += n;
		}
		if (!writing) f.word(bytes);
	}
	return f.end();
}
