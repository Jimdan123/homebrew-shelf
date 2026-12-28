#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *title, *author, *description;
    char *file; /* CIA file name */
    char *url;
    unsigned long long size; /* bytes, 0 if unknown */
} Entry;

typedef struct {
    Entry *items;
    size_t count, capacity;
} Catalog;

void catalogFree(Catalog *c);

/* True if the entry matches the search text. */
bool entryMatches(const Entry *e, const char *search);
