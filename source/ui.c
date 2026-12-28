/* All the screens. The top screen shows the selected app; the touch screen is a set of shelves. */
#include "ui.h"
#include "draw.h"
#include <stdio.h>
#include <string.h>

#define BG RGB(27, 36, 66)
#define PANEL RGB(43, 58, 103)
#define WOOD RGB(196, 148, 96)
#define WOOD_DARK RGB(132, 94, 58)
#define CREAM RGB(244, 228, 193)
#define WHITE RGB(255, 255, 255)
#define MUTED RGB(164, 176, 210)
#define ORANGE RGB(255, 179, 71)
#define TEAL RGB(78, 205, 196)
#define RED RGB(255, 107, 107)

#define TAB_H 26
#define TAB_W (320.0f / CATEGORY_COUNT)
#define CELL_W 64
#define CELL_H 64
#define GRID_Y 28
#define ICON 48

const char *const uiCategories[CATEGORY_COUNT] = {NULL, "game", "utility", "app", "emulator", "media", "save-tool"};
static const char *const tabNames[CATEGORY_COUNT] = {"All", "Games", "Tools", "Apps", "Emus", "Media", "Saves"};

/* ---------- text ---------- */

static size_t decode(const char *s, uint32_t *cp) {
    unsigned char c = (unsigned char)s[0];
    size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : 3;
    *cp = n == 1 ? c : c & (n == 2 ? 0x1F : 0x0F);
    for (size_t i = 1; i < n; i++) {
        if (((unsigned char)s[i] & 0xC0) != 0x80) return i; /* broken text: skip it */
        *cp = *cp << 6 | ((unsigned char)s[i] & 0x3F);
    }
    return n;
}

static float textWidth(const char *s, float scale) {
    float w = 0;
    uint32_t cp;
    while (*s) {
        s += decode(s, &cp);
        w += drawCharWidth(cp, scale);
    }
    return w;
}

/* Draws up to maxLines lines, breaking at spaces, with "..." if text is left over.
 * Returns how many lines it drew. */
static int textBox(float x, float y, float width, int maxLines, float scale, uint32_t color, const char *s) {
    float dots = 3 * drawCharWidth('.', scale);
    int line = 0;
    while (*s == ' ') s++;
    while (*s && line < maxLines) {
        bool last = line == maxLines - 1;
        float w = 0;
        size_t i = 0, space = 0, dotFit = 0;
        while (s[i]) {
            uint32_t cp;
            size_t n = decode(s + i, &cp);
            float cw = drawCharWidth(cp, scale);
            if (w + cw > width) break;
            if (cp == ' ') space = i;
            w += cw;
            i += n;
            if (w + dots <= width) dotFit = i;
        }
        char buf[256];
        bool cut = s[i] != 0;
        size_t len = !cut ? i : last ? dotFit : space ? space : i;
        if (!len && cut) len = i ? i : 1;
        if (len > sizeof(buf) - 4) len = sizeof(buf) - 4;
        memcpy(buf, s, len);
        strcpy(buf + len, cut && last ? "..." : "");
        drawText(x, y + line * 30 * scale, scale, color, buf);
        s += len;
        while (*s == ' ') s++;
        line++;
    }
    return line;
}

static void centered(float mid, float y, float scale, uint32_t color, const char *s) {
    drawText(mid - textWidth(s, scale) / 2, y, scale, color, s);
}

/* ---------- pieces ---------- */

static void appIcon(const Entry *e, float x, float y, float scale) {
    float size = ICON * scale;
    if (drawIcon(e->icon, x, y, scale)) return;
    char letter[2] = {(e->title[0] & 0x80) ? '?' : e->title[0], 0};
    drawRect(x, y, size, size, TEAL);
    centered(x + size / 2, y + size / 2 - 15 * scale, scale, BG, letter);
}

static float chip(float x, float y, uint32_t color, const char *s) {
    float w = textWidth(s, 0.42f) + 12;
    drawRect(x, y, w, 17, color);
    drawText(x + 6, y + 2, 0.42f, BG, s);
    return x + w + 6;
}

static void sizeText(char *out, size_t n, unsigned long long bytes) {
    if (!bytes) snprintf(out, n, "Size unknown");
    else if (bytes < 1048576) snprintf(out, n, "%llu KB", (bytes + 1023) / 1024);
    else snprintf(out, n, "%.1f MB", bytes / 1048576.0);
}

static void topBar(const char *right) {
    drawRect(0, 0, 400, 26, PANEL);
    drawRect(0, 26, 400, 2, WOOD);
    drawText(10, 4, 0.55f, ORANGE, "Homebrew Shelf");
    if (right) drawText(390 - textWidth(right, 0.45f), 6, 0.45f, MUTED, right);
}

static void appDetails(const Entry *e, const char *right) {
    drawScreen(SCREEN_TOP, BG);
    topBar(right);
    drawRect(12, 40, 104, 104, CREAM);
    appIcon(e, 16, 44, 2);
    int lines = textBox(128, 38, 260, 2, 0.7f, WHITE, e->title);
    float y = 38 + lines * 21 + 3;
    textBox(128, y, 260, 1, 0.5f, MUTED, e->author);
    char size[32];
    sizeText(size, sizeof(size), e->size);
    float x = chip(128, y + 21, TEAL, size);
    if (e->categories[0]) chip(x, y + 21, ORANGE, e->categories);
    textBox(128, y + 43, 260, 1, 0.42f, MUTED, e->file);
    textBox(12, 152, 376, 5, 0.52f, CREAM, e->description);
}

static void footer(const char *s, const char *right) {
    drawRect(0, 220, 320, 20, PANEL);
    drawText(8, 223, 0.45f, CREAM, s);
    if (right) drawText(312 - textWidth(right, 0.45f), 223, 0.45f, MUTED, right);
}

/* ---------- screens ---------- */

void uiBrowse(const Browser *b) {
    char text[96];
    if (b->search[0]) snprintf(text, sizeof(text), "\"%.20s\"  %u found", b->search, (unsigned)b->shownCount);
    else snprintf(text, sizeof(text), "%u found", (unsigned)b->shownCount);

    drawFrameBegin();
    if (b->shownCount) {
        appDetails(&b->catalog->items[b->shown[b->cursor]], text);
    } else {
        drawScreen(SCREEN_TOP, BG);
        topBar(text);
        centered(200, 95, 0.7f, WHITE, "This shelf is empty");
        centered(200, 125, 0.5f, MUTED, "Press X to change the search, or Y for another shelf.");
    }

    drawScreen(SCREEN_BOTTOM, BG);
    for (int i = 0; i < CATEGORY_COUNT; i++) {
        bool on = i == b->category;
        drawRect(i * TAB_W, 0, TAB_W - 1, TAB_H, on ? ORANGE : PANEL);
        centered((i + 0.5f) * TAB_W, 6, 0.43f, on ? BG : MUTED, tabNames[i]);
    }
    size_t first = b->cursor / PAGE_SIZE * PAGE_SIZE;
    for (int row = 0; row < GRID_ROWS; row++) {
        float y = GRID_Y + row * CELL_H;
        drawRect(4, y + 57, 312, 4, WOOD);
        drawRect(4, y + 61, 312, 2, WOOD_DARK);
        for (int col = 0; col < GRID_COLS; col++) {
            size_t i = first + (size_t)(row * GRID_COLS + col);
            if (i >= b->shownCount) break;
            float x = col * CELL_W + (CELL_W - ICON) / 2.0f;
            if (i == b->cursor) drawRect(x - 4, y + 4, ICON + 8, ICON + 5, ORANGE);
            appIcon(&b->catalog->items[b->shown[i]], x, y + 8, 1);
        }
    }
    snprintf(text, sizeof(text), "%u / %u", (unsigned)(first / PAGE_SIZE + (b->shownCount > 0)),
             (unsigned)((b->shownCount + PAGE_SIZE - 1) / PAGE_SIZE));
    footer("A Install   X Search   Y Shelf   L/R Page", text);
    drawFrameEnd();
}

void uiConfirm(const Entry *e) {
    drawFrameBegin();
    appDetails(e, NULL);
    drawScreen(SCREEN_BOTTOM, BG);
    centered(160, 40, 0.7f, WHITE, "Install this app?");
    drawText(16, 84, 0.45f, MUTED, "Downloads from");
    textBox(16, 100, 288, 5, 0.45f, CREAM, e->url);
    footer("A Install   B Back", NULL);
    drawFrameEnd();
}

void uiProgress(const char *title, const Entry *e, unsigned long long now, unsigned long long total) {
    char text[64];
    drawFrameBegin();
    if (e) {
        appDetails(e, NULL);
    } else {
        drawScreen(SCREEN_TOP, BG);
        topBar(NULL);
        centered(200, 105, 0.7f, WHITE, "Stocking the shelves...");
    }
    drawScreen(SCREEN_BOTTOM, BG);
    centered(160, 60, 0.65f, WHITE, title);
    drawRect(28, 104, 264, 24, PANEL);
    if (total) {
        float part = now < total ? (float)now / total : 1;
        drawRect(31, 107, 258 * part, 18, ORANGE);
        snprintf(text, sizeof(text), "%d%%   %.1f of %.1f MB", (int)(part * 100), now / 1048576.0, total / 1048576.0);
    } else {
        snprintf(text, sizeof(text), "%.1f MB", now / 1048576.0);
    }
    centered(160, 138, 0.5f, CREAM, text);
    footer("B Cancel", NULL);
    drawFrameEnd();
}

void uiMessage(const char *title, bool good, const char *body, const char *hint) {
    drawFrameBegin();
    drawScreen(SCREEN_TOP, BG);
    topBar(NULL);
    centered(200, 105, 0.8f, good ? TEAL : RED, title);
    drawScreen(SCREEN_BOTTOM, BG);
    textBox(16, 60, 288, 8, 0.55f, CREAM, body);
    footer(hint, NULL);
    drawFrameEnd();
}

int uiHitTab(int x, int y) { return y < TAB_H && x >= 0 && x < 320 ? (int)(x / TAB_W) : -1; }

int uiHitIcon(int x, int y) {
    if (y < GRID_Y || y >= GRID_Y + GRID_ROWS * CELL_H || x < 0 || x >= 320) return -1;
    return (y - GRID_Y) / CELL_H * GRID_COLS + x / CELL_W;
}
