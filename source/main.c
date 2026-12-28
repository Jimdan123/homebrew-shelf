/* Homebrew Shelf: browse Universal-DB and install 3DS homebrew over Wi-Fi. */
#include "catalog.h"
#include "draw.h"
#include "install.h"
#include "net.h"
#include "ui.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CATALOG_URL "https://db.universal-team.net/data/full.json"
#define ICONS_URL "https://db.universal-team.net/unistore/universal-db-%d.t3x"
#define MAX_CATALOG (8 * 1024 * 1024)
#define MAX_ICONS (4 * 1024 * 1024)

static Catalog catalog;
static Browser browser = {.catalog = &catalog};

/* ---------- downloading ---------- */

static const char *progressTitle;
static const Entry *progressEntry;

typedef struct {
    char *data;
    size_t len, max;
} Buffer;

static bool toMemory(void *user, const void *data, size_t len) {
    Buffer *b = user;
    if (b->len + len > b->max) return false;
    memcpy(b->data + b->len, data, len);
    b->len += len;
    return true;
}

static bool showProgress(void *user, unsigned long long now, unsigned long long total) {
    (void)user;
    static u64 last;
    hidScanInput();
    if (hidKeysDown() & KEY_B) return false;
    u64 t = osGetTime();
    if (t - last >= 100) {
        last = t;
        uiProgress(progressTitle, progressEntry, now, total);
    }
    return true;
}

static bool fetch(const char *url, Buffer *b, size_t max, char *err, size_t errSize) {
    *b = (Buffer){malloc(max), 0, max};
    if (!b->data) {
        snprintf(err, errSize, "Out of memory");
        return false;
    }
    return netDownload(url, toMemory, showProgress, b, err, errSize);
}

static bool loadCatalog(char *err, size_t errSize) {
    Buffer b;
    progressTitle = "Getting the app list";
    bool ok = fetch(CATALOG_URL, &b, MAX_CATALOG, err, errSize) &&
              catalogParse(&catalog, b.data, b.len, err, errSize);
    free(b.data);
    return ok;
}

/* Icons are a bonus: if they fail to load, the app shows letters instead. */
static void loadIcons(void) {
    int highest = -1;
    for (size_t i = 0; i < catalog.count; i++)
        if (catalog.items[i].icon > highest) highest = catalog.items[i].icon;
    progressTitle = "Getting the icons";
    bool ok = true;
    for (int n = 0; ok && n < 8 && drawIconCount() <= highest; n++) {
        char url[128], err[256];
        Buffer b;
        snprintf(url, sizeof(url), ICONS_URL, n);
        ok = fetch(url, &b, MAX_ICONS, err, sizeof(err)) && drawAddIconSheet(b.data, b.len);
        free(b.data);
    }
}

/* ---------- actions ---------- */

static void lockConsole(bool lock) {
    aptSetHomeAllowed(!lock);
    aptSetSleepAllowed(!lock);
}

static void applyFilter(void) {
    browser.shownCount = browser.cursor = 0;
    for (size_t i = 0; i < catalog.count; i++)
        if (entryMatches(&catalog.items[i], uiCategories[browser.category], browser.search))
            browser.shown[browser.shownCount++] = i;
}

static void askSearch(void) {
    SwkbdState kb;
    char text[sizeof(browser.search)] = "";
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 30);
    swkbdSetHintText(&kb, "Search (leave empty for all)");
    swkbdSetInitialText(&kb, browser.search);
    if (swkbdInputText(&kb, text, sizeof(text)) == SWKBD_BUTTON_CONFIRM) {
        strcpy(browser.search, text);
        applyFilter();
    }
}

static void messageBox(const char *title, bool good, const char *body, const char *hint, u32 keys) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & keys) break;
        uiMessage(title, good, body, hint);
    }
}

static void installSelected(void) {
    const Entry *e = &catalog.items[browser.shown[browser.cursor]];
    u32 key = 0;
    while (!key && aptMainLoop()) {
        hidScanInput();
        key = hidKeysDown() & (KEY_A | KEY_B);
        uiConfirm(e);
    }
    if (key != KEY_A) return;

    char err[256] = "";
    progressTitle = "Installing";
    progressEntry = e;
    lockConsole(true);
    bool ok = installFromUrl(e->url, e->size, showProgress, err, sizeof(err));
    lockConsole(false);
    progressEntry = NULL;
    if (ok) messageBox("Installed!", true, "You'll find it on your HOME Menu.", "A OK", KEY_A | KEY_B);
    else messageBox("Not installed", false, err, "A OK", KEY_A | KEY_B);
}

static void moveCursor(u32 keys) {
    size_t n = browser.shownCount, c = browser.cursor;
    if (!n) return;
    if (keys & KEY_RIGHT) c = (c + 1) % n;
    else if (keys & KEY_LEFT) c = (c + n - 1) % n;
    else if (keys & KEY_DOWN) c = c + GRID_COLS < n ? c + GRID_COLS : n - 1;
    else if (keys & KEY_UP) c = c >= GRID_COLS ? c - GRID_COLS : 0;
    else if (keys & KEY_R) c = c + PAGE_SIZE < n ? c + PAGE_SIZE : n - 1;
    else if (keys & KEY_L) c = c >= PAGE_SIZE ? c - PAGE_SIZE : 0;
    browser.cursor = c;
}

/* Tap a tab to switch, an icon to select it, or the selected icon to install it. */
static void touch(void) {
    touchPosition p;
    hidTouchRead(&p);
    int tab = uiHitTab(p.px, p.py), icon = uiHitIcon(p.px, p.py);
    if (tab >= 0) {
        browser.category = tab;
        applyFilter();
    } else if (icon >= 0) {
        size_t i = browser.cursor / PAGE_SIZE * PAGE_SIZE + (size_t)icon;
        if (i >= browser.shownCount) return;
        if (i == browser.cursor) installSelected();
        else browser.cursor = i;
    }
}

/* ---------- start ---------- */

static void run(void) {
    char err[256] = "";
    lockConsole(true);
    bool ok = loadCatalog(err, sizeof(err));
    if (ok) {
        browser.shown = malloc(catalog.count * sizeof(*browser.shown));
        if (browser.shown) {
            loadIcons();
        } else {
            ok = false;
            snprintf(err, sizeof(err), "Out of memory");
        }
    }
    lockConsole(false);
    if (!ok) {
        messageBox("Could not load the list", false, err, "START Exit", KEY_START);
        return;
    }

    applyFilter();
    hidSetRepeatParameters(20, 5);
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        if (down & KEY_START) break;
        moveCursor(hidKeysDownRepeat());
        if (down & KEY_X) {
            askSearch();
        } else if (down & KEY_Y) {
            browser.category = (browser.category + 1) % CATEGORY_COUNT;
            applyFilter();
        } else if (down & KEY_TOUCH) {
            touch();
        } else if ((down & KEY_A) && browser.shownCount) {
            installSelected();
        }
        uiBrowse(&browser);
    }
}

int main(void) {
    gfxInitDefault();
    osSetSpeedupEnable(true); /* New 3DS only, harmless on others */
    if (drawInit()) {
        bool romfs = R_SUCCEEDED(romfsInit());
        bool am = R_SUCCEEDED(amInit());
        bool net = netInit();
        if (romfs && am && net)
            run();
        else
            messageBox("Could not start", false,
                       !am    ? "The installer is not available. This app needs custom firmware (Luma3DS)."
                       : !net ? "The network did not start. Is Wi-Fi on?"
                              : "The app's own files are missing. Try installing it again.",
                       "START Exit", KEY_START);
        free(browser.shown);
        catalogFree(&catalog);
        netExit();
        if (am) amExit();
        if (romfs) romfsExit();
    }
    drawExit();
    gfxExit();
    return 0;
}
