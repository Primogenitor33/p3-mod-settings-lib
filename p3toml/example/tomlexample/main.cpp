#define IRXME_ANY_GAME
#include <irxme.hpp>
#include "../../include/p3toml.hpp"

IRXME_PLUGIN("tomlexample", 1, 0)
{
	P3Toml *doc = toml_open("host:irxme/p3fes/example.toml");
	static char key[] = "tracks.list.0";
	printf("[example] name %s\n", toml_str(doc, "name", "nobody"));
	printf("[example] enabled %d\n", toml_bool(doc, "enabled", 0));
	printf("[example] volume %d\n", toml_int(doc, "tracks.volume", 50));
	printf("[example] address %x\n", toml_int(doc, "tracks.address", 0));
	printf("[example] speed bits %x\n", static_cast<int>(toml_float(doc, "tracks.speed", irxme::bits(1.0f))));
	printf("[example] has loop %d\n", toml_has(doc, "tracks.loop"));
	const int count = toml_count(doc, "tracks.list");
	printf("[example] list has %d\n", count);
	for (int i = 0; i < count && i < 10; i++) {
		key[sizeof(key) - 2] = '0' + i;
		printf("[example] item %d\n", toml_int(doc, key, -1));
	}
	toml_close(doc);
	return MODULE_NO_RESIDENT_END;
}
