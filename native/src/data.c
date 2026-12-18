#include "common.h"
#include <miniz.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct sr_data {
    mz_zip_archive zip;
    char root[SR_PATH_MAX]; /* Folder on disk or prefix inside the ZIP, including separator. */
};

static u8 *read_file(const char *path, size_t *size) {
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    u8 *buf = malloc((size_t)n + 1);
    if (!buf) sr_die("out of memory reading %s", path);
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    buf[n] = 0;
    *size = (size_t)n;
    return buf;
}

static int same_name(const char *s, const char *lower) {
    while (*s && tolower((unsigned char)*s) == *lower) {
        s++;
        lower++;
    }
    return !*s && !*lower;
}

int sr_data_is_zip(const char *path) {
    const char *ext = strrchr(path, '.');
    return ext && same_name(ext, ".zip");
}

/* Pick the shallowest directory containing ROADS.LZS. Keep its exact prefix
 * (even DOS backslashes) so no files from another copy get mixed in. */
static int find_game(sr_data *data) {
    mz_zip_archive *zip = &data->zip;
    mz_uint count = mz_zip_reader_get_num_files(zip);
    if (count > 4096) return 0;
    int best = SR_PATH_MAX;
    for (mz_uint i = 0; i < count; i++) {
        char path[SR_PATH_MAX];
        mz_uint n = mz_zip_reader_get_filename(zip, i, path, sizeof path);
        if (!n || n >= sizeof path || strlen(path) + 1 != n || *path == '/' || *path == '\\' ||
            strchr(path, ':'))
            continue;
        int depth = 0;
        const char *name = path;
        for (const char *p = path; *p; p++) {
            if (*p != '/' && *p != '\\') continue;
            if ((p - name == 2 && !strncmp(name, "..", 2)) ||
                (p - name == 8 && !strncmp(name, "__MACOSX", 8))) {
                depth = SR_PATH_MAX;
                break;
            }
            name = p + 1;
            depth++;
        }
        if (depth >= best || !same_name(name, "roads.lzs")) continue;
        memcpy(data->root, path, (size_t)(name - path));
        data->root[name - path] = 0;
        best = depth;
        if (!depth) break;
    }
    return best < SR_PATH_MAX;
}

sr_data *sr_data_open(const char *path) {
    sr_data *data = calloc(1, sizeof *data);
    if (!data) sr_die("out of memory");
    if (sr_data_is_zip(path)) {
        if (mz_zip_reader_init_file(&data->zip, path, 0) && find_game(data)) return data;
    } else {
        size_t len = strlen(path);
        if (len && len + 1 < sizeof data->root) {
            memcpy(data->root, path, len);
            if (path[len - 1] != '/' && path[len - 1] != '\\') data->root[len] = '/';
            return data;
        }
    }
    sr_data_close(data);
    return NULL;
}

void sr_data_close(sr_data *data) {
    if (!data) return;
    if (mz_zip_get_mode(&data->zip) == MZ_ZIP_MODE_READING) mz_zip_reader_end(&data->zip);
    free(data);
}

u8 *sr_data_read(sr_data *data, const char *name, size_t *size) {
    *size = 0;
    char path[SR_PATH_MAX];
    if (strpbrk(name, "/\\:") || snprintf(path, sizeof path, "%s%s", data->root, name) >= (int)sizeof path)
        return NULL;
    mz_zip_archive *zip = &data->zip;
    if (mz_zip_get_mode(zip) != MZ_ZIP_MODE_READING) {
        u8 *buf = read_file(path, size);
        if (buf) return buf;
        for (char *p = path + strlen(data->root); *p; p++)
            *p = (char)tolower((unsigned char)*p);
        return read_file(path, size);
    }

    /* miniz looks up names case-insensitively and checks CRC on extraction.
     * The largest original file is under 100 KiB. Never unpack to disk. */
    int index = mz_zip_reader_locate_file(zip, path, NULL, 0);
    mz_zip_archive_file_stat stat;
    if (index < 0 || !mz_zip_reader_file_stat(zip, (mz_uint)index, &stat) || !stat.m_is_supported ||
        stat.m_is_directory || !stat.m_uncomp_size || stat.m_uncomp_size > 1024 * 1024)
        return NULL;
    size_t n = (size_t)stat.m_uncomp_size;
    u8 *buf = malloc(n + 1);
    if (!buf) sr_die("out of memory reading %s", name);
    if (!mz_zip_reader_extract_to_mem(zip, (mz_uint)index, buf, n, 0)) {
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    *size = n;
    return buf;
}
