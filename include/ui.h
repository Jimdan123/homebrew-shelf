#pragma once
#include "catalog.h"

#define GRID_COLS 5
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
void uiConfirm(const Entry *e);
void uiProgress(const char *title, const Entry *e, unsigned long long now, unsigned long long total);
void uiMessage(const char *title, bool good, const char *body, const char *hint);

/* What a touch at (x, y) hit. Return -1 for nothing. */
int uiHitTab(int x, int y);
int uiHitIcon(int x, int y); /* 0 to PAGE_SIZE - 1 */
