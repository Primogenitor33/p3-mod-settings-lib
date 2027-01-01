// What the two halves of modsettings.irx tell each other.
#pragma once
enum Event : int { NEW_GAME = 1, LOADED, SAVED, CHANGED, SLOTS, JOIN };
constexpr int MODS = 48, SLOT_COUNT = 16, LISTED = 64;
constexpr unsigned BUFFER = 4096, SLOTS_SIZE = 512;
// A playthrough is a number, counted for each card and each part of the game: Journey 1, Answer 1. 0 is none.
constexpr unsigned ANSWER = 0x10000, COUNTED = 0xFFFF;
enum Trouble : int { FINE, NOT_WRITTEN, NO_CARD_FOLDER };
#define OWN_FILE "modsettings.toml"
struct Link {
	int event;
	unsigned mark_1, mark_2;        // LOADED, SAVED, JOIN: the save's fingerprint
	unsigned head;                  // the same of its first 52 bytes, which is what a list of saves reads
	unsigned card;                  // the ID in our folder on the memory card, 0: it has none
	unsigned part;                  // 0 or ANSWER
	unsigned slot;                  // LOADED, SAVED, JOIN: 0 to 15
	int mod, option;                // CHANGED
	unsigned target;                // JOIN: the playthrough this save belongs to
	int count;
	unsigned mods[MODS];
	unsigned playthrough;           // the current one, 0: not saved yet
	int trouble;
	unsigned heads[SLOT_COUNT];     // SLOTS: in, 0 is an empty slot
	unsigned plays[SLOT_COUNT];     // out, 0: not linked
	int listed;                     // out: the playthroughs of this card and part
	unsigned list[LISTED];
	unsigned own_address;           // our own settings: one value for everything, in OWN_FILE
	unsigned buffer;                // BUFFER bytes of EE memory for the card, then SLOTS_SIZE for the list of slots
};
