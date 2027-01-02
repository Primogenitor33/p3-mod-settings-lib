// Mod Settings for Persona 3 FES: lets a mod be configured in the game, under Config in the camp menu and the main menu.
// For code on the EE: a .ram plugin, or the ee folder of an .irx. For an .irx without one: p3settings_irx.hpp.
//
//   static int speed = 1, loud = 1;
//   static constexpr const char *speeds[] = { "Slow", "Normal", "Fast" };
//   P3_SETTINGS("mymod", "My Mod", nullptr, nullptr,
//       p3s::choice("speed", "Walking speed", "How fast you walk.", speed, speeds, 1),
//       p3s::toggle("loud", "Loud steps", "Everybody hears you.", loud, 1));
//
// The last number is the default: the same as the value of the variable. A choice counts from 0.
// That is all: use the variables. They hold your defaults until the player changes something or loads a game, then what
// was chosen in that playthrough. Only change them yourself if they are p3s::hidden(...). modsettings.irx finds the list by itself. Without it the variables keep their defaults.
//
// Settings that only matter when another one is on: put p3s::when(loud, 1) in front of them. They are shown while loud is 1.
// It counts up to the next p3s::when(...) or p3s::always().
//
// P3_SETTINGS_GLOBAL(...) takes the same, for a mod whose settings are the same in every playthrough.
#pragma once

namespace p3s {
enum Kind : int { TOGGLE, NUMBER, CHOICE, HIDDEN, CONDITION };
struct Option {
	const char *key;                // in the TOML file: letters, digits, _ and -
	const char *label, *help;
	int kind;
	int *value;
	int otherwise, min, max, step;  // otherwise: the default. step of a HIDDEN one: used by modsettings.irx
	const char *const *names;       // of a CHOICE
};                                      // a CONDITION has only value, min and max: what follows is shown while value is from min to max
constexpr unsigned MARK_1 = 0x53443350, MARK_2 = 0x31475453, MARK_BUTTONS = 0x314E5442, VERSION = 1, GLOBAL = 0x100, CONDITIONS = 0x200;
struct Mod {
	unsigned mark_1, mark_2;
	const Mod *self;                // tells the real thing from a copy of it
	unsigned version;               // VERSION, with GLOBAL: the same values in every playthrough, with CONDITIONS: has some
	const char *id, *title;         // id: the table in the TOML file, never change it
	const char *file;               // your own TOML file in irxme/p3fes with the defaults, or nullptr. Keys as in "file_table.key"
	const char *file_table;         // the table in it, or nullptr for none
	const Option *options;
	int count;
	void (*changed)();              // called in the game's thread after values changed, or nullptr
};

// For a mod that shows the buttons of another controller: draws what the tabs at the top of Config have for L1 and R1.
enum Button : int { BUTTON_L, BUTTON_R };
struct Buttons {
	unsigned mark_1, mark_2;
	const Buttons *self;
	unsigned version;
	bool (*draw)(int button, int x, int y, int w, int h);
};

constexpr Option toggle(const char *key, const char *label, const char *help, int &value, int otherwise = 0)
{ return { key, label, help, TOGGLE, &value, otherwise, 0, 1, 1, nullptr }; }
constexpr Option number(const char *key, const char *label, const char *help, int &value, int otherwise, int min, int max, int step = 1)
{ return { key, label, help, NUMBER, &value, otherwise, min, max, step, nullptr }; }
template <int N> constexpr Option choice(const char *key, const char *label, const char *help, int &value, const char *const (&names)[N], int otherwise = 0)
{ return { key, label, help, CHOICE, &value, otherwise, 0, N - 1, 1, names }; }
// Kept for each playthrough like the others, but the player doesn't see it: your mod changes the variable.
constexpr Option hidden(const char *key, int &value, int otherwise = 0, int min = -0x7FFFFFFF - 1, int max = 0x7FFFFFFF)
{ return { key, nullptr, nullptr, HIDDEN, &value, otherwise, min, max, otherwise, nullptr }; }
// What follows is only shown while the variable has this value, or one of from ... to. Mostly the variable of a setting above it:
// if that one isn't shown, these aren't either. Settings that aren't shown keep their values.
constexpr Option when(int &variable, int from, int to) { return { nullptr, nullptr, nullptr, CONDITION, &variable, 0, from, to, 0, nullptr }; }
constexpr Option when(int &variable, int value) { return when(variable, value, value); }
constexpr Option always() { return { nullptr, nullptr, nullptr, CONDITION, nullptr, 0, 0, 0, 0, nullptr }; }
template <int N> constexpr unsigned flags(const Option (&&options)[N]) { for (const Option &o : options) if (o.kind == CONDITION) return CONDITIONS; return 0; }
}

// P3_SETTINGS(id, title, changed, file, options...)
#define P3_SETTINGS(id, title, changed, file, ...) P3_SETTINGS_TABLE(id, title, changed, file, nullptr, __VA_ARGS__)
#define P3_SETTINGS_TABLE(id, title, changed, file, table, ...) P3_SETTINGS_MOD(p3s::VERSION, id, title, changed, file, table, __VA_ARGS__)
#define P3_SETTINGS_GLOBAL(id, title, changed, file, ...) P3_SETTINGS_GLOBAL_TABLE(id, title, changed, file, nullptr, __VA_ARGS__)
#define P3_SETTINGS_GLOBAL_TABLE(id, title, changed, file, table, ...) P3_SETTINGS_MOD(p3s::VERSION | p3s::GLOBAL, id, title, changed, file, table, __VA_ARGS__)
#define P3_SETTINGS_MOD(version, id, title, changed, file, table, ...) \
	static constinit p3s::Option p3_settings_options[] = { __VA_ARGS__ }; \
	extern "C" { extern p3s::Mod p3_settings_mod; \
	__attribute__((used, externally_visible, aligned(16))) constinit p3s::Mod p3_settings_mod = { p3s::MARK_1, p3s::MARK_2, &p3_settings_mod, (version) | p3s::flags({ __VA_ARGS__ }), id, title, file, table, \
		p3_settings_options, sizeof(p3_settings_options) / sizeof(p3s::Option), changed }; }

// P3_BUTTONS(draw): bool draw(int button, int x, int y, int w, int h) is called in the game's thread, in every frame that
// shows the tabs, once for p3s::BUTTON_L and once for p3s::BUTTON_R. Draw your button inside x, y, w, h, at depth 1, and
// return true. Return false to have L1 or R1 drawn as always. Only one mod can do this.
#define P3_BUTTONS(draw) \
	extern "C" { extern p3s::Buttons p3_settings_buttons; \
	__attribute__((used, externally_visible, aligned(16))) constinit p3s::Buttons p3_settings_buttons = { p3s::MARK_1, p3s::MARK_BUTTONS, &p3_settings_buttons, p3s::VERSION, draw }; }
