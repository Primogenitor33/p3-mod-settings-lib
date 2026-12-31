// The memory card, through the game's own card library (libmc2). The game's saves are only read. The one thing written
// is a folder of our own: an ID that tells this card from others, and what the console's Browser needs to show it.
// Every call waits until the card is done. The game asks for results in the same place, so nothing may be left open.
#pragma once
IRXME_FUNCTION(int, card_info, 0x00514950, int, void *);
IRXME_FUNCTION(int, card_read, 0x00514A10, int, const char *, void *, int, int);
IRXME_FUNCTION(int, card_write, 0x00514A50, int, const char *, const void *, int, int);
IRXME_FUNCTION(int, card_create, 0x00514B10, int, const char *);
IRXME_FUNCTION(int, card_folder, 0x00514BD0, int, const char *);
IRXME_FUNCTION(int, card_mode, 0x00514C90, int, const char *, int);
constexpr u32 SOCKET = 0x007CE024;
constexpr int NOT_THERE = (int)0x81010002, IS_THERE = (int)0x81010011;
static int socket() { return IRXME_VARIABLE(int, SOCKET); }
static u8 *buffer() { return reinterpret_cast<u8 *>(link.buffer); }

// With the game's product code in front, PCSX2 shows it to the game on folder cards, too.
#define OURS "/BASLUS-21621MODS"
struct Identity { u32 magic, id, check, spare; };
constexpr u32 IDENTITY_MAGIC = 0x534D3350, IDENTITY_CHECK = 0x9E3779B9;
enum CardState { CARD_MISSING, CARD_NEW, CARD_KNOWN };

// Reads the ID into link.card. The card's description stays at the start of the buffer: kind, formatted, free KB.
constexpr int NEEDED = 24;                                   // KB for our folder: it takes 20
static int free_space() { return reinterpret_cast<int *>(buffer())[2]; }       // after look_at_card
static CardState look_at_card()
{
	link.card = 0;
	int *info = reinterpret_cast<int *>(buffer()), r = -1;
	for (int i = 0; i < 3 && r; i++) r = card_info(socket(), info);     // the first answer may be that the card was changed
	if (r || info[0] != 2 || !info[1]) return CARD_MISSING;
	Identity *i = reinterpret_cast<Identity *>(buffer() + 64);
	r = card_read(socket(), OURS "/id", i, 0, sizeof(Identity));
	if (r < 0) return r == NOT_THERE ? CARD_NEW : CARD_MISSING;
	if (r != sizeof(Identity) || i->magic != IDENTITY_MAGIC || !i->id || i->check != (i->id ^ IDENTITY_CHECK)) return CARD_NEW;    // cut off while it was made
	link.card = i->id;
	return CARD_KNOWN;
}

// A file written piece by piece through the buffer.
#define SMALL __attribute__((noinline))
struct CardFile {
	const char *name; int at; u32 fill; bool good;
	SMALL void begin(const char *file)
	{
		name = file; at = 0; fill = 0;
		const int r = card_create(socket(), file);
		good = !r || r == IS_THERE;
	}
	SMALL void flush()
	{
		if (good && fill) good = card_write(socket(), name, buffer(), at, fill) == (int)fill;
		at += fill; fill = 0;
	}
	SMALL void byte(u8 b) { buffer()[fill++] = b; if (fill == BUFFER) flush(); }
	SMALL void half(int v) { byte(v); byte(v >> 8); }
	SMALL void word(u32 v) { half(v); half(v >> 16); }
	void real(float f) { word(__builtin_bit_cast(u32, f)); }
	SMALL bool end() { flush(); return good; }
};
#include "evoker.hpp"

// The Browser's description of the folder.
static int wide(CardFile &f, const char *s)                 // Shift JIS, letters of full width
{
	int n = 0;
	for (; *s; s++, n += 2) {
		const u8 c = *s;
		f.byte(c == ' ' ? 0x81 : 0x82);
		f.byte(c == ' ' ? 0x40 : c <= '9' ? c - '0' + 0x4F : c <= 'Z' ? c - 'A' + 0x60 : c - 'a' + 0x81);
	}
	return n;
}
static bool make_description()
{
	static const u8 corners[4][3] = { { 24, 46, 118 }, { 24, 46, 118 }, { 4, 10, 40 }, { 4, 10, 40 } };
	static const float lights[7][3] = { { .5f, .5f, .5f }, { 0, -.4f, -.1f }, { -.5f, -.5f, .5f }, { .48f, .48f, .5f }, { .5f, .5f, .55f }, { .35f, .38f, .45f }, { .45f, .45f, .5f } };
	CardFile f;
	f.begin(OURS "/icon.sys");
	f.word('P' | 'S' << 8 | '2' << 16 | 'D' << 24);
	f.half(0); f.half(26); f.word(0); f.word(0x60);            // the second line begins after 13 letters
	for (auto &c : corners) { for (u8 v : c) f.word(v); f.word(0); }
	for (auto &l : lights) { for (float v : l) f.real(v); f.real(0); }       // three directions, three colors, everywhere
	int n = wide(f, "Persona 3 FES");
	for (n += wide(f, "Mod Data"); n < 68; n++) f.byte(0);
	for (int i = 0; i < 3; i++) { const char *s = "evoker.ico"; for (int k = 0; k < 64; k++) f.byte(*s ? *s++ : 0); }
	while (f.fill < 964) f.byte(0);
	return f.end();
}
// Makes our folder. The ID comes last, so a folder with an ID is complete. seed: something no other card has.
static bool make_card(u32 seed)
{
	const int r = card_folder(socket(), OURS);
	if (r && r != IS_THERE) return false;
	if (!make_description() || !make_evoker(OURS "/evoker.ico")) return false;
	u32 count;
	asm volatile("mfc0 %0, $9" : "=r"(count));
	u32 id = (seed ^ count) * 0x85EBCA6B; id ^= id >> 15; if (!id) id = 1;
	CardFile f;
	f.begin(OURS "/id");
	f.word(IDENTITY_MAGIC); f.word(id); f.word(id ^ IDENTITY_CHECK); f.word(0);
	if (!f.end()) return false;
	card_mode(socket(), OURS, 0x842F);                         // a folder that the Browser doesn't copy
	return look_at_card() == CARD_KNOWN && link.card == id;
}

// ---- the game's saves ---------------------------------------------------------------------------------
struct Fingerprint {
	u32 a = 0x811C9DC5, b = 0x9E3779B9;
	void add(const u8 *data, u32 size) { for (u32 i = 0; i < size; i++) { a = (a ^ data[i]) * 0x01000193; b = (b + data[i]) * 0x85EBCA6B; b ^= b >> 15; } }
};
constexpr u32 HEAD = 52;                                    // after the version: day, play time, level, names, a sum
static u32 head_of(const u8 *data) { Fingerprint f; f.add(data, HEAD); const u32 h = f.a ^ f.b; return h ? h : 1; }
struct Slot { u32 head; u16 day; u8 level, cycle, state; char name[19]; };
enum SlotState : u8 { EMPTY, USED, DAMAGED };
static const char *slot_file(int slot)
{
	static char s[48];
	char *p = s;
	for (int k = 0; k < 2; k++) {
		for (const char *q = link.part ? "/BASLUS-21621SaveG" : "/BASLUS-21621Save"; *q; ) *p++ = *q++;
		if (slot > 9) *p++ = '1';
		*p++ = '0' + slot % 10;
	}
	*p = 0;
	return s;
}
static void read_slot(int number, Slot &s)
{
	u8 *d = buffer() + 4;                                      // behind the version
	s.head = 0; s.state = EMPTY;
	const int r = card_read(socket(), slot_file(number), buffer(), 0, HEAD + 4);
	if (r == NOT_THERE) return;
	u8 sum = 0;
	for (int i = 0; i < 50; i++) sum += d[i];
	if (r != HEAD + 4 || sum != d[50]) { s.state = DAMAGED; return; }
	s.state = USED; s.head = head_of(d); s.day = d[0] | d[1] << 8; s.level = d[8]; s.cycle = d[10];
	int n = 0;                                                 // the first name: the game's letters are ASCII, moved up
	for (int i = 30; i < 48 && d[i]; i += 2) {
		if (d[i] == 0x80 && d[i + 1] >= 0x81 && d[i + 1] < 0xDF) s.name[n++] = d[i + 1] - 0x60;
		else { s.name[n++] = d[i]; s.name[n++] = d[i + 1]; }
	}
	s.name[n] = 0;
}
// Reads a whole save for its fingerprint. False if it can't be read or isn't the one in the list any more.
static bool read_whole(int number, const Slot &s)
{
	Fingerprint f;
	for (int at = 0;; at += BUFFER) {
		const int n = card_read(socket(), slot_file(number), buffer(), at, BUFFER);
		if (n < 0 || (!at && (n < (int)HEAD + 4 || head_of(buffer() + 4) != s.head))) return false;
		f.add(buffer() + (at ? 0 : 4), at ? n : n - 4);
		if (n < (int)BUFFER) break;
	}
	link.mark_1 = f.a; link.mark_2 = f.b; link.head = s.head;
	return true;
}
