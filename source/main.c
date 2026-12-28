/* Homebrew Shelf: browse Universal-DB and install 3DS homebrew over Wi-Fi. */
#include "catalog.h"
#include "install.h"
#include "net.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CATALOG_URL "https://db.universal-team.net/data/full.json"
#define MAX_CATALOG (8 * 1024 * 1024)
#define ROWS 26

static PrintConsole top, bottom;
static Catalog catalog;
static size_t *shown, shownCount, cursor;
static char search[64];

static const char *const categories[] = {NULL, "game", "utility", "app", "emulator", "media", "save-tool"};
static size_t category;

/* ---------- downloading ---------- */

typedef struct {
    char *data;
    size_t len;
} Buffer;

static bool toMemory(void *user, const void *data, size_t len) {
    Buffer *b = user;
    if (b->len + len > MAX_CATALOG) return false;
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
    if (t - last < 200) return true;
    last = t;
    consoleSelect(&bottom);
    if (total) {
        int filled = (int)(now * 30 / total);
        printf("\x1b[24;1H [");
        for (int i = 0; i < 30; i++) putchar(i < filled ? '#' : '-');
        printf("] %3d%%", (int)(now * 100 / total));
    }
    printf("\x1b[25;1H %.1f MB   B: cancel   ", now / 1048576.0);
    fflush(stdout);
    gfxFlushBuffers();
    return true;
}

static bool loadCatalog(char *err, size_t errSize) {
    Buffer b = {malloc(MAX_CATALOG), 0};
    if (!b.data) {
        snprintf(err, errSize, "Out of memory");
        return false;
    }
    bool ok = netDownload(CATALOG_URL, toMemory, showProgress, &b, err, errSize) &&
              catalogParse(&catalog, b.data, b.len, err, errSize);
    free(b.data);
    return ok;
}

/* ---------- screens ---------- */

static void applyFilter(void) {
    shownCount = 0;
    cursor = 0;
    for (size_t i = 0; i < catalog.count; i++)
        if (entryMatches(&catalog.items[i], categories[category], search)) shown[shownCount++] = i;
}

static void drawList(void) {
    consoleSelect(&top);
    consoleClear();
    printf("\x1b[36mHomebrew Shelf\x1b[0m  %s  %u found", categories[category] ? categories[category] : "all",
           (unsigned)shownCount);
    if (search[0]) printf("  \"%.12s\"", search);
    size_t first = cursor / ROWS * ROWS;
    for (size_t i = 0; i < ROWS && first + i < shownCount; i++) {
        const Entry *e = &catalog.items[shown[first + i]];
        printf("\x1b[%u;1H%s%c %-46.46s\x1b[0m", (unsigned)i + 3, first + i == cursor ? "\x1b[7m" : "",
               first + i == cursor ? '>' : ' ', e->title);
    }
}

static void drawDetails(void) {
    consoleSelect(&bottom);
    consoleClear();
    if (shownCount) {
        const Entry *e = &catalog.items[shown[cursor]];
        printf("\x1b[33m%.78s\x1b[0m\nby %.70s\n\n%.400s\n\n", e->title, e->author, e->description);
        printf("Type: %.70s\nFile: %.70s\nSize: %.1f MB\n", e->categories, e->file, e->size / 1048576.0);
    } else {
        printf("Nothing matches. Press X to change the search\nor Y to change the category.\n");
    }
    printf("\x1b[28;1HA install  X search  Y category");
    printf("\x1b[29;1HUp/Down move  L/R page  START exit");
}

static void askSearch(void) {
    SwkbdState kb;
    char text[sizeof(search)] = "";
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, sizeof(search) - 1);
    swkbdSetHintText(&kb, "Search (leave empty for all)");
    swkbdSetInitialText(&kb, search);
    if (swkbdInputText(&kb, text, sizeof(text)) == SWKBD_BUTTON_CONFIRM) {
        strcpy(search, text);
        applyFilter();
    }
}

/* Waits for one of the buttons. Returns 0 if the app is being closed. */
static u32 waitKey(u32 keys) {
    while (aptMainLoop()) {
        hidScanInput();
        u32 k = hidKeysDown() & keys;
        if (k) return k;
        gfxFlushBuffers();
        gspWaitForVBlank();
    }
    return 0;
}

static void installSelected(void) {
    const Entry *e = &catalog.items[shown[cursor]];
    consoleSelect(&bottom);
    consoleClear();
    printf("Install this?\n\n\x1b[33m%.78s\x1b[0m\n%.78s\n%.1f MB\n\nFrom: %.150s\n\nA: install   B: back", e->title,
           e->file, e->size / 1048576.0, e->url);
    if (waitKey(KEY_A | KEY_B) != KEY_A) return;

    consoleClear();
    printf("Installing %.60s...\n\nKeep the console on and near your Wi-Fi.", e->title);
    char err[256] = "";
    aptSetHomeAllowed(false);
    aptSetSleepAllowed(false);
    bool ok = installFromUrl(e->url, e->size, showProgress, err, sizeof(err));
    aptSetSleepAllowed(true);
    aptSetHomeAllowed(true);

    consoleClear();
    if (ok) printf("\x1b[32mInstalled!\x1b[0m\n\nIt will be on your HOME Menu.");
    else printf("\x1b[31mNot installed\x1b[0m\n\n%s", err);
    printf("\n\nPress A to go back.");
    waitKey(KEY_A | KEY_B);
}

/* ---------- start ---------- */

static void run(void) {
    char err[256] = "";
    printf("Loading the homebrew list...\n");
    gfxFlushBuffers();
    aptSetHomeAllowed(false);
    aptSetSleepAllowed(false);
    bool ok = loadCatalog(err, sizeof(err));
    aptSetSleepAllowed(true);
    aptSetHomeAllowed(true);
    if (ok) {
        shown = malloc(catalog.count * sizeof(*shown));
        if (!shown) {
            ok = false;
            snprintf(err, sizeof(err), "Out of memory");
        }
    }
    if (!ok) {
        consoleClear();
        printf("Could not load the list:\n%s\n\nPress START to exit.", err);
        waitKey(KEY_START);
        return;
    }

    applyFilter();
    bool redraw = true;
    hidSetRepeatParameters(20, 4);
    while (aptMainLoop()) {
        if (redraw) {
            drawList();
            drawDetails();
            redraw = false;
        }
        gfxFlushBuffers();
        gspWaitForVBlank();
        hidScanInput();
        u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
        if (down & KEY_START) break;

        size_t before = cursor;
        if (shownCount) {
            if (rep & KEY_DOWN) cursor = (cursor + 1) % shownCount;
            else if (rep & KEY_UP) cursor = (cursor + shownCount - 1) % shownCount;
            else if (rep & KEY_R) cursor = cursor + ROWS < shownCount ? cursor + ROWS : shownCount - 1;
            else if (rep & KEY_L) cursor = cursor > ROWS ? cursor - ROWS : 0;
        }
        redraw = cursor != before;

        if (down & KEY_X) {
            askSearch();
            redraw = true;
        } else if (down & KEY_Y) {
            category = (category + 1) % (sizeof(categories) / sizeof(*categories));
            applyFilter();
            redraw = true;
        } else if ((down & KEY_A) && shownCount) {
            installSelected();
            redraw = true;
        }
    }
}

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_TOP, &top);
    consoleInit(GFX_BOTTOM, &bottom);
    osSetSpeedupEnable(true); /* New 3DS only, harmless on others */

    bool romfs = R_SUCCEEDED(romfsInit());
    bool am = R_SUCCEEDED(amInit());
    bool net = netInit();

    if (romfs && am && net) {
        run();
    } else {
        printf("Could not start:\n");
        if (!romfs) printf("- app files missing\n");
        if (!am) printf("- installer not available. Custom firmware\n  (Luma3DS) is needed.\n");
        if (!net) printf("- network failed. Is Wi-Fi on?\n");
        printf("\nPress START to exit.");
        waitKey(KEY_START);
    }

    free(shown);
    catalogFree(&catalog);
    netExit();
    if (am) amExit();
    if (romfs) romfsExit();
    gfxExit();
    return 0;
}
