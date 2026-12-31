# p3toml

Reads and saves TOML settings for [PS2-IRX-ME](https://github.com/Primogenitor33/ps2-irx-me) plugins, in any game.

## Install

Plugins that need it bring it along. By hand, copy `p3toml.irx`, from the release or [your own build](#build), into `irxme/p3fes/` and put it in `plugins.txt` above every plugin that uses it.

In an Aemulus package, put it next to your plugin.

## Use it in a plugin

Include the header, after `irxme.hpp`:

```cpp
#include "../../p3irx-toml/include/p3toml.hpp"

P3Toml *doc = toml_open("host:irxme/p3fes/mymod.toml");
int volume = toml_int(doc, "sound.volume", 80);
toml_close(doc);
```

| Function | Returns |
|---|---|
| `toml_open(path)` | The settings, or 0 when the file is missing or broken |
| `toml_int(doc, key, fallback)` | A whole number |
| `toml_bool(doc, key, fallback)` | 1 or 0 |
| `toml_str(doc, key, fallback)` | Text, valid until `toml_close` |
| `toml_float(doc, key, fallback_bits)` | The bits of a 32-bit float |
| `toml_count(doc, key)` | The length of a list, or -1 |
| `toml_has(doc, key)` | 1 when the key exists |
| `toml_type(doc, key)` | The kind of the setting, see `p3toml.hpp` |
| `toml_close(doc)` | Frees the memory and logs settings that nobody read |
| `toml_free(doc)` | Frees the memory |
| `toml_save_int`, `toml_save_bool`, `toml_save_float` `(path, key, value)` | 1 when saved, else 0 |

- A key is `table.name`, and an item of a list is `table.list.0`.
- With 0 as `doc`, every function gives the fallback.
- One bad line rejects the whole file. The log names the line.
- Saving keeps comments and order, and creates what's missing. It never changes the kind of a setting.
- Open the file again to see saved values.
- Save when something changes, not every frame.

`example/` uses every function.

## Supported TOML

Tables, dotted and quoted keys, text, 32-bit whole numbers and floats, `true` and `false`, and lists, up to 32 KB.

Not supported: multi-line strings, dates, `inf`, `nan`, lists in lists, inline tables and `[[arrays of tables]]`.

## Build

You need [the toolchain](https://github.com/Primogenitor33/ps2-irx-me/blob/main/docs/TOOLCHAIN.md) and PS2-IRX-ME.

    git clone https://github.com/Primogenitor33/ps2-irx-me ../ps2-irx-me
    (cd ../ps2-irx-me && g++ -std=c++23 -O2 -Iinclude -Igames -o irxme tools/*.cpp games/games.cpp)
    ../ps2-irx-me/irxme plugin p3toml --game p3fes --out build

## Credits

Alexankitty. GPLv3, see `LICENSE`.
