#include "archive.h"
#include <jansson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define ARCHIVE_ITEM "GBA-CIA-3DS"
#define META_LIMIT (8 * 1024 * 1024)
#define MAX_CIA_NAME 240

typedef struct {
    char *data;
    size_t used, capacity;
    NetProgress progress;
} Memory;

static bool memorySink(void *user, const void *data, size_t len) {
    Memory *m = user;
    if (len > m->capacity - m->used) return false;
    memcpy(m->data + m->used, data, len);
    m->used += len;
    return true;
}

/* netDownload hands the same user pointer to both callbacks, so the sink's Memory arrives here too. */
static bool memoryProgress(void *user, unsigned long long now, unsigned long long total) {
    return ((Memory *)user)->progress(NULL, now, total);
}

static bool isCiaPath(const char *name) {
    size_t n = name ? strlen(name) : 0;
    if (n < 5 || n > MAX_CIA_NAME || strcasecmp(name + n - 4, ".cia"))
        return false;

    /* Permit subfolders, but reject traversal and empty path components. */
    const char *p = name;
    while (*p) {
        const char *start = p;
        while (*p && *p != '/') {
            if (*p == '\\' || (unsigned char)*p < 0x20) return false;
            p++;
        }
        size_t part = (size_t)(p - start);
        if (!part || (part == 1 && start[0] == '.') ||
            (part == 2 && start[0] == '.' && start[1] == '.'))
            return false;
        if (*p == '/') p++;
    }
    return true;
}

static char *copyText(const char *s) {
    if (!s) s = "";
    size_t n = strlen(s);
    char *p = malloc(n + 1);
    if (p) memcpy(p, s, n + 1);
    return p;
}

static char *encodePath(const char *s) {
    static const char hex[] = "0123456789ABCDEF";
    size_t n = strlen(s);
    char *out = malloc(n * 3 + 1), *p = out;
    if (!out) return NULL;

    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') {
            *p++ = (char)c;
        } else {
            *p++ = '%';
            *p++ = hex[c >> 4];
            *p++ = hex[c & 15];
        }
    }
    *p = 0;
    return out;
}

static unsigned long long fileSize(json_t *file) {
    json_t *v = json_object_get(file, "size");
    if (json_is_integer(v) && json_integer_value(v) >= 0)
        return (unsigned long long)json_integer_value(v);
    if (json_is_string(v)) {
        const char *s = json_string_value(v);
        if (s && *s) return strtoull(s, NULL, 10);
    }
    return 0;
}

static bool appendEntry(Catalog *out, const char *name, unsigned long long size,
                        char *err, size_t errSize) {
    if (out->count == out->capacity) {
        size_t cap = out->capacity ? out->capacity * 2 : 64;
        if (cap > 20000) {
            snprintf(err, errSize, "Archive.org item contains too many files");
            return false;
        }
        Entry *p = realloc(out->items, cap * sizeof(*p));
        if (!p) {
            snprintf(err, errSize, "Out of memory");
            return false;
        }
        out->items = p;
        out->capacity = cap;
    }

    char *encoded = encodePath(name);
    if (!encoded) {
        snprintf(err, errSize, "Out of memory");
        return false;
    }
    size_t urlLen = strlen(encoded) + sizeof("https://archive.org/download/" ARCHIVE_ITEM "/");
    char *url = malloc(urlLen);
    if (!url) {
        free(encoded);
        snprintf(err, errSize, "Out of memory");
        return false;
    }
    snprintf(url, urlLen, "https://archive.org/download/%s/%s", ARCHIVE_ITEM, encoded);
    free(encoded);

    Entry e = {
        .title = copyText(name),
        .author = copyText("Archive.org"),
        .description = copyText("CIA file from the Archive.org GBA-CIA-3DS collection."),
        .file = copyText(name),
        .url = url,
        .size = size
    };
    if (!e.title || !e.author || !e.description || !e.file || !e.url) {
        free(e.title); free(e.author); free(e.description);
        free(e.file); free(e.url);
        snprintf(err, errSize, "Out of memory");
        return false;
    }
    out->items[out->count++] = e;
    return true;
}

static int byFilename(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    return strcasecmp(x->file, y->file);
}

bool archiveLoad(Catalog *out, NetProgress progress, char *err, size_t errSize) {
    memset(out, 0, sizeof(*out));
    Memory meta = {malloc(META_LIMIT), 0, META_LIMIT, progress};
    if (!meta.data) {
        snprintf(err, errSize, "Out of memory");
        return false;
    }

    char url[160];
    snprintf(url, sizeof(url), "https://archive.org/metadata/%s", ARCHIVE_ITEM);
    bool downloaded = netDownload(url, memorySink, memoryProgress, &meta, err, errSize);
    if (!downloaded) {
        free(meta.data);
        return false;
    }

    json_error_t je;
    json_t *root = json_loadb(meta.data, meta.used, 0, &je);
    free(meta.data);
    if (!json_is_object(root)) {
        snprintf(err, errSize, "Archive.org returned invalid metadata");
        if (root) json_decref(root);
        return false;
    }

    json_t *files = json_object_get(root, "files");
    if (!json_is_array(files)) {
        json_decref(root);
        snprintf(err, errSize, "Archive.org metadata has no file list");
        return false;
    }

    size_t i;
    json_t *file;
    json_array_foreach(files, i, file) {
        const char *name = json_string_value(json_object_get(file, "name"));
        if (!isCiaPath(name)) continue;
        if (!appendEntry(out, name, fileSize(file), err, errSize)) {
            json_decref(root);
            catalogFree(out);
            return false;
        }
    }
    json_decref(root);

    if (!out->count) {
        snprintf(err, errSize, "No .cia files were found in this Archive.org item");
        catalogFree(out);
        return false;
    }
    qsort(out->items, out->count, sizeof(Entry), byFilename);
    return true;
}
