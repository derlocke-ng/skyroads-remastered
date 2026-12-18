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

/* One DOS game directory, either loose or inside a ZIP. */
typedef struct sr_data sr_data;
int sr_data_is_zip(const char *path);
sr_data *sr_data_open(const char *path);
void sr_data_close(sr_data *data);
/* Caller owns the returned buffer. Failure returns NULL and sets *size to zero. */
u8 *sr_data_read(sr_data *data, const char *name, size_t *size);

void sr_die(const char *fmt, ...);
void sr_warn(const char *fmt, ...);

static inline u16 rd16le(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 rd32le(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

#endif
