// Mod Settings for an .irx without EE code. See p3settings.hpp for what it does.
//
//   static p3s::List<2> settings;
//   IRXME_PLUGIN("mymod", 1, 0)
//   {
//       settings.toggle("loud", "Loud steps", "Everybody hears you.", 1);
//       settings.number("speed", "Speed", "How fast you walk.", 5, 1, 10);
//       settings.publish("mymod", "My Mod");
//       ...
//   }
//   if (settings[0]) ...            // in a callback: the value now. It is read from the EE, so don't do it needlessly
//
// settings.hidden("seen", 0) is kept, too, but the player doesn't see it. Change it with settings.set(2, 1): the third one.
//
// settings.when(0, 1) before others: they are only shown while the first setting is 1. It counts up to the next settings.when(...)
// or settings.always(), and isn't counted as a setting itself.
//
// settings.publish_global("mymod", "My Mod") is for a mod whose settings are the same in every playthrough.
//
// The same table in EE memory as every other mod has. If there is no memory for it, the defaults stay.
#pragma once
#include <irxme.hpp>
#include "p3settings.hpp"

namespace p3s {
template <int N> class List {
	struct Condition { int on, from, to; };                       // on: the number of a setting, or -1 for none
	Option options[N] = {};
	Condition conditions[N] = {}, now = { -1, 0, 0 };
	int count = 0;
	u32 values = 0;
	static u32 text(const char *s)
	{
		if (!s) return 0;
		int n = 0;
		while (s[n]) n++;
		const u32 at = irxme::alloc(n + 1);
		if (at) irxme::write(at, s, n + 1);
		return at;
	}
	void add(const Option &o) { if (count < N) { conditions[count] = now; options[count++] = o; } }
public:
	void toggle(const char *key, const char *label, const char *help, int otherwise) { add({ key, label, help, TOGGLE, nullptr, otherwise, 0, 1, 1, nullptr }); }
	void number(const char *key, const char *label, const char *help, int otherwise, int min, int max, int step = 1) { add({ key, label, help, NUMBER, nullptr, otherwise, min, max, step, nullptr }); }
	template <int M> void choice(const char *key, const char *label, const char *help, const char *const (&names)[M], int otherwise = 0)
	{ add({ key, label, help, CHOICE, nullptr, otherwise, 0, M - 1, 1, names }); }

	void hidden(const char *key, int otherwise = 0, int min = -0x7FFFFFFF - 1, int max = 0x7FFFFFFF) { add({ key, nullptr, nullptr, HIDDEN, nullptr, otherwise, min, max, otherwise, nullptr }); }

	void when(int setting, int from, int to) { now = { setting, from, to }; }
	void when(int setting, int value) { when(setting, value, value); }
	void always() { now = { -1, 0, 0 }; }

	// Call one of them once, while the plugin loads.
	bool publish(const char *id, const char *title, const char *file = nullptr, const char *file_table = nullptr) { return publish_as(VERSION, id, title, file, file_table); }
	bool publish_global(const char *id, const char *title, const char *file = nullptr, const char *file_table = nullptr) { return publish_as(VERSION | GLOBAL, id, title, file, file_table); }
private:
	bool publish_as(u32 version, const char *id, const char *title, const char *file, const char *file_table)
	{
		int entries = count;
		Condition last = { -1, 0, 0 };
		const auto differs = [&](const Condition &c) { return c.on != last.on || c.from != last.from || c.to != last.to; };
		for (int i = 0; i < count; i++) if (differs(conditions[i])) { last = conditions[i]; entries++; }
		if (entries != count) version |= CONDITIONS;
		last = { -1, 0, 0 };
		const u32 list = irxme::alloc(entries * sizeof(Option)), mod = irxme::alloc(sizeof(Mod)), numbers = irxme::alloc(4 * N);
		if (!list || !mod || !numbers) return false;
		for (int i = 0, at = 0; i < count; i++) {
			if (differs(conditions[i])) {
				last = conditions[i];
				const u32 words[] = { 0, 0, 0, (u32)CONDITION, last.on < 0 ? 0 : numbers + 4 * last.on, 0, (u32)last.from, (u32)last.to, 0, 0 };
				irxme::write(list + at++ * sizeof(Option), words, sizeof(words));
			}
			const Option &o = options[i];
			u32 names = 0;
			if (o.names) {
				if (!(names = irxme::alloc(4 * (o.max + 1)))) return false;
				for (int j = 0; j <= o.max; j++) irxme::put(names + 4 * j, text(o.names[j]));
			}
			const u32 words[] = { text(o.key), text(o.label), text(o.help), (u32)o.kind, numbers + 4 * i, (u32)o.otherwise, (u32)o.min, (u32)o.max, (u32)o.step, names };
			static_assert(sizeof(words) == sizeof(Option));
			irxme::write(list + at++ * sizeof(Option), words, sizeof(words));
			irxme::put(numbers + 4 * i, o.otherwise);
		}
		const u32 head[] = { MARK_1, MARK_2, mod, version, text(id), text(title), text(file), text(file_table), list, (u32)entries, 0 };
		static_assert(sizeof(head) == sizeof(Mod));
		values = numbers;
		return irxme::write(mod, head, sizeof(head)) >= 0;
	}
public:
	void set(int i, int value) { if (values) irxme::put(values + 4 * i, value); }       // only for a hidden one
	int operator[](int i) const { return values ? irxme::get<int>(values + 4 * i) : options[i].otherwise; }
};
}
