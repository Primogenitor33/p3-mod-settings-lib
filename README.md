# p3toml: TOML settings for p3irx plugins

An IRX that reads a TOML file for other plugins. It needs only the IOP, not the game or the p3irx core.

## Install

Copy `p3toml.irx` into `p3irx/` and list it in `plugins.txt` above every plugin that uses it.
A plugin listed above it, or without it, fails to load, and the log says so.

## Use it in a plugin

Add `-I/path/to/p3irx-toml/include` to `IOP_INCS`, and list the functions you call in `imports.lst`:

    #include <p3toml.h>

    p3toml_IMPORTS_start
    I_toml_open
    I_toml_close
    I_toml_int
    p3toml_IMPORTS_end

```c
P3Toml *doc = toml_open("host:p3irx/mymod.toml");
int volume = toml_int(doc, "sound.volume", 80);
toml_close(doc);
```

| Function | Returns |
|---|---|
| `toml_open(path)` | The settings, or 0 when the file is missing or broken |
| `toml_int(doc, key, fallback)` | A whole number |
| `toml_bool(doc, key, fallback)` | 1 or 0 |
| `toml_str(doc, key, fallback)` | Text, valid until `toml_close` |
| `toml_float(doc, key, fallback_bits)` | The raw bits of a 32-bit float, as `p3_f2u` gives them, since the IOP has no FPU |
| `toml_count(doc, key)` | The length of a list, or -1 |
| `toml_has(doc, key)` | 1 when the key exists |
| `toml_close(doc)` | Nothing. It frees the memory and logs settings that nobody read |

- A key is a path with dots, `table.name`, and an item of a list is `table.list.0`.
- Every function accepts 0 as `doc` and then gives the fallback, so a plugin needs no check of its own.
- `path` has to stay valid until `toml_close`.
- One bad line rejects the whole file, so a plugin never runs on half of its settings.

What the log says:

    [p3toml] host:p3irx/mymod.toml: file not found, using defaults
    [p3toml] host:p3irx/mymod.toml line 4: string is not closed, using defaults
    [p3toml] host:p3irx/mymod.toml line 7: sound.volume must be a whole number, using the default
    [p3toml] host:p3irx/mymod.toml line 9: volmue is not a known setting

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

While a file is open it takes its own size plus 16 bytes per setting, table and list item, and `toml_close` gives that back.

## Build

    export PS2DEV=/path/to/ps2dev PS2SDK=$PS2DEV/ps2sdk
    export PATH=$PATH:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2SDK/bin
    make P3IRX_SDK=/path/to/p3irx-sdk
    make -C example P3IRX_SDK=/path/to/p3irx-sdk

The SDK path defaults to a folder next to this one. `example/` is a plugin that uses every function.

## Tested

    python3 test/TestParser.py
    python3 test/TestIrx.py

- `TestParser.py` builds the parser for the PC with memory checks on, and compares it with Python's own TOML reader on good, bad and unsupported files and on 20000 randomly damaged ones.
- `TestIrx.py` runs the built IRX and the example in the SDK's IOP simulator: missing, broken, binary, oversized and mistyped files, and no memory left.

Not tested: PCSX2 or real hardware.
