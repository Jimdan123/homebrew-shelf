/* All the screens. The top screen is only icons; the touch screen has search and the selected app. */
#include "ui.h"
#include "draw.h"
#include <stdio.h>
#include <string.h>

#define BG RGB(27, 36, 66)
#define PANEL RGB(43, 58, 103)
#define CREAM RGB(244, 228, 193)
#define WHITE RGB(255, 255, 255)
#define MUTED RGB(164, 176, 210)
#define ORANGE RGB(255, 179, 71)
#define TEAL RGB(78, 205, 196)
#define RED RGB(255, 107, 107)

#define ICON 48
#define CELL_W 64
#define CELL_H 76
#define GRID_X 8
#define GRID_Y 6

#define SEARCH_Y 14
#define SEARCH_H 40
#define BUTTON_X 210
#define BUTTON_Y 68
#define BUTTON_W 94
#define BUTTON_H 36
#define FOOTER_Y 218

const char *const uiCategories[CATEGORY_COUNT] = {NULL, "game", "utility", "app", "emulator", "media", "save-tool"};
static const char *const categoryNames[CATEGORY_COUNT] = {"Everything", "Games", "Tools", "Apps",
                                                          "Emulators", "Media", "Save tools"};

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

static const Entry *selected(const Browser *b) {
    return b->shownCount ? &b->catalog->items[b->shown[b->cursor]] : NULL;
}

static void appIcon(const Entry *e, float x, float y) {
    if (drawIcon(e->icon, x, y, 1)) return;
    char letter[2] = {(e->title[0] & 0x80) ? '?' : e->title[0], 0};
    drawRect(x, y, ICON, ICON, TEAL);
    centered(x + ICON / 2, y + 9, 1, BG, letter);
}

static void checkBadge(float x, float y) {
    drawCircle(x, y, 9, BG);
    drawCircle(x, y, 7.5f, TEAL);
    drawLine(x - 3.5f, y, x - 1, y + 3, 2, BG);
    drawLine(x - 1, y + 3, x + 4, y - 3, 2, BG);
}

/* The whole top screen: one page of icons. */
static void iconGrid(const Browser *b) {
    drawScreen(SCREEN_TOP, BG);
    if (!b->shownCount) {
        centered(200, 105, 0.8f, CREAM, "Nothing found");
        return;
    }
    size_t first = b->cursor / PAGE_SIZE * PAGE_SIZE;
    for (size_t i = first; i < first + PAGE_SIZE && i < b->shownCount; i++) {
        const Entry *e = &b->catalog->items[b->shown[i]];
        float x = GRID_X + (i - first) % GRID_COLS * CELL_W + (CELL_W - ICON) / 2.0f;
        float y = GRID_Y + (i - first) / GRID_COLS * CELL_H + (CELL_H - ICON) / 2.0f;
        if (i == b->cursor) {
            drawRect(x - 5, y - 5, ICON + 10, ICON + 10, ORANGE);
            drawRect(x - 1, y - 1, ICON + 2, ICON + 2, BG);
        }
        appIcon(e, x, y);
        if (e->installed) checkBadge(x + ICON - 2, y + ICON - 2);
    }
}

static void loadingTop(void) {
    drawScreen(SCREEN_TOP, BG);
    centered(200, 98, 1, ORANGE, "Homebrew Shelf");
}

static void searchBar(const char *text) {
    float r = SEARCH_H / 2.0f, y = SEARCH_Y + r;
    drawCircle(16 + r, y, r, WHITE);
    drawCircle(304 - r, y, r, WHITE);
    drawRect(16 + r, SEARCH_Y, 288 - SEARCH_H, SEARCH_H, WHITE);
    drawLine(44, y + 3, 49, y + 8, 3, BG);
    drawCircle(39, y - 2, 7.5f, BG);
    drawCircle(39, y - 2, 5, WHITE);
    textBox(58, y - 10, 225, 1, 0.65f, text[0] ? BG : RGB(90, 97, 128), text[0] ? text : "Search");
}

static void button(const char *label, uint32_t color) {
    drawRect(BUTTON_X, BUTTON_Y, BUTTON_W, BUTTON_H, color);
    centered(BUTTON_X + BUTTON_W / 2, BUTTON_Y + 10, 0.55f, BG, label);
}

static void sizeText(char *out, size_t n, unsigned long long bytes) {
    if (!bytes) snprintf(out, n, "Size unknown");
    else if (bytes < 1048576) snprintf(out, n, "%llu KB", (bytes + 1023) / 1024);
    else snprintf(out, n, "%.1f MB", bytes / 1048576.0);
}

static void footer(const char *left, const char *right) {
    drawRect(0, FOOTER_Y, 320, 240 - FOOTER_Y, PANEL);
    drawText(12, FOOTER_Y + 4, 0.45f, CREAM, left);
    if (right) drawText(308 - textWidth(right, 0.45f), FOOTER_Y + 4, 0.45f, MUTED, right);
}

/* ---------- screens ---------- */

void uiBrowse(const Browser *b) {
    char left[48], right[48], size[32], line[128];
    const Entry *e = selected(b);

    drawFrameBegin();
    iconGrid(b);
    drawScreen(SCREEN_BOTTOM, BG);
    searchBar(b->search);
    if (e) {
        int lines = textBox(16, 64, 184, 2, 0.65f, WHITE, e->title);
        sizeText(size, sizeof(size), e->size);
        snprintf(line, sizeof(line), "%s, %.80s", size, e->author);
        textBox(16, 64 + lines * 19.5f + 2, 184, 1, 0.45f, MUTED, line);
        button(e->installed ? "Installed" : "A Install", e->installed ? TEAL : ORANGE);
        textBox(16, 128, 288, 5, 0.55f, CREAM, e->description);
    } else {
        textBox(16, 76, 288, 3, 0.55f, CREAM, "Try another search, or press Y to look somewhere else.");
    }
    snprintf(left, sizeof(left), "Y  %s", categoryNames[b->category]);
    if (e)
        snprintf(right, sizeof(right), "L/R  Page %u of %u", (unsigned)(b->cursor / PAGE_SIZE + 1),
                 (unsigned)((b->shownCount + PAGE_SIZE - 1) / PAGE_SIZE));
    footer(left, e ? right : NULL);
    drawFrameEnd();
}

void uiConfirm(const Browser *b) {
    const Entry *e = selected(b);
    drawFrameBegin();
    iconGrid(b);
    drawScreen(SCREEN_BOTTOM, BG);
    centered(160, 24, 0.7f, WHITE, e->installed ? "Install it again?" : "Install this?");
    textBox(16, 62, 288, 2, 0.6f, ORANGE, e->title);
    textBox(16, 104, 288, 1, 0.45f, MUTED, e->file);
    drawText(16, 126, 0.45f, MUTED, "Downloads from");
    textBox(16, 141, 288, 5, 0.45f, CREAM, e->url);
    footer("A  Install", "B  Back");
    drawFrameEnd();
}

void uiProgress(const char *title, const Browser *b, unsigned long long now, unsigned long long total) {
    char text[64];
    drawFrameBegin();
    if (b) iconGrid(b);
    else loadingTop();
    drawScreen(SCREEN_BOTTOM, BG);
    centered(160, 48, 0.65f, WHITE, title);
    if (b) textBox(28, 76, 264, 1, 0.5f, MUTED, selected(b)->title);
    drawRect(28, 104, 264, 24, PANEL);
    if (total) {
        float part = now < total ? (float)now / total : 1;
        drawRect(31, 107, 258 * part, 18, ORANGE);
        snprintf(text, sizeof(text), "%d%%   %.1f of %.1f MB", (int)(part * 100), now / 1048576.0, total / 1048576.0);
    } else {
        snprintf(text, sizeof(text), "%.1f MB", now / 1048576.0);
    }
    centered(160, 138, 0.5f, CREAM, text);
    footer("B  Cancel", NULL);
    drawFrameEnd();
}

void uiMessage(const char *title, bool good, const char *body, const char *hint) {
    drawFrameBegin();
    loadingTop();
    drawScreen(SCREEN_BOTTOM, BG);
    centered(160, 40, 0.75f, good ? TEAL : RED, title);
    textBox(16, 80, 288, 8, 0.55f, CREAM, body);
    footer(hint, NULL);
    drawFrameEnd();
}

Hit uiHit(int x, int y) {
    if (y >= SEARCH_Y && y < SEARCH_Y + SEARCH_H && x >= 16 && x < 304) return HIT_SEARCH;
    if (y >= BUTTON_Y && y < BUTTON_Y + BUTTON_H && x >= BUTTON_X && x < BUTTON_X + BUTTON_W) return HIT_INSTALL;
    if (y >= FOOTER_Y && x < 150) return HIT_CATEGORY;
    return HIT_NONE;
}
