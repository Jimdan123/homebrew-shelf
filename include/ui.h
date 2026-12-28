#pragma once
#include "catalog.h"

#define GRID_COLS 6
#define GRID_ROWS 3
#define PAGE_SIZE (GRID_COLS * GRID_ROWS)

typedef struct {
    const Catalog *catalog;
    size_t *shown, shownCount, cursor;
    char search[64];
} Browser;

void uiBrowse(const Browser *b);
void uiConfirm(const Browser *b);
void uiProgress(const char *title, const Browser *b, unsigned long long now, unsigned long long total);
void uiMessage(const char *title, bool good, const char *body, const char *hint);

typedef enum { HIT_NONE, HIT_SEARCH, HIT_INSTALL } Hit;
Hit uiHit(int x, int y);
