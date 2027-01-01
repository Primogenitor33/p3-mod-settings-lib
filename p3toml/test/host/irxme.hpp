#pragma once
#include <ioman.h>
#define IRXME_PLUGIN(name, major, minor) int plugin_start()
#define MODULE_RESIDENT_END 0
#define MODULE_NO_RESIDENT_END 1
struct irx_export_table { int unused; };
extern "C" int RegisterLibraryEntries(irx_export_table *table);
