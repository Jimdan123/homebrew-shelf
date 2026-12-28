#pragma once
#include "catalog.h"

#define GRID_COLS 6
#define GRID_ROWS 3
#define PAGE_SIZE (GRID_COLS * GRID_ROWS)
#define CATEGORY_COUNT 7

extern const char *const uiCategories[CATEGORY_COUNT]; /* Universal-DB names, NULL = all */

typedef struct {
    const Catalog *catalog;
    size_t *shown, shownCount, cursor;
    int category;
    char search[64];
} Browser;

void uiBrowse(const Browser *b);
void uiConfirm(const Browser *b);
/* b is NULL while the list is still loading. */
void uiProgress(const char *title, const Browser *b, unsigned long long now, unsigned long long total);
void uiMessage(const char *title, bool good, const char *body, const char *hint);

typedef enum { HIT_NONE, HIT_SEARCH, HIT_INSTALL, HIT_CATEGORY } Hit;
Hit uiHit(int x, int y); /* what a touch on the browse screen landed on */
