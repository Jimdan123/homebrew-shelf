#include "catalog.h"
#include <jansson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* Copies text on one line. Drops 4-byte UTF-8 characters (emoji), which the 3DS font lacks. */
static char *cleanCopy(const char *s) {
    if (!s) s = "";
    char *out = malloc(strlen(s) + 1), *o = out;
    if (!out) return NULL;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 0xF0) {
            while (((unsigned char)s[1] & 0xC0) == 0x80) s++;
        } else {
            *o++ = c < 0x20 || c == 0x7F ? ' ' : (char)c;
        }
    }
    *o = 0;
    return out;
}

static const char *str(json_t *obj, const char *key) {
    return json_string_value(json_object_get(obj, key));
}

static bool arrayHas(json_t *arr, const char *want) {
    size_t i;
    json_t *v;
    json_array_foreach(arr, i, v) {
        const char *s = json_string_value(v);
        if (s && !strcmp(s, want)) return true;
    }
    return false;
}

static char *joinCategories(json_t *arr) {
    char buf[128] = "";
    size_t i, n = 0;
    json_t *v;
    json_array_foreach(arr, i, v) {
        const char *s = json_string_value(v);
        if (!s || n + strlen(s) + 3 > sizeof(buf)) continue;
        n += snprintf(buf + n, sizeof(buf) - n, "%s%s", n ? ", " : "", s);
    }
    return cleanCopy(buf);
}

static void entryFree(Entry *e) {
    free(e->title);
    free(e->author);
    free(e->description);
    free(e->categories);
    free(e->file);
    free(e->url);
}

static bool addEntry(Catalog *c, json_t *app, const char *file, json_t *dl, unsigned uniqueId) {
    if (c->count == c->capacity) {
        size_t cap = c->capacity ? c->capacity * 2 : 128;
        Entry *p = realloc(c->items, cap * sizeof(Entry));
        if (!p) return false;
        c->items = p;
        c->capacity = cap;
    }
    json_t *icon = json_object_get(app, "icon_index");
    Entry e = {
        .title = cleanCopy(str(app, "title")),
        .author = cleanCopy(str(app, "author")),
        .description = cleanCopy(str(app, "description")),
        .categories = joinCategories(json_object_get(app, "categories")),
        .file = cleanCopy(file),
        .url = strdup(str(dl, "url")),
        .icon = json_is_integer(icon) ? (int)json_integer_value(icon) : -1,
        .uniqueId = uniqueId,
        .size = (unsigned long long)json_integer_value(json_object_get(dl, "size")),
    };
    if (!e.title || !e.author || !e.description || !e.categories || !e.file || !e.url) {
        entryFree(&e);
        return false;
    }
    c->items[c->count++] = e;
    return true;
}

static int byTitle(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    int r = strcasecmp(x->title, y->title);
    return r ? r : strcasecmp(x->file, y->file);
}

static bool isCia(const char *file) {
    size_t n = strlen(file);
    return n >= 4 && !strcasecmp(file + n - 4, ".cia");
}

/* Only trust the ID when the app has exactly one CIA and one ID. */
static unsigned findUniqueId(json_t *app) {
    json_t *ids = json_object_get(app, "unique_ids"), *dl;
    const char *file;
    int cias = 0;
    json_object_foreach(json_object_get(app, "downloads"), file, dl) cias += isCia(file);
    return cias == 1 && json_array_size(ids) == 1 ? (unsigned)json_integer_value(json_array_get(ids, 0)) : 0;
}

/* A few apps share an ID, so finding it on the console would not say which one it is. */
static void dropSharedIds(Catalog *c) {
    for (size_t i = 0; i < c->count; i++) {
        unsigned id = c->items[i].uniqueId;
        bool shared = false;
        for (size_t j = i + 1; id && j < c->count; j++)
            if (c->items[j].uniqueId == id) {
                c->items[j].uniqueId = 0;
                shared = true;
            }
        if (shared) c->items[i].uniqueId = 0;
    }
}

bool catalogParse(Catalog *out, const char *json, size_t len, char *err, size_t errSize) {
    memset(out, 0, sizeof(*out));
    json_error_t je;
    json_t *root = json_loadb(json, len, 0, &je);
    if (!json_is_array(root)) {
        snprintf(err, errSize, "Bad catalog: %s", root ? "not a list" : je.text);
        json_decref(root);
        return false;
    }

    size_t i;
    json_t *app;
    json_array_foreach(root, i, app) {
        if (!arrayHas(json_object_get(app, "systems"), "3DS")) continue;
        unsigned uniqueId = findUniqueId(app);
        const char *file;
        json_t *dl;
        json_object_foreach(json_object_get(app, "downloads"), file, dl) {
            const char *url = str(dl, "url");
            if (!isCia(file)) continue;
            if (!url || strncmp(url, "https://", 8)) continue;
            if (!addEntry(out, app, file, dl, uniqueId)) {
                snprintf(err, errSize, "Out of memory");
                json_decref(root);
                catalogFree(out);
                return false;
            }
        }
    }
    json_decref(root);
    if (!out->count) {
        snprintf(err, errSize, "The catalog has no CIA files");
        catalogFree(out);
        return false;
    }
    dropSharedIds(out);
    qsort(out->items, out->count, sizeof(Entry), byTitle);
    return true;
}

void catalogFree(Catalog *c) {
    for (size_t i = 0; i < c->count; i++) entryFree(&c->items[i]);
    free(c->items);
    memset(c, 0, sizeof(*c));
}

static bool containsNoCase(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    for (; *hay; hay++)
        if (!strncasecmp(hay, needle, n)) return true;
    return n == 0;
}

bool entryMatches(const Entry *e, const char *category, const char *search) {
    if (category && !containsNoCase(e->categories, category)) return false;
    if (!search || !*search) return true;
    return containsNoCase(e->title, search) || containsNoCase(e->author, search) ||
           containsNoCase(e->description, search);
}
