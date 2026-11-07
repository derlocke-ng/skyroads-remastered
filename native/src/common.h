#ifndef SR_COMMON_H
#define SR_COMMON_H

#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;

#define SR_SCREEN_W 320
#define SR_SCREEN_H 200
#define SR_PATH_MAX 1024

/* Read a whole file. Returns NULL (and *size = 0) if it cannot be opened. */
u8 *sr_read_file(const char *path, size_t *size);

/* "dir/NAME" with the original DOS file name, falling back to lower case. */
int sr_data_path(char *out, size_t cap, const char *dir, const char *name);

void sr_die(const char *fmt, ...);
void sr_warn(const char *fmt, ...);

static inline u16 rd16le(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 rd32le(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

#endif
