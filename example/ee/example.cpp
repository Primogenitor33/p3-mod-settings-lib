// The smallest mod with settings: it only tells the log what they are, and counts in a hidden one how often it did.
#include <irxme_ram.hpp>
#include "../../include/p3settings.hpp"
using namespace irxme;

static int greet = 1, times = 3, mood = 1, told = 0;
static constexpr const char *moods[] = { "Gloomy", "Fine", "Great" };
static void changed() { told++; print("[example] greet %d, times %d, mood %s, told %d\n", greet, times, moods[mood], told); }

P3_SETTINGS("example", "Example Mod", changed, nullptr,
	p3s::toggle("greet", "Greeting", "Say hello in the log.", greet, 1),
	p3s::when(greet, 1),                                    // these two don't matter without a greeting
	p3s::number("times", "How often", "From 0 to 10 times.", times, 3, 0, 10),
	p3s::choice("mood", "Mood", "How the greeting sounds.", mood, moods, 1),
	p3s::hidden("told", told));

IRXME_RAM_PLUGIN("example") { changed(); }
