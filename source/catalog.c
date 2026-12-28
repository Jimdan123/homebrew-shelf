#include "catalog.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void entryFree(Entry *e) {
    free(e->title);
    free(e->author);
    free(e->description);
    free(e->file);
    free(e->url);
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

bool entryMatches(const Entry *e, const char *search) {
    if (!search || !*search) return true;
    return containsNoCase(e->title, search) || containsNoCase(e->author, search) ||
           containsNoCase(e->description, search);
}
