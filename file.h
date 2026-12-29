#ifndef FILE_H
#define FILE_H
#include "toml.h"

#define MAX_FILE 0x8000

enum { FILE_NOT_FOUND = -1, FILE_UNREADABLE = -2, FILE_TOO_LARGE = -3, FILE_NO_MEMORY = -4 };

const char *file_problem(int code);
int file_read(const char *path, int extra, char **text);
void file_finish(const char *path);
int file_replace(const char *path, char *text, int size);
P3Toml *toml_load(const char *path, char *text, int size);
#endif
