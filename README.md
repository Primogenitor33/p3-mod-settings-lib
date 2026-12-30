# p3toml: TOML settings for PS2-IRX-ME plugins

An IRX that reads a TOML file for other plugins, and saves single settings back to it. It needs only the IOP, not the game or the PS2-IRX-ME core.

## Install

Copy `p3toml.irx`, from the release or [your own build](#build), into `irxme/p3fes/` and list it in `plugins.txt` there, above every plugin that uses it. It has no game addresses, so another game with PS2-IRX-ME can use it from its own folder.
A plugin listed above it, or without it, fails to load, and the log says so.

## In an Aemulus package

Put `p3toml.irx` in the package of the plugin that uses it. It has no package of its own, because on its own it does nothing. When several packages bring it, Aemulus keeps the newest and loads it first.

## Use it in a plugin

Add `-I/path/to/p3irx-toml/include` to `IOP_INCS`, and list the functions you call in `imports.lst`:

    #include <p3toml.h>

    p3toml_IMPORTS_start
    I_toml_open
    I_toml_close
    I_toml_int
    p3toml_IMPORTS_end

```c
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
| `toml_float(doc, key, fallback_bits)` | The raw bits of a 32-bit float, as `irxme_f2u` gives them, since the IOP has no FPU |
| `toml_count(doc, key)` | The length of a list, or -1 |
| `toml_has(doc, key)` | 1 when the key exists |
| `toml_close(doc)` | Nothing. It frees the memory and logs settings that nobody read |
| `toml_free(doc)` | Nothing. The same without the log lines, for a plugin that doesn't read every setting |
| `toml_type(doc, key)` | The kind of the setting, `TOML_NONE` when it doesn't exist. The kinds are in `p3toml.h` |
| `toml_save_int(path, key, value)` | 1 when saved, else 0 |
| `toml_save_bool(path, key, value)` | 1 when saved, else 0 |
| `toml_save_float(path, key, bits)` | 1 when saved, else 0. `bits` as in `toml_float` |

- A key is a path with dots, `table.name`, and an item of a list is `table.list.0`.
- Every function accepts 0 as `doc` and then gives the fallback, so a plugin needs no check of its own.
- `path` has to stay valid until `toml_close`.
- One bad line rejects the whole file, so a plugin never runs on half of its settings.

## Saving

- Only the value is replaced. Comments, spacing, line ends, order and settings the plugin doesn't know stay byte for byte.
- A missing setting is added at the end of its table, and a missing table or file is created.
- The kind of a setting never changes. A save that would put a number over text, a list or a table is refused, and so is any save to a file with a mistake.
- The new text is read back by the parser before anything is written.
- The text goes to `mymod.toml.new` first, then to `mymod.toml`, and the copy is removed. If the game is closed in between, the next open or save finishes the job from the copy. PCSX2 has no rename for host files, so this is the way to never lose the settings.
- An open `doc` keeps its old values. Close it and open the file again to see saved ones.
- The game waits while a callback writes, so save when something changes, not every frame.

What the log says:

    [p3toml] host:irxme/p3fes/mymod.toml: file not found, using defaults
    [p3toml] host:irxme/p3fes/mymod.toml line 4: string is not closed, using defaults
    [p3toml] host:irxme/p3fes/mymod.toml line 7: sound.volume must be a whole number, using the default
    [p3toml] host:irxme/p3fes/mymod.toml line 9: volmue is not a known setting

## Supported TOML

| Supported | Not supported, reported as an error |
|---|---|
| Comments, blank lines, LF and CRLF, UTF-8 with or without a BOM | Multi-line strings |
| `[table]`, `[table.sub]`, dotted keys, quoted keys | Quoted keys that are empty or hold a dot or a backslash |
| `"text"` with escapes, `'text'` | Zero bytes in text |
| Whole numbers: decimal, `0x`, `0o`, `0b`, `_` | Numbers beyond 32 bits |
| Floats, to within the last bit of a 32-bit float | `inf`, `nan` |
| `true`, `false` | Dates and times |
| Lists of the values above, over several lines | Lists in lists, inline tables, `[[arrays of tables]]` |

Decimal numbers run from -2147483648 to 2147483647. Hexadecimal, octal and binary go up to 32 bits, for addresses.
A file can be 32 KB. Its bytes are not checked for valid UTF-8.

While a file is open it takes its own size plus 20 bytes per setting, table and list item, and `toml_close` gives that back.

## Build

Build with PS2-IRX-ME 0.9.1, commit `caa2a6f`. It is the last version for plugins in C, and what it builds runs on newer loaders too.

    export PS2DEV=/path/to/ps2dev PS2SDK=$PS2DEV/ps2sdk
    export PATH=$PATH:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2SDK/bin
    make IRXME_SDK=/path/to/ps2-irx-me
    make -C example IRXME_SDK=/path/to/ps2-irx-me

The SDK path defaults to a folder next to this one. `example/` is a plugin that uses every function.

## Tested

    python3 test/TestParser.py
    python3 test/TestIrx.py
    python3 test/TestSave.py

- `TestParser.py` builds the parser for the PC with memory checks on, and compares it with Python's own TOML reader on good, bad and unsupported files and on 20000 randomly damaged ones.
- `TestIrx.py` runs the built IRX and the example in the SDK's IOP simulator: missing, broken, binary, oversized and mistyped files, and no memory left.
- `TestSave.py` checks saving on the PC: exact edits, refusals, unreadable and read-only files, no memory left, and a stop at each step of the write. It also compares 11109 random saves with Python's TOML reader.
- In PCSX2 2.6.3 with the US disc, a script saved two settings through the flow utilities. The file kept its comments, and the values were still there after a restart.
- With PS2-IRX-ME 0.9.0 in PCSX2, Enhanced BGM read its settings through it and a script saved two. Its own compiled code is the same as before the move, so it also still loads under p3irx.

Not tested: real hardware.
