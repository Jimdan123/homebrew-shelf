/* Homebrew Shelf: browse the preset Archive.org collection. */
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

static Catalog catalog;
static Browser browser = {.catalog = &catalog};

/* ---------- downloading ---------- */

static const char *progressTitle;
static bool installing;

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

/* ---------- browser ---------- */

static void applyFilter(void) {
    browser.shownCount = browser.cursor = 0;
    for (size_t i = 0; i < catalog.count; i++)
        if (entryMatches(&catalog.items[i], browser.search))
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
    const Entry *e = &catalog.items[browser.shown[browser.cursor]];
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

static void touch(void) {
    touchPosition p;
    hidTouchRead(&p);
    Hit hit = uiHit(p.px, p.py);
    if (hit == HIT_SEARCH) askSearch();
    else if (hit == HIT_INSTALL && browser.shownCount) installSelected();
}

/* ---------- start ---------- */

static void run(void) {
    char err[256] = "";
    lockConsole(true);
    progressTitle = "Loading Archive.org files";
    bool ok = archiveLoad(&catalog, showProgress, err, sizeof(err));
    if (ok) {
        browser.shown = malloc(catalog.count * sizeof(*browser.shown));
        if (!browser.shown) {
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
        catalogFree(&catalog);
        netExit();
        if (am) amExit();
        if (romfs) romfsExit();
    }
    drawExit();
    gfxExit();
    return 0;
}
