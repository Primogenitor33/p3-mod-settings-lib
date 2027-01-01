#pragma once
#define O_RDONLY 1
#define O_WRONLY 2
#define O_CREAT 0x200
#define O_TRUNC 0x400
#define SEEK_SET 0
#define SEEK_END 2
#define open iop_open
#define close iop_close
#define read iop_read
#define write iop_write
#define lseek iop_lseek
#define remove iop_remove
#define printf iop_printf
extern "C" {
int open(const char *path, int flags);
int close(int fd);
int read(int fd, void *to, int size);
int write(int fd, void *from, int size);
int lseek(int fd, int at, int from);
int remove(const char *path);
int iop_printf(const char *format, ...);
}
