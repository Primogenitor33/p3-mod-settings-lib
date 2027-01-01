// The page in the game, and the moments when a playthrough begins, is loaded or saved.
#pragma GCC optimize("Os")                                // small: other mods have their code right behind, from 0xA58000
#include <irxme_ee.hpp>
#include "../../include/p3settings.hpp"
#include "../link.hpp"
using namespace p3s;

IRXME_EE_ADDRESS(0x00A50000)

IRXME_SHARED(Link, link);
// main.cpp hooks this: link.event says what happened. When it returns, the values are in place.
IRXME_EXPORT __attribute__((noinline, noclone)) void tell() { asm volatile("nop\n nop\n nop\n nop"); }

// ---- the game --------------------------------------------------------------------------------
// The library's bridges to the game's functions are 124 bytes each. These do the same, but share all except the address.
asm(".pushsection .text\n .set push\n .set noreorder\n .set noat\nto_the_game:\n"
	" move $24, $sp\n addiu $sp, $sp, -96\n li $15, -16\n and $sp, $sp, $15\n sd $31, 64($sp)\n sd $24, 72($sp)\n"
	IRXME_CP_(0) IRXME_CP_(8) IRXME_CP_(16) IRXME_CP_(24) IRXME_CP_(32) IRXME_CP_(40) IRXME_CP_(48) IRXME_CP_(56)
	" jalr $25\n nop\n ld $31, 64($sp)\n ld $24, 72($sp)\n jr $31\n move $sp, $24\n .set pop\n .popsection\n");
#undef IRXME_THUNK_
#define IRXME_THUNK_(name, load) \
	asm(".pushsection .text\n .set push\n .set noreorder\n .set noat\n .globl " #name "\n .type " #name ", @function\n" #name ":\n" \
	load " j to_the_game\n nop\n .set pop\n .popsection\n")
IRXME_FUNCTION(int, draw_text, 0x003B32D0, int x, int y, float z, u32 color, int style, int font, const char *text, int flags, int wide);
IRXME_FUNCTION(void, draw_box, 0x00113A30, u32 color, float z, float x, float y, int w, int h);     // color: RRGGBBAA
IRXME_FUNCTION(void, draw_sprite, 0x001159F0, int, u32 sheet, int sprite, int clear, float x, float y, float z);    // clear: 0 is solid
IRXME_FUNCTION(void, draw_sprite_task, 0x001127D0, void *, int set_up);
IRXME_FUNCTION(void, play_sound, 0x0010A4E0, int, int, int, int);
IRXME_ORIGINAL(int, camp_system, u32);
IRXME_ORIGINAL(int, title_config, u32);
IRXME_ORIGINAL(u32, build_save, int, int *);
IRXME_ORIGINAL(int, save_status);
IRXME_ORIGINAL(int, read_save, u32, const u8 *, u32);
IRXME_ORIGINAL(void, new_game);
IRXME_ORIGINAL(int, one_frame);
constexpr u32 PRESSED = 0x007E094E, REPEATED = 0x007E0952, STICK = 0x007E0958, STICK_REPEATED = 0x007E095A;     // u16, as the config screen reads them
enum : u32 { L1 = 0x04, R1 = 0x08, TRIANGLE = 0x10, CIRCLE = 0x20, CROSS = 0x40, UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000 };
enum { MOVE = 0, OK = 1, BACK = 2, VALUE = 5 };
static u32 button(u32 at) { return IRXME_VARIABLE(u16, at); }

constexpr u32 PART = 0x007CDFA4;                             // int, 0: The Journey, 1: The Answer
constexpr u32 SLOT = 0x007CE034;                             // int, 0 to 15: the slot the game saves to or loads from
constexpr u32 IMPORTING = 0x007CE00C;                        // int, not 0: the save is one of the first Persona 3
static u32 part() { return IRXME_VARIABLE(int, PART) == 1 ? ANSWER : 0; }

#include "card.hpp"
SMALL static void sound(int which) { play_sound(0, 0, 0, which); }

// ---- mods ------------------------------------------------------------------------------------
// Our own settings are in the list like those of any mod.
enum { PLAYSTATION, XBOX, SWITCH };
static int buttons = PLAYSTATION;
static constexpr const char *button_names[] = { "PlayStation", "Xbox", "Switch" };      // L1 and R1, LB and RB, L and R
P3_SETTINGS("modsettings", "Mod Settings", nullptr, OWN_FILE,
	p3s::choice("buttons", "Button names", "L1 and R1, LB and RB, or L and R.", buttons, button_names))

// Every plugin's memory is in this range. A mod's table is found by its marks and by knowing its own address.
IRXME_EXPORT int find_mods(u32 from, u32 to)
{
	int n = 0;
	for (u32 at = (from + 3) & ~3u; at + sizeof(Mod) <= to; at += 4) {
		const Mod *m = reinterpret_cast<const Mod *>(at);
		if (m->self != m || m->mark_1 != MARK_1 || m->mark_2 != MARK_2 || m->version != VERSION || m->count <= 0 || n == MODS) continue;
		link.mods[n++] = at;
	}
	link.count = n;
	link.own_address = reinterpret_cast<u32>(&p3_settings_mod);
	return n;
}
static const Mod &mod(int i) { return *reinterpret_cast<const Mod *>(link.mods[i]); }
// Hidden settings are changed by their mods. Their step is the value that is in the file.
enum Action { LOOK, WRITE, KEEP };                            // KEEP: the file and the memory are the same now
static u32 hidden_changes(Action what)                       // 0: none
{
	u32 sum = 0;
	for (int i = 0; i < link.count; i++) for (int j = 0; j < mod(i).count; j++) {
		Option &o = const_cast<Option &>(mod(i).options[j]);
		const int v = *static_cast<volatile int *>(o.value);
		if (o.kind != HIDDEN || v == o.step) continue;
		sum = (sum * 31 + v * 2 + j * 64) | 1;
		if (what == LOOK) continue;
		o.step = v;
		if (what == WRITE) { link.event = CHANGED; link.mod = i; link.option = j; tell(); }
	}
	return sum;
}
// Writing takes a moment, so it is done when no value changed for a while, when the playthrough ends, or after 600 frames:
// one that never rests doesn't keep the others waiting.
IRXME_EXPORT int on_one_frame()
{
	static u32 before;
	static int steady, waited;
	const int r = one_frame();
	const u32 now = link.playthrough ? hidden_changes(LOOK) : 0;
	steady = now == before ? steady + 1 : 0;
	waited = now ? waited + 1 : 0;
	if (now && (steady >= 30 || waited >= 600)) { hidden_changes(WRITE); steady = waited = 0; }
	before = now;
	return r;
}
static void happened(int event)
{
	const bool all = event != CHANGED && event != SLOTS;
	if (all && link.playthrough) hidden_changes(WRITE);
	link.event = event;
	link.part = part();
	tell();
	if (all) hidden_changes(KEEP);
	if (event == SAVED || event == SLOTS) return;
	for (int i = 0; i < link.count; i++) if ((event != CHANGED || i == link.mod) && mod(i).changed) mod(i).changed();
}

// ---- playthroughs ------------------------------------------------------------------------------
// The game's saves are only read. A save is recognized by all of its bytes, so by the play time to 1/30 s, too.
static void fingerprint(const u8 *data, u32 size)
{
	Fingerprint f;
	f.add(data, size);
	link.mark_1 = f.a; link.mark_2 = f.b; link.head = head_of(data);
}
static u32 built_1, built_2, built_head;
static bool built;
static u32 my_build_save(int version, int *size)
{
	const u32 data = build_save(version, size);
	built = false;
	if (data && size && *size > 4) { fingerprint(reinterpret_cast<const u8 *>(data) + 4, *size - 4); built_1 = link.mark_1; built_2 = link.mark_2; built_head = link.head; built = true; }
	return data;
}
IRXME_EXPORT u32 on_build_save(int version, int *size) { return my_build_save(version, size); }
IRXME_EXPORT int on_save_status()
{
	const int r = save_status();
	if (r == 100 && built) {                                   // it is on the card, and the game is done with it
		built = false;
		if (look_at_card() == CARD_NEW && free_space() >= NEEDED) make_card(built_1 ^ built_2);
		link.mark_1 = built_1; link.mark_2 = built_2; link.head = built_head; link.slot = IRXME_VARIABLE(u32, SLOT);
		happened(SAVED);
	}
	else if (r < 0) built = false;
	return r;
}
IRXME_EXPORT int on_read_save(u32 version, const u8 *data, u32 size)
{
	if (IRXME_VARIABLE(int, IMPORTING)) { built = false; return read_save(version, data, size); }      // part of a New Game
	fingerprint(data, size);
	const u32 a = link.mark_1, b = link.mark_2, head = link.head;
	const int r = read_save(version, data, size);
	built = false;                                          // the game builds a save to check a loaded one, too
	look_at_card();
	link.mark_1 = a; link.mark_2 = b; link.head = head; link.slot = IRXME_VARIABLE(u32, SLOT);
	happened(LOADED);
	return r;
}
// The game clears its data when the main menu begins, so what was not saved is gone then. It does so once more when you
// leave the list of saves without loading one: what was set in the main menu stays.
constexpr u32 LOAD_CANCELLED = 0x00265AC0;
IRXME_EXPORT void on_new_game()
{
	const u32 from = reinterpret_cast<u32>(__builtin_return_address(0));
	new_game();
	if (from != LOAD_CANCELLED) happened(NEW_GAME);
}
// New Game+ needs nothing: it goes on in the same playthrough.

// ---- the page ------------------------------------------------------------------------------------
constexpr int ROWS = 7, ROW = 33, LEFT_EDGE = 112, NAMES = 150, DATES = 294, CYCLES = 376, VALUES = 440, TOP = 112;     // the screen is 640 x 448, Config uses 67 to 379
constexpr u32 BAR = 0x002640FF, OTHER_TAB = 0x0A62B0FF;
constexpr u32 PROMPTS = 0x00833BA0;                          // the camp menu's sheet with "X OK" and "O Back"
enum { PROMPT_OK = 0, PROMPT_BACK = 1 };
enum { LIGHT = 8, DARK = 10 };                                // the game's own text styles
enum View { MOD_LIST, ONE_MOD, SAVE_SLOTS, OWNERS, VIEWS };
static bool open, main_menu;                                  // main_menu: no playthrough yet, so no Save Slots
static int view, inside, at[VIEWS], top[VIEWS];              // inside: the mod, in ONE_MOD
#define slots reinterpret_cast<Slot *>(link.buffer + BUFFER)       // Slot[SLOT_COUNT]
static int slots_read;                                       // one with each frame
static_assert(sizeof(Slot) * SLOT_COUNT <= SLOTS_SIZE);
static CardState card;
static bool failed;

// Rows of the page, without the hidden settings and the mods that have no others.
static int options_shown(const Mod &m) { int n = 0; for (int i = 0; i < m.count; i++) n += m.options[i].kind != HIDDEN; return n; }
static const Option &option_at(int row)
{
	const Option *o = mod(inside).options;
	while (o->kind == HIDDEN || row--) o++;
	return *o;
}
static int mods_shown() { int n = 0; for (int i = 0; i < link.count; i++) n += options_shown(mod(i)) > 0; return n; }
static int mod_at(int row) { int i = 0; while (!options_shown(mod(i)) || row--) i++; return i; }

static void text(int x, int y, int style, const char *s) { if (s) draw_text(x, y, 1.0f, 0xFFFFFFFF, style, 1, s, 0, 120); }
// Both pages have the same two tabs at the top, shaped as in the Velvet Room: a bar with a point at its outer end, the
// button inside it. The one you are in is dark. L1 and R1 are shaped as in the Persona Compendium, a little heavier, and the
// B of LB and RB is made to match. Its pictures aren't loaded in the camp menu, so all of it is drawn from shapes with
// slanted sides, soft at the edges.
struct Part { short x, w; u8 y, h; signed char left, right; };       // x, w and how far each side moves with a line: in 1/32
enum { ABOVE = 64, BELOW = 128 };                             // with h: its first or last line is faint
static void draw(const Part *p, int n, int x, int top, u32 color, float z)
{
	for (; n--; p++) {
		const int last = (p->h & 63) - 1;
		int left = x + p->x, right = left + p->w;
		for (int i = 0; i <= last; i++, left += p->left, right += p->right) {
			const int from = left >> 5, wide = (right >> 5) - from, y = top + p->y + i;
			const bool faint = (!i && p->h & ABOVE) || (i == last && p->h & BELOW);
			draw_box(faint ? 0xFFFFFF50 : color, z, from + 1, y, wide - 1, 1);
			if (faint) continue;
			draw_box(color - (left & 31) * 8, z, from, y, 1, 1);           // the last byte is how solid it is
			draw_box(color - 255 + (right & 31) * 8, z, from + wide, y, 1, 1);
		}
	}
}
template <int N> static void draw(const Part (&parts)[N], int x, int y, u32 color = 0xFFFFFFFF, float z = 1) { draw(parts, N, x * 32, y, color, z); }
static void tabs(bool mods)
{
	static constexpr Part left_tab[] = { { 65 * 32 + 16, 231 * 32 - 16, 0, 16, -32, 0 }, { 50 * 32 + 16, 246 * 32 - 16, 16, 16, 32, 0 } };
	static constexpr Part right_tab[] = { { 344 * 32, 231 * 32 - 16, 0, 16, 0, 32 }, { 344 * 32, 246 * 32 - 16, 16, 16, 0, -32 } };
	static constexpr Part arrows[] = { { 2502, 34, 0, 9, -47, 0 }, { 2139, 397, 9, 8, 47, 0 }, { 18016, 34, 0, 9, 0, 47 }, { 18016, 397, 9, 8, 0, -47 } };
	static constexpr Part l[] = { { 187, 288, 0, 17 | ABOVE, -11, -11 }, { 66, 600, 11, 7 | ABOVE | BELOW, -11, -8 } };
	static constexpr Part r[] = { { 187, 288, 0, 18 | ABOVE | BELOW, -11, -11 }, { 300, 440, 0, 5 | ABOVE, 0, 37 }, { 605, 300, 5, 3, -5, 0 },
		{ 300, 605, 7, 5 | ABOVE, 0, -38 }, { 350, 330, 12, 6 | BELOW, 27, 31 } };
	static constexpr Part one[] = { { 32, 288, 0, 18 | ABOVE | BELOW, -10, -11 }, { -42, 200, 2, 3, -80, 0 }, { -242, 340, 5, 4 | BELOW, -8, -20 } };
	static constexpr Part b[] = { { 187, 288, 0, 18 | ABOVE | BELOW, -11, -11 }, { 300, 440, 0, 5 | ABOVE, 0, 37 }, { 605, 300, 5, 2, -5, 0 },
		{ 300, 600, 7, 2, 0, -25 }, { 300, 550, 9, 2, 0, 18 }, { 565, 310, 11, 3, -6, 0 }, { 250, 625, 14, 4 | BELOW, 0, -40 } };
	constexpr int LETTERS = 39;
	draw(left_tab, 0, 32, mods ? OTHER_TAB : BAR, 20);
	draw(right_tab, 0, 32, mods ? BAR : OTHER_TAB, 20);
	draw(arrows, 0, 40);
	static constexpr short places[][4] = { { 84, 115, 509, 548 }, { 84, 105, 503, 531 }, { 97, 0, 516, 0 } };       // L, 1 or B, R, 1 or B
	const short *at = places[buttons];
	draw(l, at[0], LETTERS);
	draw(r, at[2], LETTERS);
	for (int i = 1; i < 4 && at[i]; i += 2) if (buttons == XBOX) draw(b, at[i], LETTERS); else draw(one, at[i], LETTERS);
	const int room = buttons == XBOX ? 6 : 0;                  // the widest names
	text(143 + room, 30, LIGHT, "Game Config");
	text(361 - room, 30, LIGHT, "Mod Settings");
}
// The big title at the left, as the game's own "CONFIG": blue behind, dark in front, turned to read upwards. There is no
// "MOD SETTINGS" in the System menu's sheet, so it is put together from the letters of its other titles.
struct Letter { u8 x, y, w, h, whole, down; };                 // whole: the height of the whole letter, down: where this part of it begins
constexpr int HIGH = 28, GAP = 1, SPACE = 11, S = 3, S_TOP = 9;
struct Sprite { u32 chain[2], sheet; int sprite; float x, y; u8 clear[4]; u32 unknown; float turn; short middle[2]; u16 scale[2]; float z; u8 color[4]; };
static_assert(sizeof(Sprite) == 52);
static u16 scaled(int from, int to) { return ((to << 12) + from - 1) / from; }
static void letter(Sprite &s, volatile int (&from)[4], const Letter &l, float left)
{
	// The game leaves out the last line and column of a sprite.
	from[0] = l.x; from[1] = l.y; from[2] = l.x + l.w + 1; from[3] = l.y + l.h + 2;
	s.scale[0] = scaled(l.w + 1, (l.w * HIGH + l.whole / 2) / l.whole);
	s.scale[1] = scaled(l.h + 2, ((l.h + 1) * HIGH + l.whole / 2) / l.whole);
	s.x = left + l.down * HIGH / l.whole;
	draw_sprite_task(&s, 1);
}
static void title(u32 sheet, int sprite, const Letter *letters, float x, float y, float z)
{
	static const u8 word[] = { 0, 1, 2, 255, S, 4, 5, 5, 6, 7, 8, S };        // M O D  S E T T I N G S
	volatile int (&from)[4] = IRXME_VARIABLE(int[4], IRXME_VARIABLE(u32, sheet + 388) + sprite * 128 + 84);
	const int before[4] = { from[0], from[1], from[2], from[3] };
	Sprite s = { { 0, 0 }, sheet, sprite, x, y, { 0, 0, 0, 0 }, 0, 270, { 0, 0 }, { 0, 0 }, z, { 255, 255, 255, 0 } };
	for (u8 i : word) {
		if (i == 255) { s.y -= SPACE; continue; }
		if (i == S) letter(s, from, letters[S_TOP], x);
		letter(s, from, letters[i], x);
		s.y -= letters[i].w * HIGH / letters[i].whole + GAP;
	}
	for (int i = 0; i < 4; i++) from[i] = before[i];
}
static void title(u32 screen)
{
	// M O D S E T I N G, and the top of the S: a corner of the Y in "SYSTEM" is beside it, so it is cut narrower.
	static const Letter blue[] = { { 161, 3, 39, 35, 35, 0 }, { 33, 132, 33, 32, 32, 0 }, { 112, 43, 26, 23, 23, 0 }, { 3, 8, 31, 30, 35, 5 }, { 130, 3, 29, 35, 35, 0 },
		{ 97, 3, 32, 35, 35, 0 }, { 125, 132, 11, 32, 32, 0 }, { 67, 132, 30, 32, 32, 0 }, { 138, 132, 32, 32, 32, 0 }, { 3, 3, 29, 5, 35, 0 } };
	static const Letter dark[] = { { 161, 3, 38, 35, 35, 0 }, { 33, 217, 33, 31, 31, 0 }, { 5, 89, 25, 29, 29, 0 }, { 3, 8, 31, 30, 35, 5 }, { 130, 3, 29, 35, 35, 0 },
		{ 97, 3, 32, 35, 35, 0 }, { 125, 217, 11, 31, 31, 0 }, { 67, 217, 29, 31, 31, 0 }, { 139, 217, 31, 31, 31, 0 }, { 3, 3, 29, 5, 35, 0 } };
	const u32 sheet = IRXME_VARIABLE(u32, screen + 20);
	if (!sheet || !IRXME_VARIABLE(u32, sheet + 388)) return;
	title(sheet, 30, blue, 24, 326, 100);
	title(sheet, 20, dark, 54, 374, 100);
}
static char *add(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *add(char *p, int v)
{
	char digits[12]; int n = 0; u32 u = v < 0 ? -(u32)v : v;
	do digits[n++] = '0' + u % 10; while (u /= 10);
	if (v < 0) *p++ = '-';
	while (n) *p++ = digits[--n];
	*p = 0;
	return p;
}
static const char *shown(const Option &o)
{
	static char s[16];
	const int v = *o.value;
	if (o.kind == TOGGLE) return v ? "On" : "Off";
	if (o.kind == CHOICE) return v >= 0 && v <= o.max ? o.names[v] : "?";
	add(s, v);
	return s;
}
static char *add_playthrough(char *p, u32 number) { return add(add(p, number & ANSWER ? "Answer " : "Journey "), number & COUNTED); }
static const char *when(const Slot &s)                      // the date, 0 is April 5. In The Answer it is always 3/31, so the level
{
	static const u8 days[] = { 30, 31, 30, 31, 31, 30, 31, 30, 31, 31, 28, 31 };
	static char t[8];
	if (link.part) { add(add(t, "Lv "), s.level); return t; }
	int month = 0, day = s.day + 5;
	for (; day > days[month % 12]; month++) day -= days[month % 12];
	add(add(add(t, (month + 3) % 12 + 1), "/"), day);
	return t;
}
static const char *who(const Slot &s) { return link.part ? "Aigis" : s.name[0] ? s.name : "New cycle"; }
static void change(const Option &o, int by)
{
	int v = *o.value + by * o.step;
	if (o.kind != NUMBER) v = v > o.max ? o.min : v < o.min ? o.max : v;
	if (v > o.max) v = o.max;
	if (v < o.min) v = o.min;
	if (v == *o.value) return;
	*o.value = v;
	link.mod = inside; link.option = &o - mod(inside).options;
	sound(VALUE);
	happened(CHANGED);
}
static void go(int to)                                       // always begins at the top
{
	view = to; at[to] = top[to] = 0;
}
static void press(u32 now, u32 again, int here)              // buttons other than up, down and back
{
	switch (view) {
	case MOD_LIST:
		if (!(now & CROSS)) return;
		sound(OK);
		if (here < mods_shown()) { inside = mod_at(here); go(ONE_MOD); return; }
		go(SAVE_SLOTS);
		slots_read = 0; failed = false;
		link.part = part();
		card = look_at_card();
		return;
	case ONE_MOD: {
		const Option &o = option_at(here);
		if ((now | again) & RIGHT) change(o, 1);
		else if ((now | again) & LEFT) change(o, -1);
		else if ((now & CROSS) && o.kind != NUMBER) change(o, 1);
		else if ((now & TRIANGLE) && *o.value != o.otherwise) {
			*o.value = o.otherwise; link.mod = inside; link.option = &o - mod(inside).options;
			sound(VALUE); happened(CHANGED);
		}
		return;
	}
	case SAVE_SLOTS:
		if (!(now & CROSS) || slots[here].state != USED || !link.listed) return;
		sound(OK);
		go(OWNERS);
		failed = false;
		for (int i = 0; i < link.listed; i++) if (link.list[i] == link.plays[here]) at[OWNERS] = i;
		return;
	case OWNERS: {
		if (!(now & CROSS)) return;
		const int slot = at[SAVE_SLOTS];
		sound(OK);
		view = SAVE_SLOTS;
		if (link.list[here] == link.plays[slot]) return;
		const u32 before = link.card;                           // is it still the same card, and the same save?
		failed = look_at_card() != CARD_KNOWN || link.card != before || !read_whole(slot, slots[slot]);
		if (failed) { link.card = before; return; }
		link.target = link.list[here]; link.slot = slot;
		happened(JOIN);
		failed = link.trouble;
		happened(SLOTS);
		return;
	}
	}
}
static void read_next_slot()
{
	if (card == CARD_MISSING || slots_read == SLOT_COUNT) return;
	read_slot(slots_read, slots[slots_read]);
	link.heads[slots_read] = slots[slots_read].head;
	link.plays[slots_read] = 0;
	if (++slots_read == SLOT_COUNT) happened(SLOTS);
}
static void row(int i, int y, int style)
{
	char s[24];
	if (view == MOD_LIST) { text(LEFT_EDGE, y, style, i < mods_shown() ? mod(mod_at(i)).title : "Save Slots"); return; }
	if (view == ONE_MOD) {
		const Option &o = option_at(i);
		text(LEFT_EDGE, y, style, o.label);
		text(VALUES, y, style, shown(o));
		return;
	}
	const Slot *slot = &slots[i];
	if (view == OWNERS) {
		add_playthrough(s, link.list[i]);
		text(LEFT_EDGE, y, style, s);
		slot = nullptr;
		for (int k = 0; k < SLOT_COUNT && !slot; k++) if (k != at[SAVE_SLOTS] && link.plays[k] == link.list[i]) slot = &slots[k];
		if (!slot) { text(NAMES + 100, y, style, "No other save on this card"); return; }
		text(NAMES + 100, y, style, who(*slot));
		text(DATES + 100, y, style, when(*slot));
		return;
	}
	add(s, i + 1);
	text(LEFT_EDGE, y, style, s);
	if (slot->state != USED) { text(NAMES, y, style, slot->state == EMPTY ? "Empty" : "Can't be read"); return; }
	text(NAMES, y, style, who(*slot));
	text(DATES, y, style, when(*slot));
	if (slot->cycle) text(CYCLES, y, style, "NG+");
	if (slots_read < SLOT_COUNT) return;                        // not known yet
	if (link.plays[i]) add_playthrough(s, link.plays[i]); else add(s, "Not linked");
	text(VALUES, y, style, s);
}
static const char *heading()
{
	static char s[32];
	switch (view) {
	case MOD_LIST: return "Choose a mod";
	case ONE_MOD: return mod(inside).title;
	case SAVE_SLOTS: return link.part ? "Save Slots of The Answer" : "Save Slots of The Journey";
	}
	add(add(add(s, "Slot "), at[SAVE_SLOTS] + 1), " belongs to");
	return s;
}
static const char *help()
{
	static char s[40];
	switch (view) {
	case MOD_LIST:
		if (link.trouble == NO_CARD_FOLDER) return "The memory card could not be set up.";
		if (link.trouble) return "The settings could not be saved.";
		if (main_menu) return "A new game begins with these settings.";
		if (!link.playthrough) return "Not linked yet: kept from your next save on.";
		add_playthrough(add(s, "You are playing "), link.playthrough);
		return s;
	case ONE_MOD: return option_at(at[ONE_MOD]).help;
	case SAVE_SLOTS:
		if (failed) return "That did not work. Nothing was changed.";
		if (slots_read < SLOT_COUNT) return "Reading the memory card...";
		if (!link.listed) return "Save the game once, then you can link saves.";
		return "Choose a save to link it to a playthrough.";
	}
	return "The save will use the settings of this one.";
}
static void page(u32 screen, u32 now, u32 again)
{
	if (view == SAVE_SLOTS) read_next_slot();
	const bool no_card = view == SAVE_SLOTS && card == CARD_MISSING;
	const int count = view == MOD_LIST ? mods_shown() + !main_menu : view == ONE_MOD ? options_shown(mod(inside)) : view == OWNERS ? link.listed : no_card ? 0 : slots_read;

	if (now & L1) { sound(BACK); open = false; return; }        // back to the game's Config from anywhere
	if (now & CIRCLE) {
		sound(BACK);
		if (view == MOD_LIST) open = false;
		else if (view == OWNERS) view = SAVE_SLOTS;             // on the same slot
		else go(MOD_LIST);
		return;
	}
	int &here = at[view], &first = top[view];
	if (count) {
		const int before = here;
		if (now & UP) here = here ? here - 1 : count - 1;
		else if (now & DOWN) here = here < count - 1 ? here + 1 : 0;
		else if (again & UP) here -= here > 0;
		else if (again & DOWN) here += here < count - 1;
		if (here != before) sound(MOVE);
		if (here < first) first = here;
		if (here >= first + ROWS) first = here - ROWS + 1;
		const int was = view;
		if (view != SAVE_SLOTS || slots_read == SLOT_COUNT) press(now, again, here);
		if (view != was) return;
	}

	if (main_menu) draw_box(0x72B5FFFF, 100, 0, 20, 640, 410);   // there, Config draws its background itself
	title(screen);
	text(LEFT_EDGE, 78, DARK, heading());
	if (no_card) text(LEFT_EDGE, TOP, DARK, "There is no memory card in slot 1.");
	for (int i = first; i < count && i < first + ROWS; i++) {
		const int y = TOP + (i - first) * ROW;
		if (i == here) draw_box(BAR, 20, LEFT_EDGE - 10, y + 2, 480, ROW - 2);
		row(i, y, i == here ? LIGHT : DARK);
	}
	tabs(true);
	if (const u32 prompts = IRXME_VARIABLE(u32, PROMPTS)) {
		draw_sprite(0, prompts, PROMPT_OK, 0, 494, 415, 1);
		draw_sprite(0, prompts, PROMPT_BACK, 0, 562, 415, 1);
	}
	if (!no_card) text(LEFT_EDGE, 348, DARK, help());
}

// The camp menu's System is a task. What it does is a number at the start of its data, and 8 is Config when it takes
// buttons. L1 and R1 are free there. The main menu's Config is a task of its own with the same data and numbers.
static int config(u32 task, int (*original)(u32), bool in_main_menu)
{
	const u32 screen = IRXME_VARIABLE(u32, task + 60);
	if (IRXME_VARIABLE(int, screen) != 8) { open = false; return original(task); }
	main_menu = in_main_menu;
	if (!open && button(PRESSED) & R1) { open = true; go(MOD_LIST); sound(OK); page(screen, 0, 0); return 0; }
	if (open) { page(screen, button(PRESSED) | button(STICK), button(REPEATED) | button(STICK_REPEATED)); return 0; }
	const int r = original(task);
	tabs(false);
	return r;
}
IRXME_EXPORT int on_camp_system(u32 task) { return config(task, camp_system, false); }
IRXME_EXPORT int on_title_config(u32 task) { return config(task, title_config, true); }
