// Mod Settings for Persona 3 FES: a page under Config, in the camp menu and the main menu, for the settings of all mods that have some,
// kept for each playthrough, or once for all of them if the mod wants that. The menu is in the ee folder. This side reads and writes the files:
//
//   irxme/p3fes/modsettings/1A2B3C4D/journey1.toml   the settings of a playthrough on the memory card with this ID, through p3toml.irx
//   irxme/p3fes/modsettings/global.toml              the settings of global mods
//   irxme/p3fes/modsettings/saves0.bin               which save belongs to which playthrough, two copies in turn
//
// plugins.txt:   p3toml.irx, then modsettings.irx, anywhere: mods are looked for when all plugins are loaded
#include <irxme.hpp>
#include <ee.hpp>
#include "../include/p3settings.hpp"
#include "link.hpp"
extern "C" {
#include <ioman.h>
#include <sysclib.h>
}
using namespace irxme;

// ---- p3toml.irx, found at run time: a module that imports from a missing one can't be loaded ------------
struct P3Toml;
struct TomlLibrary {
	P3Toml *(*open)(const char *path);
	void (*close)(P3Toml *);
	int (*has)(P3Toml *, const char *key);
	int (*count)(P3Toml *, const char *key);
	int (*integer)(P3Toml *, const char *key, int otherwise);
	int (*boolean)(P3Toml *, const char *key, int otherwise);
	void *others[4];
	int (*save_integer)(const char *path, const char *key, int value);        // since version 1.1, 1: saved, 0: not
	int (*save_boolean)(const char *path, const char *key, int value);
};
static const TomlLibrary *toml;
static const TomlLibrary *toml_library()
{
	for (auto *l = reinterpret_cast<irx_export_table *>(GetLoadcoreInternalData()->let_next); l; l = l->next) {
		bool same = true;
		for (int i = 0; i < 8; i++) same &= l->name[i] == static_cast<u8>("p3toml\0"[i]);
		if (same && l->version >= 0x101 && l->version < 0x200) return reinterpret_cast<const TomlLibrary *>(l->fptrs + 4);
	}
	return nullptr;
}

#define FOLDER "host:irxme/p3fes/"
constexpr u32 LINK = ee::link;
template <class T> static T linked(int offset) { return get<T>(LINK + offset); }
#define LINKED(member) linked<decltype(Link::member)>(__builtin_offsetof(Link, member))
static void trouble(int what) { put<int>(LINK + __builtin_offsetof(Link, trouble), what); }

// ---- which save belongs to which playthrough --------------------------------------------------------------
// One for each slot of each card: whatever is saved there next takes its place. slot: 0 to 15, with ANSWER in The Answer.
struct Save { u32 mark_1, mark_2, head, card, slot, playthrough; };
struct Head { u32 magic, turn, count, sum; };
constexpr u32 SAVES_MAGIC = 0x33533350, MOST = 2048;         // 64 cards with every slot in use
static Head head = { SAVES_MAGIC, 0, 0, 0 };
static u32 saves;                                               // Save[MOST] in EE memory
static Save part[64];

static const char *saves_file(u32 turn) { return turn & 1 ? FOLDER "modsettings/saves1.bin" : FOLDER "modsettings/saves0.bin"; }
static u32 sum(u32 s, const Save *v, int n) { const u32 *w = &v->mark_1; for (int i = 0; i < n * 6; i++) s = (s ^ w[i]) * 0x01000193; return s; }
static u32 start_sum(const Head &h) { return (0x811C9DC5 ^ h.turn) * 0x01000193 ^ h.count; }
static bool read_saves(u32 turn, Head &h, bool keep)
{
	const int f = open(saves_file(turn), O_RDONLY);
	if (f < 0) return false;
	bool good = read(f, &h, sizeof(h)) == sizeof(h) && h.magic == SAVES_MAGIC && h.count <= MOST;
	u32 s = start_sum(h);
	for (u32 i = 0; good && i < h.count; i += 64) {
		const int n = h.count - i < 64 ? h.count - i : 64;
		good = ::read(f, part, n * sizeof(Save)) == (int)(n * sizeof(Save));
		s = sum(s, part, n);
		if (good && keep) irxme::write(saves + i * sizeof(Save), part, n * sizeof(Save));
	}
	close(f);
	return good && s == h.sum;
}
static void load_saves()
{
	static Head a, b;
	const bool good_a = read_saves(0, a, false), good_b = read_saves(1, b, false);
	if (!good_a && !good_b) return;
	const Head &newest = good_a && (!good_b || a.turn > b.turn) ? a : b;
	const u32 turn = newest.turn;
	if (!read_saves(turn, head, true)) head = { SAVES_MAGIC, 0, 0, 0 };
}
static bool write_saves()
{
	head.turn++;
	head.sum = start_sum(head);
	for (u32 i = 0; i < head.count; i += 64) {
		const int n = head.count - i < 64 ? head.count - i : 64;
		irxme::read(part, saves + i * sizeof(Save), n * sizeof(Save));
		head.sum = sum(head.sum, part, n);
	}
	const int f = open(saves_file(head.turn), O_WRONLY | O_CREAT | O_TRUNC);
	if (f < 0) return false;
	bool good = ::write(f, &head, sizeof(head)) == sizeof(head);
	for (u32 i = 0; good && i < head.count; i += 64) {
		const int n = head.count - i < 64 ? head.count - i : 64;
		irxme::read(part, saves + i * sizeof(Save), n * sizeof(Save));
		good = ::write(f, part, n * sizeof(Save)) == (int)(n * sizeof(Save));
	}
	return close(f) >= 0 && good;
}
// Calls f for every save, the newest first, until it returns true.
template <class F> static void newest_first(F f)
{
	for (u32 i = head.count; i > 0; ) {
		const u32 from = i > 64 ? i - 64 : 0;
		irxme::read(part, saves + from * sizeof(Save), (i - from) * sizeof(Save));
		for (u32 j = i - from; j-- > 0; ) if (f(part[j])) return;
		i = from;
	}
}
// Every card has playthroughs of its own. other: where the same save belongs on another card, if it was copied.
static u32 find_save(u32 mark_1, u32 mark_2, u32 card, Save *other = nullptr)
{
	u32 found = 0;
	if (other) other->playthrough = 0;
	newest_first([&](const Save &s) {
		if (s.mark_1 != mark_1 || s.mark_2 != mark_2) return false;
		if (s.card == card) { found = s.playthrough; return true; }
		if (other && !other->playthrough) *other = s;
		return false;
	});
	return found;
}
static void forget(u32 at, u32 n)
{
	for (u32 i = at + n; i < head.count; i += 64) {
		const int size = (head.count - i < 64 ? head.count - i : 64) * sizeof(Save);
		irxme::read(part, saves + i * sizeof(Save), size);
		irxme::write(saves + (i - n) * sizeof(Save), part, size);
	}
	head.count -= n;
}
static bool remember(const Save &s)
{
	u32 at = head.count;
	bool same = false;
	for (u32 i = 0; i < head.count && at == head.count; i += 64) {
		const u32 n = head.count - i < 64 ? head.count - i : 64;
		irxme::read(part, saves + i * sizeof(Save), n * sizeof(Save));
		for (u32 j = 0; j < n; j++) if (part[j].card == s.card && part[j].slot == s.slot) {
			at = i + j;
			same = part[j].mark_1 == s.mark_1 && part[j].mark_2 == s.mark_2 && part[j].playthrough == s.playthrough;
			break;
		}
	}
	if (same) return true;
	if (at < head.count) forget(at, 1);
	else if (head.count == MOST) forget(0, 64);                // more than 64 cards: the links that didn't change for the longest time
	irxme::write(saves + head.count++ * sizeof(Save), &s, sizeof(s));
	return write_saves();
}
static u32 playthrough, home;                                   // 0: not saved yet. home: the card it is on
static u32 left, left_card;                                     // what the last linked slot belonged to before. It may have no other save
// For the list of slots: whose they are, and all playthroughs of this card and part of the game.
static void list_slots()
{
	static u32 heads[SLOT_COUNT], plays[SLOT_COUNT], list[LISTED];
	static int listed;
	const u32 card = LINKED(card), of = LINKED(part);
	irxme::read(heads, LINK + __builtin_offsetof(Link, heads), sizeof(heads));
	for (u32 &p : plays) p = 0;
	listed = 0;
	const auto offer = [&](u32 number) {                       // in order, each one once
		if (!number || (number & ANSWER) != of) return;
		int at = 0;
		while (at < listed && list[at] < number) at++;
		if ((at < listed && list[at] == number) || listed == LISTED) return;
		for (int i = listed++; i > at; i--) list[i] = list[i - 1];
		list[at] = number;
	};
	if (card) newest_first([&](const Save &s) {
		if (s.card != card || (s.slot & ANSWER) != of) return false;
		for (int i = 0; i < SLOT_COUNT; i++) if (heads[i] && heads[i] == s.head && !plays[i]) plays[i] = s.playthrough;
		offer(s.playthrough);
		return false;
	});
	if (card && home == card) offer(playthrough);
	if (card && left_card == card) offer(left);
	irxme::write(LINK + __builtin_offsetof(Link, plays), plays, sizeof(plays));
	irxme::write(LINK + __builtin_offsetof(Link, list), list, sizeof(list));
	put<int>(LINK + __builtin_offsetof(Link, listed), listed);
}

// ---- settings ------------------------------------------------------------------------------------------------
struct Mod { u32 mark_1, mark_2, self, version, id, title, file, file_table, options; int count; u32 changed; };
struct Option { u32 key, label, help; int kind; u32 value; int otherwise, min, max, step; u32 names; };
static_assert(sizeof(Mod) == sizeof(p3s::Mod) && sizeof(Option) == sizeof(p3s::Option));
static u32 last_1, last_2;                                      // the save that was loaded or written last
static char path[64], key[100], line[160];

static const char *name_of(u32 number) { return number & ANSWER ? "answer" : "journey"; }
// Number 0 is no playthrough. Here it stands for what is the same in all of them: the file and the mods.
constexpr u32 EVERYWHERE = 0, ANY = 1;
static const char *settings_file(u32 card, u32 number)
{
	if (number == EVERYWHERE) return strcpy(path, FOLDER "modsettings/global.toml");
	sprintf(path, FOLDER "modsettings/%08X/%s%d.toml", (int)card, name_of(number), (int)(number & COUNTED));
	return path;
}
static bool full_key(u32 table, u32 name)
{
	int n = 0;
	if (table) { n = read_string(key, table, 48); if (n < 0) return false; key[n++] = '.'; }
	return read_string(key + n, name, 48) > 0;
}
static int fit(const Option &o, int v) { return v < o.min ? o.min : v > o.max ? o.max : v; }
template <class F> static void each(F f)
{
	const int mods = LINKED(count);
	for (int i = 0; i < mods; i++) {
		const Mod m = get<Mod>(get<u32>(LINK + __builtin_offsetof(Link, mods) + 4 * i));
		for (int j = 0; j < m.count; j++) f(i, m, j, get<Option>(m.options + j * sizeof(Option)));
	}
}
static bool global(const Mod &m) { return m.version & p3s::GLOBAL; }
template <class F> static void each_of(u32 number, F f)      // only the mods whose settings are in this file
{
	each([&](int i, const Mod &m, int j, const Option &o) { if (global(m) == (number == EVERYWHERE)) f(i, m, j, o); });
}
static int look(P3Toml *t, const Option &o, int otherwise)
{
	if (!t || !toml->has(t, key)) return otherwise;
	return fit(o, o.kind == p3s::TOGGLE ? toml->boolean(t, key, otherwise) : toml->integer(t, key, otherwise));
}
static void use_defaults(u32 number) { each_of(number, [](int, const Mod &, int, const Option &o) { put(o.value, o.otherwise); }); }
// A mod's own TOML file says what its defaults are.
static void read_defaults()
{
	static P3Toml *t;
	each([](int, const Mod &m, int j, const Option &o) {
		if (!j) t = m.file && read_string(line, m.file, 60) > 0 && (strcpy(path, FOLDER), strlen(line) + strlen(path) < sizeof(path)) ? toml->open(strcat(path, line)) : nullptr;
		if (t && full_key(m.file_table, o.key)) put(m.options + j * sizeof(Option) + __builtin_offsetof(Option, otherwise), look(t, o, o.otherwise));
		if (j == m.count - 1 && t) { toml->close(t); t = nullptr; }
	});
}
// Writes the tables of all mods this file is for, or only of those it doesn't have yet.
static bool write_tables(u32 number, int f, P3Toml *old)
{
	static int file; static P3Toml *have; static bool good, skip;
	file = f; have = old; good = true;
	each_of(number, [](int, const Mod &m, int j, const Option &o) {
		if (!full_key(m.id, o.key)) { good = false; return; }
		const char *name = key; while (*name != '.') name++;
		const int length = name - key;
		if (!j) {
			key[length] = 0;
			skip = have && toml->has(have, key);
			if (!skip) { sprintf(line, "\n[%s]\n", key); const int n = strlen(line); good &= ::write(file, line, n) == n; }
		}
		if (skip) return;
		const int v = get<int>(o.value);
		if (o.kind == p3s::TOGGLE) sprintf(line, "%s = %s\n", name + 1, v ? "true" : "false"); else sprintf(line, "%s = %d\n", name + 1, v);
		const int n = strlen(line);
		good &= ::write(file, line, n) == n;
	});
	return good;
}
static bool create(u32 card, u32 number)
{
	sprintf(path, FOLDER "modsettings/%08X", (int)card);
	mkdir(path);
	const int f = open(settings_file(card, number), O_WRONLY | O_CREAT | O_TRUNC);
	if (f < 0) return false;
	sprintf(line, "# Mod settings of %s %d. Change them in the game: Config, then R1.\n", number & ANSWER ? "Answer" : "Journey", (int)(number & COUNTED));
	const int n = strlen(line);
	const bool good = ::write(f, line, n) == n && write_tables(number, f, nullptr);
	return close(f) >= 0 && good;
}
// add: tables that are missing in the file are written, for mods that are new since then.
static bool apply(u32 card, u32 number, bool add)
{
	static P3Toml *t;
	static int missing;
	use_defaults(number);
	t = toml->open(settings_file(card, number));
	missing = 0;
	each_of(number, [](int, const Mod &m, int j, const Option &o) {
		if (!full_key(m.id, o.key)) return;
		if (t && toml->has(t, key)) put(o.value, look(t, o, o.otherwise)); else if (!j) missing++;
	});
	bool good = true;
	if (missing && add) {
		const int f = open(settings_file(card, number), O_WRONLY | O_CREAT | O_APPEND);
		good = f >= 0;
		if (good) { lseek(f, 0, SEEK_END); good = write_tables(number, f, t); good = close(f) >= 0 && good; }
	}
	if (t) toml->close(t);
	return good;
}
static bool save(u32 card, u32 number, const Mod &m, const Option &o)
{
	return full_key(m.id, o.key) && (o.kind == p3s::TOGGLE ? toml->save_boolean : toml->save_integer)(settings_file(card, number), key, get<int>(o.value)) > 0;
}
// The file begins with the first change. One that is there but can't be read, after a typing mistake, is left alone.
static bool save_global(const Mod &m, const Option &o)
{
	P3Toml *t = toml->open(settings_file(0, EVERYWHERE));
	const bool known = t && full_key(0, m.id) && toml->has(t, key);
	bool good = known;
	if (!known) {
		const int f = open(path, O_WRONLY | O_CREAT | O_APPEND);
		const int size = f < 0 ? -1 : lseek(f, 0, SEEK_END);
		good = size == 0 || (size > 0 && t);
		if (!size) {
			strcpy(line, "# Mod settings for all playthroughs. Change them in the game: Config, then R1.\n");
			const int n = strlen(line);
			good = ::write(f, line, n) == n;
		}
		good = good && write_tables(EVERYWHERE, f, t);
		if (f >= 0) good = close(f) >= 0 && good;
	}
	if (t) toml->close(t);
	return known ? save(0, EVERYWHERE, m, o) : good;
}
// A new playthrough on this card, with the values that are in memory. Its number was never used before: one without a
// slot is no longer in the list, but its file is still there.
static u32 begin(u32 card, u32 of, bool &good)
{
	u32 number = of;
	newest_first([&](const Save &s) { if (s.card == card && (s.playthrough & ANSWER) == of && s.playthrough > number) number = s.playthrough; return false; });
	for (int f; number++, (f = open(settings_file(card, number), O_RDONLY)) >= 0; ) close(f);
	good &= create(card, number);
	return number;
}

static void told(Context &)
{
	const int event = LINKED(event);
	const Save now = { LINKED(mark_1), LINKED(mark_2), LINKED(head), LINKED(card), LINKED(slot) | LINKED(part), LINKED(target) };
	const u32 of = LINKED(part);
	int result = FINE;
	bool good = true;
	switch (event) {
	case NEW_GAME: playthrough = 0; use_defaults(ANY); break;
	case LOADED: {
		Save other;
		playthrough = find_save(now.mark_1, now.mark_2, now.card, &other);
		home = now.card; last_1 = now.mark_1; last_2 = now.mark_2;
		if (playthrough) good = apply(home, playthrough, true);
		else if (other.playthrough) apply(other.card, other.playthrough, false);        // copied to this card: begin with the same
		break;                                                 // else it has none: what was set in the main menu stays
	}
	case SAVED:
		last_1 = now.mark_1; last_2 = now.mark_2;
		if (!now.card) { result = NO_CARD_FOLDER; break; }
		if (!playthrough || home != now.card) { playthrough = begin(now.card, of, good); home = now.card; }
		good &= remember({ now.mark_1, now.mark_2, now.head, home, now.slot, playthrough });
		break;
	case SLOTS: list_slots(); return;
	case JOIN:
		left = find_save(now.mark_1, now.mark_2, now.card); left_card = now.card;
		good = remember(now);
		if (now.mark_1 == last_1 && now.mark_2 == last_2 && good) { playthrough = now.playthrough; home = now.card; good = apply(home, playthrough, true); }
		break;
	case CHANGED: {
		const Mod m = get<Mod>(get<u32>(LINK + __builtin_offsetof(Link, mods) + 4 * LINKED(mod)));
		const Option o = get<Option>(m.options + LINKED(option) * sizeof(Option));
		if (global(m)) good = save_global(m, o);
		else if (playthrough) good = save(home, playthrough, m, o);        // else kept in memory until the first save
		break;
	}
	}
	put<u32>(LINK + __builtin_offsetof(Link, playthrough), playthrough);
	if (!good) result = NOT_WRITTEN;
	trouble(result);
	printf("[modsettings] event %d, save %08x%08x, card %08X, %s %d%s\n", event, (int)now.mark_1, (int)now.mark_2, (int)now.card, name_of(playthrough), (int)(playthrough & COUNTED),
		result == NOT_WRITTEN ? ", could not write" : result ? ", no folder on the card" : "");
}
static void all_loaded()
{
	const int n = call(ee::find_mods, game.heap(), game.heap_end());
	read_defaults();
	use_defaults(ANY);
	apply(0, EVERYWHERE, false);
	each([](int, const Mod &m, int j, const Option &o) { if (o.kind == p3s::HIDDEN) put(m.options + j * sizeof(Option) + __builtin_offsetof(Option, step), get<int>(o.value)); });
	printf("[modsettings] %d mods with settings, %d saves known\n", n, (int)head.count);
}

IRXME_PLUGIN("modsettings", 1, 0)
{
	toml = toml_library();
	if (!toml) { printf("[modsettings] needs p3toml.irx 1.1 above it in plugins.txt\n"); return MODULE_NO_RESIDENT_END; }
	saves = alloc(MOST * sizeof(Save));
	const u32 buffer = alloc(BUFFER + SLOTS_SIZE + 64);
	if (!saves || !buffer || install(ee::payload) < 0) { printf("[modsettings] not enough memory\n"); return MODULE_NO_RESIDENT_END; }
	put<u32>(LINK + __builtin_offsetof(Link, buffer), (buffer + 63) & ~63u);
	mkdir(FOLDER "modsettings");
	load_saves();
	int r = hook(ee::tell, told);
	const struct { u32 at, to, slot; } hooks[] = {
		{ 0x0014F7D0, ee::on_camp_system, ee::camp_system_slot },
		{ 0x0015B430, ee::on_title_config, ee::title_config_slot },
		{ 0x00177DB0, ee::on_build_save, ee::build_save_slot },
		{ 0x0018F2C0, ee::on_save_status, ee::save_status_slot },
		{ 0x00179030, ee::on_read_save, ee::read_save_slot },
		{ 0x00195DE0, ee::on_new_game, ee::new_game_slot },
		{ 0x001983A0, ee::on_one_frame, ee::one_frame_slot },
	};
	for (auto &h : hooks) if (r >= 0) r = hook_native(h.at, h.to, h.slot);
	if (r >= 0) r = on_loaded(all_loaded);
	if (r < 0) printf("[modsettings] could not install (%x)\n", r);
	return MODULE_RESIDENT_END;
}
