#include <loadcore.h>
#include <stdio.h>
#include <p3toml.h>

IRX_ID("tomlexample", 1, 0);

int _start(int argc, char *argv[])
{
	P3Toml *doc = toml_open("host:irxme/p3fes/example.toml");
	static char key[] = "tracks.list.0";
	int i, count;
	(void)argc; (void)argv;
	printf("[example] name %s\n", toml_str(doc, "name", "nobody"));
	printf("[example] enabled %d\n", toml_bool(doc, "enabled", 0));
	printf("[example] volume %d\n", toml_int(doc, "tracks.volume", 50));
	printf("[example] address %x\n", toml_int(doc, "tracks.address", 0));
	printf("[example] speed bits %x\n", (int)toml_float(doc, "tracks.speed", 0x3f800000));
	printf("[example] has loop %d\n", toml_has(doc, "tracks.loop"));
	count = toml_count(doc, "tracks.list");
	printf("[example] list has %d\n", count);
	for (i = 0; i < count && i < 10; i++) {
		key[sizeof(key) - 2] = '0' + i;
		printf("[example] item %d\n", toml_int(doc, key, -1));
	}
	toml_close(doc);
	return MODULE_NO_RESIDENT_END;
}
