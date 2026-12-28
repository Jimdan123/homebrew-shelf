#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *title, *author, *description, *categories;
    char *file; /* CIA file name */
    char *url;
    int icon;   /* running index into the icon sheets, -1 if none */
    unsigned uniqueId; /* the app's ID on the console, 0 if unknown or unclear */
    bool installed;
    unsigned long long size; /* bytes, 0 if unknown */
} Entry;

typedef struct {
    Entry *items;
    size_t count, capacity;
} Catalog;

/* Parses Universal-DB's full.json. Keeps only 3DS CIA files served over HTTPS. */
bool catalogParse(Catalog *out, const char *json, size_t len, char *err, size_t errSize);
void catalogFree(Catalog *c);

/* True if the entry is in the category (NULL = any) and matches the search text. */
bool entryMatches(const Entry *e, const char *category, const char *search);
