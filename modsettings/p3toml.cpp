// p3toml by alexankitty, built in. Its source is in the p3toml folder and isn't changed: only its start becomes a function.
// start_p3toml() offers it to all other mods under its own name, as p3toml.irx does.
#include "../p3toml/p3toml/iop.hpp"
#undef IRXME_PLUGIN
#define IRXME_PLUGIN(name, major, minor) int start_p3toml()
#include "../p3toml/p3toml/exports.cpp"
#include "../p3toml/p3toml/toml.cpp"
#include "../p3toml/p3toml/file.cpp"
#include "../p3toml/p3toml/save.cpp"
#include "../p3toml/p3toml/main.cpp"
