asm(".text\n .globl p3toml_exports\n .type p3toml_exports, @object\np3toml_exports:\n"
    " .word 0x41c00000, 0\n .byte 1, 1, 0, 0\n .ascii \"p3toml\\0\\0\"\n"
    " .word _start, p3toml_nothing, p3toml_nothing, p3toml_nothing\n"
    " .word toml_open, toml_close, toml_has, toml_count, toml_int, toml_bool, toml_float, toml_str, toml_type, toml_free\n"
    " .word toml_save_int, toml_save_bool, toml_save_float\n"
    " .word 0\n .size p3toml_exports, . - p3toml_exports\n");
extern "C" void p3toml_nothing() {}
