/* Homebrew Shelf: browse Universal-DB and the preset Archive.org collection. */
#include "archive.h"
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

static Catalog universalCatalog, archiveCatalog;
static Browser browser = {.catalog = &universalCatalog, .category = 1};
static size_t shownCapacity;
static bool archiveLoaded;

/* ---------- downloading ---------- */

static const char *progressTitle;
static bool installing;

typedef struct {
    char *data;
    size_t len, max;
} Buffer;

static bool toMemory(void *user, const void *data, size_t len) {
    Buffer *b = user;
    if (len > b->max - b->len) return false;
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
        uiProgress(progressTitle, installing ? &browser : NULL, now, total);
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

static bool loadUniversalCatalog(char *err, size_t errSize) {
    Buffer b = {0};
    progressTitle = "Getting the app list";
    bool ok = fetch(CATALOG_URL, &b, MAX_CATALOG, err, errSize);
    if (ok) ok = catalogParse(&universalCatalog, b.data, b.len, err, errSize);
    free(b.data);
    return ok;
}

/* Icons are optional and only apply to Universal-DB entries. */
static void loadIcons(void) {
    int highest = -1;
    for (size_t i = 0; i < universalCatalog.count; i++)
        if (universalCatalog.items[i].icon > highest) highest = universalCatalog.items[i].icon;
    progressTitle = "Getting the icons";
    bool ok = true;
    for (int n = 0; ok && n < 8 && drawIconCount() <= highest; n++) {
        char url[128], err[256];
        Buffer b = {0};
        snprintf(url, sizeof(url), ICONS_URL, n);
        ok = fetch(url, &b, MAX_ICONS, err, sizeof(err)) && drawAddIconSheet(b.data, b.len);
        free(b.data);
    }
}

/* ---------- browser ---------- */

static bool reserveShown(size_t count) {
    if (count <= shownCapacity) return true;
    size_t *p = realloc(browser.shown, count * sizeof(*p));
    if (!p) return false;
    browser.shown = p;
    shownCapacity = count;
    return true;
}

static void applyFilter(void) {
    browser.shownCount = browser.cursor = 0;
    const char *category = browser.archiveMode ? NULL : uiCategories[browser.category];
    for (size_t i = 0; i < browser.catalog->count; i++)
        if (entryMatches(&browser.catalog->items[i], category, browser.search))
            browser.shown[browser.shownCount++] = i;
}

static void lockConsole(bool lock) {
    aptSetHomeAllowed(!lock);
    aptSetSleepAllowed(!lock);
}

static void messageBox(const char *title, bool good, const char *body, const char *hint, u32 keys) {
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & keys) break;
        uiMessage(title, good, body, hint);
    }
}

static void askSearch(void) {
    SwkbdState kb;
    char text[sizeof(browser.search)] = "";
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 30);
    swkbdSetHintText(&kb, "Search by filename or name");
    swkbdSetInitialText(&kb, browser.search);
    if (swkbdInputText(&kb, text, sizeof(text)) == SWKBD_BUTTON_CONFIRM) {
        strcpy(browser.search, text);
        applyFilter();
    }
}

static void installSelected(void) {
    if (!browser.shownCount) return;
    const Entry *e = &browser.catalog->items[browser.shown[browser.cursor]];
    u32 key = 0;
    while (!key && aptMainLoop()) {
        hidScanInput();
        key = hidKeysDown() & (KEY_A | KEY_B);
        uiConfirm(&browser);
    }
    if (key != KEY_A) return;

    char err[256] = "";
    progressTitle = "Installing";
    installing = true;
    lockConsole(true);
    bool ok = installFromUrl(e->url, e->size, showProgress, err, sizeof(err));
    lockConsole(false);
    installing = false;
    markInstalled(&universalCatalog);
    if (archiveLoaded) markInstalled(&archiveCatalog);
    if (ok) messageBox("Installed!", true, "You'll find it on your HOME Menu.", "A OK", KEY_A | KEY_B);
    else messageBox("Not installed", false, err, "A OK", KEY_A | KEY_B);
}

static void switchSource(void) {
    char err[256] = "";
    if (!browser.archiveMode) {
        if (!archiveLoaded) {
            progressTitle = "Loading Archive.org files";
            lockConsole(true);
            bool ok = archiveLoad(&archiveCatalog, showProgress, NULL, err, sizeof(err));
            lockConsole(false);
            if (!ok) {
                messageBox("Archive.org unavailable", false,
                           err[0] ? err : "Could not load the Archive.org file list.",
                           "A / B  Back", KEY_A | KEY_B);
                return;
            }
            archiveLoaded = true;
        }
        if (!reserveShown(archiveCatalog.count)) {
            messageBox("Out of memory", false, "Could not make room for the Archive.org list.",
                       "A / B  Back", KEY_A | KEY_B);
            return;
        }
        browser.catalog = &archiveCatalog;
        browser.archiveMode = true;
        browser.category = 0;
    } else {
        browser.catalog = &universalCatalog;
        browser.archiveMode = false;
        browser.category = 1;
    }
    browser.search[0] = 0;
    applyFilter();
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

static void nextCategory(void) {
    if (browser.archiveMode) return;
    browser.category = (browser.category + 1) % CATEGORY_COUNT;
    applyFilter();
}

static void touch(void) {
    touchPosition p;
    hidTouchRead(&p);
    Hit hit = uiHit(p.px, p.py);
    if (hit == HIT_SEARCH) askSearch();
    else if (hit == HIT_CATEGORY) nextCategory();
    else if (hit == HIT_INSTALL && browser.shownCount) installSelected();
}

/* ---------- start ---------- */

static void run(void) {
    char err[256] = "";
    lockConsole(true);
    bool ok = loadUniversalCatalog(err, sizeof(err));
    if (ok) {
        shownCapacity = universalCatalog.count;
        browser.shown = malloc(shownCapacity * sizeof(*browser.shown));
        if (browser.shown) {
            markInstalled(&universalCatalog);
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
        if (down & KEY_SELECT) {
            switchSource();
        } else if (down & KEY_X) {
            askSearch();
        } else if (down & KEY_Y) {
            nextCategory();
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
    osSetSpeedupEnable(true);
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
        catalogFree(&universalCatalog);
        catalogFree(&archiveCatalog);
        netExit();
        if (am) amExit();
        if (romfs) romfsExit();
    }
    drawExit();
    gfxExit();
    return 0;
}
